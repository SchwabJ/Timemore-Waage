#!/usr/bin/env python3
"""Baut docs/demo/index.html aus der Seite der Waage (seite.h) und der Attrappe. Ohne Zusatzpakete.

    python3 werkzeuge/demo/demo_bauen.py            bauen
    python3 werkzeuge/demo/demo_bauen.py --pruefen  nur vergleichen, Exit 1 wenn veraltet"""
import pathlib
import re
import sys

HIER = pathlib.Path(__file__).resolve().parent
REPO = HIER.parents[1]
FW = REPO / "firmware/waage_wlan"
ZIEL = REPO / "docs/demo/index.html"


def wert(datei, name):
    return re.search(rf'#define {name} "([^"]+)"', (FW / datei).read_text("utf-8"))[1]


seite = re.search(r'R"HTML\((.*)\)HTML"', (FW / "seite.h").read_text("utf-8"), re.S)[1]
attrappe = (HIER / "attrappe.js").read_text("utf-8").replace("FASSUNG", wert("waage_wlan.ino", "FASSUNG")).replace("MODELL", wert("modell.h", "MODELL"))
assert seite.count("<script>") == 1
hinweis = "<!-- Erzeugt von werkzeuge/demo/demo_bauen.py, nicht von Hand ändern -->\n"
neu = seite.replace("<!doctype html>", "<!doctype html>\n" + hinweis).replace("<script>", "<script>\n" + attrappe + "</script>\n<script>")
if "--pruefen" in sys.argv:
    sys.exit(0 if ZIEL.read_text("utf-8") == neu else "docs/demo/index.html ist veraltet: demo_bauen.py laufen lassen")
ZIEL.write_text(neu, "utf-8")
print(ZIEL.relative_to(REPO), len(neu), "Zeichen")
