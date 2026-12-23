"""Exercise the prototype's actual PIO source, including wire bit order and tag expiry."""
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[1] / "fw/a2ext-mb"


def program(filename, name, root=SOURCE):
    source = (root / filename).read_text().split(".program " + name + "\n")[1]
    instructions, labels = [], {}
    for line in source.split(".program")[0].splitlines():
        line = line.partition(";")[0].strip()
        if line == ".wrap_target":
            labels["wrap"] = len(instructions)
        elif line.endswith(":"):
            labels[line[:-1]] = len(instructions)
        elif line and not line.startswith("."):
            instructions.append(line.replace(",", "").split())
    return instructions, labels


def test_audio():
    code, labels = program("audio.pio", "mb_i2s")
    words = [0xa57e1369, 0x0001fffe]
    bits = [(word >> bit) & 1 for word in words for bit in range(31, -1, -1)]
    pc = x = last_clock = 0
    sent, received, ws = 0, [], []
    data = None
    trace = []
    while len(received) < len(bits) and len(trace) < 540:
        op, *args = code[pc]
        pc += 1
        delay = int(args.pop()[1:-1]) if args[-1].startswith("[") else 0
        side = int(args[-1])
        clock = side & 1
        if op == "nop":
            pass
        elif op == "set":
            x = int(args[1])
        elif op == "out":
            assert clock == 0
            data = bits[sent]
            sent += 1
        elif op == "jmp":
            if x:
                pc = labels[args[1]]
            x = (x - 1) & 0xffffffff
        else:
            raise AssertionError(op)
        if clock and not last_clock and data is not None:
            received.append(data)
            ws.append(side >> 1)
        state = (clock, side >> 1, data)
        if trace:
            assert sum(a != b for a, b in zip(trace[-1], state)) <= 1
        trace.extend([state] * (delay + 1))
        last_clock = clock
        if pc == len(code):
            pc = labels["wrap"]
    assert [b for b, l, d in trace] == [1]*4 + ([0]*4 + [1]*4)*64
    # The final two low ticks must already carry the sampled data.
    for i, bit in enumerate(bits):
        edge = 8 * (i + 1)
        assert trace[edge-2][2] == trace[edge-1][2] == bit
    assert received == bits
    assert ws == ([0]*15 + [1]*16 + [0])*2
    assert listen(trace) == [words[1]]
    assert not listen([(0, l, d) for b, l, d in trace])
    assert not listen([(b, 1, d) for b, l, d in trace])
    assert listen([(b, l, 0) for b, l, d in trace]) == [0]


def listen(trace):
    code, labels = program("audio.pio", "mb_listen")
    pc = x = word = 0
    frames = []
    for bck, lck, din in trace:
        for _ in range(22):  # 252 MHz receiver, 11.2896 MHz transmitter
            op, *args = code[pc]
            if op == "wait":
                if {37:bck, 38:lck}[int(args[2])] != int(args[0]):
                    break
            elif op == "set":
                x = int(args[1])
            elif op == "in":
                assert args == ["pins", "1"]
                word = word << 1 | din
            elif op == "jmp":
                if x:
                    x -= 1
                    pc = labels[args[1]]
                    continue
            elif op == "push":
                frames.append(word)
                word = 0
            else:
                raise AssertionError(op)
            pc = (pc+1) % len(code)
    return frames


class Bus:
    def __init__(self, source=SOURCE, file="bus.pio", name="mb_data"):
        self.code, self.labels = program(file, name, source)
        self.pc = self.delay = 0
        self.reg = dict(x=0, y=0, osr=0, isr=0, pindirs=0, pins=0, null=0)
        self.rx, self.tx = [], []
        assert len(self.code) <= 32

    def tick(self, inputs):
        if self.delay:
            self.delay -= 1
            return
        op, *args = self.code[self.pc]
        if args[-1].startswith("["):
            delay = int(args.pop()[1:-1])
        else:
            delay = 0
        pc = self.pc + 1
        r = self.reg
        phi = bool(inputs & 16)
        if op == "wait":
            if phi != int(args[0]):
                return
        elif op == "mov":
            dst, src = args
            value = inputs if src == "pins" else r[src.lstrip("~")]
            r[dst] = (value if not src.startswith("~") else ~value) & 0xffffffff
        elif op == "out":
            dst, n = args[0], int(args[1])
            if dst != "null":
                r[dst] = r["osr"] & ((1 << n) - 1)
            r["osr"] >>= n
        elif op == "in":
            n = int(args[1])
            bits = inputs if args[0] == "pins" else r[args[0]]
            r["isr"] = ((r["isr"] << n) | (bits & ((1 << n) - 1))) & 0xffffffff
        elif op == "set":
            r[args[0]] = int(args[1])
        elif op == "pull":
            r["osr"] = self.tx.pop(0) if self.tx else r["x"]
        elif op == "push":
            self.rx.append(r["isr"])
            r["isr"] = 0
        elif op == "jmp":
            c = args[0]
            take = (len(args) == 1 or c == "pin" and phi or
                    c == "x!=y" and r["x"] != r["y"] or
                    c == "!x" and r["x"] == 0 or c == "!y" and r["y"] == 0)
            if c == "y--":
                take = r["y"] != 0
                r["y"] = (r["y"] - 1) & 0xffffffff
            if take:
                pc = self.labels[args[-1]]
        else:
            raise AssertionError(op)
        self.delay = delay
        self.pc = self.labels["wrap"] if pc == len(self.code) else pc

    def cycle(self, control, payload=None, at=5):
        # GPIO18..33 rotated to low bits. The host drives a sample byte on writes.
        signals = control | (0x9d << 8)
        for _ in range(30):
            self.tick(signals & ~16)
        drove = False
        for t in range(61):
            if payload is not None and t == at:
                self.tx.append(payload)
            self.tick(signals | 16)
            if self.reg["pindirs"]:
                drove = True
                assert self.reg["pins"] == 0xa5
        for t in range(30):
            self.tick(signals & ~16)
            if t >= 3:
                assert self.reg["pindirs"] == 0
        sample, = self.rx
        self.rx.clear()
        assert (sample & 0xffff) == signals | 16
        assert (sample >> 16) == int(drove)
        return drove


def test_bus():
    read = 0b1001011  # /RES, /IOSTRB, /DEVSEL, R/W
    for ctrl in [read, read & ~1, read | 4, read & ~64, read & ~2, read & ~8]:
        bus = Bus()
        assert bus.cycle(ctrl, 0xa5ffffff) == (ctrl == read)
    for at in range(61):
        bus = Bus()
        drove = bus.cycle(read, 0xa5ffffff, at)
        if at < 30:
            assert drove
        if at > 50:
            assert not drove
        assert not bus.cycle(read)  # an unconsumed late reply expires
    bus = Bus()
    assert not bus.cycle(read, 0xa5fffffe)
    bus.reg["y"] = 1
    assert bus.cycle(read, 0xa5000001)
    assert bus.cycle(read, 0xa5ffffff)


if __name__ == "__main__":
    test_audio()
    test_bus()
    print("Mockingboard PIO: stereo framing, slot gating, release, late replies and rollover passed")
