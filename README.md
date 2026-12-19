# krnl-ports

Programs of others, built for [krnl](https://github.com/rxrbln/krnl) against its own libc, libGL and libSDL.
In the krnl tree this repository is the submodule `ports`.

```bash
git submodule update --init ports
make -C ports ARCH=x86_64 tyrquake      # result: ports/build/x86_64/tyrquake/tyr-glquake
```

In a checkout of its own, `KRNL=<krnl tree>` names the tree to build against.

| Port | Program | Needs at run time |
|------|---------|-------------------|
| `libpcap` | [libpcap](https://www.tcpdump.org/) 1.11.1, static library and headers | krnl network server for live capture |
| `tcpdump` | [tcpdump](https://www.tcpdump.org/) 4.99.7, linked with `libpcap` | root for live capture |
| `tyrquake` | [TyrQuake](https://disenchant.net/tyrquake/) 0.71, NetQuake with OpenGL | `id1/pak0.pak` of Quake, given with `-basedir` |
| `sdl3` | [SDL](https://libsdl.org) 3.4.22 with a backend for krnl: `lib/libSDL3.a`, `include` | gpu-srv, hid-srv, snd-srv |
| `sdl2-compat` | [sdl2-compat](https://github.com/libsdl-org/sdl2-compat) 2.32.76 on `sdl3`: `lib/libSDL2.a`, `include` | the same |
| `sdl12-compat` | [sdl12-compat](https://github.com/libsdl-org/sdl12-compat) 1.2.78 on `sdl2-compat`: `lib/libSDL.a`, `include` | the same |

TyrQuake is tested on x86_64 in QEMU (`timedemo demo1`). x86 builds. The other architectures do not link yet, as krnl lacks the helper
functions of the compiler for `long double` there.

## libpcap and tcpdump

Use a krnl SDK with `abi/capture.h`. In addition to the SDK toolchain, the build uses
curl, sha256sum, tar, patch, sed, Bison, Flex and llvm-strip. The ports verify the SHA-256
digests of the upstream source archives before unpacking them.

```sh
make -C ports ARCH=x86_64 tcpdump
```

The executable is `ports/build/x86_64/tcpdump/tcpdump`. To build the library alone use
`make -C ports ARCH=x86_64 libpcap`. Add `-Iports/build/x86_64/libpcap/include` when
compiling a client and link `ports/build/x86_64/libpcap/lib/libpcap.a` before `KRNL_LIBS`.

The passive backend lists devices from `/net/interfaces` and opens `/net/<interface>/capture`.
It reports raw IP on `lo` and Ethernet on other interfaces. Use `tcpdump -D` to list them and
`tcpdump -p -i eth0 -nn icmp` to capture without requesting promiscuous mode. The backend
supports directions, selectable descriptors, timeouts, nonblocking reads and userspace BPF.
Built-in and isolated wired drivers with receive filter controls support
`pcap_set_promisc`. The last requesting handle to close restores normal reception.
Unsupported devices return `PCAP_WARNING_PROMISC_NOTSUP` with an active handle.
Use `-p` to opt out even when other readers request promiscuous reception.
Receive statistics count records read before filtering. Drops reflect the last record read.

Filter expressions support numeric IPv4 and IPv6 addresses, IPv4 host lookups and a small
built-in list of protocol and service names. Use numeric ports for other services. Reverse
DNS, privilege switching, monitor mode and injection are unavailable.
With `-v -w`, statistics are printed at the end of capture.

## SDL

`make -C ports ARCH=x86_64 sdl12-compat` builds all three SDL ports, each on the one before it. A port puts its library in
`build/$(ARCH)/<port>/lib`, the headers for programs in `build/$(ARCH)/<port>/include`, and its test programs in
`build/$(ARCH)/<port>/test`. A program links one of the three libraries, then `KRNL_LIBS` without `KRNL_SDL_LIB`, krnl's own libSDL:

| API | Compiler flags | Library |
|-----|----------------|---------|
| SDL 3 | `-I.../sdl3/include` | `sdl3/lib/libSDL3.a` |
| SDL 2 | `-I.../sdl2-compat/include` (`<SDL2/SDL.h>`), also `.../include/SDL2` for `<SDL.h>` | `sdl2-compat/lib/libSDL2.a` |
| SDL 1.2 | `-I.../sdl12-compat/include -I.../sdl12-compat/include/SDL -DNO_SDL_GLU -DNO_SDL_GLEXT` | `sdl12-compat/lib/libSDL.a` |

krnl has no dynamic loader, so libSDL2.a contains SDL3 with its `SDL_` names renamed to `KRNL_SDL_`, and libSDL.a of SDL 1.2 contains both,
with the names of SDL2 renamed to `KRNL2_SDL_`. A program links only one of them. The backend of SDL3 is a patch with its own license, the
GPL, version 2, so the libraries are under the GPL as a whole.

What the backend does: one display and one window. A software window starts at the origin of the scanout, moves and resizes, and is clipped
to the display; the area it leaves turns black. An OpenGL window stays at the origin with the size of its context, through krnl's libGL,
one context per process. SDL's 2D renderer draws in software; the SDL GPU API, gamepads, haptics, sensors, recording, dynamic loading,
processes and the folders of the user and the program are not there, nor thread priorities. Keyboard and mouse come from hid-srv, text as
printable ASCII; PS/2 has the same codes for the cursor keys and the keypad, the cursor keys win. Playback goes to the first card of
snd-srv in its format, mono or stereo with 16 bits.

The test programs run in QEMU from krnl: `make test-sdl` (the upstream test suites) and `make test-sdl-smoke`, see `docs/sdl-automation.md`
of krnl. Tested: x86_64 in QEMU.

## A new port

`<port>/port.mk` fetches the sources into `$(DIST)`, checks their SHA-256, unpacks them below `$(OUT)`, applies `patches/*.patch`
(`-p1`) and builds. Add its name to `PORTS` in the `Makefile`, and what it builds on as a dependency there: it finds those ports in
`$(BUILD)/<port>`. The sources themselves do not go into this repository.

`make sdk` of krnl writes what a port needs to `build/$(ARCH)/sdk.mk`:

| Variable | Content |
|----------|---------|
| `KRNL_CC`, `KRNL_CXX`, `KRNL_AR` | compilers and archiver |
| `KRNL_CFLAGS` | target, architecture and include directories |
| `KRNL_CXXFLAGS` | the same for C++, with the C++ options of krnl and its `user` directory for `common/*.h` |
| `KRNL_LD`, `KRNL_LDFLAGS` | linker, with the linker script of the architecture |
| `KRNL_LIBS` | libSDL, libGL, libc and the base library, in the order for the linker |
| `KRNL_SDL_LIB` | krnl's own libSDL in `KRNL_LIBS`, for ports that bring their own |
| `KRNL_HEADERS` | headers of krnl, as dependencies |

The build files are under the GPL, version 2. A patch has the license of the program it changes.
