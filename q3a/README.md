# Quake III Arena on x86_64 krnl

This port builds [id Software's GPL engine](https://github.com/id-Software/Quake-III-Arena/tree/dbe4ddb10315479fc00086f08e25d968b4b43c49) with krnl SDL and libGL. Supply your
own patched retail baseq3 directory, including the game, UI and client QVMs.
The interpreter runs these modules locally. Audio, Internet play and native
game libraries are disabled. Use a krnl build with full 32-bit ext2 stat
sizes so the engine can find the ZIP directory at the end of pak0.pk3.

From the krnl root with LLVM, QEMU, OVMF, Python 3 and e2fsprogs installed:

```sh
make -j8 ARCH=x86_64 INTERACTIVE=1 build/x86_64-efi/esp/EFI/BOOT/BOOTX64.EFI build/x86_64/disk.img
make -j8 -C ports ARCH=x86_64 q3a
python3 ports/q3a/run.py ports/build/x86_64/q3a/q3a.elf /path/to/baseq3
python3 ports/q3a/run.py ports/build/x86_64/q3a/q3a.elf /path/to/baseq3 --play
```

The first command after the build runs the 640×480 `four.dm_68` timedemo
headlessly. Each benchmark has a 30-second wall-clock limit from QEMU
launch, including guest boot and game startup. The port stops after 20 seconds
of playback or 25 seconds from game startup, whichever comes first. A shorter
run prints `Timedemo sample` and the number of frames measured. Compare
samples separately from full 1,260-frame runs. A timeout without a clean
exit fails the run. Look for the fps
line in the terminal or `ports/build/x86_64/q3a/q3a.log`. The second opens a
QEMU window and starts a local q3dm1 match with Sarge. To change the game
command line, pass e.g. `--args '+set com_introplayed 1 +map q3dm7'`.
Use `--timeout` to shorten the benchmark limit. Interactive `--play` sessions
default to 600 seconds and can run longer unless the arguments include
`timedemo`.

On physical krnl hardware, `+set timedemo 1` also starts a watchdog that
stops Q3 after 29 seconds even if the frame loop stalls. From the parent of
`baseq3`, run

```sh
/ext2/bin/q3a +set com_introplayed 1 +set r_fullscreen 0 +set r_mode 3 +set timedemo 1 +set nextdemo quit +demo four.dm_68
```

The launcher copies pak*.pk3 to a disposable disk. It selects KVM if
accessible. Set OVMF to override firmware detection. Use the grave key to
open the console and enter `/quit` to exit. For a persistent installation,
copy `ports/build/x86_64/q3a/q3a` to the guest and run it from the parent
of baseq3 with gpu-srv and hid-srv running.
