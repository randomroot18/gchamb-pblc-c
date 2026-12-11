#pragma once
#include "settings.h"
#include <cstddef>
namespace chamber {
inline uint32_t checksum(const void* data,size_t size){uint32_t h=2166136261u;const uint8_t* b=(const uint8_t*)data;while(size--)h=(h^*b++)*16777619u;return h;}
// Decode layout/integrity separately from per-field validation.
inline bool decodeClimateBlob(uint32_t schema,const void* data,size_t size,uint32_t crc,Config& result){
 if(!data||checksum(data,size)!=crc)return false;
 Config next;
 if(schema==1&&size==sizeof(ConfigV1))memcpy(static_cast<ConfigV1*>(&next),data,size);
 else if(schema==SCHEMA&&size==sizeof(Config))memcpy(&next,data,size);
 else return false;
 result=next;return true;
}
// Preserve the existing strict decoder for callers and regression tests.
inline bool decodeClimate(uint32_t schema,const void* data,size_t size,uint32_t crc,Config& result){
 Config next;if(!decodeClimateBlob(schema,data,size,crc,next)||!validConfig(next))return false;result=next;return true;
}
}
