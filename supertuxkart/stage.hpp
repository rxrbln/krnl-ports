// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <cstdlib>
#include <cstdio>
#include <time.h>

// Monotonic timestamps, shared across the main thread's loading stages.
inline void stk_stage(const char *name, const char *detail = "")
{
    if (!std::getenv("STK_LOAD_TIMES")) return;
    timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts)) return;
    long ms = ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    static const long start = ms;
    std::printf("[stk-load] %ld ms %s %s\n", ms - start, name, detail);
}
