# Shunya 1.0.5

Status: unpublished bench candidate. Firmware changes are implemented; hardware acceptance and field approval are pending.

- Neutral product naming throughout the package, sketch, UI, display and Serial output; the pilot banner is removed.
- Validated settings blobs retain their exact layouts, keys, namespaces and schema versions. Invalid individual fields fall back to compiled defaults; valid fields survive. Custom names and URLs remain, while exact former defaults adopt the new product name and stable update channel.
- Relay outputs are OFF before startup work. The boot display precedes settings, sensor initialization and Wi-Fi. Climate control remains independent of networking.
- Early-reset recovery enters SAFE MODE after three failed attempts. It stays latched across warm resets, supports a cold-power retry and retries automatically every 15 minutes. The last ten reset reasons are persisted.
- QR onboarding uses the control code as the setup AP password, a cached scan and ordinary HTML forms. Saving returns immediately after persistence; network switching happens later. Failed onboarding returns to setup with a reason. Stored credentials retry every five minutes without automatically opening setup.
- Factory reset clears user configuration after safe cooldown, preserving safety records, history, diagnostics and OTA partition selection.
- Existing synchronous WebServer retained. Scans, connections and restarts are deferred; history transfers use bounded nonblocking writes. Framework parsing can still wait for incomplete clients.
- The stable update channel receives future releases. A fixed compatibility manifest offers 1.0.5 to installed devices; both manifests reference one identical application image.
- Push subscribers must switch to the renamed topic. Its private suffix is unchanged and its full value is not published here.

## Reset diagnosis and hardware

**First-boot reset cause: unconfirmed.** No board was available for a clean-flash power-on trace. A panic alone does not establish a null-pointer fault; decode its backtrace against the matching ELF. Record any brownout indication separately.

**RTC retention during brownout: unverified on hardware.** The recovery record has no startup initializer and includes integrity checks. If a reported brownout leaves invalid RTC data, firmware uses the durable recovery checkpoint. Actual retention depends on the supply event; test controlled dips separately from complete power removal and record observed reset reasons and RTC validity. No guaranteed retention claim is made.

**Hardware recommendation:** add **470–1000 µF bulk capacitance plus 100 nF at VIN**, with appropriate voltage rating and polarity. This is a power-integrity recommendation, not proof of the reset cause or a substitute for measurement.

## Release gates

Real-device OTA from 1.0.4 with populated settings, QR onboarding on phones/laptop, sensor-disconnect safety, forced crashes, brownout retention, runtime heap and subsequent stable-channel OTA remain pending. See `BENCH_TESTS.md` and `TEST_RESULTS.md`. No field manifest has been changed.
