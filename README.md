# Patrick Baitman - Episode 02
## Boot three operating systems in QEMU

Choose Luma OS for the mountain desktop, Reynard OS for the Music Box, or NeonOS for the spinning torus. All three are experimental x86 guest systems. Keep them inside QEMU. Do not install them on a physical computer. Never replace os.img with a physical drive such as \\.\PhysicalDrive0 or /dev/sda, and do not write these images to a USB stick.

## Start a guest

Extract the ZIP or clone this repository first. Install QEMU with x86 system emulation and make sure qemu-system-x86_64 is on your PATH. Open a terminal in images/Luma_OS, images/Reynard_OS or images/NeonOS. The same command works in all three folders.

    qemu-system-x86_64 -snapshot -nic none -drive format=raw,file=os.img -m 256M -vga std

The -snapshot flag sends writes to a temporary overlay, and -nic none disables guest networking. Closing the guest discards those changes and leaves the supplied disk intact. Use the QEMU window's close control to exit.

In each guest, open Terminal and type calc 6*7. All three should print 42. For another test, try NeonPaint in NeonOS, Orbit in Luma OS or Hedge Maze in Reynard OS.

## Compare the sound on Windows

If your QEMU build supports DirectSound, use this line for the PC speaker chimes.

    qemu-system-x86_64 -snapshot -nic none -drive format=raw,file=os.img -m 256M -vga std -audiodev dsound,id=guest -machine pcspk-audiodev=guest

For the Music Box stereo synth, run this in images/Reynard_OS.

    qemu-system-x86_64 -snapshot -nic none -drive format=raw,file=os.img -m 256M -vga std -audiodev dsound,id=guest -machine pcspk-audiodev=guest -device sb16,audiodev=guest

Open Music Box and press Q, T and I together. Repeat with the speaker command. The extra Sound Blaster device lets several notes play at once. On the PC speaker you hear one pitch.

## Review or rebuild the source

Each source folder contains the full src tree, its build.py and a Windows TOOLCHAIN_PATHS.json. The configuration uses nasm.exe, clang.exe and ld.lld.exe on PATH. Replace those names with full executable paths if needed. QEMU, the compilers and Python are separate dependencies.

For a local rebuild on 64-bit Windows, install 64-bit Python 3, NASM and LLVM with Clang and LLD. In source/Luma_OS, source/Reynard_OS or source/NeonOS run the following command.

    python build.py

The build writes a new os.img and a build folder beside build.py. Only run a rebuild inside the chosen source folder. Luma uses a Windows DLL to rasterize its artwork at build time. Local builds may differ from the supplied images, for example because Reynard dates the files it adds to its disk.

SHA256SUMS.txt covers the included files. The three images under images/ carry the original factory hashes recorded for the contest.
