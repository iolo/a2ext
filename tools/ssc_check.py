"""Run the SSC pattern check or transfer a binary file to/from Apple II RAM."""
import argparse
from pathlib import Path
import time


def send(port, data):
    if port.write(data) != len(data):
        raise IOError("Short serial write")


def read(port, count):
    data = port.read(count)
    if len(data) != count:
        raise TimeoutError(f"Expected {count} bytes, got {len(data)}")
    return data


def check_block(expected, actual, index):
    for offset, (want, got) in enumerate(zip(expected, actual)):
        if want != got:
            raise ValueError(f"Apple to PC block ${index:02X} byte ${offset:02X}: "
                             f"expected ${want:02X}, got ${got:02X}. "
                             f"First bytes: {actual[:8].hex(' ')}")


def exchange(port, *, upload=None, download=None, verbose=False, paced=False):
    """No arguments selects the same 32 KiB pattern as the standalone test."""
    size = len(upload) if upload is not None else download
    if size is not None:
        if not 1 <= size <= 32768:
            raise ValueError("File size must be 1..32768")
        if read(port, 1) != (b'W' if upload is not None else b'R'):
            raise ValueError("Wrong Apple entry point")
    result = bytearray()
    for index in range(256):
        count = 128
        if size is not None:
            count = min(128, size - len(result))
            send(port, bytes([count, count ^ 255]))
            if not count:
                break
        if upload is not None:
            chunk = upload[len(result):len(result)+count]
            send(port, chunk)
            check_block(chunk, read(port, count), index)
        else:
            try:
                chunk = read(port, count)
            except TimeoutError as exc:
                raise TimeoutError(f"Apple to PC block ${index:02X}: {exc}") from exc
            if size is None:
                check_block(bytes(i ^ index for i in range(128)), chunk, index)
            if paced:
                # Diagnostic mode for the pattern test. Keep the wire bytes identical.
                for byte in chunk:
                    send(port, bytes([byte]))
                    time.sleep(0.001)
            else:
                send(port, chunk)
        if verbose and size is None and (index < 16 or index % 16 == 15):
            print(f"Received and echoed block ${index:02X}", flush=True)
        result.extend(chunk)
        if count < 128:
            break
    if read(port, 1) != b'\xcb':
        raise ValueError("Missing Apple acknowledgement")
    send(port, b'\xcb')
    return result


def main():
    import serial
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('port', help='SSC data port, e.g. /dev/ttyUSB0 or native CDC interface 0')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--paced', action='store_true',
                      help='Echo the test pattern one byte at a time with a 1 ms delay')
    mode.add_argument('--send', type=Path, help='Overwrite Apple RAM starting at $1000')
    mode.add_argument('--receive', type=Path, help='Save Apple RAM starting at $1000')
    parser.add_argument('--size', type=int, help='Bytes to receive (1..32768)')
    args = parser.parse_args()
    if bool(args.receive) != (args.size is not None):
        parser.error('--receive and --size must be used together')
    if args.receive and args.receive.exists():
        parser.error('Output already exists')
    upload = args.send.read_bytes() if args.send else None
    entry = 3078 if args.send else 3075 if args.receive else 3072
    with serial.Serial(args.port, 115200, timeout=30, write_timeout=5) as port:
        port.reset_input_buffer()
        command = "BRUN /SSC/CHECKOUT" if entry == 3072 else f"CALL {entry}"
        print(f"Run {command} within 30 seconds.", flush=True)
        start = time.monotonic()
        try:
            data = exchange(port, upload=upload, download=args.size, verbose=True, paced=args.paced)
        except (ValueError, OSError) as exc:
            raise SystemExit(f"{exc}\nReset the Apple and restart the helper before retrying.") from exc
        if args.receive:
            with args.receive.open('xb') as out:
                out.write(data)
        print(f"Verified {len(data)} bytes each way in {time.monotonic()-start:.2f}s including startup")


if __name__ == '__main__':
    main()
