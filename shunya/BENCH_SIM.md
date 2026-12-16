# Bench simulator (never for release)

For a bench board with only the ESP32 and the display. The firmware runs the real 1.0.6 controller,
display and web UI, but the two SHT4x readings come from a simple chamber model driven by the relay outputs.

## Build and flash

    ./build_sim.sh                 # compile into build-sim/
    ./build_sim.sh /dev/cu.usbserial-XXXX   # compile and flash over USB (keeps Wi-Fi and settings)
    SHUNYA_FLASH_MODE=dio ./build_sim.sh /dev/cu.usbserial-1430   # the current bench board (its flash rejects QIO)

## Drive it

Serial monitor at 115200, or the browser:

| Command | Effect |
|---|---|
| `sim status` | print the model state |
| `sim wet on` / `sim wet off` | bottom RH pinned at ~98.5% (soiled membrane) / follows the air |
| `sim top off` / `sim top on` | top sensor stops answering / recovers |
| `sim bottom off` / `sim bottom on` | same for the bottom sensor |
| `sim room 18 70` | room temperature and RH outside the chamber |
| `sim set 22 80` | jump the chamber air to 22 °C, 80% RH |

Browser: `http://<board-ip>/api/sim?c=wet+on` (spaces as `+`).

Model: heater ~1.8 °C/min, heat loss to the room, bottom lags the top and sits ~0.6 °C cooler,
humidifier +0.12 %RH/s, mist +0.6 %RH/s, exhaust pulls the air toward the room, warming lowers RH.

## Why it cannot reach a chamber

- Only `build_sim.sh` defines `SHUNYA_SIM`; `build.sh` never does, and the sim output goes to `build-sim/`, not `build/`.
- The sim image has device family `shunya-chamber-SIM`. Installed units only accept an image whose embedded
  marker is `SHUNYA_IMAGE:shunya-chamber:<version>:END`, so even a published sim image would be refused.
- It embeds `SHUNYA_SIM_BUILD_NOT_FOR_RELEASE`. `make_manifest.py`, `tools/package_release.py` and
  `tools/check_release.py` refuse any image (or any served `firmware/**.bin`) containing it.
- The screen header reads `1.0.6 SIM` in amber, `/api/status` reports `banner: "SIM"`, and ntfy is off.
- The sim board itself refuses real OTA updates (family mismatch). To go back to OTA testing, flash
  `bench-1.0.5-dev` (or `./build.sh` + upload).
