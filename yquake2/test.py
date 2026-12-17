#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-only
"""Boot a disposable krnl disk with a user-supplied baseq2 directory."""
import argparse
from array import array
import json
import os
from pathlib import Path
import re
import runpy
import select
import socket
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import wave

ROOT = Path(os.environ["KRNL"])
OUT = Path(os.environ["OUT"])
BUILD = ROOT / "build/x86_64"
command = runpy.run_path(str(ROOT / "scripts/test-sdl.py"))["command"]
qmp = runpy.run_path(str(ROOT / "scripts/test-sdl3.py"))["qmp"]


def disk(temp, data, play):
    tree = temp / "root"
    shutil.copytree(BUILD / "image/ext2root", tree)
    dest = tree / "quake2"
    (dest / "baseq2").mkdir(parents=True)
    if not play:
        (dest / "baseq2/autoexec.cfg").write_text('bind w "+forward"\n')
    for pak in data.glob("pak*.pak"):
        shutil.copyfile(pak, dest / "baseq2" / pak.name)
    binary = "yquake2.elf" if play else "yqtest.elf"
    subprocess.run(["llvm-strip", "-o", tree / "bin/yquake2", OUT / binary], check=True)
    used = sum(p.stat().st_size for p in tree.rglob("*") if p.is_file())
    size = 64 + used * 11 // (10 * 1024 * 1024)
    # Preserve krnl's boot archive and grow the second MBR partition for the PAKs.
    image = temp / "disk.img"
    with image.open("wb") as out, (BUILD / "disk.img").open("rb") as template:
        out.write(template.read(1024 * 1024))
        out.seek(446 + 16 + 12)
        out.write(struct.pack("<I", size * 2048))
        out.truncate((size + 1) * 1024 * 1024)
    subprocess.run(["/sbin/mke2fs", "-q", "-t", "ext2", "-F", "-b", "1024", "-O", "none,filetype",
                    "-E", "offset=1048576", "-d", tree, image, str(size * 1024)], check=True)
    return image


def scanout(stream, path, renderer):
    qmp(stream, "screendump", filename=str(path))
    magic, size, depth, pixels = path.read_bytes().split(b"\n", 3)
    width, height = map(int, size.split())
    if magic != b"P6" or depth != b"255" or width < 320 or height < 240:
        raise RuntimeError("Unexpected framebuffer format")
    # GL presents at the lower left, SDL software at the upper left.
    top = height - 240 if renderer != "soft" else 0
    samples = []
    for y in range(16, 188, 4):
        for x in range(16, 304, 4):
            offset = (width * (top + y) + x) * 3
            samples.append(pixels[offset:offset + 3])
    if len(set(samples)) < 16:
        raise RuntimeError("No textured view on scanout")
    return samples


def play(proc, log):
    # A level change can shut down the base game without exiting the process.
    output = b""
    while b"krnl$ " not in output:
        chunk = os.read(proc.stdout.fileno(), 65536)
        if not chunk:
            return
        log.write(chunk)
        sys.stdout.buffer.write(chunk)
        sys.stdout.buffer.flush()
        output = output[-256:] + chunk
    if b"exited (code=0)" not in output:
        raise RuntimeError("Yamagi failed, see build/x86_64/yquake2/yquake2.log")


def verify(proc, log, temp, renderer):
    frames = []
    output = bytearray()
    deadline = time.monotonic() + 160
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(10)
        sock.connect(str(temp / "monitor"))
        with sock.makefile("rwb", buffering=0) as stream:
            json.loads(stream.readline())
            qmp(stream, "qmp_capabilities")
            while b"krnl$ " not in output:
                remaining = deadline - time.monotonic()
                if remaining <= 0 or not select.select([proc.stdout], [], [], remaining)[0]:
                    raise TimeoutError("Yamagi did not exit")
                chunk = os.read(proc.stdout.fileno(), 65536)
                if not chunk:
                    raise RuntimeError("QEMU stopped during gameplay")
                log.write(chunk)
                output.extend(chunk)
                if output.count(b"[yq2] active ") > len(frames):
                    frames.append(scanout(stream, temp / "frame.ppm", renderer))

    if f"Successfully loaded ref_{renderer}.so as rendering backend.".encode() not in output:
        raise RuntimeError(f"Requested renderer {renderer} did not load")
    lines = re.findall(rb"\[yq2\] active (\d+) server (\d+) pos (-?\d+) (-?\d+) yaw (-?\d+)", output)
    if len(lines) != 2 or len(frames) != 2 or b"Map: base1" not in output:
        raise RuntimeError("Incomplete base1 run")
    first, last = [tuple(map(int, row)) for row in lines]
    if first[0] != 3 or last[0] != 25 or last[1] <= first[1]:
        raise RuntimeError("Client or server did not advance")
    if first[2:4] == last[2:4] or first[4] == last[4]:
        raise RuntimeError("Expected keyboard movement and mouse rotation")
    changed = sum(a != b for a, b in zip(*frames))
    if changed < len(frames[0]) // 10:
        raise RuntimeError("Scanout did not change with movement")
    task = re.search(rb"spawned task #(\d+) \(elf-exec\)", output)
    if not task or b"ShutdownGame" not in output or b"task #" + task[1] + b" exited (code=0)" not in output:
        raise RuntimeError("Yamagi did not shut down cleanly")
    print(f"PASS {renderer} base1, server frames {first[1]} to {last[1]}, keyboard and mouse, "
          f"{changed}/{len(frames[0])} changed display samples, clean exit")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="directory containing pak0.pak")
    parser.add_argument("--play", action="store_true", help="start the normal client in a QEMU window")
    parser.add_argument("--renderer", choices=("soft", "gl1", "gl3"), default="soft")
    args = parser.parse_args()
    if not (args.data / "pak0.pak").is_file():
        parser.error("Set YQ2_DATA to your baseq2 directory containing pak0.pak")
    firmware = os.getenv("OVMF") or next((path for path in (
        "/usr/share/OVMF/OVMF_CODE_4M.fd", "/usr/share/qemu/edk2-x86_64-code.fd",
        "/usr/share/OVMF/OVMF_CODE.fd") if Path(path).is_file()), None)
    if not firmware:
        parser.error("Set OVMF to the x86-64 firmware code file")
    with tempfile.TemporaryDirectory(dir=BUILD) as tmp, (OUT / "yquake2.log").open("wb", buffering=0) as log:
        temp = Path(tmp)
        image = disk(temp, args.data, args.play)
        boot = temp / "esp/EFI/BOOT"
        boot.mkdir(parents=True)
        shutil.copyfile(ROOT / "build/x86_64-efi/esp/EFI/BOOT/BOOTX64.EFI", boot / "BOOTX64.EFI")
        cmd = ["qemu-system-x86_64", "-machine", "pc", "-smp", "2", "-m", "320M",
               "-monitor", "none", "-serial", "stdio", "-no-reboot",
               "-drive", f"if=pflash,format=raw,readonly=on,file={firmware}",
               "-drive", f"format=raw,file=fat:rw:{temp}/esp,if=ide",
               "-drive", f"file={image},format=raw,if=none,id=hd0",
               "-device", "virtio-blk-pci,drive=hd0,disable-modern=on", "-device", "intel-hda"]
        if args.play:
            cmd += ["-device", "hda-output"]
        else:
            cmd += ["-display", "none", "-qmp", f"unix:{temp}/monitor,server=on,wait=off",
                    "-audiodev", f"wav,id=snd,path={temp}/audio.wav", "-device", "hda-output,audiodev=snd"]
        with subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, bufsize=0) as proc:
            try:
                command(proc, log)
                for service in ("gpu", "hid", "snd"):
                    command(proc, log, f"svc start {service}-srv")
                    time.sleep(0.35)
                command(proc, log, "cd /ext2/quake2")
                proc.stdin.write(f"/ext2/bin/yquake2 +set vid_renderer {args.renderer} +set r_mode 0 +map base1\n".encode())
                if args.play:
                    return play(proc, log)
                verify(proc, log, temp, args.renderer)
            finally:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()

        with wave.open(str(temp / "audio.wav"), "rb") as wav:
            pcm = array("h", wav.readframes(wav.getnframes()))
            if sys.byteorder != "little":
                pcm.byteswap()
            if wav.getsampwidth() != 2 or not pcm or min(pcm) > -500 or max(pcm) < 500:
                raise RuntimeError("No HDA playback signal")
            print(f"PASS HDA playback, {wav.getnframes()} PCM frames")


if __name__ == "__main__":
    main()
