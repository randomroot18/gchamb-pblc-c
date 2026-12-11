#pragma once
#include "config.h"
#include <stdint.h>
#include <stddef.h>
#include <type_traits>
namespace recovery {
inline uint32_t hash(const void* p,size_t n){uint32_t h=2166136261u;auto b=static_cast<const uint8_t*>(p);while(n--)h=(h^*b++)*16777619u;return h;}
struct Record {
 uint32_t magic,bootCount,streak,lastFailure;
 uint32_t armed,reached30,reached60,latched,intentional,retry,crc;
};
static_assert(std::is_trivially_default_constructible<Record>::value,"RTC record must never run a startup constructor");
inline void seal(Record& r){r.magic=0x53485235;r.crc=hash(&r,offsetof(Record,crc));}
inline bool valid(const Record& r){return r.magic==0x53485235&&r.crc==hash(&r,offsetof(Record,crc))&&r.armed<=1&&r.reached30<=1&&r.reached60<=1&&r.latched<=1&&r.intentional<=1&&r.retry<=1;}
inline bool boot(Record& r,uint32_t reason,bool cold){
 if(cold||!valid(r))r={};
 const bool retry=r.retry&&r.intentional;
 if(r.armed&&!r.intentional){
  if(!r.reached30){if(r.streak!=UINT32_MAX)++r.streak;r.lastFailure=reason;}
  if(r.latched||r.streak>=3){r.latched=1;r.lastFailure=reason;}
 }
 if(!r.lastFailure)r.lastFailure=reason;
 ++r.bootCount;bool safe=r.latched&&!retry;
 r.armed=!safe;r.reached30=r.reached60=r.intentional=r.retry=0;seal(r);return safe;
}
inline bool milestone(Record& r,uint32_t uptime){
 bool changed=false;
 if(r.armed&&uptime>=BOOT_EARLY_MS&&!r.reached30){r.reached30=1;changed=true;}
 if(r.armed&&uptime>=BOOT_STABLE_MS&&!r.reached60){r.reached60=1;r.streak=0;r.latched=0;changed=true;}
 if(changed)seal(r);return changed;
}
inline void restart(Record& r,bool retry){r.intentional=1;r.retry=retry;seal(r);}
struct Entry {uint32_t sequence=0,reason=0,bootCount=0,rtcValid=0;};
struct History {
 uint32_t magic=0,sequence=0,count=0,next=0;
 Record checkpoint{};Entry entries[10];uint32_t crc=0;
};
inline void seal(History& h){h.magic=0x53484435;h.crc=hash(&h,offsetof(History,crc));}
inline bool valid(const History& h){return h.magic==0x53484435&&h.count<=10&&h.next<10&&h.crc==hash(&h,offsetof(History,crc))&&valid(h.checkpoint);}
inline void append(History& h,const Record& r,uint32_t reason,bool rtcValid){
 h.entries[h.next]={++h.sequence,reason,r.bootCount,rtcValid?1u:0u};h.next=(h.next+1)%10;if(h.count<10)++h.count;h.checkpoint=r;seal(h);
}
}
