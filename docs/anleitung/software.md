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

**Nur für die große Waage** kommt ESP-IDF dazu, erprobt ist **5.5.6**. Das sind einige Gigabyte und dauert.

```bash
brew install cmake ninja
```

```bash
git clone -b v5.5.6 --recursive https://github.com/espressif/esp-idf.git ~/esp/esp-idf
```

```bash
~/esp/esp-idf/install.sh esp32c3
```

Liegt es woanders, setz vor dem Bauen `IDF_PATH`.

**Warum?** Im fertigen Arduino-Kern ist der automatische Schlaf abgeschaltet. Für „Strom sparen“ wird er deshalb mit ESP-IDF neu übersetzt, der Quelltext bleibt derselbe.

## Bauen

Große Waage (TES005):

```bash
werkzeuge/bauen.sh
```

Kleine Waage, Nano (TES010):

```bash
werkzeuge/bauen.sh nano
```

**Richtig:** „Fertig: build/waage_1.17.bin“ oder „Fertig: build/waage_nano_1.18n3.bin“. Es dauert etwa eine Minute. Beim ersten Mal holt die große Waage noch `mdns` von GitHub.

<details>
<summary>Lieber mit der Arduino-Oberfläche?</summary>

<br>

`firmware/waage_wlan/waage_wlan.ino` oder `firmware/waage_nano/waage_nano.ino` öffnen und einstellen: Board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Minimal SPIFFS**. Nach einer Änderung an `seite.h` vorher `seite_packen.py` im selben Ordner starten.

Bei der großen Waage schläft der ESP mit diesem Weg nicht, „Strom sparen“ bringt dann wenig. Dieser Bau lässt sich übersetzen, ist mit 1.17 aber nicht an der Waage erprobt.

</details>

## Das erste Mal aufspielen

Der ESP hängt **allein** am Rechner, noch nicht in der Waage.

```bash
arduino-cli board list
```

Den Port aus der Liste einsetzen. Große Waage:

```bash
(. ~/esp/esp-idf/export.sh && cd build/tes005 && python -m esptool --chip esp32c3 --port /dev/cu.usbmodemXXXX write_flash @flash_args)
```

**Noch nicht erprobt:** Die Waage hier bekam ihre erste Fassung mit Arduino über USB und 1.17 danach über WLAN.

Nano:

```bash
arduino-cli upload --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs --input-dir build/tes010 --port /dev/cu.usbmodemXXXX firmware/waage_nano
```

**Richtig:** Am Handy erscheint das WLAN `Waage-XXXX`. Taucht kein Port auf, die Taste BOOT halten, einstecken, loslassen.

## Updates über WLAN

1. Neue Fassung bauen.
2. Freigeben, danach ist das Update 10 Minuten offen:
   - **Große Waage:** auf ihrer Seite **Software › Update freigeben**, dann innerhalb von 45 Sekunden **zweimal kurz auf die Waage drücken**, jeweils mit mehr als 100 g. Einstecken oder Einschalten an der Taste gibt ebenfalls frei. Auch das ist kein voller Schutz: Jeder in deinem WLAN kann die Freigabe anfordern, und zweimal etwas Schweres auflegen und abnehmen zählt wie Drücken. Danach nimmt die Waage das Update von jedem im Netz an.
   - **Nano:** Netzstecker kurz ziehen. Das ist kein echter Schutz: Auch ein neuer Name startet sie neu, und das kann jeder in deinem WLAN.
3. Seite der Waage öffnen: **Software › Datei wählen**, dann die Datei aus `build/` und **Aufspielen**.

Auf den erprobten Waagen dauerte das 9 bis 19 Sekunden. Bricht die Übertragung ab, bleibt die alte Fassung.

- **Nimm die Datei für dein Modell:** `waage_….bin` für die große, `waage_nano_….bin` für die Nano. Die Waage prüft das nicht.
- **Nano neben den Router stellen** und ausgeschaltet lassen. Im Metallgehäuse ist der Empfang sonst zu schwach, und solange sie wiegt und an der Maschine hängt, ruht ihr WLAN. Die Kopplung bleibt nach dem Update.
- **Nur diese eine Datei.** `…merged.bin` und `…bootloader.bin` gehören nicht hierher.
- **Sie passt nur zu deiner Verdrahtung.** Die Pins stehen fest in `modell.h`.
- **Startet eine neue Fassung nicht richtig:** Die große kehrt von selbst zur alten zurück, wenn die neue keine 20 Sekunden läuft oder kein WLAN findet und dann neu startet. Ausgelöst wurde das hier noch nie. Bei der Nano hilft nur USB.

## Aufbau

Je Waage ein Ordner unter `firmware/`, die Dateien heißen fast gleich:

| Datei | Aufgabe |
|---|---|
| `waage_wlan.ino`, `waage_nano.ino` | Anzeige mitlesen, Taste, WLAN, Webserver, Bluetooth, Update. Die Nano dazu: Direktfunk |
| `idf/` | nur große Waage: Einstellungen für den Bau mit ESP-IDF |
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
