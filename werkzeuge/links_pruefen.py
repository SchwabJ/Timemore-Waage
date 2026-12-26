#!/usr/bin/env python3
"""Prüft alle Verweise in .md und docs/*.html: Dateien und Sprungmarken im Repo, auf Wunsch auch das Netz.

    python3 werkzeuge/links_pruefen.py [--netz]"""
import pathlib
import re
import sys
import urllib.parse
import urllib.request

REPO = pathlib.Path(__file__).resolve().parents[1]
EIGEN = ("https://github.com/SchwabJ/Timemore-Waage/blob/main/", "https://github.com/SchwabJ/Timemore-Waage/tree/main/")
SEITE = "https://schwabj.github.io/Timemore-Waage/"


def marken(datei):
    t = re.sub(r"```.*?```", "", datei.read_text("utf-8"), flags=re.S)
    if datei.suffix == ".html":
        return set(re.findall(r'\bid="([^"]+)"', t))
    return {re.sub(r"[^\w\- ]", "", re.sub(r"[`*]|\[|\]\([^)]*\)", "", k).strip().lower()).replace(" ", "-") for k in re.findall(r"^#+ (.+)$", t, re.M)}


fehler, netz, zahl = [], set(), 0
dateien = [d for d in [*REPO.rglob("*.md"), *REPO.glob("docs/*.html")] if "build" not in d.relative_to(REPO).parts]
for d in dateien:
    t = re.sub(r"```.*?```", "", d.read_text("utf-8"), flags=re.S)
    for z in re.findall(r'\]\(([^)\s]+)\)|(?:href|src)="([^"$]+)"|url\((?!["\']?data:)([^)]+)\)', t):
        z = next(x for x in z if x)
        zahl += 1
        if z.startswith(SEITE):
            z, basis = z[len(SEITE):] or "index.html", REPO / "docs"
        elif z.startswith(EIGEN):
            z, basis = z.split("/main/", 1)[1], REPO
        elif z.startswith("https://github.com/SchwabJ/Timemore-Waage"):
            continue
        elif re.match(r"https?:", z):
            netz.add(z)
            continue
        else:
            basis = d.parent
        pfad, _, marke = z.partition("#")
        ziel = (basis / urllib.parse.unquote(pfad)).resolve() if pfad else d
        if ziel.is_dir() and (ziel / "index.html").exists():
            ziel = ziel / "index.html"
        if not ziel.exists() or REPO not in [ziel, *ziel.parents]:
            fehler.append(f"{d.relative_to(REPO)}: {z} gibt es nicht")
        elif marke and urllib.parse.unquote(marke) not in marken(ziel):
            fehler.append(f"{d.relative_to(REPO)}: Sprungmarke #{marke} fehlt")
if "--netz" in sys.argv:
    for z in sorted(netz):
        try:
            urllib.request.urlopen(urllib.request.Request(z.split("#")[0], headers={"User-Agent": "Mozilla/5.0"}), timeout=15).close()
        except Exception as e:
            fehler.append(f"Netz: {z}: {e}")
print(f"{len(dateien)} Dateien, {zahl} Verweise, davon {len(netz)} verschiedene ins Netz")
sys.exit("\n".join(fehler) if fehler else 0)
