# Mach mit

![Timemore-Waage, jetzt mit WLAN](docs/bilder/banner.png)

Bis jetzt läuft das auf **einer** Waage. Mit deiner sind es zwei.

## Womit du anfangen kannst

| Du hast … | Das hilft am meisten |
|---|---|
| ⚖️ **eine Timemore-Waage** | Schreib die Modellnummer vom Etikett dazu und mach ein Foto der Platine, wenn sie ohnehin offen ist |
| ⏱️ **zehn Minuten** | [Öffne die Demo](https://schwabj.github.io/Timemore-Waage/demo/) und schreib, was dich stört oder fehlt |
| 🔧 **einen Lötkolben** | [Bau sie nach](waagen/tes005/LIESMICH.md) und erzähl, wo die Anleitung hakt |
| 💻 **Lust auf Code** | C++ für den ESP32, JavaScript für die Seite |
| 📱 **eine App für Waagen** | Probier Bluetooth aus, das hat noch niemand getan |

## Was noch offen ist

- Wie viele Schrauben hat das Gehäuse, und wo sitzen sie?
- Wo liegt der ESP am besten?
- Wie kalibriert man die Waage selbst?
- Betrieb mit Akku statt am USB

## Ohne Waage loslegen

`docs/demo/index.html` im Browser öffnen. Danach: [Software](docs/anleitung/software.md) · [Schnittstelle](docs/schnittstelle.md)

Vor einem Pull Request:

```bash
werkzeuge/bauen.sh && python3 werkzeuge/links_pruefen.py
```

## Damit es gut bleibt

- **Eine Sache je Pull Request.** Schreib dazu, was du an echter Hardware ausprobiert hast und was nicht.
- **Nur belegte Werte.** Gemessen, nachgelesen oder ehrlich als offen markiert.
- **Deutsch**, kurze Sätze.
- Erzeugte Dateien kommen aus den Erzeugern, nie von Hand: `seite_gz.h`, `docs/demo/index.html`, die `.png` unter `docs/bilder`.
- Software von Timemore und Code unter GPL gehören nicht hierher.
- Mit deinem Beitrag bestätigst du, dass er von dir stammt oder du ihn weitergeben darfst, und stellst ihn unter die [Lizenzen dieses Projekts](NOTICE): privat frei, nicht kommerziell.

## Sicherheit geht vor

In der Waage steckt ein Lithium-Akku. Alles geschieht auf eigene Gefahr ([Haftungsausschluss](HAFTUNG.md)).

**Etwas Gefährliches gefunden?** Melde es vertraulich über „Security“ › „Report a vulnerability“. Ist das nicht eingeschaltet, eröffne ein Issue ohne Einzelheiten und bitte um Kontakt.

Kennwörter, Netzwerknamen, Adressen und Seriennummern bitte nie in Issues oder Logs.
