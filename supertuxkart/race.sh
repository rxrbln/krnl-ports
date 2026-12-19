#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-only
# Host launcher for a staged copy on krnl with the Navi 23 pipe driver.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/../.."
root=${STK_ROOT:-/nfs/stk}
[[ $root =~ ^/[a-zA-Z0-9_./-]+$ ]] || { echo "Invalid STK_ROOT" >&2; exit 2; }
export HW_RETRY=0
hw() { scripts/hw-serial.sh "$@"; }
counter() {
    hw 6 'cat /dev/fb0/ctl' | awk '
        /1920x1080x32/ && /gfx=pipe_draw/ {
            for (i=1; i<=NF; i++) {
                if ($i ~ /^pipe_hw=[0-9]+$/) draws=substr($i,9)
                if ($i ~ /^flips=[0-9]+$/) flips=substr($i,7)
            }
            if (length(draws) && length(flips)) { print draws, flips; found=1 }
        }
        END { if (!found) exit 1 }
    '
}
mode=${1:-watch}
vars="SUPERTUXKART_DATADIR=$root SUPERTUXKART_SAVEDIR=$root/save HOME=$root/save STK_LOAD_TIMES=1"
case "$mode" in
    watch)
        vars="$vars STK_DEMO_ONCE=1"
        args="--demo-mode=1 --demo-laps=2 --demo-karts=4 --demo-tracks=lighthouse --ai=gnu,nolok,konqi"
        wait_s=240 ;;
    bench)
        args="--profile-time=5 --fps-debug --track=lighthouse --aiNP=tux,gnu,nolok,konqi"
        # Allow for the shell login and ELF transfer. The game enforces 30 s.
        wait_s=37 ;;
    *) echo "Usage: $0 [watch|bench]" >&2; exit 2 ;;
esac
read -r before first_flip < <(counter) || { echo "Expected 1080p and gfx=pipe_draw" >&2; exit 1; }
log=$(mktemp "${TMPDIR:-/tmp}/stk-$mode.XXXXXX")
echo "Saving race log to $log"
hw "$wait_s" "export $vars; $root/supertuxkart $args --seed=1 --screensize=1920x1080 --windowed --no-sound --disable-polling --xmas=2 --easter=2 --log=1 --log=nocolor" | tee "$log"
read -r after last_flip < <(counter)
echo "Hardware draws $((after-before)), flips $((last_flip-first_flip))"
# Broken texture uploads can leave only the loading screen draws and a
# fast loop presenting empty frames. Require sustained drawing for this scene.
if ((last_flip <= first_flip || after-before < last_flip-first_flip)); then
    echo "Too few hardware draws for Lighthouse. Check texture settings." >&2
    exit 1
fi
if [[ $mode == bench ]]; then
    awk -f "$here/profile.awk" "$log"
else
    grep -q 'Demo ended with 4 finished karts' "$log"
fi
