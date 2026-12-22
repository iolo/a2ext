"""Execute a linked VGA or DVI menu with py65 and a slot-aware memory model."""
from pathlib import Path
import sys
from py65.devices.mpu6502 import MPU

rom = Path(sys.argv[1]).read_bytes()
assert len(rom) == 4096
dvi = "--dvi" in sys.argv


class Bus:
    def __init__(self, slot, keys, status=1):
        self.base = 0xc000 + slot*256
        self.io = 0xc080 + 16*slot
        self.mem = bytearray(65536)
        self.keys = list(keys)
        self.writes = []
        self.status = status
        self.selected = False
        self.releases = 0
        self.screens = []
        self.bad_addr = None
        self.output = bytearray()
        self.mem[6:13] = b'1234567'
        self.mem[0x7f8] = 0xa5
        self.mem[0x36:0x38] = bytes([0, 0xc0+slot])

    def __getitem__(self, a):
        if self.base <= a < self.base+256:
            self.selected = True
            return rom[a & 4095]
        if a == 0xcfff:
            self.selected = False
            self.releases += 1
            return 0
        if 0xc800 <= a < 0xcfff:
            assert self.selected
            return rom[a & 4095] ^ int(a == self.bad_addr)
        if a == 0xc000:
            assert self.keys, self.writes
            self.screens.append(bytes(self.mem[0x400:0x800]))
            return ord(self.keys.pop(0)) | 128
        if a == self.io+5:
            return self.status
        return self.mem[a]

    def __setitem__(self, a, v):
        if 0xc090 <= a < 0xc100:
            assert self.io <= a < self.io+16
            self.writes.append((a-self.io, v))
        else:
            assert a < 0xc100
            self.mem[a] = v


def run(slot, keys, status=1):
    bus = Bus(slot, keys, status)
    cpu = MPU(memory=bus, pc=bus.base)
    cpu.a, cpu.x, cpu.y = 42, 55, 66
    cpu.stPushWord(0x2ff)
    for _ in range(6000000 if status == 0x80 else 300000):
        cpu.step()
        if cpu.pc == 0x300:
            break
    assert cpu.pc == 0x300 and cpu.sp == 0xff and not bus.keys
    assert not bus.selected and bus.releases == 2
    assert (cpu.a, cpu.x, cpu.y) == (42, 55, 66)
    assert bus.mem[6:13] == b'1234567' and bus.mem[0x7f8] == 0xa5
    assert bus.mem[0x36:0x38] == bytes([0xf0, 0xfd])
    assert bus.screens[0][36] == 0xb0 + slot
    return bus


def probe(slot, addr, corrupt):
    bus = Bus(slot, '')
    bus.bad_addr = corrupt
    cpu = MPU(memory=bus, pc=bus.base+addr)
    cpu.stPushWord(0x2ff)
    for _ in range(20000):
        if cpu.pc == 0x300:
            break
        assert not (0xc800 <= cpu.pc < 0xd000)
        if cpu.pc == 0xfdf0:
            bus.output.append(cpu.a & 127)
            cpu.pc = cpu.stPopWord()+1
        else:
            cpu.step()
    assert cpu.pc == 0x300 and cpu.sp == 0xff and not bus.selected
    assert bus.output == (b'C8 FAIL\r' if corrupt else b'C8 OK\r')


for slot in range(1, 8):
    probe(slot, 0xa0, None)
    probe(slot, 0xa0, 0xcdab)
    probe(slot, 0, 0xc823)
    if dvi:
        b = run(slot, '12345678mcDLF0FaFFv p i sNQ')
        assert b'A2EXT DVI' in bytes(c & 127 for c in b.screens[0][:40])
        assert b.writes == [(15,11), (15,22), (0,1), (0,2)] + [
            (r,n) for r in (1,7) for n in range(3)] + [
            (6,128), (6,0), (4,0), (4,1), (4,16), (4,26), (4,31), (15,0)]
    else:
        b = run(slot, '1234567890mchrDLF0FaFFv p i sNQ')
        assert b'A2EXT VGA' in bytes(c & 127 for c in b.screens[0][:40])
        assert b.writes == [(0,1), (0,2)] + [(1,n) for n in (1,2,3,16,32,48,64,128)] + [
            (6,128), (6,0), (7,128), (7,0), (4,0), (4,1), (4,16), (4,26), (4,31)]
    assert any(s[:32] == bytes(range(32)) for s in b.screens)
    assert any(s[:32] == bytes((x//2)*17 for x in range(32)) for s in b.screens)
    if not dvi:
        assert run(slot, 'THR Q').writes == [(8,1), (7,128), (7,0), (8,0)]
    start, end = ([(15,11),(15,22)], [(15,0)]) if dvi else ([], [])
    assert run(slot, 'SY').writes == start + [(4,2)] + end
    for status, message in enumerate((b'NO SAVE SPACE', b'VERIFY FAILED', b'COMMAND LOST'), 2):
        error = run(slot, 'SY Q', status)
        assert error.writes == start + [(4,2)] + end
        assert message in bytes(c & 127 for c in error.screens[2][:40])
    assert run(slot, '\x1b').writes == start + end
timeout = run(7, 'SY Q', 0x80)
assert timeout.writes == start + [(4,2)] + end
assert b'SAVE TIMEOUT' in bytes(c & 127 for c in timeout.screens[2][:40])
print('6502', 'DVI' if dvi else 'VGA', 'ROM: seven slots, C800 selection/release, menu, previews, save and return passed')
