# Schnittstelle

Offen für eigene Projekte. Alles gilt für Fassung 1.17 der großen Waage. Was die Nano (1.18n3) anders macht, steht unter [Nano](#nano).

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

`grund`: `aus` (einmal je Sekunde, mit „Strom sparen“ etwa alle 3 Sekunden), `ueberlast`, `lesefehler`. Ein alter Wert wird nie wiederholt.

### Befehle

Als einfacher Text über dieselbe Verbindung:

| Befehl | Wirkung | Antwort |
|---|---|---|
| `tare` | auf null | `{"type":"ok","cmd":"tare"}` |
| `an` | einschalten und anlassen, mit „Strom sparen“ nur einschalten | `{"type":"ok","cmd":"an","neustart":true,"rest_s":165}` |
| `aus` | ausschalten | `{"type":"ok","cmd":"aus"}` |
| `info` | Auskunft | `{"type":"info","v":1,"fassung":"1.17","modell":"TES005",…}` |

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

Das erste: Jemand hat sie an der Waage ausgeschaltet. Das zweite: Sie ist von selbst ausgegangen und wird wieder eingeschaltet. Bei der großen gibt es zu `aus` noch den Grund `kein_gewicht`: eingeschaltet, aber ohne lesbares Gewicht wieder ausgegangen, zum Beispiel bei leerem Akku. Nachrichten **ohne** `type` sind immer Gewichte.

### So nutzt es die Rocket R58

Sie verbindet sich mit `/snapshot`, schaltet mit dem Hebel ein (`an`) und nach dem Bezug aus (`aus`). Im Bezug tariert sie nicht, sondern zieht das Gewicht der Tasse selbst ab. Fehlende Nummern erkennt sie an `nr`. Quelltext: [`waage_ws.c`](https://github.com/SchwabJ/Rocket-R58/blob/main/firmware/n/main/waage_ws.c).

## Nano

Dieselbe Schnittstelle, mit diesen Unterschieden:

- **Name** ab Werk `waage-nano.local`, `modell` ist `TES010`.
- **Gewichte** etwa alle 107 ms.
- **Ein und aus ist derselbe lange Druck.** Sie hält die Taste, bis die Anzeige anspringt oder ausgeht, und drückt nur, wenn der Zustand nicht schon passt. Der letzte Befehl zählt.
- **Tara** wird abgelehnt (`beschaeftigt`), wenn der Befehl älter als 0,7 s ist.
- **Mehr Ereignisse:** `an` mit `druck_ms`, `bild_ms` und `gewicht_ms`, `aus` mit `grund` `befehl`, dazu `an_fehlt` und `aus_fehlt`, wenn die Anzeige nicht reagiert.
- **Ohne „Strom sparen“ und ohne Freigabe:** `/sparen`, `/freigeben` und die [Felder dazu in `/stand`](#felder-in-stand) gibt es nur bei der großen.
- **`GET /stand`** hat zusätzlich `maschine` (gekoppelt, verbunden, Kanal, Zähler) und `diagnose`.
- **`POST /koppeln`** sucht 60 s lang ohne WLAN die Maschine, **`POST /loesen`** vergisst sie.

## Direktfunk (ESP-NOW)

Nur Nano, in Erprobung. Waage und Maschine funken ohne Router miteinander. Quelltext für beide Seiten: [`n_waage_paket.h`](../firmware/waage_nano/n_waage_paket.h).

Alles little-endian, ohne Füllbytes, feste Länge je Art. Jedes Paket beginnt mit `57 47 01` und der Art. Passt Kennung, Fassung oder Länge nicht, wird es verworfen.

| Art | Richtung | Länge | Inhalt ab Byte 4 |
|---|---|---|---|
| 1 Gewicht | Waage an Maschine | 24 | u32 `waage_start`, u32 `nr`, u32 `ms`, i32 Gramm × 100, u8 gültig, u8 Grund, 2 frei |
| 2 Befehl | Maschine an Waage | 20 | u32 `waage_start`, u32 `maschine_start`, u32 `befehl_nr`, u8 Befehl (1 Tara, 2 an, 3 aus), 3 frei |
| 3 Antwort | Waage an Maschine | 20 | u32 `waage_start`, u32 `maschine_start`, u32 `befehl_nr`, u8 Befehl, u8 angenommen, u8 Grund, 1 frei |
| 4 Suche | Waage an alle | 36 | u32 `waage_start`, u32 `suche_nr`, 24 Byte Name in UTF-8 |
| 5 Fund | Maschine an Waage | 20 | u32 `waage_start`, u32 `suche_nr`, u32 `maschine_start`, u8 Kanal, u8 gekoppelt, 2 frei |

Gründe: 0 keiner, 1 Lesefehler, 2 Überlast, 3 aus, 4 beschäftigt, 5 unbekannt, 6 `waage_start` passt nicht, 7 `befehl_nr` zu alt.

- **`waage_start` und `maschine_start`** sind zufällig je Einschalten. So wirkt ein alter Befehl nach einem Neustart nicht.
- **Nie doppelt drücken:** Kommt derselbe Befehl noch einmal, wiederholt die Waage nur ihre Antwort.
- **Kanal:** Es gilt der aus dem Fund, nicht der, auf dem die Antwort ankam. Verbunden sucht die Waage alle 10 s auf dem laufenden Kanal, nach 10 unbestätigten Gewichten in Folge überall.
- **Verlorene Gewichte** sendet sie sofort noch einmal, bis das nächste da ist.
- **Kopplung:** Die Waage bindet sich an die erste Maschine, die „gekoppelt“ meldet, und hört danach nur auf sie. Eine ungekoppelte Waage nimmt jede an, die in Funkweite antwortet. **Es gibt keine Verschlüsselung,** und eine Funkadresse lässt sich fälschen.

## Einstellungen: HTTP

| Aufruf | Rumpf |
|---|---|
| `GET /stand` | Name, Adresse, WLAN, Empfang, Fassung, Modell, gefundene Netze |
| `POST /name` | neuer Name, bis 24 Byte. Startet neu |
| `POST /wlan` | Netzname, Zeilenumbruch, Kennwort |
| `POST /suchen` | nach Netzen suchen |
| `POST /vergessen` | WLAN-Daten löschen, startet neu |
| `POST /sparen` | `1` an, `0` aus, startet neu. `2` ist nur zum Vergleichen: sparen ohne Schlaf. Nur große Waage |
| `POST /freigeben` | leer. Schaltet die Waage ein und wartet 45 s auf zweimal Drücken, dann ist das Update 10 Minuten offen. Nur große Waage |
| `POST /update` | die `.bin` als Rumpf, sonst `403`. Große: 10 Minuten nach der Freigabe, dem Einstecken oder dem Einschalten an der Taste. Nano: 10 Minuten nach jedem Start, auch nach dem durch `/name`. Eine Signatur wird nicht geprüft |

**Zugang:** ohne Kennwort, für alle im selben Netz. Fremde Webseiten im Browser weist die Waage ab (Prüfung von `Origin` und `Host`).

### Felder in /stand

Zusätzlich bei der großen Waage:

| Feld | Bedeutung |
|---|---|
| `update`, `freigabe` | Update ist offen; wartet gerade auf zweimal Drücken |
| `sparen` | „Strom sparen“ ist an |
| `schlaf` | `lauf_ms` Laufzeit, `geschlafen_ms` davon geschlafen, `phasen` Zahl der Schlafphasen, `fehlwecken`, `pegel` Ruhepegel der zwei Leitungen (-1 = noch keiner), `stoert` = Leitungen nicht ruhig. `hing` nur, wenn der ESP zuletzt im Schlaf hängen blieb |
| `akku` | `zeichen` letztes Byte der Anzeige, `balken` 0 bis 3 (-1 = unbekannt), `laedt`. **Die Balken sind eine Vermutung,** noch nicht mit der Anzeige verglichen |
| `anzeige` | letzte Übertragung roh, dazu die längste 0 (`null_max`) und kürzeste 1 (`eins_min`) in Hundertstel Mikrosekunden |
| `neustart` | `grund` nach [`esp_reset_reason`](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32c3/api-reference/system/misc_system_api.html), `starts`, `stuerze`, `schutz` = Sparen nach drei Abstürzen abgeschaltet, `stufe`, `absturz` mit Programmadressen |

### Warum der Schlaf den Quarz anlässt

Mit den üblichen Einstellungen kam der erprobte ESP nach wenigen Sekunden nicht mehr aus dem Schlaf zurück, der Watchdog startete ihn neu. Bleibt der Quarz an, hält ESP-IDF 5.5.6 die Kernspannung im Schlaf bei 1,1 V statt 0,6 V, und der Fehler trat nicht mehr auf. Sehr wahrscheinlich lag es an der Spannung, getrennt nachgewiesen ist das nicht.

## Bluetooth

Eingebaut und eingeschaltet, außer mit „Strom sparen“, aber **noch mit keiner Gegenstelle erprobt**. Unverschlüsselt.

| Dienst | Zweck |
|---|---|
| `8b1f0001-6a5c-4d0e-9c1b-7a6f5e4d3c2b` | eigener Dienst. Gewicht und Antwort auf `…0002…`, Befehle an `…0003…`. Aufbau der Pakete: [`n_waage_paket.h`](../firmware/waage_wlan/n_waage_paket.h) |
| `FFF0` mit `FFF4` und `36F5` | für andere Apps, selbst geschrieben nach der [öffentlichen Beschreibung von Decent](https://decentespresso.com/decentscale_api) |

Keine Verbindung zu Decent Espresso oder [Beanconqueror](https://github.com/graphefruit/Beanconqueror), aus ihren Projekten ist kein Code übernommen. Apps erkennen Waagen oft am Namen, diese hier also vielleicht nicht.

## So liest sie die Anzeige mit

### Große Waage: nur aus dem Takt

![Bits aus der Länge der Takt-Pause](bilder/tes005/takt.svg)

Der Hauptchip schickt die Ziffern über drei Leitungen an die Anzeige: Freigabe, Takt und Daten. Die Datenleitung haben wir nicht gefunden, und sie wird nicht gebraucht: Für eine 1 ist die Pause im Takt messbar länger als für eine 0.

Eine Übertragung beginnt mit `C0`, dann folgen die Datenbytes, das niedrigste Bit zuerst: vier Stellen Timer, vier Stellen Gewicht (Bit 7 ist der Punkt), ein Byte Symbole. Ausgewertet werden das Gewicht und das Akkuzeichen. Sind alle Ziffern leer, gilt die Waage als aus, auch wenn beim Laden das Akkuzeichen weiterläuft.

**Unsichere Bits:** Liegt eine Pause zu nah an der Grenze, probiert der ESP beide Lesarten. Ergibt nur eine davon eine gültige Ziffer, gilt sie. Sonst verwirft er den Wert, lieber keiner als ein falscher.

**Bei deiner Waage anders?** Die Grenzen stehen in [`modell.h`](../firmware/waage_wlan/modell.h) in Hundertstel Mikrosekunden: `BIT_EINS`, `BIT_VON`, `BIT_BIS`, `BIT_MAX`. Steigt `verworfen` in der Antwort auf `info` schnell, passen sie nicht.

### Nano: Daten direkt

Hier liegt die Datenleitung offen an Bein 6 des Anzeigechips. Die SPI-Hardware des ESP hört mit, der Prozessor bleibt frei. Freigabe ist das Auswahlsignal, der Takt ruht auf 0, gültig ist die steigende Flanke, das niedrigste Bit zuerst.

Etwa alle 107 ms kommen drei Übertragungen: `40`, dann `C0` mit 16 Datenbytes, dann `8F`. Das Gewicht steht in den Datenbytes 5 bis 8, vom Zehntel aufwärts, Bit 7 ist der Punkt. Ab 100 g ist das noch nicht nachgeprüft.
