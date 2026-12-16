#!/bin/sh
set -eu
cd "$(dirname "$0")"
SHUNYA_CLI="${SHUNYA_CLI:-arduino-cli}"
if ! command -v "$SHUNYA_CLI" >/dev/null 2>&1; then
 SHUNYA_CLI='/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli'
fi
SHUNYA_BUILD="${SHUNYA_BUILD:-${TMPDIR:-/tmp}/shunya-106-build}"
"$SHUNYA_CLI" compile </dev/null --fqbn 'esp32:esp32:esp32:UploadSpeed=921600,CPUFreq=240,FlashFreq=80,FlashMode=dio,FlashSize=4M,PartitionScheme=min_spiffs,DebugLevel=none,PSRAM=disabled,LoopCore=1,EventsCore=1,EraseFlash=none,JTAGAdapter=default,ZigbeeMode=default' --build-path "$SHUNYA_BUILD" --output-dir "$PWD/build" "$PWD/Shunya"
echo "Built. Stage with: python3 tools/package_release.py --branch dev|main"
