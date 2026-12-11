# Bench acceptance — Shunya 1.0.5

Every row below is **NOT RUN** until an operator records the date, board, power supply, firmware hash and observed result. Use SMPS power and disconnect USB except for flashing or an electrically appropriate UART capture. Confirm relay outputs with instruments, not only UI indicators.

| Test | Required result | Status |
|---|---|---|
| Clean-flash diagnosis at 115200 | Capture from power-on, version/partition/reset reason/default-loading messages; decode any panic with its matching ELF. Record cause or explicitly unresolved. Restore Erase All Flash to Disabled. | NOT RUN |
| First 1.0.5 boot after full erase | No unexpected reset or backlight drop; relays HIGH before startup work; boot screen before network; Wi-Fi starts at least 500 ms later. | NOT RUN |
| QR: iPhone | AP joins; portal opens within 10 seconds; no additional code; form works; TFT shows connected SSID, IP and hostname. | NOT RUN |
| QR: Android and laptop | Same result, including fallback browser address. | NOT RUN |
| Core flow with JavaScript disabled | Manual/selected network and password submit successfully; password toggle is optional. | NOT RUN |
| Wrong password | Plain failure on TFT; setup returns within 60 seconds of submission; same reason appears above form. | NOT RUN |
| Missing network / absent DHCP | Correct supported reason, or honest generic failure if the driver cannot distinguish it; setup returns on time. | NOT RUN |
| Rescan | Response arrives before AP closes; phone reconnects after one scan; no scanning while AP clients are served. | NOT RUN |
| All captive probes / unknown path | HTTP 302 to the local setup root; wildcard DNS resolves to 192.168.4.1. | NOT RUN |
| Malformed/oversized form or JSON | Bounded rejection; no saved credential change, crash or relay change. | NOT RUN |
| Interrupted/slow HTTP client | Measure maximum parser stall, DNS response gap and control timing; record the retained synchronous-server limitation. History export must not stall DNS/control and must close stalled readers. | NOT RUN |
| Factory reset while heating/cooling | Outputs OFF, visible remaining cooldown; no early reboot. Setup within 10 seconds after restart; running OTA partition unchanged; history/safety/diagnostics retained. | NOT RUN |
| Invalid stored fields with a correct checksum | Only invalid fields return to compiled defaults, with the specified log message. | NOT RUN |
| Bad checksum/size, missing namespace, failed persistence | Defaults on invalid blob; no reset loop; unsuccessful saves are not reported as saved. | NOT RUN |
| Both sensors unplugged, including >90 s retry period | Device remains running; all relays OFF; fault displayed; heater never ON. | NOT RUN |
| Three forced crashes before 30 s | Next boot enters SAFE MODE; Wi-Fi OFF and relays OFF; reason/version/countdown visible. | NOT RUN |
| Warm reset in SAFE MODE | Latch survives; no normal startup. | NOT RUN |
| 15-minute automatic retry | Exactly one normal attempt; failure <30 s returns to safe mode and increments streak; 30–60 s reset retains latch; 60 stable seconds clear it. | NOT RUN |
| Full power removal | Recovery latch clears at cold power-on; last ten reset entries remain in NVS. | NOT RUN |
| Controlled brownout | Record dip voltage/duration, reported reset reason, prior/recovered RTC CRC and validity; check durable fallback when RTC is invalid. Distinguish complete power loss. | NOT RUN |
| Router absent for 10 minutes | Control continues; no setup AP; five-minute retries reconnect when router returns. | NOT RUN |
| Runtime heap | Free heap stays >100,000 bytes through boot, portal/scan, status/history, reconnect, notifications and OTA; record minimum and largest block. | NOT RUN |
| Protected actions | Change Wi-Fi, system/OTA settings, install, restart and resets require code on the normal LAN; climate controls remain public as before. | NOT RUN |

## Populated-settings OTA: 1.0.4 → 1.0.5

1. Run the existing firmware with representative **non-default** climate targets, offsets, timing values, output modes, Wi-Fi credentials, local control code, custom name, custom OTA/remote settings, safety/replay state and history. Record expected values without putting passwords/tokens in the report.
2. Preserve a recoverable backup. Do not erase flash. Host the candidate application and bridge manifest on a bench-controlled direct HTTPS endpoint, without changing the field manifest. Point the bench unit to that endpoint through its protected settings.
3. Let the actual installed updater discover and validate 1.0.5. Install through its existing approval/cooldown path. Confirm the inactive slot becomes the running slot, and all populated settings and histories survive.
4. Verify unchanged blob schemas and layout. For the channel-default normalization case, stage a separate fixture with the exact previous default URL; verify that 1.0.5 changes only that URL to stable. Custom URLs and explicitly empty URLs must remain untouched. Test the former factory-default name separately from a custom name.
5. Verify the control code is unchanged by OTA. Factory reset must subsequently generate a new code and retain the running partition.
6. Verify a later bench-only, greater version with the new family marker can be discovered and installed through the stable channel. A same-version manifest must not offer another update. Do not publish this test image to field devices.
7. Record the before/after firmware hashes, partition labels and redacted settings comparison. **Status: NOT RUN.**

## Publication gate

Do not publish field manifests until all required hardware results are recorded and approved. Publish the exact application image first, wait for the raw cache, verify its hash, then publish the stable and one-time compatibility manifests. Leave the compatibility manifest fixed at 1.0.5. Runtime heap or safety failures block release even when compilation and host tests pass.
