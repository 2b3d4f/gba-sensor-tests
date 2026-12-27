#!/usr/bin/env python3
"""Fill in the title, game code and header checksum of a GBA ROM image.

Unlike gbafix, this never writes the boot logo block, so the output contains
nothing copied from a commercial cartridge.

usage: gbahdr.py IN.bin OUT.gba TITLE GAMECODE
"""
import sys


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    src, dst, title, code = sys.argv[1:]
    if len(code) != 4:
        sys.exit("game code must be exactly 4 characters")
    if len(title) > 12:
        sys.exit("title must be at most 12 characters")

    rom = bytearray(open(src, "rb").read())
    if len(rom) < 0xC0:
        sys.exit("input is too small to be a GBA ROM")

    rom[0xA0:0xAC] = title.upper().encode("ascii").ljust(12, b"\0")
    rom[0xAC:0xB0] = code.upper().encode("ascii")
    rom[0xB2] = 0x96
    rom[0xBD] = (-(sum(rom[0xA0:0xBD]) + 0x19)) & 0xFF

    rom += b"\0" * (-len(rom) % 4)
    open(dst, "wb").write(rom)


if __name__ == "__main__":
    main()
