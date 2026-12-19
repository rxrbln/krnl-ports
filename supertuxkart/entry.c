// SPDX-License-Identifier: GPL-2.0-only
#include <png.h>
#include <pthread.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

// libpng checks for a consistent jmp_buf size on repeated png_jmpbuf calls.
// Both callers use krnl's setjmp and longjmp, with storage owned by libpng.
jmp_buf *stk_png_set_longjmp_fn(png_structp png, png_longjmp_ptr fn, size_t size)
{
    return png_set_longjmp_fn(png, fn, sizeof(jmp_buf));
}

static uint64_t deadline;

static uint64_t monotonic_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) _exit(1);
    return (uint64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
}

static void *watchdog(void *unused)
{
    for (;;) {
        uint64_t now = monotonic_ms();
        if (now >= deadline) {
            static const char msg[] = "STK benchmark exceeded 30 seconds\n";
            write(STDERR_FILENO, msg, sizeof(msg) - 1);
            _exit(124);
        }
        uint64_t left = deadline - now;
        usleep((left > 250 ? 250 : left) * 1000);
    }
}

int stk_main(int argc, char **argv);

int main(int argc, char **argv)
{
    deadline = monotonic_ms() + 30000;
    int profiling = 0, no_player = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strncmp(argv[i], "--aiNP=", 7)) no_player = 1;
        if (!strcmp(argv[i], "--benchmark") ||
            !strncmp(argv[i], "--profile-time=", 15) ||
            !strncmp(argv[i], "--profile-laps=", 15)) {
            profiling = 1;
        }
    }
    // STK 1.5's ordinary race AI dereferences the missing player kart.
    if (no_player && !profiling) {
        fputs("Use --ai for a player race or --profile-time with --aiNP.\n", stderr);
        return 2;
    }
    if (profiling) {
        pthread_t timer;
        if (pthread_create(&timer, NULL, watchdog, NULL)) return 1;
        pthread_detach(timer);
    }
    return stk_main(argc, argv);
}
