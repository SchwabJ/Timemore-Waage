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

```bash
werkzeuge/bauen.sh
```

**Richtig:** „Fertig: build/waage_1.11.bin“. Es dauert etwa eine Minute.

<details>
<summary>Lieber mit der Arduino-Oberfläche?</summary>

<br>

`firmware/waage_wlan/waage_wlan.ino` öffnen und einstellen: Board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Minimal SPIFFS**. Nach einer Änderung an `seite.h` vorher `python3 firmware/waage_wlan/seite_packen.py`.

</details>

## Das erste Mal aufspielen

Der ESP hängt **allein** am Rechner, noch nicht in der Waage.

```bash
arduino-cli board list
```

Den Port aus der Liste einsetzen:

```bash
arduino-cli upload --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs --input-dir build --port /dev/cu.usbmodemXXXX firmware/waage_wlan
```

**Richtig:** Am Handy erscheint das WLAN `Waage-XXXX`. Taucht kein Port auf, die Taste BOOT halten, einstecken, loslassen.

## Updates über WLAN

1. Neue Fassung bauen.
2. Netzstecker der Waage kurz ziehen. **Ein Update geht nur in den ersten 10 Minuten nach dem Einstecken.** So kann es nur, wer an der Waage steht.
3. Seite der Waage öffnen: **Software › Datei wählen**, dann `build/waage_1.11.bin` (mit deiner Nummer) und **Aufspielen**.

Auf der erprobten Waage dauerte das 13 bis 19 Sekunden. Bricht die Übertragung ab, bleibt die alte Fassung.

- **Nur diese eine Datei.** `…merged.bin` und `…bootloader.bin` gehören nicht hierher.
- **Sie passt nur zu deiner Verdrahtung.** Die Pins stehen fest in `modell.h`.
- **Startet eine neue Fassung nicht richtig,** hilft nur USB. Ein Rückfall auf die alte ist nicht eingebaut.

## Aufbau

| Datei | Aufgabe |
|---|---|
| `waage_wlan.ino` | Anzeige mitlesen, Taste, WLAN, Webserver, Bluetooth, Update |
| `modell.h` | alles, was vom Modell abhängt: Pins, Zeiten, Druckdauer, Sendeleistung |
| `seite.h` | die Seite für den Browser |
| `seite_gz.h` | dieselbe Seite gepackt, erzeugt mit `seite_packen.py` |
| `n_waage_paket.h` | Pakete für Bluetooth, für beide Seiten derselbe Code |

**Warum gepackt?** So passt die Seite in einen Rutsch. Sonst hielte das Ausliefern die Gewichte auf.

## Ohne Waage entwickeln

`docs/demo/index.html` im Browser öffnen: dieselbe Seite, die Waage dahinter ist nachgespielt. Nach einer Änderung an `seite.h`:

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
