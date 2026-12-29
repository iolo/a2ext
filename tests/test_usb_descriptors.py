"""Inspect the USB descriptors embedded in the actual firmware binaries."""
from pathlib import Path
import sys

def check(path):
    data = path.read_bytes()
    count = 2
    # Full-speed composite device, IAD class and development VID/PID.
    device = bytes.fromhex('12 01 00 02 ef 02 01 40 fe ca 01 41')
    assert data.count(device) == 1, path
    size = 9 + 66 * count
    header = bytes([9, 2, size, 0, 2 * count, 1, 0, 0x80, 50])
    assert data.count(header) == 1, path
    pos = data.index(header) + 9
    end = pos + size - 9
    interfaces, endpoints = [], []
    while pos < end:
        length, kind = data[pos:pos+2]
        assert length >= 2 and pos + length <= end
        if kind == 4:
            interfaces.append((data[pos+2], data[pos+5]))
        if kind == 5:
            endpoints.append(data[pos+2])
        pos += length
    assert interfaces == [(i, 2 if i % 2 == 0 else 10) for i in range(2 * count)]
    assert endpoints == [0x81, 2, 0x82, 0x83, 4, 0x84][:3 * count]
    print(f'{path.stem}: {count} CDC port(s), descriptors passed')

if __name__ == '__main__':
    for name in sys.argv[1:]:
        check(Path(name))
