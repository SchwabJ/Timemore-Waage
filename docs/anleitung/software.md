# Software bauen, aufspielen, aktualisieren

Erprobt auf einem Mac. Andere Systeme sind nicht geprüft.

## Einmal einrichten

Du brauchst [Homebrew](https://brew.sh) und Python 3. Alle Befehle starten im Projektordner.

```bash
brew install arduino-cli
```

```bash
arduino-cli core update-index && arduino-cli core install esp32:esp32@3.3.12
```

Erprobt ist genau dieser Kern, **3.3.12**.

## Bauen

Große Waage (TES005):

```bash
werkzeuge/bauen.sh
```

Kleine Waage, Nano (TES010):

```bash
werkzeuge/bauen.sh nano
```

**Richtig:** „Fertig: build/waage_1.11.bin“ oder „Fertig: build/waage_nano_1.18n3.bin“. Es dauert etwa eine Minute.

<details>
<summary>Lieber mit der Arduino-Oberfläche?</summary>

<br>

`firmware/waage_wlan/waage_wlan.ino` oder `firmware/waage_nano/waage_nano.ino` öffnen und einstellen: Board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Minimal SPIFFS**. Nach einer Änderung an `seite.h` vorher `seite_packen.py` im selben Ordner starten.

</details>

## Das erste Mal aufspielen

Der ESP hängt **allein** am Rechner, noch nicht in der Waage.

```bash
arduino-cli board list
```

Den Port aus der Liste einsetzen. Große Waage:

```bash
arduino-cli upload --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs --input-dir build/tes005 --port /dev/cu.usbmodemXXXX firmware/waage_wlan
```

Nano:

```bash
arduino-cli upload --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs --input-dir build/tes010 --port /dev/cu.usbmodemXXXX firmware/waage_nano
```

**Richtig:** Am Handy erscheint das WLAN `Waage-XXXX`. Taucht kein Port auf, die Taste BOOT halten, einstecken, loslassen.

## Updates über WLAN

1. Neue Fassung bauen.
2. Netzstecker der Waage kurz ziehen. **Ein Update geht nur in den ersten 10 Minuten nach einem Start.** Das ist kein echter Schutz: Auch ein neuer Name startet die Waage neu, und das kann jeder in deinem WLAN.
3. Seite der Waage öffnen: **Software › Datei wählen**, dann die Datei aus `build/` und **Aufspielen**.

Auf den erprobten Waagen dauerte das 9 bis 19 Sekunden. Bricht die Übertragung ab, bleibt die alte Fassung.

- **Nimm die Datei für dein Modell:** `waage_….bin` für die große, `waage_nano_….bin` für die Nano. Die Waage prüft das nicht.
- **Nano neben den Router stellen** und ausgeschaltet lassen. Im Metallgehäuse ist der Empfang sonst zu schwach, und solange sie wiegt und an der Maschine hängt, ruht ihr WLAN. Die Kopplung bleibt nach dem Update.
- **Nur diese eine Datei.** `…merged.bin` und `…bootloader.bin` gehören nicht hierher.
- **Sie passt nur zu deiner Verdrahtung.** Die Pins stehen fest in `modell.h`.
- **Startet eine neue Fassung nicht richtig,** hilft nur USB. Ein Rückfall auf die alte ist nicht eingebaut.

## Aufbau

Je Waage ein Ordner unter `firmware/`, die Dateien heißen fast gleich:

| Datei | Aufgabe |
|---|---|
| `waage_wlan.ino`, `waage_nano.ino` | Anzeige mitlesen, Taste, WLAN, Webserver, Bluetooth, Update. Die Nano dazu: Direktfunk |
| `modell.h` | alles, was vom Modell abhängt: Pins, Zeiten, Druckdauer, Sendeleistung |
| `seite.h` | die Seite für den Browser |
| `seite_gz.h` | dieselbe Seite gepackt, erzeugt mit `seite_packen.py` |
| `n_waage_paket.h` | Pakete für Bluetooth und Direktfunk, für beide Seiten derselbe Code |

**Warum gepackt?** So passt die Seite in einen Rutsch. Sonst hielte das Ausliefern die Gewichte auf.

## Ohne Waage entwickeln

`docs/demo/index.html` im Browser öffnen: die Seite der großen Waage, die Waage dahinter ist nachgespielt. Nach einer Änderung an ihrer `seite.h`:

```bash
python3 werkzeuge/demo/demo_bauen.py
```

Bilder der Anleitungen neu aufnehmen (macOS mit Google Chrome, Node ab 22):

```bash
node werkzeuge/bilder/bilder.mjs
```

## Befehle über USB

Zum Suchen von Fehlern:

```bash
arduino-cli monitor --port /dev/cu.usbmodemXXXX
```

Jedes Gewicht erscheint als Zeile. Tippen kannst du `info`, `tare`, `an`, `aus`.
