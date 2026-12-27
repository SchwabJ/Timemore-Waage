# Mach mit

![Timemore-Waage, jetzt mit WLAN](docs/bilder/banner.png)

Bis jetzt läuft das auf **zwei** Waagen, einer großen und einer Nano. Mit deiner sind es drei.

## Womit du anfangen kannst

| Du hast … | Das hilft am meisten |
|---|---|
| ⚖️ **eine Timemore-Waage** | Schreib die Modellnummer vom Etikett dazu und mach ein Foto der Platine, wenn sie ohnehin offen ist |
| ⏱️ **zehn Minuten** | [Öffne die Demo](https://schwabj.github.io/Timemore-Waage/demo/) und schreib, was dich stört oder fehlt |
| 🔧 **einen Lötkolben** | Bau die [große](waagen/tes005/LIESMICH.md) oder die [Nano](waagen/nano/LIESMICH.md) nach und erzähl, wo die Anleitung hakt |
| 💻 **Lust auf Code** | C++ für den ESP32, JavaScript für die Seite |
| 📱 **eine App für Waagen** | Probier Bluetooth aus, das hat noch niemand getan |

## Was noch offen ist

- Wie viele Schrauben hat das Gehäuse, und wo sitzen sie?
- Wo liegt der ESP am besten?
- Wie kalibriert man die Waage selbst?
- Große Waage auf Akku: Wie lange hält er, wie viel Strom braucht sie, und stimmt das gelesene Akkuzeichen mit der Anzeige überein?
- Zugang absichern: Kennwort für die Seite, Update mit Signatur, bei der Nano erst nach echtem Einstecken, bei der großen die Freigabe nur für den, der sie angefordert hat, und mit einer Geste, die beim Wiegen nicht vorkommt, Direktfunk verschlüsselt
- Nano: Stimmen die Werte ab 100 g, was zeigt sie bei Überlast, und wann schaltet sie sich selbst ab?
- Nano: Welcher Chip steckt in anderen Baujahren?

## Ohne Waage loslegen

`docs/demo/index.html` im Browser öffnen. Danach: [Software](docs/anleitung/software.md) · [Schnittstelle](docs/schnittstelle.md)

Vor einem Pull Request:

```bash
werkzeuge/bauen.sh && werkzeuge/bauen.sh nano && python3 werkzeuge/links_pruefen.py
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
