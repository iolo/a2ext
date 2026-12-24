"""Execute both terminal directions, exit and expansion probe in slots 1–7."""
from pathlib import Path
import sys
from py65.devices.mpu6502 import MPU

rom = Path(sys.argv[1]).read_bytes()
assert len(rom) == 4096
banner = rom[0x800:].split(b'\0', 1)[0]
assert len(banner) < 256 and banner.startswith(b'A2EXT DE')
assert all(len(line) < 40 for line in banner.split(b'\r'))
assert b'OLIVER SCHMIDT' in banner and b'A2PICO' in banner


class Terminal:
    def __init__(self, slot):
        self.io = 0xc080 + (slot << 4)
        self.ram = bytearray(65536)
        self.ram[0xc000:0xd000] = rom
        self.keys = bytearray(b"\x1bHi\r")  # stale Escape at entry
        self.polls = 0
        self.first_output = None
        self.pending = bytearray(b"Hello ][")
        self.received = bytearray()

    def __getitem__(self, address):
        if address == 0xc000:
            self.polls += 1
            if self.polls < 50:
                return 0  # wait in the ROM with no keyboard activity
            if self.keys:
                return self.keys[0] | 0x80
            return 0 if self.pending else 0x9b  # ESC once both queues drain
        if address == 0xc010:
            return self.keys.pop(0) if self.keys else 0
        if address == self.io+1:
            return 0x80 | (0x40 if self.polls >= 50 and self.pending else 0)
        if address == self.io:
            if self.first_output is None:
                self.first_output = len(self.received)
            return self.pending.pop(0)
        return self.ram[address]

    def __setitem__(self, address, value):
        if address == self.io:
            self.received.append(value)
        else:
            assert isinstance(address, slice) or address < 0xc000
            self.ram[address] = value


def run(slot, offset):
    memory = Terminal(slot)
    memory[0x3fe:0x400] = b'\x34\x12'
    base = 0xc000 + 256 * slot
    cpu = MPU(memory=memory, pc=base + offset)
    cpu.p |= cpu.INTERRUPT
    cpu.stPushWord(0x2ff)
    output = bytearray()
    for _ in range(5000):
        if cpu.pc == 0x300:
            break
        if cpu.pc in (0xfded, 0xfdda):  # COUT or PRBYTE
            output.append(cpu.a & 0x7f if cpu.pc == 0xfded else cpu.a)
            cpu.x = 0x55  # output hooks need not preserve the banner index
            cpu.pc = cpu.stPopWord() + 1
        else:
            assert base <= cpu.pc < base + 256
            cpu.step()
    assert cpu.pc == 0x300 and cpu.sp == 0xff
    assert memory[0x7f8] == 0xc0 + slot and memory[0x3fe:0x400] == b'\x34\x12'
    if not offset:
        assert cpu.p & cpu.INTERRUPT
        assert memory.first_output == 1  # receive even with keys waiting
        assert memory.received == b"Hi\n" and not memory.pending
    return output


for slot in range(1, 8):
    assert run(slot, 0) == banner + b"Hello ]["
    assert run(slot, 0xa0).hex() == '4132455854204445'
print('6502 demo: banner, text exchange, ESC, IRQ vector restoration and probe passed in all slots')
