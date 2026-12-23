#!/usr/bin/env python3
"""Splits an ESP32-C3 app image into its segments and disassembles the code: disassemble.py <app.bin> <out dir>"""
import struct
import subprocess
import sys
from pathlib import Path

OBJDUMP = Path.home() / ".cache/esphome/idf/tools/riscv32-esp-elf/esp-14.2.0_20260121/riscv32-esp-elf/bin/riscv32-esp-elf-objdump"


def segments(image: bytes):
    offset = 24
    for _ in range(image[1]):
        address, size = struct.unpack_from("<II", image, offset)
        yield address, image[offset + 8:offset + 8 + size]
        offset += 8 + size


def main():
    image, out = Path(sys.argv[1]).read_bytes(), Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    with (out / "code.asm").open("w") as asm:
        for address, data in segments(image):
            part = out / f"seg_{address:08x}.bin"
            part.write_bytes(data)
            if address >> 24 == 0x42 or address >> 16 in (0x4038, 0x4039):
                subprocess.run([OBJDUMP, "-D", "-b", "binary", "-m", "riscv:rv32", "-M", "no-aliases,numeric" if "--raw" in sys.argv else "numeric",
                                f"--adjust-vma={address:#x}", part], stdout=asm, check=True)


if __name__ == "__main__":
    main()
