"""Run the assembled checkout against the C responder and PC verifier."""
import ctypes
from pathlib import Path
import sys
from py65.devices.mpu6502 import MPU

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from ssc_check import exchange

image = Path(sys.argv[1]).read_bytes()
model = ctypes.CDLL(sys.argv[2])


class Machine:
    def __init__(self, echo=False, entry=3072):
        model.start()
        self.echo = echo
        self.ram = bytearray(65536)
        self.ram[3072:3072+len(image)] = image
        self.cpu = MPU(memory=self, pc=entry)
        self.cpu.stPushWord(0x7fff)  # return address for CALL
        self.ram[0xfded] = 0x60     # monitor COUT stub (RTS)
        self.output = ""
        self.blocked = False

    def step(self):
        if self.cpu.pc == 0xfded:
            self.output += chr(self.cpu.a & 127)
            self.cpu.x = self.cpu.y = 0xff
        self.cpu.step()

    def __getitem__(self, addr):
        if self.blocked and addr == 0xc0a9:
            return 0
        if 0xc0a0 <= addr < 0xc0b0:
            return model.access_reg(addr, -1, self.echo)
        return self.ram[addr]

    def __setitem__(self, addr, value):
        if 0xc0a0 <= addr < 0xc0b0:
            model.access_reg(addr, value, self.echo)
        else:
            self.ram[addr] = value

    def read(self, count):
        data = bytearray()
        for _ in range(20000):
            self.step()
            b = model.take()
            if b >= 0:
                data.append(b)
                if len(data) == count:
                    return bytes(data)
        raise AssertionError("No block from 6502")

    def write(self, data):
        for b in data:
            assert model.put(b)
        return len(data)

    def result(self):
        for _ in range(3000000):
            if self.cpu.pc == 0x8000:
                assert self.output.startswith("\rSSC CHECKOUT - SLOT 2\r")
                return self.output.splitlines()[-1]
            self.step()
        raise AssertionError("No result from 6502")


m = Machine()
exchange(m)
assert m.result() == 'PASS'
m = Machine(True)
assert m.result() == 'PASS'
assert '.' * 16 in m.output
print(m.output.replace('\r', '\n'), m.cpu.processorCycles, 'cycles')
m = Machine()
m.read(128)
m.write(b'\xff')
assert m.result() == 'EXPECTED $00 GOT $FF'
assert 'DATA MISMATCH\rBLOCK $00 BYTE $00' in m.output
m = Machine()
m.write(b'\x00')
assert m.result() == 'RESET AND RETRY'
assert 'RX BEFORE TEST $00' in m.output
assert model.take() == -1
m = Machine()
m.read(128)
m.write(bytes(range(95)) + b'\xab')
assert m.result() == 'EXPECTED $5F GOT $AB'
assert 'BLOCK $00 BYTE $5F' in m.output
assert Machine().result() == 'RX TIMEOUT - NO REPLY'
m = Machine()
m.blocked = True
assert m.result() == 'TX TIMEOUT - NO SEND SPACE'
print("SSC 6502: 32 KiB each way via PC and loopback, mismatch and timeout passed")

for size in (1, 128, 257, 32768):
    payload = bytes((i * 37 + i // 256) % 256 for i in range(size))
    m = Machine(entry=3078)
    m.ram[0x1000+size] = 42
    exchange(m, upload=payload)
    assert m.result() == 'PASS' and m.ram[0x1000:0x1000+size] == payload
    assert m.ram[0x1000+size] == 42
    m = Machine(entry=3075)
    m.ram[0x1000:0x1000+size] = payload
    assert exchange(m, download=size) == payload and m.result() == 'PASS'
print("SSC file transfers: 1, 128, 257 and 32768 bytes in both directions passed")


def test_rate_command(rom, command, baud):
    # Start at the slot 2 input entry with the monitor's input vector set.
    # Stub the monitor's RTS and screen output. No motherboard ROM required.
    m = Machine(entry=0xc200)
    m.ram[0x38:0x3a] = b'\x00\xc2'
    m.ram[0xc200:0xc300] = rom[0x700:]
    m.ram[0xc800:0xcfff] = rom[:0x7ff]
    m.ram[0xff58] = m.ram[0xfdf6] = 0x60
    keys = iter(ch | 128 for ch in b'\t' + command + b'\r')
    prompt = ''
    controls = []
    for _ in range(50000):
        if m.cpu.pc == 0xfdf6:
            prompt += chr(m.cpu.a & 127)
            if prompt.endswith('B\r'):
                break
        if m.cpu.pc == 0xcc34:  # 341-0065-A keyboard poll
            m.ram[0xc000] = next(keys, 0)
        old = model.next_baud()
        m.cpu.step()
        if model.next_baud() != old:
            controls.append(model.next_baud())
    assert prompt == '\rAPPLE SSC:' + command.decode() + '\r', repr(prompt)
    assert controls[0] == 9600 and model.next_baud() == baud, controls
    assert model.take() == -1
    m[0xc0ab] = 0x10
    assert model.next_baud() == 115200


if len(sys.argv) > 3:
    rom = Path(sys.argv[3]).read_bytes()
    for command, baud in [(b'10B', 2400), (b'14B', 9600), (b'15B', 19200)]:
        test_rate_command(rom, command, baud)
    print("SSC ROM: Ctrl-I 10B/14B/15B and direct 115200 selection passed")
