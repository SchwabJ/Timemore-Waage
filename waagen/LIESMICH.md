# Waagen

Je Modell ein Ordner. Schnittstelle, Seite und Bedienung sind fast gleich. Es unterscheiden sich der Anschluss, die Software und der Weg zur Maschine.

| Modell | Anschluss | Software | Weg zur Rocket | Stand |
|---|---|---|---|---|
| Timemore Black Mirror Basic, TES005 | [tes005](tes005/LIESMICH.md) | [`waage_wlan`](../firmware/waage_wlan/) 1.17 | WLAN | läuft |
| Timemore Black Mirror Nano, TES010 | [nano](nano/LIESMICH.md) | [`waage_nano`](../firmware/waage_nano/) 1.18n3 | Direktfunk, WLAN daneben | läuft |

**Ein neues Modell** bekommt hier einen Ordner mit `LIESMICH.md`. Schaltbild und Lötpunkte liegen unter `docs/bilder/<Modell>`, damit auch die Webseite sie zeigt. Pins, Zeiten und Druckdauer stehen in der `modell.h` der jeweiligen Software. Findest du an deiner Anzeige auch die Datenleitung, ist [`waage_nano`](../firmware/waage_nano/) die bessere Vorlage, sonst [`waage_wlan`](../firmware/waage_wlan/).
