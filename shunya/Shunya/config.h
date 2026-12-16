#pragma once
#include <stdint.h>
// Hardware and safety constants retained.
#define FW_VERSION "1.0.6"
#ifdef SHUNYA_SIM
// BENCH SIMULATOR BUILD (./build_sim.sh only). A different family means no
// shunya-chamber unit will ever accept this image, and this image will not
// accept real releases. ntfy is off so the field feed stays clean.
#define FW_BANNER "SIM"
#define FW_DEVICE_FAMILY "shunya-chamber-SIM"
#define FW_DISPLAY_VERSION FW_VERSION " SIM"
#define NTFY_TOPIC ""
#else
#define FW_BANNER ""
#define FW_DEVICE_FAMILY "shunya-chamber"
#define FW_DISPLAY_VERSION FW_VERSION
// ntfy.sh push telemetry (outbound HTTPS only). The topic is public to anyone who knows
// its name; keep it private. Empty string disables ntfy entirely.
#define NTFY_TOPIC "shunya-3fae3f917736f9dddf13b258" // field topic (Nainital)
#endif
constexpr uint32_t NTFY_PERIOD_MS=10UL*60UL*1000UL;    // routine status
constexpr uint32_t NTFY_ALERT_GAP_MS=5UL*60UL*1000UL;  // minimum spacing of new-fault alerts
// Idle memory below these levels risks TLS (OTA / ntfy) failures.
constexpr uint32_t LOW_HEAP_WARN=80000, LOW_BLOCK_WARN=32000;
#define DEFAULT_OTA_MANIFEST_URL "https://raw.githubusercontent.com/randomroot18/gchamb-pblc-c/main/firmware/stable/manifest.json"
// Heater command moved to 4-ch relay CH3 (GPIO19). GPIO13 (old 1-ch relay) is spare, held OFF.
constexpr int PIN_HUM=26, PIN_MIST=25, PIN_SPARE=13, PIN_EXHAUST=27, PIN_HEAT=19;
constexpr int TFT_CS=14, TFT_DC=17, TFT_RST=16, TFT_SCK=18, TFT_MOSI=23, TFT_MISO=34;
constexpr uint32_t TFT_HZ=10000000, SENSOR_MS=1000, SENSOR_STALE_MS=2500;
constexpr uint32_t SENSOR_RETRY_MS=30000, WDT_SECONDS=15;
// 38 C leaves 3 C above maximum user target (35 C), but is NOT a product
// temperature guarantee. Commission overshoot with the actual thermal mass.
constexpr float HARD_TEMP_C=38, RECOVERY_TEMP_C=35, MIN_SENSOR_C=-10, MAX_SENSOR_C=60;
constexpr uint32_t HOT_RECOVERY_MS=120000, BOOT_GUARD_MS=120000;
constexpr uint32_t HUM_PAUSE_MS=60000, MANUAL_HUM_MS=600000;
constexpr uint32_t PURGE_SETTLE_MS=30000;
// 1.0.6 heater: thermostat on a weighted control temperature (top-led, bottom
// at a low weight), independent of the humidifier. Top ceiling, 38 C latch and
// sensor checks still apply. A long continuous run gets a short rest.
constexpr float HEAT_ON_BELOW=0.3f, HEAT_OFF_ABOVE=0.2f;  // deadband around target
constexpr uint32_t MAX_HEAT_MS=1200000, HEAT_REST_MS=60000; // 20 min run, 60 s rest
constexpr uint32_t MIN_HEAT_ON_MS=30000, MIN_HEAT_OFF_MS=30000; // relay anti-chatter
// Lower sensor use (sh-ext NVS blob). FULL = 1.0.5 behaviour for RH, RH_IGNORED =
// bottom temperature at a low weight only, IGNORED = top sensor only.
constexpr uint8_t BOTTOM_FULL=0, BOTTOM_RH_IGNORED=1, BOTTOM_IGNORED=2;
constexpr uint8_t DEFAULT_BOTTOM_USE=BOTTOM_RH_IGNORED, DEFAULT_BOTTOM_WEIGHT_PCT=25, MAX_BOTTOM_WEIGHT_PCT=50;
constexpr uint32_t EXT_SCHEMA=1;
// TFT self-heal: read back the panel power mode; re-initialise on mismatch.
constexpr uint32_t TFT_CHECK_MS=2000, TFT_BLIND_REINIT_MS=300000;
// Rollback guard: a new OTA image is confirmed only after it has run this long
// AND completed one HTTPS exchange; otherwise it rolls back to the old image.
// A new image is confirmed after OTA_CONFIRM_MS of normal running AND one valid
// manifest fetched since boot (retried every OTA_VERIFY_RETRY_MS while pending).
constexpr uint32_t OTA_CONFIRM_MS=120000, OTA_CONFIRM_DEADLINE_MS=30UL*60UL*1000UL, OTA_VERIFY_RETRY_MS=60000;
constexpr float PURGE_DROP=5, PURGE_END_RH=85;
constexpr uint32_t ADVISORY_CLEAR_MS=300000, DISAGREE_MS=300000;
constexpr uint32_t HTTP_TIMEOUT_MS=8000, DOWNLOAD_STALL_MS=15000, DOWNLOAD_TOTAL_MS=300000;
constexpr uint32_t OTA_MIN_HEAP=70000, FIRST_OTA_MS=45000;
constexpr uint32_t WIFI_RETRY_MS=300000, WIFI_CONNECT_MS=30000;
constexpr uint32_t MIST_STARVATION_MS=20UL*60UL*1000UL, HUM_STARVATION_MS=30UL*60UL*1000UL;
constexpr uint32_t SCHEMA=2, SYSTEM_SCHEMA=1; // System blob layout is unchanged.

// Single source of truth: field, compiled default, minimum, maximum.
#define CLIMATE_FLOAT_V1(X) \
 X(temperature_target,27,20,35) X(temperature_band,3,.5,8) X(top_margin,2,.5,2) \
 X(humidity_target,85,30,95) X(humidity_band,5,1,20)
#define CLIMATE_UINT_V1(X) \
 X(post_heat_sec,120,120,900) X(post_mist_sec,120,60,900) X(hum_max_sec,600,30,600) \
 X(mist_period_min,180,0,720) X(mist_duration_sec,10,1,120) X(fae_period_min,60,0,720) X(fae_duration_sec,120,10,300)
#define CLIMATE_RH_V1(X) X(high_rh,95,93,98) X(preheat_rh,90,80,95)
#define CLIMATE_PURGE_V1(X) X(purge_max_sec,120,10,120) X(purge_cooldown_sec,300,60,1800)
#define CLIMATE_MODES(X) X(heater,0,0,1) X(humidifier,0,0,1) X(mist,0,0,1) X(exhaust,0,0,1)
#define CLIMATE_OFFSETS(X) X(top_t_offset,0,-3,3) X(top_rh_offset,0,-10,10) X(bottom_t_offset,0,-3,3) X(bottom_rh_offset,0,-10,10)
#define CLIMATE_REDUCER(X) X(humidity_reducer,0,0,1)
#define SYSTEM_UINT(X) X(otaMin,10,1,1440) X(remoteSec,60,30,3600)
#define DEFAULT_DEVICE_NAME "Shunya Chamber 01"
constexpr uint32_t BOOT_EARLY_MS=30000, BOOT_STABLE_MS=60000, SAFE_RETRY_MS=900000;
constexpr uint32_t WIFI_SCAN_MS=5000, WIFI_RESPONSE_MS=2000, WIFI_RETURN_MS=55000;
