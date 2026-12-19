# SuperTuxKart 1.5 on krnl

This opt-in x86_64 port builds the offline game and a separate Lighthouse
mesh test. The game uses its bundled Irrlicht, Bullet, AngelScript and
kart AI with legacy OpenGL, SDL2 over SDL3, FreeType and HarfBuzz.

## Build

Use a native x86_64 Linux host with Clang, LLD and LLVM tools on PATH.
The tested toolchain uses LLVM 19, GCC 14, the GNU C++ and glibc development
headers and static archives, and OpenSSL and curl headers. The game uses
a private C++ runtime for exceptions, RTTI, threads and streams. It uses
the host GNU C locale tables and links against krnl libc. This depends
on the host GNU archive layout. Other toolchains are untested.

From the krnl checkout with the ports submodule initialized, run

```sh
make -j8 -C ports ARCH=x86_64 supertuxkart
```

The target downloads and checks the 1.5 source and data archive (about
693 MiB) and dependencies. Copy the executable `supertuxkart` and the
entire `src/data` tree from `ports/build/x86_64/supertuxkart/` to a
directory such as `/nfs/stk` with `data` directly under it.

## Play

Start gpu-srv and hid-srv and use a writable save directory with room for logs,
settings, kart icons and player data. A writable NFS directory works well.
For a new save, place `offline/config.xml` in
`/nfs/stk/save/config-0.10/config.xml` to select legacy OpenGL at
1920×1080, geometry level 2, vsync off and offline mode. The sample caps textures at 128 pixels
to fit the GPU-accessible memory on a small BAR.

On Navi 23 with GPU-only VRAM enabled, check for `high_total_kib` and
`gfx=pipe_draw` in `/dev/fb0/ctl`. In the saved configuration, change
`max_texture_size` to 4096 for the full source sizes. Keep
`enable_high_definition_textures="2"` so the legacy renderer uses the
configured limit. The HD preset imposes a separate 2048-pixel limit.
At 512 and above, a driver limited to a 256 MiB BAR can show only the
clear color. Verify that the race renders before accepting an FPS result.

In the krnl shell, launch the menu or use the second invocation to go
straight into a four-kart player race. On first menu launch, select Offline
Account and enter a local name. Use the Up arrow to accelerate.

```sh
export SUPERTUXKART_DATADIR=/nfs/stk SUPERTUXKART_SAVEDIR=/nfs/stk/save HOME=/nfs/stk/save
/nfs/stk/supertuxkart --no-sound --disable-polling
/nfs/stk/supertuxkart -R --track=lighthouse --kart=tux --ai=gnu,nolok,konqi --no-sound --disable-polling
```

The game uses the C/POSIX locale. Audio, online services, gamepads and
haptics are unavailable. The online menus are still present. HTTP and
socket requests fail, and reaching an unavailable OpenSSL operation
terminates the process. Use the legacy renderer. Vulkan is untested.

## Replay from the host

With the game staged as above, gpu-srv in pipe mode and the test machine idle, use
the host launcher. Set `HW_HOST` to the krnl shell host and `STK_ROOT` to
the installation path on the target. Run from the krnl checkout.

```sh
export HW_HOST=192.0.2.1 STK_ROOT=/nfs/stk
ports/supertuxkart/race.sh watch
ports/supertuxkart/race.sh bench
```

The launcher saves a log and checks for at least one hardware draw per
flip on average. This catches the observed clear-only frames. It assumes
no other graphics clients are active and cannot verify image quality.

## Watch one complete race

Use the data and save paths above. In a separate krnl shell session run

```sh
export STK_DEMO_ONCE=1 STK_LOAD_TIMES=1
/nfs/stk/supertuxkart --demo-mode=1 --demo-laps=2 --demo-karts=4 --demo-tracks=lighthouse --ai=gnu,nolok,konqi --seed=1 --screensize=1920x1080 --windowed --no-sound --disable-polling --xmas=2 --easter=2 --log=1 --log=nocolor
```

With `STK_DEMO_ONCE` set, the game enters the demo immediately and exits
when all karts finish or the demo is interrupted. Leave the controls idle.
The camera follows the last kart on the grid. This spectator mode has no
benchmark time limit. Use a fresh shell for ordinary menu play.

`STK_LOAD_TIMES` adds elapsed milliseconds to the console starting at
configuration setup. The catalog includes all installed karts. The later
`kart` lines identify the actual racers. The interval between `karts ready`
and `go` includes the start sequence.

## Reproduce the hardware profile

Use the same environment and initial settings as above. On Navi 23 check
`cat /dev/fb0/ctl` for 1920×1080 and `gfx=pipe_draw`. Run one race per log.

```sh
/nfs/stk/supertuxkart --profile-time=5 --fps-debug --seed=1 --track=lighthouse --aiNP=tux,gnu,nolok,konqi --screensize=1920x1080 --windowed --no-sound --disable-polling --xmas=2 --easter=2 --log=1 --log=nocolor
```

This shortens the Pine64 Mesa workload to five seconds of race time.
A watchdog caps profiling and benchmark launches at 30 seconds from
main entry, including loading and shutdown. Timeout status is 124.
Ordinary interactive play has no watchdog. Reserve `--aiNP` for profiles.
For a player race, use `--ai` so the AI can find the player kart.

After a clean exit, run the following on the build host with the captured
console output or the save directory's `config-0.10/stdout.log`.

```sh
awk -f ports/supertuxkart/profile.awk race.log
```

The script counts positive render-loop intervals in the first five wall
seconds of movement, skipping the countdown and first moving sample.
SuperTuxKart's built-in Average FPS counts physics updates. Per-frame
logging adds I/O overhead, so keep the log destination consistent.

## Separate mesh test

Copy `stk-track-test` and the `lighthouse` directory from
`ports/build/x86_64/supertuxkart/` to the same parent on the target.
For example, with the parent on NFS at `/nfs/stk` and gpu-srv running,
the krnl shell commands are

```sh
/nfs/stk/stk-track-test /nfs/stk/lighthouse
/nfs/stk/stk-track-test /nfs/stk/lighthouse --render
/nfs/stk/stk-track-test /nfs/stk/lighthouse --bench
```

The first command checks 115 driveline quads and raycasts against the 42,094
triangles in lighthouse_track.spm. It requires a hit at every quad center.
The second also draws one 640×480 frame. The benchmark requires a 1920×1080
display. On Navi 23 check `cat /dev/fb0/ctl` for `gfx=pipe_draw`. If needed,
enable it before opening graphics clients with `echo set pipe3d 1 > /dev/fb0/ctl`.
This switch lasts for the lifetime of the GPU service.

The `--bench` command has a 30-second wall-time limit starting at program entry.
This includes loading, collision checks, warm-up, rendering and device teardown.
A timeout exits with status 124 and produces no FPS result. Neither the collision
test nor `--render` starts the watchdog.

The benchmark warms up for 12 frames and draws 1,380 timed frames. It interpolates
12 camera positions per sector and looks one sector ahead. It calls glFinish
before and after timing. Data loading, collision validation and warm-up are
excluded. Count hardware/software draws before and after each run to detect a
change in renderer behavior. On the i5-2500K with Navi 23 this workload submitted
37,584 hardware draws including warm-up, with no software draws.

### Mesh test scope

The mesh test uses vertex colors and one base texture per material. The reader
only accepts this release's unskinned Lighthouse track file. It omits additional
scene objects, lighting effects, material shaders, kart models, gameplay and AI.
The test supplies its own isolated renderer configuration and ignores joystick
and network notifications. The Irrlicht build disables Vulkan and ZIP archives.
Only ASCII paths are supported in its file dialog.
