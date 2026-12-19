#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Launch Quake III on x86_64 krnl with a disposable baseq3 directory."""
import argparse
import os
import re
from pathlib import Path
import select
import shutil
import struct
import subprocess
import tempfile
import threading
import time

ROOT = Path(os.environ.get("KRNL", Path(__file__).resolve().parents[2])).resolve()
BUILD = ROOT / "build/x86_64"


def disk(temp, binary, data):
    tree = temp / "root"
    shutil.copytree(BUILD / "image/ext2root", tree)
    dest = tree / "q3/baseq3"
    dest.mkdir(parents=True)
    for pak in data.glob("pak*.pk3"):
        shutil.copyfile(pak, dest / pak.name)
    subprocess.run(["llvm-strip", "-o", tree / "bin/q3a", binary], check=True)
    used = sum(p.stat().st_size for p in tree.rglob("*") if p.is_file())
    size = 64 + used * 11 // (10 * 1024 * 1024)
    # Keep the boot archive and enlarge the second MBR partition for the PK3s.
    image = temp / "disk.img"
    with image.open("wb") as out, (BUILD / "disk.img").open("rb") as template:
        out.write(template.read(1024 * 1024))
        out.seek(446 + 16 + 12)
        out.write(struct.pack("<I", size * 2048))
        out.truncate((size + 1) * 1024 * 1024)
    subprocess.run(["/sbin/mke2fs", "-q", "-t", "ext2", "-F", "-b", "4096", "-O", "none,filetype",
                    "-E", "offset=1048576", "-d", tree, image, str(size * 256)], check=True)
    return image


def command(proc, log, cmd="", timeout=60):
    if cmd:
        proc.stdin.write((cmd + "\n").encode())
    output = bytearray()
    deadline = time.monotonic() + timeout
    while b"krnl$ " not in output[-4096:]:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not select.select([proc.stdout], [], [], remaining)[0]:
            raise TimeoutError(f"Timeout during {cmd or 'boot'}")
        chunk = os.read(proc.stdout.fileno(), 65536)
        if not chunk:
            raise RuntimeError("QEMU stopped")
        log.write(chunk)
        if cmd.startswith("/ext2/bin/"):
            print(chunk.decode(errors="replace"), end="", flush=True)
        output.extend(chunk)
    return output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("data", type=Path, help="directory containing pak0.pk3")
    parser.add_argument("--args", help="override the game command line")
    parser.add_argument("--qmp", type=Path, help="optional QEMU monitor socket path")
    parser.add_argument("--play", action="store_true", help="open a QEMU window")
    parser.add_argument("--timeout", type=int, help="seconds (benchmarks capped at 30, interactive default 600)")
    args = parser.parse_args()
    benchmark = not args.play and args.args is None
    if args.args is None:
        args.args = "+set com_introplayed 1 +set r_fullscreen 0 +set r_mode 3 "
        args.args += ("+set timedemo 1 +set nextdemo quit +demo four.dm_68" if benchmark
                      else "+devmap q3dm1 +addbot sarge")
    if args.timeout is not None and args.timeout <= 0:
        parser.error("--timeout must be positive")
    limited = not args.play or "timedemo" in args.args.lower()
    timeout = min(args.timeout or 30, 30) if limited else args.timeout or 600
    if not (args.data / "pak0.pk3").is_file():
        parser.error("Supply a baseq3 directory containing pak0.pk3")
    firmware = os.getenv("OVMF") or next((path for path in (
        "/usr/share/OVMF/OVMF_CODE_4M.fd", "/usr/share/qemu/edk2-x86_64-code.fd",
        "/usr/share/OVMF/OVMF_CODE.fd") if Path(path).is_file()), None)
    if not firmware:
        parser.error("Set OVMF to the x86-64 firmware code file")
    log_path = args.binary.with_name("q3a.log")
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp, log_path.open("wb", buffering=0) as log:
        temp = Path(tmp)
        image = disk(temp, args.binary, args.data)
        cmd = ["qemu-system-x86_64", "-machine", "pc", "-smp", "2", "-m", "768M",
               "-monitor", "none", "-serial", "stdio", "-no-reboot",
               "-drive", f"if=pflash,format=raw,readonly=on,file={firmware}",
               "-drive", f"file={image},format=raw,if=ide",
               "-kernel", str(ROOT / "build/x86_64-efi/esp/EFI/BOOT/BOOTX64.EFI"),
               "-append", "root=/dev/blk0p2"]
        if os.access("/dev/kvm", os.R_OK | os.W_OK):
            cmd += ["-enable-kvm", "-cpu", "host"]
        if args.qmp:
            cmd += ["-qmp", f"unix:{args.qmp},server=on,wait=off"]
        if not args.play:
            cmd += ["-display", "none"]
        with subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, bufsize=0) as proc:
            # One host clock covers boot, service setup, game loading and playback.
            # Kill QEMU even if the guest stops answering or serial output blocks.
            expired = threading.Event()

            def stop():
                expired.set()
                proc.kill()

            watchdog = threading.Timer(timeout, stop)
            watchdog.start()
            try:
                command(proc, log)
                for service in ("gpu", "hid"):
                    command(proc, log, f"svc start {service}-srv")
                    expired.wait(0.35)
                command(proc, log, "cd /ext2/q3")
                if b"/ext2/q3" not in command(proc, log, "pwd"):
                    raise RuntimeError(f"Game directory unavailable, see {log_path}")
                result = command(proc, log, "/ext2/bin/q3a " + args.args, timeout)
                task = re.search(rb"spawned task #(\d+) \(elf-exec\)", result)
                if not task or b"task #" + task[1] + b" exited (code=0)" not in result:
                    raise RuntimeError(f"Quake III failed, see {log_path}")
                if benchmark and not re.search(rb"(?:1260|Timedemo sample: [1-9][0-9]*) frames, [0-9.]+ seconds: [0-9.]+ fps", result):
                    raise RuntimeError(f"Incomplete four.dm_68 timedemo, see {log_path}")
            except (RuntimeError, TimeoutError, BrokenPipeError) as exc:
                if expired.is_set():
                    raise SystemExit(f"Run stopped at wall-time limit ({timeout}s), see {log_path}") from exc
                raise
            finally:
                watchdog.cancel()
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()


if __name__ == "__main__":
    main()
