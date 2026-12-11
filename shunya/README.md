# Shunya 1.0.5

Arduino IDE package for the ESP32-WROOM-32U chamber controller. Open `Shunya/Shunya.ino`. The original source package is untouched.

## Release status

This is an **unpublished bench candidate**. Read `RELEASE_NOTES.md`, `TEST_RESULTS.md` and `BENCH_TESTS.md` before flashing. Hardware tests and runtime heap measurements remain required. Files under `firmware/` are local publication candidates, not evidence of publication.

## Build

Use ESP32 Arduino core **3.3.8** (bundled ESP-IDF 5.5.4), ESP32 Dev Module, 4 MB flash, QIO/80 MHz, 240 MHz CPU, PSRAM disabled, and **Minimal SPIFFS (dual OTA)**. The supplied partition table retains two 1,835,008-byte application slots. Application size must be strictly less than that limit.

Keep Erase All Flash **Disabled** for normal uploads. Enable it only for the deliberate clean-flash diagnosis, then restore Disabled. Erasing destroys saved settings; never erase for the populated-settings OTA test.

Pinned external libraries:

| Library | Version |
|---|---|
| ArduinoJson | 7.4.3 |
| Adafruit SHT4x Library | 1.0.5 |
| Adafruit BusIO | 1.17.4 |
| Adafruit Unified Sensor | 1.1.15 |
| Adafruit ILI9341 | 1.6.3 |
| Adafruit GFX Library | 1.12.6 |

WiFi, Preferences, WebServer, LittleFS and TLS libraries come from core 3.3.8. QRCode is vendored under `Shunya/src/qrcode` with its MIT license; its exact files are hashed in `SHA256SUMS.txt`. No async HTTP server dependency is used.

Run `./build.sh` with `arduino-cli` available, or set `SHUNYA_CLI` to its executable. The script also stages the two manifests locally. Run `./tests/run.sh` for host checks; set `SHUNYA_GFX` to the installed Adafruit GFX folder and `SHUNYA_JSON` to the ArduinoJson `src` folder if necessary. Host tests require a C/C++ compiler and Node.js.

## Artifacts and publication

`build/` contains application/flashing binaries and the matching ELF. The merged image is for a deliberate clean/full-flash bench operation; do not use it to preserve existing settings. Use normal Arduino IDE sketch upload with erase disabled for routine USB updates. The application image is the only OTA payload; never point a manifest to the merged or bootloader image. `firmware/stable/1.0.5/Shunya.ino.bin` is the staged publication payload.

Only after the bench checklist passes: upload the application first, wait for the raw cache to serve it, verify the downloaded SHA-256, and then publish both manifests. The compatibility manifest stays fixed at 1.0.5. All later releases use the stable channel only. Use `git add -f` for binaries where required by the destination repository. No publication is performed by this package's scripts.

The new push-notification topic removes the former location segment and retains the private suffix. Existing subscribers must switch to the configured topic in `config.h`; the full topic is intentionally omitted from documentation.

## Retained behavior and limits

Targets remain 20–35 °C and 30–95% RH; defaults remain 27 °C and 85% RH. Existing thermal and sensor interlocks remain in force. Factory reset waits for cooldown and preserves safety/replay records, history and diagnostics.

The existing WebServer is synchronous. Application handlers no longer wait for scans, connections, cooldowns or restarts; history exports progress in small nonblocking socket chunks. An incomplete request can still wait inside the framework parser. That limitation must be measured on the bench; this release does not claim an asynchronous transport.

Safe mode disables all outputs and Wi-Fi, so `/api/status` is not reachable while it is active. The screen and Serial show recovery diagnostics. A cold power-on clears the recovery latch; automatic recovery attempts occur every 15 minutes. The touch retry button is deferred.
