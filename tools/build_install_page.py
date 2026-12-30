#!/usr/bin/env python3
"""One HTML file that installs a firmware: page, scripts and both update records.
  build_install_page.py sine    after `make firmware-sine`
  build_install_page.py wind    after `make firmware`
Writes build/BrainGuide_<version>_install.html."""
# SPDX-License-Identifier: GPL-3.0-only
import base64
import hashlib
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
SCRIPTS = ("installer/checks.mjs", "installer/transport.mjs", "installer/record.mjs", "usb/app.mjs")
STOCK = json.loads((DOCS / "installer/release.json").read_text())
SITE = "https://plieuw.github.io/brainguide/"

PAGES = {
    "sine": {
        "VERSION": "SINE-0.1",
        "SUBTITLE": "BrainGuide-testtoon voor Behringer BRAINS met 1.0.3",
        "AGREE": "Ik weet dat dit experimentele firmware is en dat ik dit op eigen risico doe.",
        "LISTEN": """<h2>4. Luisteren</h2>
<p>Draai de mixer langzaam open. Zo hoort het:</p>
<ul>
<li>OUT 1 en OUT 2 geven allebei een zachte, zuivere toon van 440 Hz (een A).</li>
<li>De toon stopt niet en verandert niet. Knoppen en jacks doen niets.</li>
<li>Het scherm en de lampjes worden niet aangestuurd. Een donker scherm is dus goed.</li>
</ul>
<p class="quiet">Geen toon? Zet het rack een keer uit en aan. Blijft het stil, zet dan het origineel terug.</p>""",
    },
    "wind": {
        "VERSION": STOCK["version"],
        "SUBTITLE": "BrainGuide, dertig modellen, voor Behringer BRAINS met 1.0.3",
        "AGREE": "Ik weet dat dit experimentele firmware is, dat hij veel harder is dan de testtoon en dat ik dit op eigen risico doe.",
        "LISTEN": f"""<h2>4. Spelen</h2>
<p><strong>Dit is veel harder dan de testtoon:</strong> tot negen keer de spanning. Zonder kabels begint het eerste model, Stentor, meteen te blazen. Draai de mixer heel langzaam open.</p>
<ul>
<li>Eerst speelt er een filmpje van 18 seconden met insecten. Het geluid is er dan al. Een knop indrukken of ergens aan draaien slaat het over.</li>
<li>Daarna beweegt er een beestje op het scherm. Zie je dat, dan loopt de firmware.</li>
<li>MODEL kiest het volgende model, BANK de volgende bank van tien. Allebei tegelijk speelt de noot opnieuw.</li>
<li>FREQ en V/OCT maken de toonhoogte. De snaren en slagmodellen wachten op een trigger, of op een nieuwe noot als TRIG leeg is.</li>
<li>Houd MODEL ingedrukt: dan regelen de knoppen de galm.</li>
<li>Na uit- en aanzetten begint hij weer bij je laatste model, met dezelfde galm. Hij bewaart dat na vijf seconden. Wil je bij het eerste model beginnen, houd dan &eacute;&eacute;n knop ingedrukt bij het aanzetten.</li>
<li>Dit wordt bewaard in het geheugenchipje van de module, in een leeg hoekje naast de kalibratie. BrainGuide zet daar eerst een reservekopie van de kalibratie neer.</li>
<li>Meer staat in de <a href="{SITE}manual.pdf" target="_blank" rel="noopener">veldgids</a> (Engels).</li>
</ul>
<h2>Wat ik graag terug hoor</h2>
<ul>
<li>Houd BANK een seconde ingedrukt. Welk getal staat er achter CPU bij Stentor, en bij Mycelium (bank 2, nummer 10)?</li>
<li>Klopt de toonhoogte, en doen alle knoppen wat? FREQ blijft hangen op zuivere noten; dat hoort zo.</li>
<li>Blijft het geluid stil staan als je nergens aan draait?</li>
<li>Verschijnt er een melding? NO CAL: de stemming is bij benadering. NO KNOBS: de knoppen worden niet gelezen. NO SAVE: het laatste model wordt niet onthouden. REVERB OFF: dit model is te zwaar met galm; bij het volgende model komt de galm terug.</li>
</ul>
<h2>Loopt hij vast?</h2>
<p>Dan stopt het geluid en staat er groot <strong>ERROR</strong> met een cijfer op het scherm. Maak er een scherpe foto van, met alle regels erop, en schrijf op wat je deed. Zet het rack daarna uit en aan. Het scherm blijft staan tot de stroom eraf gaat.</p>
<p>Wil je het foutscherm eerst een keer zien? Houd BANK en MODEL samen tien seconden ingedrukt. Dan komt ERROR 0, TEST.</p>
<p class="quiet">Blijft alles donker en stil, ook zonder ERROR? Zet het rack een keer uit en aan. Helpt dat niet, zet dan de <a href="{SITE}sine.html">testtoon</a> of het origineel terug.</p>""",
    },
}


def main():
    if len(sys.argv) != 2 or sys.argv[1] not in PAGES:
        raise SystemExit("usage: build_install_page.py sine|wind")
    texts = PAGES[sys.argv[1]]
    version = texts["VERSION"]
    release = {"version": version, "stockData": STOCK["stock"]["data"]}
    page = (DOCS / "usb/page.html").read_text()
    for name, text in texts.items():
        page = page.replace(f"@{name}@", text)
    for part, size in (("data", 932632), ("program", 262208)):
        raw = (ROOT / f"build/brains/BrainGuide_{version}_PREVIEW_{part}.bin").read_bytes()
        if len(raw) != size:
            raise SystemExit(f"{part}: incorrect record size")
        release[part] = {"size": size, "sha256": hashlib.sha256(raw).hexdigest()}
        page = page.replace(f"@{part.upper()}@", base64.b64encode(raw).decode())
    script = "\n".join((DOCS / name).read_text() for name in SCRIPTS)
    script = re.sub(r"^import .*\n", "", script, flags=re.M)
    script = re.sub(r"^export ", "", script, flags=re.M)
    page = page.replace("@RELEASE@", json.dumps(release)).replace("@SCRIPT@", script)
    out = ROOT / "build" / f"BrainGuide_{version}_install.html"
    out.write_text(page)
    print(out.relative_to(ROOT), len(page), "bytes; program", release["program"]["sha256"])


if __name__ == "__main__":
    main()
