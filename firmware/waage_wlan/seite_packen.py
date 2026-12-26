#!/usr/bin/env python3
# Packt seite.h in seite_gz.h. Nach jeder Änderung an seite.h ausführen, sonst bleibt die alte Seite im Programm.
# Grund: Gepackt passt die Seite in den Sendepuffer (5744 Byte). Sonst wartet der Webserver beim Ausliefern und hält die Gewichte auf.
import gzip, pathlib, re
d = pathlib.Path(__file__).parent
html = re.search(r'R"HTML\((.*)\)HTML"', (d / "seite.h").read_text("utf-8"), re.S).group(1).encode()
z = gzip.compress(html, 9, mtime=0)
assert len(z) < 5500, f"gepackt {len(z)} Byte, zu groß für einen Rutsch"
zeilen = "\n".join(",".join(map(str, z[i:i + 32])) + "," for i in range(0, len(z), 32))
(d / "seite_gz.h").write_text(f"// Erzeugt von seite_packen.py aus seite.h, nicht von Hand ändern\nconst uint8_t SEITE_GZ[] = {{\n{zeilen}\n}};\n", "utf-8")
print(len(html), "->", len(z), "Byte")
