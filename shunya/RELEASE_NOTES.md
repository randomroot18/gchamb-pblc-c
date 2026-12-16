# Shunya 1.0.6

Patch release on top of 1.0.5 for the 4-relay chamber (family `shunya-chamber`). It is delivered over the existing 1.0.5 GitHub OTA path. Partition table, bootloader, TLS roots, the 1.0.5 climate/system NVS blobs and the ntfy line format are unchanged.

## Why

Report 14 (nainital-001, 25 Nov to 11 Dec) shows the lower sensor stuck at 98 to 99% RH since 26 Nov. Its readings no longer follow the physics: correlation with the RH expected from the top air at the bottom temperature fell from 0.43 (Oct) to 0.02. After the chamber sat off for 6 days it read a normal 80% (9 and 11 Dec), so the sensor works but its membrane stays wet. In 1.0.5 that one reading drove the high-RH purges, the preheat purge, the humidifier cutoff and the mist gate, and the water-starvation rules blocked the heater most nights.

## Changes

**Lower sensor can be disregarded** (new setting, own NVS namespace `sh-ext`):
- `rh_ignored` (default after the update): bottom humidity is not used for anything. Bottom temperature counts in the heater's control temperature at a low weight (25% by default, adjustable 0 to 50%).
- `ignored`: the bottom sensor is not used at all; control runs on the top sensor.
- `use`: 1.0.5 humidity roles (bottom RH counts), temperature still weighted.
- Set from the web page (Advanced → Lower sensor) or `POST /api/config {"bottom_sensor":"ignored","bottom_weight":25}`. No control code needed, same as other climate settings.
- The 38 °C hard latch still watches both sensors, ignored or not. It uses temperature validity only, so an out-of-range RH reading never hides an over-temperature. The sensor that tripped it must itself read ≤ the recovery temperature before heat resumes (going offline is not recovery); after a reboot with the latch stored, both must, as in 1.0.5.

**Heater holds the target evenly:**
- Thermostat on the control temperature = top × (100 − w)% + bottom × w%. Turns on at target − 0.3 °C, off at target + 0.2 °C, at least 30 s on and 30 s off.
- Top ceiling (target + top margin) and the 38 °C latch unchanged. The top sensor is required for heat; losing the bottom no longer stops heating.
- No preheat purge. Run limit raised from 10 min to 20 min, followed by a 60 s rest.
- `temperature_band` and `preheat_rh` stay in the stored settings but are not used.

**Humidifier is independent of the heater:** no water-priority lockout, no post-heat humidifier lockout, and the relay driver no longer refuses humidifier + heater together.

**Mist deadlock fixed:** a mist that falls due while RH is already at or above the high limit is skipped (logged) instead of blocking heat. Mist still waits for the heater to be off for `post_heat_sec`, and the heater still pauses during the mist and settle period. An overdue mist can pause the heater for one bounded cycle.

**Exhaust** (high-RH purge, fresh-air exchange) runs only while the heater is off; the heater waits at most one purge or FAE duration.

**Display:**
- The hero number is the control temperature (labelled CONTROL C), the value the heater regulates.
- Sensor cards always show the raw readings. Tags show the weight (`WT 75%` / `WT 25%`). A disregarded value is greyed: `98% RH ignored`, or `IGNORED` for the whole card.
- Device rows say why: `AT TEMP`, `REST m:ss`, `TOP LIMIT`, `NO TOP`, `HIGH RH`, `PAUSE m:ss`, `START m:ss`.
- Footer: an advisory uses line 1, and the control code stays on line 2, so the code needed to approve updates is always visible.
- **White-out fix:** 1.0.5 initialised the ILI9341 once. 1.0.6 reads back the panel power mode every 2 s and re-initialises and fully redraws on a change. Readback is trusted only if three boot probes agree and show sleep-out/normal/display-on; if the panel cannot be read (MISO not wired), or three re-inits in a row do not restore a good mode, it re-initialises blindly every 5 min. `/api/status.display` reports the readback mode and re-init count.

**Telemetry and status:**
- The ntfy line is unchanged in format. The reason is refreshed every tick (no more stale reasons) and ends with `[bottom RH ignored]` or `[bottom sensor ignored]` when applicable.
- `/api/status` adds `control_temperature`, `bottom_sensor{use,weight_pct,temperature_used,rh_used}`, `heat_on_below`, `heat_off_above`, `heat_ceiling_top`, `heat_rest_remaining_sec`, `display`, and `ota_pending_verify`.
- A board that has never seen a sensor (bench ESP32 + display) does not post to ntfy, so bench tests stay out of the field topic.

**OTA rollback guard:** a newly installed image stays "pending verify". It is confirmed only after 120 s of normal running and one valid manifest fetched since boot (an HTTP error status or an ntfy delivery does not count); while pending, the manifest is retried every 60 s and a new install is refused. A reset before confirmation makes the bootloader boot the previous image. With no valid manifest within 30 min, outputs go to OTA_SAFE and, after the heater cooldown, the previous image is booted. Every ESP-IDF call is checked: if rollback is impossible the unit keeps 1.0.6, marks it valid and resumes control. This protects the only remote update path.

**Also in the review round:** the humidifier no longer gets short pulses while a fresh-air exchange waits for the heater; the 60 s heater rest follows every 20-min cap; a planned reboot waits for the post-mist settle; the SIM build never energises a relay; tools/check_release.py fails explicitly (no asserts).

**Final corrections:** a sensor is re-initialised only after three temperature (bus) failures, so an invalid RH alone never pauses temperature reads; ntfy reports the no-sensor fault once the 60 s startup grace has passed (the SIM build still has no topic); the display readback rejects 0x00/0xFF explicitly; the OTA guard checks the result of every confirm and OTA_OFF call and retries until it succeeds, so a failure can neither clear verification silently nor leave outputs held.

## Build

The published image is built with Flash Mode **DIO** (every other setting as 1.0.5: ESP32 Dev Module, 4 MB, 80 MHz, Minimal SPIFFS with the sketch's partitions.csv). DIO runs on every ESP32 flash chip; it is the exact image that passed the bench OTA test. The bench board's flash rejected QIO, and a QIO image on it was rolled back to 1.0.5 by the bootloader as designed.

## Hardware note

Heater and humidifier can now be energised together. Confirm the supply and relay ratings carry both loads before installing on the chamber.

## Tests

`./tests/run.sh`: the new controller suite (scenarios + 600,000 randomised safety steps over all three sensor modes), settings/storage ABI, boot recovery, portal, TFT renderer (previews in `previews/`), web UI, web/Wi-Fi handlers. The 1.0.5 behaviour tests are kept in `tests/legacy_105/` for reference.
