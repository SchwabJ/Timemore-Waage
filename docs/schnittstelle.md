# Schnittstelle

Offen für eigene Projekte. Alles gilt für Fassung 1.11.

## Finden

Die Waage meldet sich im Heimnetz über mDNS als Dienst `_rocketwaage._tcp`, Port 80, Zusatz `v=1`. Ihr Name ist ab Werk `waage.local`.

## Gewicht: WebSocket

`ws://waage.local/snapshot`, Text in JSON. Nach dem Verbinden kommt jedes Gewicht von selbst, etwa alle 250 ms:

```json
{"grams":38.2,"ms":123456,"nr":812,"ok":true}
```

| Feld | Bedeutung |
|---|---|
| `grams` | Gewicht in Gramm, genau wie auf der Anzeige |
| `ms` | Laufzeit des ESP, als er den Wert las |
| `nr` | zählt um 1 hoch. Fehlt eine, ging etwas verloren |
| `ok` | `false` = kein Gewicht, dann ist `grams` `null` und `grund` nennt die Ursache |

`grund`: `aus` (einmal je Sekunde), `ueberlast`, `lesefehler`. Ein alter Wert wird nie wiederholt.

### Befehle

Als einfacher Text über dieselbe Verbindung:

| Befehl | Wirkung | Antwort |
|---|---|---|
| `tare` | auf null | `{"type":"ok","cmd":"tare"}` |
| `an` | einschalten und anlassen | `{"type":"ok","cmd":"an","neustart":true,"rest_s":165}` |
| `aus` | ausschalten | `{"type":"ok","cmd":"aus"}` |
| `info` | Auskunft | `{"type":"info","v":1,"fassung":"1.11","modell":"TES005",…}` |

- Geht es nicht: `{"type":"error","cmd":"tare","grund":"aus"}`. Mögliche Gründe: `aus`, `beschaeftigt`, `unbekannt`.
- `ok` heißt: Die Taste wird gedrückt. Ob es gewirkt hat, zeigt das nächste Gewicht.
- `neustart`: Sie war aus, das erste Gewicht kommt in rund 3 Sekunden. `rest_s`: So lange bleibt sie ohne Gewichtsänderung mindestens von selbst an.
- Bei `an` und schon laufender Waage drückt sie nicht, das wäre Tara.
- `info` nennt außerdem `start` (zufällig je Einschalten), `rssi`, `ms`, `an`, `verworfen`, `ble`, `speicher` und `tiefster`.

### Ereignisse

```json
{"type":"ereignis","was":"aus","grund":"taste"}
{"type":"ereignis","was":"neustart","grund":"selbstabschaltung"}
```

Das erste: Jemand hat sie an der Waage ausgeschaltet. Das zweite: Sie ist von selbst ausgegangen und wird wieder eingeschaltet. Nachrichten **ohne** `type` sind immer Gewichte.

### So nutzt es die Rocket R58

Sie verbindet sich mit `/snapshot`, schaltet mit dem Hebel ein (`an`) und nach dem Bezug aus (`aus`). Im Bezug tariert sie nicht, sondern zieht das Gewicht der Tasse selbst ab. Fehlende Nummern erkennt sie an `nr`. Quelltext: [`waage_ws.c`](https://github.com/SchwabJ/Rocket-R58/blob/main/firmware/n/main/waage_ws.c).

## Einstellungen: HTTP

| Aufruf | Rumpf |
|---|---|
| `GET /stand` | Name, Adresse, WLAN, Empfang, Fassung, Modell, gefundene Netze |
| `POST /name` | neuer Name, bis 24 Byte. Startet neu |
| `POST /wlan` | Netzname, Zeilenumbruch, Kennwort |
| `POST /suchen` | nach Netzen suchen |
| `POST /vergessen` | WLAN-Daten löschen, startet neu |
| `POST /update` | die `.bin` als Rumpf, nur in den ersten 10 Minuten |

**Zugang:** ohne Kennwort, für alle im selben Netz. Fremde Webseiten im Browser weist die Waage ab (Prüfung von `Origin` und `Host`).

## Bluetooth

Eingebaut und eingeschaltet, aber **noch mit keiner Gegenstelle erprobt**. Unverschlüsselt.

| Dienst | Zweck |
|---|---|
| `8b1f0001-6a5c-4d0e-9c1b-7a6f5e4d3c2b` | eigener Dienst. Gewicht und Antwort auf `…0002…`, Befehle an `…0003…`. Aufbau der Pakete: [`n_waage_paket.h`](../firmware/waage_wlan/n_waage_paket.h) |
| `FFF0` mit `FFF4` und `36F5` | für andere Apps, selbst geschrieben nach der [öffentlichen Beschreibung von Decent](https://decentespresso.com/decentscale_api) |

Keine Verbindung zu Decent Espresso oder [Beanconqueror](https://github.com/graphefruit/Beanconqueror), aus ihren Projekten ist kein Code übernommen. Apps erkennen Waagen oft am Namen, diese hier also vielleicht nicht.

## So liest sie die Anzeige mit

![Bits aus der Länge der Takt-Pause](bilder/tes005/takt.svg)

Der Hauptchip schickt die Ziffern über drei Leitungen an die Anzeige: Freigabe, Takt und Daten. Die Datenleitung haben wir nicht gefunden, und sie wird nicht gebraucht: Für eine 1 ist die Pause im Takt messbar länger als für eine 0.

Eine Übertragung beginnt mit `C0`, dann folgen die Datenbytes, das niedrigste Bit zuerst: vier Stellen Timer, vier Stellen Gewicht (Bit 7 ist der Punkt), ein Byte Symbole. Ausgewertet wird nur das Gewicht.

**Unsichere Bits:** Liegt eine Pause zu nah an der Grenze, probiert der ESP beide Lesarten. Ergibt nur eine davon eine gültige Ziffer, gilt sie. Sonst verwirft er den Wert, lieber keiner als ein falscher.

**Bei deiner Waage anders?** Die Grenzen stehen in [`modell.h`](../firmware/waage_wlan/modell.h) in Hundertstel Mikrosekunden: `BIT_EINS`, `BIT_VON`, `BIT_BIS`, `BIT_MAX`. Steigt `verworfen` in der Antwort auf `info` schnell, passen sie nicht.
