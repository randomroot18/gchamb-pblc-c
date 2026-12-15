#pragma once
// BENCH SIMULATOR. Everything here exists only in images built with
// -DSHUNYA_SIM by ./build_sim.sh. Release builds (./build.sh) compile none of it,
// and tools/package_release.py, make_manifest.py and check_release.py refuse
// any image that contains SIM_IMAGE_MARKER.
#include "config.h"
#ifdef SHUNYA_SIM
#include <Arduino.h>
#include "control.h"
using namespace chamber;
// Advances a simple chamber model from the relay outputs and feeds both
// simulated SHT4x readings through the normal Sensor::ingest path.
void simStep(const Outputs& o,uint32_t now,Sensor& top,Sensor& bottom,const Config& cfg);
// Text commands, from Serial ("sim wet on") or GET /api/sim?c=wet+on.
String simCommand(const String& cmd);
void simSerial();
#endif
