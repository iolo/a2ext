"""Store the menu's additive checksum in each slot page, outside C800."""
from pathlib import Path
import sys

rom = bytearray(Path(sys.argv[1]).read_bytes())
assert len(rom) == 4096 and rom[0x800] == 0x8d
for slot in range(1, 8):
    rom[slot*256 + 0xf0] = sum(rom[0x800:0xe00]) & 255
Path(sys.argv[2]).write_bytes(rom)
