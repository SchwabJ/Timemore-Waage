#!/bin/bash
# Baut die Software einer Waage. Spielt nichts auf.
#   werkzeuge/bauen.sh          große Waage (TES005), mit ESP-IDF: build/waage_<Fassung>.bin
#   werkzeuge/bauen.sh nano     kleine Waage (TES010), mit Arduino: build/waage_nano_<Fassung>.bin
# Die .bin ist für das Update über WLAN.
set -euo pipefail
cd "$(dirname "$0")/.."
KERN=3.3.12
SKETCH=waage_wlan DATEI=waage ZIEL=build/tes005
if [ "${1:-}" = nano ]; then SKETCH=waage_nano DATEI=waage_nano ZIEL=build/tes010; shift; fi
FW=firmware/$SKETCH

command -v arduino-cli >/dev/null || { echo "arduino-cli fehlt, siehe docs/anleitung/software.md"; exit 1; }
[[ "$(arduino-cli core list)" =~ esp32:esp32\ +$KERN ]] || echo "Hinweis: erprobt ist der ESP32-Kern $KERN, hier ist ein anderer installiert."

python3 $FW/seite_packen.py
if [ $SKETCH = waage_nano ]; then
  arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=min_spiffs --output-dir $ZIEL "$@" $FW
  BIN=$ZIEL/$SKETCH.ino.bin
else
  # Der Schlaf im Sparmodus ist im fertigen Arduino-Kern abgeschaltet. Deshalb wird der Kern hier mit ESP-IDF neu übersetzt.
  python3 werkzeuge/demo/demo_bauen.py
  IDF=${IDF_PATH:-$HOME/esp/esp-idf} MDNS=mdns-v1.15.1
  [ -f "$IDF/export.sh" ] || { echo "ESP-IDF fehlt, siehe docs/anleitung/software.md"; exit 1; }
  ARDUINO=$(arduino-cli config get directories.data)/packages/esp32
  [ -d "$ARDUINO/hardware/esp32/$KERN" ] || { echo "ESP32-Kern $KERN fehlt, siehe docs/anleitung/software.md"; exit 1; }
  TEILE=$PWD/build/teile
  mkdir -p "$TEILE/komponenten" $ZIEL
  ln -sfn "$ARDUINO/hardware/esp32/$KERN" "$TEILE/komponenten/arduino"
  [ -d "$TEILE/$MDNS" ] || git -c advice.detachedHead=false clone -q --depth 1 --branch $MDNS https://github.com/espressif/esp-protocols.git "$TEILE/$MDNS"
  ln -sfn "$TEILE/$MDNS/components/mdns" "$TEILE/komponenten/mdns"
  # Dieselben Grundeinstellungen wie der Arduino-Kern, ohne Matter (CHIP). Danach gilt sdkconfig.defaults.
  grep '^CONFIG' "$ARDUINO/tools/esp32c3-libs/$KERN/sdkconfig" | grep -vE '^CONFIG_(ARDUHAL_PARTITION|CHIP|BLE_DEVICE_NAME_PREFIX)' > "$TEILE/sdkconfig.arduino"
  export IDF_COMPONENT_MANAGER=0
  set +u; . "$IDF/export.sh" >/dev/null; set -u
  [[ "$(idf.py --version)" = *v5.5.6* ]] || echo "Hinweis: erprobt ist ESP-IDF v5.5.6, hier ist es $(idf.py --version)."
  idf.py -C $FW/idf -B "$PWD/$ZIEL" -D KOMPONENTEN="$TEILE/komponenten" -D IDF_TARGET=esp32c3 -D SDKCONFIG="$PWD/$ZIEL/sdkconfig" \
    -D SDKCONFIG_DEFAULTS="$TEILE/sdkconfig.arduino;sdkconfig.defaults" -D CMAKE_CXX_FLAGS="-DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1" "$@" build
  BIN=$ZIEL/waage.bin
fi
FASSUNG=$(sed -n 's/^#define FASSUNG "\([^"]*\)".*/\1/p' $FW/$SKETCH.ino)
cp $BIN "build/${DATEI}_$FASSUNG.bin"
echo "Fertig: build/${DATEI}_$FASSUNG.bin"
