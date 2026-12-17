#!/usr/bin/env python3
"""Builds os.img for Reynard OS from src/ with nasm, clang and ld.lld only."""
import concurrent.futures as cf
import json
import pathlib
import struct
import subprocess
import sys
import time

ROOT = pathlib.Path(__file__).resolve().parent
SRC, OUT = ROOT / "src", ROOT / "build"
TOOLS = json.loads((ROOT / "TOOLCHAIN_PATHS.json").read_text(encoding="utf-8-sig"))
SECTOR, STAGE2_SECTORS, KERNEL_LBA, FS_LBA = 512, 8, 9, 2048
CLUSTERS, CLUSTER = 8192, 1024
IMAGE_SECTORS = 20480                      # 10 MiB
MAX_KERNEL = 0x80000                       # bounce buffer 0x10000-0x8FFFF

CFLAGS = ["--target=x86_64-unknown-none-elf", "-std=gnu11", "-ffreestanding", "-nostdlib", "-fno-pic",
          "-mcmodel=small", "-mno-red-zone", "-fno-stack-protector", "-fno-asynchronous-unwind-tables",
          "-fno-math-errno", "-fno-strict-aliasing", "-O2", "-msse2", "-Wall", "-Wextra",
          "-Wno-missing-field-initializers", "-Wno-misleading-indentation", "-Wno-empty-body", "-Wno-sign-compare",
          "-I", str(SRC / "kernel")]


def run(*cmd):
    r = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if r.stderr.strip():
        print(r.stderr.strip())
    if r.returncode:
        sys.exit(f"failed: {pathlib.Path(str(cmd[0])).name}")


def compile_c(f):
    o = OUT / (f.stem + ".o")
    extra = ["-fno-builtin"] if f.name == "lib.c" else []
    run(TOOLS["clang"], *CFLAGS, *extra, "-c", f, "-o", o)
    return o


def filesystem():
    """DenFS image: superblock, 16-bit chain table, 128-entry directory, 1 KiB clusters."""
    fat, dirents, data = [0] * CLUSTERS, b"", bytearray(CLUSTERS * CLUSTER)
    fat[0], nxt = 0xFFFF, 1
    t = time.localtime()
    stamp = (t.tm_year - 2000) << 20 | t.tm_mon << 16 | t.tm_mday << 11 | t.tm_hour << 6 | t.tm_min
    for f in sorted((SRC / "files").iterdir()):
        body = f.read_bytes().replace(b"\r\n", b"\n")
        n = (len(body) + CLUSTER - 1) // CLUSTER
        for i in range(n):
            fat[nxt + i] = nxt + i + 1 if i < n - 1 else 0xFFFF
        data[nxt * CLUSTER:nxt * CLUSTER + len(body)] = body
        dirents += struct.pack("<40sIIII8x", f.name.encode(), len(body), nxt if n else 0, stamp, 1)
        nxt += n
    sb = struct.pack("<8sIIIIII", b"DENFS1\0\0", CLUSTERS, FS_LBA + 1, 32, FS_LBA + 33, 16, FS_LBA + 64)
    meta = bytearray(64 * SECTOR)
    meta[:len(sb)] = sb
    meta[SECTOR:SECTOR + CLUSTERS * 2] = struct.pack(f"<{CLUSTERS}H", *fat)
    meta[33 * SECTOR:33 * SECTOR + len(dirents)] = dirents
    return bytes(meta) + bytes(data)


def main():
    OUT.mkdir(exist_ok=True)
    sources = sorted((SRC / "kernel").glob("*.c")) + sorted((SRC / "apps").glob("*.c"))
    with cf.ThreadPoolExecutor() as ex:
        objs = list(ex.map(compile_c, sources))
    entry, kernel = OUT / "entry.o", OUT / "kernel.bin"
    run(TOOLS["nasm"], "-f", "elf64", SRC / "kernel/entry.asm", "-o", entry)
    run(TOOLS["lld"], "-T", SRC / "kernel/kernel.ld", "--oformat", "binary", "-Map", OUT / "kernel.map",
        entry, *objs, "-o", kernel)
    blob = kernel.read_bytes()
    blob += bytes(-len(blob) % SECTOR)
    if len(blob) > MAX_KERNEL:
        sys.exit(f"kernel is {len(blob)} bytes, limit is {MAX_KERNEL}")
    ksec = len(blob) // SECTOR
    run(TOOLS["nasm"], "-f", "bin", f"-DSTAGE2_SECTORS={STAGE2_SECTORS}", SRC / "boot/stage1.asm", "-o", OUT / "stage1.bin")
    run(TOOLS["nasm"], "-f", "bin", f"-DKERNEL_SECTORS={ksec}", f"-DKERNEL_LBA={KERNEL_LBA}",
        SRC / "boot/stage2.asm", "-o", OUT / "stage2.bin")
    s1, s2 = (OUT / "stage1.bin").read_bytes(), (OUT / "stage2.bin").read_bytes()
    assert len(s1) == SECTOR and len(s2) <= STAGE2_SECTORS * SECTOR and KERNEL_LBA + ksec <= FS_LBA
    img = bytearray(IMAGE_SECTORS * SECTOR)
    for lba, part in ((0, s1), (1, s2), (KERNEL_LBA, blob), (FS_LBA, filesystem())):
        assert lba * SECTOR + len(part) <= len(img)
        img[lba * SECTOR:lba * SECTOR + len(part)] = part
    (ROOT / "os.img").write_bytes(img)
    print(f"os.img: {len(img)} bytes, kernel {len(blob)} bytes in {ksec} sectors, stage 2 {len(s2)} bytes")


if __name__ == "__main__":
    main()
