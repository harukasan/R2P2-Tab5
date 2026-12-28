#!/usr/bin/env python3
"""Upload a Ruby source file to /home from an idle R2P2 shell."""
import argparse
from pathlib import Path
import re
import time
import zlib

import serial


def wait_for(port, marker):
    output = port.read_until(marker)
    if not output.endswith(marker):
        raise SystemExit("No confirmation from R2P2: " + repr(output[-300:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port")
    parser.add_argument("file", type=Path)
    args = parser.parse_args()
    if not re.fullmatch(r"[a-zA-Z0-9_-]+\.rb", args.file.name):
        parser.error("Use a simple .rb filename")
    path = "/home/" + args.file.name
    body = args.file.read_bytes()
    with serial.Serial(args.port, 115200, timeout=8, write_timeout=3) as port:
        port.reset_input_buffer()
        port.write(b"irb\r")
        wait_for(port, b"irb> ")
        # This R2P2 build includes IRB and CRC, but not the optional DFU gem.
        command = f's=""; puts :ready; {len(body)}.times{{s<<STDIN.getch}}; CRC.crc32(s)'
        port.write(command.encode() + b"\r")
        wait_for(port, b"\nready\n")
        for offset in range(0, len(body), 128):
            port.write(body[offset:offset + 128])
            time.sleep(0.025)
        wait_for(port, f"=> {zlib.crc32(body)}\n".encode())
        wait_for(port, b"irb> ")
        port.write(f'File.open("{path}","w"){{|f|f.write(s);f.size}}\r'.encode())
        wait_for(port, f"=> {len(body)}\n".encode())
        wait_for(port, b"irb> ")
        port.write(b"exit\r")
        wait_for(port, b"$> ")
        print(f"Uploaded {len(body)} bytes to {path}")


if __name__ == "__main__":
    main()
