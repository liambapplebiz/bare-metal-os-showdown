"""Build the complete Luma BIOS disk with NASM, Clang, LLD and Python's stdlib."""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).absolute().parent
os.chdir(ROOT)
SRC, OUT = Path("src"), Path("build")
OUT.mkdir(exist_ok=True)
os.environ.update(TMP=str(OUT.absolute()), TEMP=str(OUT.absolute()), TMPDIR=str(OUT.absolute()))
TOOLS = json.loads(Path("TOOLCHAIN_PATHS.json").read_text(encoding="utf-8-sig"))
SYS = ["-target", "i686-none-elf", "-march=i686", "-std=c11", "-O2",
       "-ffreestanding", "-fno-builtin", "-fno-pic", "-fno-pie", "-fno-stack-protector",
       "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-mno-mmx", "-mno-sse",
       "-nostdinc", "-Wall", "-Wextra", "-Isrc"]
VOLUME = 24 * 1024**2
SIZE = 32 * 1024**2
SIGNATURE = b"LUMA-FS-1/32M/24M/8M"


def run(tool, *args):
    flags = 0
    if os.name == "nt":
        flags = subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS
    job = subprocess.run([TOOLS[tool], *map(str, args)], creationflags=flags,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if job.stdout:
        print(job.stdout.decode("utf-8", errors="replace"), end="", flush=True)
    job.check_returncode()


def fingerprint(paths, extra=""):
    digest = hashlib.sha256(extra.encode())
    for path in paths:
        digest.update(b"\0" + str(path).encode() + b"\0")
        digest.update(path.read_bytes())
    return digest.hexdigest()


def art(clean):
    # Rasterize original paths at build time. Only the resulting raw pixels and
    # coverage masks are linked into the guest, never any host code.
    sources = sorted((SRC / "art").glob("*.*"))
    digest = fingerprint(sources + [Path("build.py"), Path("TOOLCHAIN_PATHS.json")])
    stamp = OUT / "art.hash"
    if clean or not stamp.exists() or stamp.read_text() != digest or not (OUT / "art.o").exists():
        print("Rasterizing Luma artwork...", flush=True)
        run("clang", "-target", "x86_64-pc-windows-msvc", "-O3", "-ffast-math", "-ffreestanding",
            "-fno-stack-protector", "-nostdinc", "-c", "src/art/raster.c", "-o", OUT / "raster.obj")
        run("lld", "-flavor", "link", "/dll", "/noentry", "/nodefaultlib", "/timestamp:0",
            "/out:build/raster.dll", OUT / "raster.obj")
        sys.path.insert(0, str((SRC / "art").absolute()))
        import artwork
        artwork.generate(OUT)
        run("nasm", "-f", "elf32", OUT / "art.asm", "-o", OUT / "art.o")
        stamp.write_text(digest)
    return OUT / "art.o"


def kernel(files, extras, clean=False):
    objects = []
    for name in ("start", "interrupts"):
        obj = OUT / (name + ".o")
        run("nasm", "-f", "elf32", SRC / (name + ".asm"), "-o", obj)
        objects.append(obj)
    # A conservative cache. Changing any header rebuilds every guest translation unit.
    common = fingerprint(sorted(SRC.glob("*.h")) + [Path("TOOLCHAIN_PATHS.json")], str(SYS))
    for path in files:
        obj, stamp = OUT / (path.stem + ".o"), OUT / (path.stem + ".hash")
        value = fingerprint([path], common)
        if clean or not obj.exists() or not stamp.exists() or stamp.read_text() != value:
            run("clang", *SYS, "-c", path, "-o", obj)
            stamp.write_text(value)
        objects.append(obj)
    dst = OUT / "kernel.bin"
    run("lld", "-m", "elf_i386", "-T", SRC / "luma.ld", "--oformat=binary",
        "-Map=build/kernel.map", "-o", dst, *objects, *extras)
    return dst.read_bytes()


def disk(payload, target):
    sectors = (len(payload) + 511) // 512
    if (sectors + 17) * 512 > VOLUME:
        raise ValueError("Kernel would overlap the data volume")
    for name in ("boot", "loader"):
        run("nasm", "-f", "bin", "-DKERNEL_SECTORS=" + str(sectors), SRC / (name + ".asm"),
            "-o", OUT / (name + ".bin"))
    boot, loader = (OUT / "boot.bin").read_bytes(), (OUT / "loader.bin").read_bytes()
    assert len(boot) == 512 and boot[510:] == b"\x55\xaa" and len(loader) == 8192
    temp = OUT / "luma.raw"
    with temp.open("wb") as f:
        f.write(boot + loader)
        f.write(payload)
        f.seek(VOLUME)
        f.write(SIGNATURE)
        f.truncate(SIZE)
    # Rebuilding always gives a factory image. Save a previously used Luma
    # volume before replacing the disk, keyed by content to keep distinct saves.
    if target.is_file() and target.stat().st_size == SIZE:
        with target.open("rb") as f:
            f.seek(VOLUME)
            old = f.read()
        if old.startswith(SIGNATURE) and old[len(SIGNATURE):].strip(b"\0"):
            backup = OUT / ("volume-" + hashlib.sha256(old).hexdigest()[:12] + ".bin")
            if not backup.exists() or backup.read_bytes() != old:
                staging = backup.with_suffix(".tmp")
                staging.write_bytes(old)
                staging.replace(backup)
            if backup.read_bytes() != old:
                raise OSError("Unable to verify previous Luma volume backup")
            print(f"Previous data volume preserved at {backup}")
    temp.replace(target)
    print(f"{target}: {SIZE:,} bytes. Kernel and artwork: {len(payload):,} bytes ({sectors} sectors).")
    print("SHA256", hashlib.sha256(target.read_bytes()).hexdigest())


def main():
    if sys.argv[1:] not in ([], ["--clean"]):
        raise SystemExit("Usage: python build.py [--clean]")
    clean = "--clean" in sys.argv
    art_obj = art(clean)
    payload = kernel(sorted(SRC.glob("*.c")), [art_obj], clean)
    disk(payload, Path("os.img"))


if __name__ == "__main__":
    main()
