#!/usr/bin/env python3
"""One request per invocation. Print a JSON object, or exit nonzero on failure."""
import argparse
import json
import math
import os
import secrets
import sys
import time


class ProtocolError(Exception):
    pass


def read_object(port, deadline):
    remaining = deadline - time.monotonic()
    if remaining <= 0:
        raise TimeoutError("response deadline expired")
    port.timeout = remaining
    # Match the diagnostic console output buffer plus CRLF.
    line = port.read_until(b"\n", size=1152 + 2)
    if not line.endswith(b"\n"):
        raise TimeoutError("missing or truncated response")
    obj = json.loads(line)
    if not isinstance(obj, dict):
        raise ProtocolError("expected JSON object")
    return obj


def connect(port, timeout):
    # Match a fresh challenge before accepting any old status or trace data.
    nonce = secrets.token_hex(4)
    port.reset_input_buffer()
    port.write(f"\nping {nonce}\n".encode())
    deadline = time.monotonic() + timeout
    while True:
        try:
            obj = read_object(port, deadline)
        except (ValueError, ProtocolError):
            continue
        if obj == {"a2ext_debug": 1, "pong": nonce}:
            if read_object(port, deadline) != {"end": True}:
                raise ProtocolError("bad handshake terminator")
            return


def exchange(port, command, timeout):
    port.write((command + "\n").encode("ascii"))
    deadline = time.monotonic() + timeout
    response = read_object(port, deadline)
    count = response.get("rows", 0)
    if type(count) is not int or not 0 <= count <= 8192:
        raise ProtocolError("bad row count")
    if command.split()[0].lower() == "trace" and "error" not in response:
        if "rows" not in response or response.get("state") not in ("triggered", "frozen"):
            raise ProtocolError("expected frozen trace")
        rows = []
        for _ in range(count):
            row = read_object(port, deadline)
            if not {"cycle", "op", "sample", "addr", "reset", "iosel", "iostrb", "devsel"} <= row.keys():
                raise ProtocolError("incomplete trace row")
            rows.append(row)
        response["trace"] = rows
    if read_object(port, deadline) != {"end": True} or response.get("end"):
        raise ProtocolError("missing or unexpected terminator")
    if "error" in response:
        raise ProtocolError(response["error"])
    return response


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("-p", "--port", default=os.getenv("A2EXT_PORT"))
    parser.add_argument("--timeout", type=float, default=5, help="seconds per reply, including transfer")
    parser.add_argument("--wait", type=float, help="watch only: poll for trigger for this many seconds")
    parser.add_argument("--rows", type=int, default=32, help="rows returned with --wait")
    parser.add_argument("command", choices=["status", "rom", "send", "recv", "irq", "nmi", "model", "help", "pins", "arm", "watch", "trace", "dump"])
    parser.add_argument("args", nargs="*", help="command arguments or text. See device help")
    args = parser.parse_args()
    if not args.port:
        parser.error("specify --port or A2EXT_PORT")
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        parser.error("timeout must be positive")
    if args.wait is not None and (args.command != "watch" or not math.isfinite(args.wait)
                                  or args.wait <= 0 or not 1 <= args.rows <= 8192):
        parser.error("--wait requires watch, a positive duration and 1..8192 rows")
    command = " ".join([args.command, *args.args])
    if len(command) > 79 or not command.isascii() or not command.isprintable():
        parser.error("use one ASCII command up to 79 characters")
    try:
        import serial
    except ImportError:
        parser.error("install pyserial to use the serial CLI")
    try:
        with serial.Serial(args.port, 115200, write_timeout=args.timeout, exclusive=True) as port:
            connect(port, args.timeout)
            result = exchange(port, command, args.timeout)
            if args.wait is not None:
                deadline = time.monotonic() + args.wait
                while result.get("state") == "armed":
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        raise TimeoutError("watch timed out, check status before rearming")
                    time.sleep(min(0.05, remaining / 2))
                    result = exchange(port, "status", min(args.timeout, deadline - time.monotonic()))
                if result.get("state") != "triggered":
                    raise ProtocolError("watch interrupted, check status")
                result = exchange(port, f"trace {args.rows}", args.timeout)
            print(json.dumps(result))
    except (OSError, ValueError, ProtocolError, serial.SerialException) as exc:
        print(json.dumps({"error": str(exc)}), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
