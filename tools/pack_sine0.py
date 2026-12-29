#!/usr/bin/env python3
"""Offline BRAINS SINE-0 application and empty-data record generator.
Format based on Nuno Zimas's MIT-licensed BRAINIAC brains_pack.py and
BRAINIAC FX empty_data.py. See target/brains/UPSTREAM.md and LICENSE-MIT.
No device access; no stock files required.
"""
# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import struct
import sys
from brains_codec import encode, decode

BASE = 0x24000000
STACK = 0x24070000
RECORD = 0x40000
TAIL = 64
DATA_SIZE = 932632
MAGIC = 0xEFACEFAC
MIN_SIZE = 0x12000
DATA_MARKER = b"BrainGuide SINE-0: no external resources"


def validate_image(image):
    if not 8 <= len(image) <= RECORD - 32:
        raise ValueError("Invalid application size")
    sp, reset = struct.unpack_from("<II", image)
    if sp != STACK or not (reset & 1 and BASE <= (reset & ~1) < BASE + len(image)):
        raise ValueError("Invalid SINE-0 vector table")


def pack_program(image):
    validate_image(image)
    size = max((len(image) + 16 + 7) & ~7, MIN_SIZE)
    payload = image.ljust(RECORD - 16, b"\0")
    plain = struct.pack("<4I", size, sum(image) & 0xFFFFFFFF, MAGIC, 0) + payload
    packed = encode(plain) + bytes(TAIL)
    verify_program(packed, image)
    return packed


def verify_program(packed, image):
    validate_image(image)
    if len(packed) != RECORD + TAIL or packed[-TAIL:] != bytes(TAIL):
        raise ValueError("Invalid program record length or tail")
    plain = decode(packed[:RECORD])
    size, checksum, magic, reserved = struct.unpack_from("<4I", plain)
    expected_size = max((len(image) + 16 + 7) & ~7, MIN_SIZE)
    if (size, checksum, magic, reserved) != (expected_size, sum(image) & 0xFFFFFFFF, MAGIC, 0):
        raise ValueError("Program header mismatch")
    if plain[16:16+len(image)] != image or any(plain[16+len(image):]):
        raise ValueError("Application or padding mismatch")


def pack_data():
    raw = DATA_MARKER.ljust(DATA_SIZE, b"\0")
    image = encode(raw)
    if len(image) != DATA_SIZE or decode(image) != raw:
        raise ValueError("Data roundtrip failed")
    return image


def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: pack_sine0.py app.raw program.bin data.bin")
    image = Path(sys.argv[1]).read_bytes()
    program = pack_program(image)
    data = pack_data()
    Path(sys.argv[2]).write_bytes(program)
    Path(sys.argv[3]).write_bytes(data)
    print(f"Verified records: raw {len(image)}, program {len(program)}, empty data {len(data)} bytes")


if __name__ == "__main__":
    main()
