#!/usr/bin/env python3
"""One HTML file that installs the SINE test tone: page, scripts and firmware.
Needs `make firmware-sine` first. Writes build/BrainGuide_SINE-0.1_install.html."""
# SPDX-License-Identifier: GPL-3.0-only
import base64
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
VERSION = "SINE-0.1"
OUT = ROOT / "build" / f"BrainGuide_{VERSION}_install.html"
SCRIPTS = ("installer/checks.mjs", "installer/transport.mjs", "installer/record.mjs", "sine/app.mjs")


def main():
    release = {"version": VERSION,
               "stockData": json.loads((DOCS / "installer/release.json").read_text())["stock"]["data"]}
    page = (DOCS / "sine/page.html").read_text()
    for part, size in (("data", 932632), ("program", 262208)):
        raw = (ROOT / f"build/brains/BrainGuide_{VERSION}_PREVIEW_{part}.bin").read_bytes()
        if len(raw) != size:
            raise SystemExit(f"{part}: incorrect record size")
        release[part] = {"size": size, "sha256": hashlib.sha256(raw).hexdigest()}
        page = page.replace(f"@{part.upper()}@", base64.b64encode(raw).decode())
    script = "\n".join((DOCS / name).read_text() for name in SCRIPTS)
    script = re.sub(r"^import .*\n", "", script, flags=re.M)
    script = re.sub(r"^export ", "", script, flags=re.M)
    page = page.replace("@RELEASE@", json.dumps(release)).replace("@SCRIPT@", script)
    OUT.write_text(page)
    print(OUT.relative_to(ROOT), len(page), "bytes; program", release["program"]["sha256"])


if __name__ == "__main__":
    main()
