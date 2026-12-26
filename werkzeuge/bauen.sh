#!/bin/bash
# Baut die Software der Waage. Spielt nichts auf.
#   werkzeuge/bauen.sh        Ergebnis: build/waage_<Fassung>.bin für das Update über WLAN
set -euo pipefail
cd "$(dirname "$0")/.."
KERN=3.3.12
FQBN=esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs
FW=firmware/waage_wlan

command -v arduino-cli >/dev/null || { echo "arduino-cli fehlt, siehe docs/anleitung/software.md"; exit 1; }
[[ "$(arduino-cli core list)" =~ esp32:esp32\ +$KERN ]] || echo "Hinweis: erprobt ist der ESP32-Kern $KERN, hier ist ein anderer installiert."

python3 $FW/seite_packen.py
python3 werkzeuge/demo/demo_bauen.py
arduino-cli compile --fqbn "$FQBN" --output-dir build "$@" $FW
FASSUNG=$(sed -n 's/^#define FASSUNG "\(.*\)"/\1/p' $FW/waage_wlan.ino)
cp build/waage_wlan.ino.bin "build/waage_$FASSUNG.bin"
echo "Fertig: build/waage_$FASSUNG.bin"
