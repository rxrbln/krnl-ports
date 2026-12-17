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
| `tyrquake` | [TyrQuake](https://disenchant.net/tyrquake/) 0.71, NetQuake with OpenGL | `id1/pak0.pak` of Quake, given with `-basedir` |
| `yquake2` | [Yamagi Quake II](yquake2/README.md), x86_64 with GL3, GL1 and software rendering | Classic Quake II `baseq2/pak0.pak` in the working directory |

Yamagi needs a krnl tree with SDL3 and POSIX support. See the [build and test instructions](yquake2/README.md).
The default x86_64 build includes Yamagi when `SDL3_SRC` is set.

TyrQuake was tested on x86_64 in QEMU (`timedemo demo1`). x86 builds. The other architectures do not link yet, as krnl lacks the helper functions of the
compiler for `long double` there.

## A new port

`<port>/port.mk` fetches the sources into `$(DIST)`, checks their SHA-256, unpacks them below `$(OUT)`, applies `patches/*.patch`
(`-p1`) and builds. Add its name to `PORTS` in the `Makefile`. The sources themselves do not go into this repository.

`make sdk` of krnl writes what a port needs to `build/$(ARCH)/sdk.mk`:

| Variable | Content |
|----------|---------|
| `KRNL_CC`, `KRNL_CXX`, `KRNL_AR` | compilers and archiver |
| `KRNL_CFLAGS` | target, architecture and include directories |
| `KRNL_LD`, `KRNL_LDFLAGS` | linker, with the linker script of the architecture |
| `KRNL_LIBS` | libSDL, libGL, libc and the base library, in the order for the linker |
| `KRNL_HEADERS` | headers of krnl, as dependencies |

The build files are under the GPL, version 2. A patch has the license of the program it changes.
