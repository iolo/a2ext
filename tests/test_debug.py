"""Exercise the production serial client and C console over a pseudo-terminal."""
import io
import json
import os
import pty
import subprocess
import sys
import tty
import time
from pathlib import Path

exe = sys.argv[1]
cli = Path(__file__).resolve().parents[1] / "tools/a2ext_debug.py"


sys.path.insert(0, str(cli.parent))
from a2ext_debug import exchange, read_object, ProtocolError


class InterruptedPort:
    def __init__(self, data):
        self.rx = io.BytesIO(data)

    def read_until(self, delimiter, size):
        return self.rx.readline(size)

    def write(self, request):
        assert request == b"trace 2\n"


# A status record with long counters can exceed 1 KiB.
long_line = b'{"serial":"cdc1"}'.ljust(1151) + b'\r\n'
assert read_object(InterruptedPort(long_line), time.monotonic() + 1) == {"serial": "cdc1"}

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


assert replay(b"status\n")[0]["model"] == "unknown"
assert replay(b"status\n", "enhanced")[0]["model"] == "IIe"
plus = replay(b"status\ndump aux 300 1\ndump main 300 1\n", "plus")
assert plus[0]["model"] == "II+" and "error" in plus[1] and plus[2]["shadow"] == "FE"
header, *history = replay(b"trace 8192\n", "wrap")
assert header["rows"] == len(history) == 8192
assert [row["cycle"] for row in history] == list(range(2049, 10241))
assert "gap" in replay(b"trace\n", "gap")[0]["error"]
for command in (b"\x14", b"status\n"):
    status = replay(command)[0]
    assert status["serial"] == "cdc1"
    assert status["late_tx"] == status["missed"] == status["reg_missed"] == 0
    assert status["rom"] == "off" and status["capture"] and status["cycles"] == 1024
assert replay(b"ARM RW C700 CFFF\r\ntrace 3\n")[0]["state"] == "rolling"
assert replay(b"watch w 1234\ntrace\nstatus\n")[2]["state"] == "armed"
assert len(replay(b"dump main BFc0 64\n")[0]["shadow"].split()) == 64
full = replay(b"rom on\n" + (b"send " + b"x"*64 + b"\n")*5 + b"status\nrom off\n")
assert full[0]["rom"] == "running" and "error" in full[5]
assert full[6]["send_pending"] == 256 and full[7]["send_pending"] == 0
for invalid in (b"irq on", b"nmi on", b"send Hello", b"send", b"recv 1", b"rom maybe", b"rom on extra", b"dump main bfff 2", b"dump aux 0000 65", b"watch w ffff 0",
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


proc = subprocess.Popen([exe, "enhanced"], stdin=master, stdout=master)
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
    assert call("model")["model_source"] == "auto"
    assert call("model", "iiplus")["model"] == "II+"
    assert call("model")["model_source"] == "manual"
    assert "error" in call("dump", "aux", "0300", "1", ok=False)
    assert "error" in call("model", "bad", ok=False)
    assert "error" in call("model", "auto", "iie", ok=False)
    assert call("status")["model"] == "II+"
    assert call("model", "IIe")["model"] == "IIe"
    assert call("dump", "main", "0300", "1")["model_source"] == "manual"
    auto = call("model", "auto")
    assert auto["model_source"] == "auto" and auto["model"] == "unknown"
    assert auto["state"] == "armed"
    assert call("rom")["rom"] == "off"
    assert "error" in call("send","disabled",ok=False)
    assert call("rom","on")["state"] == "armed"
    message = 'Hello  Apple ][ "Test" ' + chr(92)
    assert call("send",message)["queued"] == len(message)
    assert call("status")["recv_pending"] == len(message)
    assert call("recv")["text"] == message
    assert call("recv") == {"received":0, "text":""}
    assert call("arm","r","C700")["rom"] == "running"
    assert call("trace","1")["trace"][0]["addr"] == "C700"
    assert call("rom","off")["state"] == "frozen"
    assert call("trace","1")["rom"] == "off"
finally:
    proc.terminate()
    proc.wait()
assert "error" in call("--timeout", "0.15", "status", ok=False)
os.close(slave)
os.close(master)
print("debug: firmware console, Python CLI, UART framing, filters, timeout and gap replay passed")
