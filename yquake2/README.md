# Yamagi Quake II for krnl

This x86_64 port builds the base game and three renderers into one executable.
The build downloads [Yamagi revision a3647d66](https://github.com/yquake2/yquake2/tree/a3647d661f9df3834794cbbdb01ef78fc0217a70)
and verifies its SHA-256. Supply your own classic Quake II game data.

## Build

Use a krnl tree with the SDK target plus the changes from
[SDL3](https://github.com/rxrbln/krnl/pull/33),
[POSIX file I/O](https://github.com/rxrbln/krnl/pull/34) and
[exclusive input](https://github.com/rxrbln/krnl/pull/36).
The port asks krnl to build its SDL3 archive separately because the SDK
currently exports the original SDL library. Use the usual krnl toolchain
with LLVM (including llvm-objcopy and llvm-strip), GNU Make, curl, tar,
sha256sum and patch. Use absolute paths without spaces.

From the krnl-ports root, set `KRNL` to the krnl checkout. It defaults to
the parent directory when building inside the submodule.

```sh
export KRNL=/path/to/krnl
git clone --depth 1 --branch release-3.4.22 https://github.com/libsdl-org/SDL.git ../SDL-3.4.22
export SDL3_SRC="$PWD/../SDL-3.4.22"
make -j6 ARCH=x86_64 yquake2
```

Install `build/x86_64/yquake2/yquake2` on krnl. Start it from a writable
directory containing `baseq2/pak0.pak`. For example, with the executable
installed under `/ext2/bin`, run one of these commands. The timedemo uses
1920×1080 and requires a display that size and a PAK containing the demo.

```sh
/ext2/bin/yquake2 +set r_mode 4 +map base1
/ext2/bin/yquake2 +set vid_renderer gl3 +set r_mode 21 +set timedemo 1 +demomap demo1.dm2
```

## QEMU

Prepare krnl's normal x86_64 build dependencies, including its rivr compiler.
Install Python 3, qemu-system-x86_64, OVMF and e2fsprogs. Set `OVMF` to
the firmware code file if automatic detection fails.

```sh
export YQ2_DATA=/path/to/Quake2/baseq2
make -j6 test-yquake2
make -j6 test-yquake2 YQ2_RENDERER=gl1
make -j6 test-yquake2 YQ2_RENDERER=gl3
make -j6 run-yquake2 YQ2_RENDERER=gl3
```

Both targets load `base1` at 320×240 and default to `soft`. They copy
`pak*.pak` to a temporary disk. Saves and settings disappear on exit.
Open the console with the grave key and enter `quit` to leave interactive play.

The headless test links a separate probe into `yqtest.elf`. It checks the
requested renderer, IPv4 address conversion, server progress, keyboard
movement, mouse rotation, visible frame changes, HDA audio and clean exit.
See `build/x86_64/yquake2/yquake2.log` for serial output. GL can run in
software on QEMU. On Intel hardware, check `GL_RENDERER` and compare
`pipe_hw` and `pipe_sw` in `/dev/fb0/ctl` during gameplay.

## Port boundaries

Two small patches apply
to build-directory copies of the Unix backend. One allows startup on a
single-user system where the only UID is 0. The other lets the game loader
find the linked base game without a physical `game.so` file. The renderers
and base game are linked with private symbols. Loadable mods are unsupported.

The standalone client uses Yamagi's renderer selection (GL3 by default).
The launcher passes `-portable`, `+set vid_fullscreen 0` and `+set r_vsync 0`
before user arguments. The boot framebuffer cannot switch display modes,
and its zero refresh rate stalls Yamagi's VSync frame scheduling. SDL gamepad
support is unavailable. The client continues with keyboard and mouse.

The Unix network backend builds directly from Yamagi. A private compatibility
header supplies IPv4 address lookup through krnl libc and rejects IPv6.
The QEMU test covers IPv4 address conversion and local client/server loopback.
Remote multiplayer has not been verified.
