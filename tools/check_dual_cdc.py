#!/usr/bin/env python3
"""Check one bare a2ext carrier on Linux. Only transmit on the debug interface."""
import sys
from pathlib import Path

import serial
from serial.tools.list_ports import comports
from a2ext_debug import connect, exchange, ProtocolError


def detect():
    ports = {}
    for p in comports():
        if (p.vid, p.pid) != (0xcafe, 0x4101) or not (p.product or "").startswith("a2ext-"):
            continue
        device = Path("/sys/class/tty") / p.name / "device"
        interface = int((device / "bInterfaceNumber").read_text(), 16)
        if interface in ports:
            raise ValueError("Connect just one a2ext carrier")
        ports[interface] = p
    if set(ports) != {0, 2} or ports[0].serial_number != ports[2].serial_number:
        raise ValueError("Expected one a2ext device with interfaces 00 and 02")
    return ports[0], ports[2]


def check(product, debug, data):
    if product == "a2ext-diag":
        connect(debug, 5)
        result = exchange(debug, "status", 5)
        if result.get("serial") != "cdc1":
            raise ValueError(f"Unexpected diagnostic status {result}")
        print("serial=cdc1 rom=" + result["rom"])
    else:
        debug.write(b"?")
        line = debug.readline().decode("ascii").strip()
        print(line)
        if "serial=cdc1" not in line.split():
            raise ValueError("Missing CDC1 status reply")
    if data.read(1):
        raise ValueError("Unexpected data on CDC0 during the bare-carrier test")


def main():
    payload, console = detect()
    print(f"{console.product}   CDC0 data {payload.device}   CDC1 debug {console.device}")
    with serial.Serial(payload.device, 115200, timeout=.3, exclusive=True) as data, \
         serial.Serial(console.device, 115200, timeout=3, write_timeout=2, exclusive=True) as debug:
        check(console.product, debug, data)
    print("PASS: CDC1 answered, CDC0 stayed quiet")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, TimeoutError, ProtocolError) as exc:
        sys.exit(f"FAIL: {exc}")
