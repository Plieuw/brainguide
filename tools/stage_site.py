#!/usr/bin/env python3
"""Stage the static installer and its build-derived SHA-256 manifest."""
import hashlib
import json
from pathlib import Path
import shutil
import wave

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build" / "site"
WEB = ROOT / "docs"
BIN = ROOT / "build" / "brains"
if OUT.exists():
    shutil.rmtree(OUT)
OUT.mkdir(parents=True)
shutil.copy2(WEB / "index.html", OUT / "index.html")
shutil.copy2(WEB / "manual.pdf", OUT / "manual.pdf")
shutil.copytree(WEB / "installer", OUT / "installer")
(OUT / "firmware").mkdir()
manifest = json.loads((WEB / "installer" / "release.json").read_text())
firmware = {}
for part in ("data", "program"):
    filename = f"BrainGuide_{manifest['version']}_PREVIEW_{part}.bin"
    source = BIN / filename
    data = source.read_bytes()
    expected = {"data": 932632, "program": 262208}[part]
    if len(data) != expected:
        raise ValueError(f"{filename}: incorrect record size")
    shutil.copy2(source, OUT / "firmware" / filename)
    firmware[part] = {"file": filename, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
# Do not approve installation automatically just because compilation passed.
manifest["firmware"] = firmware
(OUT / "installer" / "release.json").write_text(json.dumps(manifest, indent=2)+"\n")
(OUT / "firmware" / "SHA256SUMS").write_text("".join(f"{e['sha256']}  {e['file']}\n" for e in firmware.values()))
if manifest.get("modelCount"):
    demos = sorted((ROOT / "build" / "wind-demos").glob("*.wav"))
    if len(demos) != manifest["modelCount"]:
        raise ValueError("Incorrect number of waveguide auditions")
    (OUT / "demos").mkdir()
    for demo in demos:
        with wave.open(str(demo)) as wav:
            if (wav.getnchannels(), wav.getframerate(), wav.getsampwidth(), wav.getnframes()) != (2, 96000, 2, 192000):
                raise ValueError(f"{demo.name}: incorrect audition format")
        shutil.copy2(demo, OUT / "demos" / demo.name)
shutil.copy2(ROOT / "build" / "BrainGuide_SINE-0.1_install.html", OUT / "sine.html")
shutil.copy2(ROOT / "build" / f"BrainGuide_{manifest['version']}_install.html", OUT / "guide.html")
(OUT / ".nojekyll").touch()
print("Installer staged; installation approved:", manifest["installApproved"])
