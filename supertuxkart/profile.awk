# SPDX-License-Identifier: GPL-2.0-only
# Use render-loop intervals as in the Pine64 Mesa test. ProfileWorld counts
# physics ticks. Skip the countdown and the first moving sample.
 /Using the fixed pipeline/ { legacy = 1 }
 /Number of frames:/ { finished = 1 }
 /STK benchmark exceeded|user fault isolated/ { failed = 1 }
 /\] fps: time / && $5 > 0 {
    for (i = 6; i < NF; ++i) {
        if ($i != "dt" || $(i+1) <= 0) continue
        if (++samples > 1) {
            elapsed += $(i+1)
            if (elapsed <= 5) {
                duration = elapsed
                frames++
            }
        }
        break
    }
}
END {
    if (!legacy || !finished || failed || !frames || elapsed < 4.9) {
        print "Incomplete five-second legacy profile" > "/dev/stderr"
        exit 1
    }
    printf "%d intervals in %.4f seconds, %.2f FPS\n", frames, duration, frames/duration
}
