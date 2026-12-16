#pragma once
// Small 1.0.6 decision helpers shared by the firmware and the host tests.
#include "control.h"
namespace chamber{
// ILI9341 RDMODE: sleep-out, normal mode and display-on (bits 4..2) must be set.
// 0x00 and 0xFF are what a floating or absent MISO line reads.
inline bool tftModeOk(uint8_t m){return m!=0x00&&m!=0xFF&&(m&0x1C)==0x1C;}
// ntfy: a fault is the hot latch, or any sensor not healthy after the 60 s startup grace.
inline bool ntfyFault(const Controller& c,uint64_t uptime){return c.hot||(uptime>60000&&(!c.top.healthy||!c.bottom.healthy));}
// Before any sensor has qualified, stay silent until the grace period has passed;
// after it, the no-sensor fault is reported.
inline bool ntfyMayReport(bool controlReady,const Controller& c,bool fault){return controlReady&&(c.top.ever||c.bottom.ever||fault);}
}
