# Shunya 1.0.5 — validation results

## Automated software checks

Passed on the host:

- Existing control suite, including 400,000 randomized safety/timer steps.
- Existing regression suite: schedules, settling, sensor glitches/degraded operation, starvation prevention, calibration, older schema reading and device identity.
- Existing status-view and browser UI harness suites.
- Actual TFT renderer: bounded text, unchanged-frame caching, QR setup, connecting/connected screens and safe-mode countdown.
- Settings validation: missing/corrupt/short blobs, finite numbers, enums, raw invalid boolean bytes, unterminated strings, per-field fallback and empty optional features.
- Persistence tests: populated settings round-trip and failure at each blob/CRC/schema write step; failed writes are not acknowledged as saved.
- Boot recovery: three early failures, safe-mode warm resets, cold reset, 30/60-second boundaries, one-at-a-time retry attempts, durable checkpoint integrity and ten-entry history rollover.
- Bounded form decoder: missing/duplicate fields, malformed escaping, lengths, open and hidden networks, and timer rollover.
- Actual web/Wi-Fi source under a host adapter: all seven OS captive checks plus unknown GET/POST paths, portal escaping and size, cached scan, protected actions, failed storage, delayed AP switch/rescan, wrong-password return, success screen and five-minute offline retry.
- Direct comparison against the supplied previous source: both persisted structure sizes and every field offset match. Climate is 88 bytes; system is 960 bytes. See `tests/legacy_abi.json`.
- Independent ZXing decode of the rendered TFT QR: exact expected test SSID and eight-character test code.

`test-log.txt` contains the suite output. HTTP tests exercise application routing and state changes, not the physical radio or the framework's live TCP parser. Host RTC tests establish state-machine behavior, not retention during supply collapse.

## ESP32 build and artifacts

The candidate builds with Arduino ESP32 core 3.3.8 and its bundled ESP-IDF 5.5.4. The actual image byte count and SHA-256 are recorded in `RELEASE_GATE.json`; `build-log.txt` contains compiler output.

The compiled partition table retains the two 1,835,008-byte OTA slots and the original NVS/OTA-data addresses. The image contains the new and legacy bridge identities, and both candidate manifests reference the same bytes and hash. `tools/check_release.py` verifies these conditions and neutral UI/release-note branding.

ELF inspection confirms the 44-byte RTC recovery record is placed in `.rtc_noinit` (NOBITS). Its type is required at compile time to be trivially default-constructible, preventing startup initialization from clearing retained data.

Compiler-reported remaining RAM is **not** a runtime free-heap measurement. The >100,000-byte heap gate remains open until measured on the device.

## Hardware and publication

**NOT RUN:** physical first-boot diagnosis, phone/laptop captive behavior, relay measurements, unplugged sensors on hardware, real populated-settings OTA from 1.0.4, subsequent OTA, brownout retention, live slow-client behavior and runtime heap measurements.

No ESP32 USB serial device was available. First-boot cause and RTC brownout retention remain **unconfirmed/unverified**. No USB flashing, erase-setting change, remote upload or field manifest publication was performed. The complete acceptance checklist is in `BENCH_TESTS.md`.
