"""Check the demo PIO source with consecutive tagged candidates and actual pin gating."""
from pathlib import Path
from test_mb_pio import Bus

DEMO = Path(__file__).resolve().parents[1] / 'fw/a2ext-diag'
SLOT, EXP, REG = 0x3b, 0x37, 0x3d
START = 0x3ffff


# SM1 on PIO0/PIO1 captures after SM0 on PIO2 enables the data pins.
def words(source):
    return [line for raw in source.splitlines()
            if (line := raw.split(';')[0].strip()) and not line.startswith('.') and not line.endswith(':')]


address, data = (DEMO/'rom.pio').read_text().split('.program rom_data')
capture = words((DEMO/'capture_late.pio').read_text())
assert len(words(address)) + len(capture) <= 32 and len(words(data)) <= 32
assert capture == ['wait 0 gpio 22', 'wait 1 gpio 22 [31]', 'nop [12]', 'in pins, 32']


def machine():
    m = Bus(DEMO, 'rom.pio', 'rom_data')
    for _ in range(28):
        m.tick(0)
    assert m.reg['y'] == START
    return m


def cycle(m, controls, request, at=20, byte=0xa5):
    tag = m.reg['y']
    signals = controls | 0x5a00 | 16
    driven = []
    for t in range(61):
        if request is not None and t == at:
            m.tx.append(byte << 24 | tag << 6 | request)
        m.tick(signals)
        if m.reg['pindirs']:
            assert m.reg['pins'] == byte
            driven.append(t)
        assert len(m.rx) == int(t >= 46)
    for t in range(30):
        m.tick(signals & ~16)
        if t >= 1:
            assert not m.reg['pindirs']
    sample, = m.rx
    m.rx.clear()
    assert sample >> 23 == tag & 511
    assert (sample >> 16) & 1 == bool(driven)
    assert sample & 0xffff == signals
    assert m.reg['y'] == (tag - 1 or START)
    if driven:
        assert driven == list(range(39, 61))
    return bool(driven)


for expected in (SLOT, EXP, REG):
    for pins in range(256):
        actual = (pins & 31) | 16 | ((pins & 64) >> 1)
        assert cycle(machine(), pins, expected) == (actual == expected)
    for at in range(61):
        m = machine()
        pins = (expected & 31) | 64
        assert cycle(m, pins, expected, at) == (at <= 34)
        assert not cycle(m, pins, None)  # reject stale reply

m = machine()
m.reg['y'] = 512
for i in range(1024):
    sel = EXP if i % 8 == 7 else SLOT
    assert cycle(m, (sel & 31) | 64, sel, byte=i & 255)
print('Demo PIO: 1024 consecutive reads, select/reset/write gating, stale replies, tag wrap and per-cycle drive reports passed')
