"""Exercise the production serial client and C console over a pseudo-terminal."""
import io
import json
import os
import pty
import subprocess
import sys
import tty
from pathlib import Path

exe = sys.argv[1]
cli = Path(__file__).resolve().parents[1] / "tools/a2ext_debug.py"


sys.path.insert(0, str(cli.parent))
from a2ext_debug import exchange, ProtocolError


class InterruptedPort:
    def __init__(self, data):
        self.rx = io.BytesIO(data)

    def read_until(self, delimiter, size):
        return self.rx.readline(size)

    def write(self, request):
        assert request == b"trace 2\n"


for partial in (b'', b'{"end":true}\n', b'{"cycle":42}\n', b'{"cycle":'):
    try:
        exchange(InterruptedPort(b'{"state":"frozen","rows":2}\n' + partial), "trace 2", 1)
    except (TimeoutError, ProtocolError):
        pass
    else:
        raise AssertionError("incomplete trace accepted")


def replay(commands, mode="replay"):
    out = subprocess.check_output([exe, mode], input=commands)
    return [json.loads(line) for line in out.splitlines() if line != b'{"end":true}']


header, *history = replay(b"trace 8192\n", "wrap")
assert header["rows"] == len(history) == 8192
assert [row["cycle"] for row in history] == list(range(2049, 10241))
assert "gap" in replay(b"trace\n", "gap")[0]["error"]
assert replay(b"\x14")[0]["cycles"] == 1024
assert replay(b"ARM RW C700 CFFF\r\ntrace 3\n")[0]["state"] == "rolling"
assert replay(b"watch w 1234\ntrace\nstatus\n")[2]["state"] == "armed"
assert len(replay(b"dump main BFc0 64\n")[0]["shadow"].split()) == 64
for invalid in (b"dump main bfff 2", b"dump aux 0000 65", b"watch w ffff 0",
                b"arm r 10000", b"trace 8193", b"trace 0", b"watch", b"arm\x00",
                b"arm " + b" " * 80, b"pins extra", b"arm w 0 1 2"):
    assert "error" in replay(invalid + b"\n")[0], invalid

master, slave = pty.openpty()
tty.setraw(slave)


def call(*args, ok=True):
    p = subprocess.run([sys.executable, cli, "--port", os.ttyname(slave), *args],
                       capture_output=True, timeout=6)
    assert p.returncode == (0 if ok else 1), p
    return json.loads(p.stdout if ok else p.stderr)


proc = subprocess.Popen([exe, "replay"], stdin=master, stdout=master)
try:
    assert call("status")["model"] == "IIe"
    pins = call("pins")
    assert pins["addr"] == "C700" and pins["sample"] == "A9" and not pins["iosel_n"]
    assert call("arm", "w", "0300")["state"] == "rolling"
    trace = call("trace")["trace"]
    assert [e["sample"] for e in trace] == ["C1", "FE", "C1", "FE"]
    assert call("dump", "main", "0300", "2")["shadow"] == "C1 ??"
    assert call("dump", "aux", "0300", "2")["shadow"] == "FE ??"
    result = call("--wait", "1", "--rows", "5", "watch", "r", "C700", "C7FF")
    assert result["state"] == "triggered" and result["reads"] == "observational"
    a, b, c, d, e = result["trace"]
    assert a["devsel"] and b["iostrb"] and c["reset"] and d["op"] == "W"
    assert e["iosel"] and e["sample"] == "A9" and e["op"] == "R"
    assert call("trace", "1")["trace"] == [e]
    assert "error" in call("trace", "0", ok=False)
    assert "error" in call("--wait", "0.15", "watch", "r", "1234", ok=False)
    assert call("status")["state"] == "armed"
finally:
    proc.terminate()
    proc.wait()
assert "error" in call("--timeout", "0.15", "status", ok=False)
os.close(slave)
os.close(master)
print("debug: firmware console, Python CLI, UART framing, filters, timeout and gap replay passed")
