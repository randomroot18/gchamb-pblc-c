#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
SHUNYA_TEST_BUILD="${TMPDIR:-/tmp}/shunya-106-tests"
mkdir -p "$SHUNYA_TEST_BUILD"
SHUNYA_GFX="${SHUNYA_GFX:-$HOME/Documents/Arduino/libraries/Adafruit_GFX_Library}"
for test in control_106_test final_106_test settings_test storage_test boot_test portal_test; do
 c++ -std=c++17 -O2 "tests/$test.cpp" -o "$SHUNYA_TEST_BUILD/$test"
 "$SHUNYA_TEST_BUILD/$test"
done
c++ -std=c++17 -O2 -DSHUNYA_SIM tests/final_106_test.cpp -o "$SHUNYA_TEST_BUILD/final_106_sim_test"
"$SHUNYA_TEST_BUILD/final_106_sim_test"
cc -O2 -c Shunya/src/qrcode/qrcode.c -o "$SHUNYA_TEST_BUILD/qrcode.o"
c++ -std=c++17 -O2 -I tests/support -I "$SHUNYA_GFX" tests/tft_test.cpp "$SHUNYA_TEST_BUILD/qrcode.o" -o "$SHUNYA_TEST_BUILD/tft_test"
"$SHUNYA_TEST_BUILD/tft_test" previews
node tests/ui_test.js
SHUNYA_JSON="${SHUNYA_JSON:-$HOME/Documents/Arduino/libraries/ArduinoJson/src}"
c++ -std=c++17 -O1 -DSHUNYA_HOST_TEST -I "$SHUNYA_JSON" tests/web_wifi_test.cpp Shunya/web.cpp Shunya/wifi.cpp -o "$SHUNYA_TEST_BUILD/web_wifi_test"
"$SHUNYA_TEST_BUILD/web_wifi_test" previews/portal.html
