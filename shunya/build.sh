#!/bin/sh
set -eu
cd "$(dirname "$0")"
SHUNYA_CLI="${SHUNYA_CLI:-arduino-cli}"
if ! command -v "$SHUNYA_CLI" >/dev/null 2>&1; then
 SHUNYA_CLI='/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli'
fi
SHUNYA_BUILD="${SHUNYA_BUILD:-${TMPDIR:-/tmp}/shunya-105-build}"
"$SHUNYA_CLI" compile --fqbn 'esp32:esp32:esp32:UploadSpeed=921600,CPUFreq=240,FlashFreq=80,FlashMode=qio,FlashSize=4M,PartitionScheme=min_spiffs,DebugLevel=none,PSRAM=disabled,LoopCore=1,EventsCore=1,EraseFlash=none,JTAGAdapter=default,ZigbeeMode=default' --build-path "$SHUNYA_BUILD" --output-dir "$PWD/build" "$PWD/Shunya"
python3 tools/package_release.py
