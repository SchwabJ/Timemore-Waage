#!/bin/bash
# Baut die Software einer Waage. Spielt nichts auf.
#   werkzeuge/bauen.sh          große Waage (TES005): build/waage_<Fassung>.bin
#   werkzeuge/bauen.sh nano     kleine Waage (TES010): build/waage_nano_<Fassung>.bin
# Die .bin ist für das Update über WLAN.
set -euo pipefail
cd "$(dirname "$0")/.."
KERN=3.3.12
FQBN=esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs
SKETCH=waage_wlan DATEI=waage ZIEL=build/tes005
if [ "${1:-}" = nano ]; then SKETCH=waage_nano DATEI=waage_nano ZIEL=build/tes010; shift; fi
FW=firmware/$SKETCH

command -v arduino-cli >/dev/null || { echo "arduino-cli fehlt, siehe docs/anleitung/software.md"; exit 1; }
[[ "$(arduino-cli core list)" =~ esp32:esp32\ +$KERN ]] || echo "Hinweis: erprobt ist der ESP32-Kern $KERN, hier ist ein anderer installiert."

python3 $FW/seite_packen.py
[ $SKETCH = waage_wlan ] && python3 werkzeuge/demo/demo_bauen.py
arduino-cli compile --fqbn "$FQBN" --output-dir $ZIEL "$@" $FW
FASSUNG=$(sed -n 's/^#define FASSUNG "\([^"]*\)".*/\1/p' $FW/$SKETCH.ino)
cp $ZIEL/$SKETCH.ino.bin "build/${DATEI}_$FASSUNG.bin"
echo "Fertig: build/${DATEI}_$FASSUNG.bin"
