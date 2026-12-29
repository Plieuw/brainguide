# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import struct
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import pack_sine0 as p
from brains_codec import decode

image = struct.pack("<II", p.STACK, p.BASE + 9) + b"\x00\xbf\xfe\xe7" + bytes(800)
record = p.pack_program(image)
assert len(record) == 262208
p.verify_program(record, image)
assert decode(record[:p.RECORD])[16:16+len(image)] == image
data = p.pack_data()
assert len(data) == 932632
assert decode(data).startswith(p.DATA_MARKER)
for broken in (record[:-1], record[:100] + bytes([record[100] ^ 1]) + record[101:]):
    try:
        p.verify_program(broken, image)
    except ValueError:
        pass
    else:
        raise AssertionError("Corruption accepted")
for bad in (b"", bytes(32), struct.pack("<II", p.STACK, p.BASE + 0x10001) + bytes(32)):
    try:
        p.pack_program(bad)
    except ValueError:
        pass
    else:
        raise AssertionError("Invalid vectors accepted")
print("Program/empty-data packaging, corruption and vector tests passed.")
