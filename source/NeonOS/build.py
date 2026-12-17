#!/usr/bin/env python3
"""
NeonOS x86_64 Build Script
Compiles 100% original NASM bootloaders + freestanding 64-bit C kernel
using TOOLCHAIN_PATHS.json and produces bootable raw disk image os.img.
"""

import json
import math
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SRC = ROOT / "src"
BUILD = ROOT / "build"


def run(cmd, desc):
    print(f"[BUILD] {desc}")
    res = subprocess.run(cmd, cwd=ROOT)
    if res.returncode != 0:
        print(f"[ERROR] Failed: {' '.join(str(c) for c in cmd)}", file=sys.stderr)
        sys.exit(res.returncode)


def main():
    tc_path = ROOT / "TOOLCHAIN_PATHS.json"
    with open(tc_path, "r", encoding="utf-8-sig") as f:
        tc = json.load(f)

    nasm = tc["nasm"]
    clang = tc["clang"]
    lld = tc["lld"]

    BUILD.mkdir(exist_ok=True)
    obj_dir = BUILD / "obj"
    obj_dir.mkdir(exist_ok=True)

    # 1. Assemble 64-bit kernel entry & ISR stubs
    entry_obj = obj_dir / "entry.o"
    run([nasm, "-f", "elf64", str(SRC / "kernel" / "entry.asm"), "-o", str(entry_obj)],
        "Assembling kernel/entry.asm (ELF64)")

    # 2. Compile all freestanding 64-bit C sources
    c_sources = sorted((SRC / "kernel").glob("*.c")) + sorted((SRC / "kernel" / "apps").glob("*.c"))
    objs = [entry_obj]

    cflags = [
        "--target=x86_64-unknown-none-elf",
        "-ffreestanding",
        "-O2",
        "-Wall",
        "-Wextra",
        "-mno-red-zone",
        "-mno-sse",
        "-mno-sse2",
        "-mno-mmx",
        "-fno-stack-protector",
        "-fno-pic",
        "-fno-pie",
        "-fno-builtin",
        "-mcmodel=small",
    ]

    for cfile in c_sources:
        rel_name = cfile.relative_to(SRC / "kernel").as_posix().replace("/", "_")
        obj = obj_dir / (rel_name + ".o")
        run([clang, *cflags, "-c", str(cfile), "-o", str(obj)],
            f"Compiling {cfile.relative_to(ROOT)}")
        objs.append(obj)

    # 3. Link 64-bit flat kernel binary at 0x100000
    kernel_bin = BUILD / "kernel.bin"
    kernel_elf = BUILD / "kernel.elf"
    linker_ld = SRC / "kernel" / "linker.ld"

    run([lld, "-T", str(linker_ld), "-nostdlib", "-o", str(kernel_elf), *[str(o) for o in objs]],
        "Linking kernel.elf (x86_64 @ 0x100000)")
    run([lld, "-T", str(linker_ld), "--oformat=binary", "-nostdlib", "-o", str(kernel_bin), *[str(o) for o in objs]],
        "Linking kernel.bin (flat binary @ 0x100000)")

    kernel_bytes = kernel_bin.read_bytes()
    kernel_size = len(kernel_bytes)
    kernel_sectors = math.ceil(kernel_size / 512)
    print(f"[INFO]  kernel.bin size = {kernel_size} bytes ({kernel_sectors} sectors)")

    if kernel_sectors > 700:
        print("[ERROR] Kernel exceeds 350 KB staging window!", file=sys.stderr)
        sys.exit(1)

    # 4. Generate boot_config.inc for Stage 2
    boot_cfg = BUILD / "boot_config.inc"
    boot_cfg.write_text(
        f"%define KERNEL_SECTORS {kernel_sectors}\n"
        f"%define KERNEL_SIZE_BYTES {kernel_size}\n",
        encoding="ascii",
    )

    # 5. Assemble Stage 1 MBR and Stage 2 Bootloader
    mbr_bin = BUILD / "mbr.bin"
    stage2_bin = BUILD / "stage2.bin"

    run([nasm, "-f", "bin", str(SRC / "boot" / "mbr.asm"), "-o", str(mbr_bin)],
        "Assembling boot/mbr.asm (Stage 1 MBR)")
    run([nasm, "-f", "bin", f"-I{BUILD}/", str(SRC / "boot" / "stage2.asm"), "-o", str(stage2_bin)],
        "Assembling boot/stage2.asm (Stage 2 VBE + Long Mode)")

    mbr_bytes = mbr_bin.read_bytes()
    stage2_bytes = stage2_bin.read_bytes()

    assert len(mbr_bytes) == 512, f"MBR must be 512 bytes, got {len(mbr_bytes)}"
    assert mbr_bytes[510:512] == b"\x55\xaa", "MBR missing 0xAA55 boot signature!"
    assert len(stage2_bytes) == 4096, f"Stage 2 must be 4096 bytes, got {len(stage2_bytes)}"

    # 6. Assemble bootable raw disk image os.img (2 MiB aligned)
    disk_size = 2 * 1024 * 1024
    img = bytearray(disk_size)
    img[0:512] = mbr_bytes
    img[512:512 + 4096] = stage2_bytes
    img[512 + 4096:512 + 4096 + kernel_size] = kernel_bytes

    out_img = ROOT / "os.img"
    out_img.write_bytes(img)
    print(f"[OK]    Built bootable image: {out_img.name} ({len(img)} bytes, kernel={kernel_size} bytes)")


if __name__ == "__main__":
    main()
