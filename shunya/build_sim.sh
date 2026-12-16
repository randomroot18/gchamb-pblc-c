#!/bin/sh
# BENCH SIMULATOR build. Never for release or OTA.
#   ./build_sim.sh              compile into build-sim/ (never build/)
#   ./build_sim.sh <port>       compile, then flash over USB (keeps saved settings/Wi-Fi)
# The image has family "shunya-chamber-SIM", shows "1.0.6 SIM" on screen, sends no ntfy,
# and carries SHUNYA_SIM_BUILD_NOT_FOR_RELEASE, which every release tool refuses.
set -eu
cd "$(dirname "$0")"
SHUNYA_CLI="${SHUNYA_CLI:-arduino-cli}"
if ! command -v "$SHUNYA_CLI" >/dev/null 2>&1; then
 SHUNYA_CLI='/Applications/Arduino IDE.app/Contents/Resources/app/lib/backend/resources/arduino-cli'
fi
MODE="${SHUNYA_FLASH_MODE:-qio}"   # dio for the bench board (its flash rejects QIO)
FQBN="esp32:esp32:esp32:UploadSpeed=460800,CPUFreq=240,FlashFreq=80,FlashMode=$MODE,FlashSize=4M,PartitionScheme=min_spiffs,DebugLevel=none,PSRAM=disabled,LoopCore=1,EventsCore=1,EraseFlash=none,JTAGAdapter=default,ZigbeeMode=default"
SIM_BUILD="${TMPDIR:-/tmp}/shunya-sim-build"
"$SHUNYA_CLI" compile </dev/null --fqbn "$FQBN" --build-property 'compiler.cpp.extra_flags=-DSHUNYA_SIM' \
  --build-path "$SIM_BUILD" --output-dir "$PWD/build-sim" "$PWD/Shunya"
grep -q SHUNYA_SIM_BUILD_NOT_FOR_RELEASE build-sim/Shunya.ino.bin || { echo "Sim marker missing; refusing"; exit 1; }
echo "Built simulator image in build-sim/ (NOT for release)."
if [ $# -ge 1 ]; then
 "$SHUNYA_CLI" upload </dev/null -p "$1" --fqbn "$FQBN" --input-dir "$PWD/build-sim" "$PWD/Shunya"
fi
