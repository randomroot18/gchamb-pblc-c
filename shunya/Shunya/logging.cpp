#include "runtime.h"
#include <LittleFS.h>
#include <lwip/sockets.h>
#include <errno.h>
bool fsOK=false;
static Sample ram[120],batch[5];static uint32_t ramCount=0,batchCount=0;static uint64_t nextId=1,lastStored=0;
static constexpr uint32_t LOG_MAGIC=0x554A4C31;
struct DiskRow {uint32_t magic;Sample sample;uint32_t crc;};
struct Segment {char path[16]="";uint64_t first=UINT64_MAX,last=0;};
static Segment segments[25];
static uint32_t hashRow(const Sample& s){const uint8_t* p=(const uint8_t*)&s;uint32_t h=2166136261u;for(size_t i=0;i<sizeof(s);++i)h=(h^p[i])*16777619u;return h;}
static bool readRow(File& f,Sample& s){DiskRow r;if(f.read((uint8_t*)&r,sizeof(r))!=sizeof(r)||r.magic!=LOG_MAGIC||r.crc!=hashRow(r.sample))return false;s=r.sample;return true;}
void loggingBegin(){
 // Format only on first use; never erase a previously mounted filesystem on an error.
 Preferences p;p.begin("uj-log",false);bool initialized=p.getBool("initialized",false);
 fsOK=LittleFS.begin(!initialized);if(fsOK&&!initialized)p.putBool("initialized",true);p.end();
 if(!fsOK)return;
 for(int i=0;i<25;++i){snprintf(segments[i].path,sizeof(segments[i].path),"/hour%02d.bin",i);File f=LittleFS.open(segments[i].path,"r");if(!f)continue;
   Sample s;while(readRow(f,s)){segments[i].first=std::min(segments[i].first,s.id);segments[i].last=std::max(segments[i].last,s.id);lastStored=std::max(lastStored,s.id);}f.close();
 }
 nextId=lastStored+1;
}
static void flushBatch(){
 if(!batchCount)return;
 if(fsOK){
   for(uint32_t i=0;i<batchCount;){
     unsigned slot=((batch[i].id-1)/60)%25;uint64_t group=(batch[i].id-1)/60;Segment& seg=segments[slot];
     bool same=seg.last&&((seg.last-1)/60)==group;
     // On reboot, an incomplete tail invalidates this segment. Keep other hours.
     if(same){File check=LittleFS.open(seg.path,"r");same=check&&check.size()%sizeof(DiskRow)==0;check.close();}
     File f=LittleFS.open(seg.path,same?"a":"w");if(!f){fsOK=false;break;}
     if(!same){seg.first=UINT64_MAX;seg.last=0;}
     while(i<batchCount&&(batch[i].id-1)/60==group){DiskRow r={};r.magic=LOG_MAGIC;r.sample=batch[i];r.crc=hashRow(r.sample);
       if(f.write((const uint8_t*)&r,sizeof(r))!=sizeof(r)){fsOK=false;break;}
       seg.first=std::min(seg.first,r.sample.id);seg.last=r.sample.id;lastStored=r.sample.id;++i;
     }f.flush();f.close();if(!fsOK)break;
   }
 }
 batchCount=0;
}
static void historyService();
void loggingService(){historyService();Sample s;while(xQueueReceive(sampleQueue,&s,0)==pdTRUE){s.id=nextId++;s.rssi=WiFi.status()==WL_CONNECTED?WiFi.RSSI():0;if(!s.rssi)s.flags|=64;ram[ramCount%120]=s;++ramCount;batch[batchCount++]=s;if(batchCount==5)flushBatch();}}
void sampleJson(JsonObject o,const Sample& s){o["id"]=s.id;o["epoch"]=s.epoch;o["uptime_ms"]=s.uptime;o["boot_id"]=s.boot;o["top"]=s.top;o["top_rh"]=s.topRH;o["bottom"]=s.bottom;o["bottom_rh"]=s.bottomRH;o["average"]=s.average;o["rh_low"]=s.rhLow;o["rh_high"]=s.rhHigh;o["state"]=stateName((State)s.state);o["output_any_bits"]=s.outputs;o["flags"]=s.flags;o["rssi"]=s.rssi;}
String recentSamplesJson(){JsonDocument d;auto a=d["samples"].to<JsonArray>();uint32_t count=std::min<uint32_t>(ramCount,5U);for(uint32_t i=0;i<count;++i)sampleJson(a.add<JsonObject>(),ram[(ramCount-count+i)%120]);String s;serializeJson(d,s);return s;}
// Deferred export: one bounded chunk or one disk row per main-loop pass.
// Keep a client reference after WebServer releases its own reference. Socket
// writes use MSG_DONTWAIT; a slow reader cannot hold DNS or the control task.
struct HistoryExport {
 NetworkClient client;File file;Segment sorted[25];bool active=false,day=false,csv=false,first=true;
 uint32_t start=0,last=0,ramStart=0,ramItems=0,ramIndex=0;unsigned segment=0,phase=0;
 uint64_t minimum=0,through=0,diskThrough=0;
 char pending[1100]="";size_t length=0,sent=0;
};
static HistoryExport exportJob;
static void stopExport(){exportJob.file.close();exportJob.client.stop();exportJob.active=false;}
static void queueExport(const String& content,bool chunk=true){
 auto& j=exportJob;j.sent=0;
 if(chunk){int prefix=snprintf(j.pending,sizeof(j.pending),"%x\r\n",(unsigned)content.length());j.length=prefix+content.length()+2;memcpy(j.pending+prefix,content.c_str(),content.length());memcpy(j.pending+prefix+content.length(),"\r\n",2);}
 else{j.length=content.length();memcpy(j.pending,content.c_str(),j.length);}
}
void sendHistory(){
 auto& j=exportJob;if(j.active){server.send(503,"text/plain","History export busy; retry shortly");return;}
 j.client=server.client();j.active=true;j.day=server.arg("range")=="24h";j.csv=server.arg("format")=="csv";j.first=true;
 j.start=j.last=millis();j.minimum=nextId>1440?nextId-1440:1;j.through=nextId-1;j.diskThrough=lastStored;
 j.ramItems=std::min<uint32_t>(ramCount,j.day?120U:60U);j.ramStart=ramCount-j.ramItems;j.ramIndex=0;j.segment=0;j.phase=0;j.length=j.sent=0;
 memcpy(j.sorted,segments,sizeof(segments));std::sort(j.sorted,j.sorted+25,[](const Segment&a,const Segment&b){return a.first<b.first;});
}
static void historyService(){
 auto& j=exportJob;if(!j.active)return;
 if(!j.client.connected()||millis()-j.start>30000||millis()-j.last>5000){stopExport();return;}
 if(j.sent<j.length){int n=::send(j.client.fd(),j.pending+j.sent,j.length-j.sent,MSG_DONTWAIT);if(n>0){j.sent+=n;j.last=millis();}else if(n<0&&errno!=EAGAIN&&errno!=EWOULDBLOCK){stopExport();}return;}
 if(j.phase==0){String h="HTTP/1.1 200 OK\r\nCache-Control: no-store\r\nConnection: close\r\nTransfer-Encoding: chunked\r\nContent-Type: ";h+=j.csv?"text/csv":"application/json";h+="\r\n";if(j.csv)h+="Content-Disposition: attachment; filename=shunya-history.csv\r\n";h+="\r\n";queueExport(h,false);j.phase=1;return;}
 if(j.phase==1){queueExport(j.csv?"id,epoch,uptime_ms,boot_id,top,top_rh,bottom,bottom_rh,average,rh_low,rh_high,state,output_any_bits,flags,rssi\n":"{\"samples\":[");j.phase=j.day&&fsOK?2:3;return;}
 Sample row;bool have=false;
 if(j.phase==2){
  if(!j.file){if(j.segment>=25){j.phase=3;return;}const auto& seg=j.sorted[j.segment++];if(seg.last<j.minimum||seg.first>j.through)return;j.file=LittleFS.open(seg.path,"r");if(!j.file)return;}
  if(!readRow(j.file,row)){j.file.close();return;}
  have=row.id>=j.minimum&&row.id<=j.through&&row.id<=j.diskThrough;
 }else if(j.phase==3){
  if(j.ramIndex>=j.ramItems){j.phase=4;return;}
  row=ram[(j.ramStart+j.ramIndex++)%120];have=row.id<=j.through&&(!j.day||!fsOK||row.id>j.diskThrough);
 }else if(j.phase==4){if(!j.csv)queueExport("],\"aggregation\":\"1-minute means; state at end; output bits and flags OR within minute\"}");j.phase=5;return;}
 else if(j.phase==5){queueExport("0\r\n\r\n",false);j.phase=6;return;}
 else{stopExport();return;}
 if(!have)return;
 if(j.csv){char line[300]="";snprintf(line,sizeof(line),"%llu,%lld,%llu,%lu,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%s,%u,%lu,%d\n",(unsigned long long)row.id,(long long)row.epoch,(unsigned long long)row.uptime,(unsigned long)row.boot,row.top,row.topRH,row.bottom,row.bottomRH,row.average,row.rhLow,row.rhHigh,stateName((State)row.state),row.outputs,(unsigned long)row.flags,row.rssi);queueExport(line);}
 else{JsonDocument d;sampleJson(d.to<JsonObject>(),row);String line=j.first?"":",";serializeJson(d,line);j.first=false;queueExport(line);}
}

String remoteSamples(uint64_t after,uint64_t& through){
 JsonDocument d;JsonArray a=d.to<JsonArray>();through=after;
 auto add=[&](const Sample& row){if(row.id>after&&a.size()<6){sampleJson(a.add<JsonObject>(),row);through=std::max(through,row.id);}};
 if(fsOK){Segment sorted[25];memcpy(sorted,segments,sizeof(sorted));std::sort(sorted,sorted+25,[](const Segment& a,const Segment& b){return a.first<b.first;});
   for(const auto& seg:sorted){if(seg.last<=after||a.size()>=6)continue;File f=LittleFS.open(seg.path,"r");if(!f)continue;Sample row;while(a.size()<6&&readRow(f,row))add(row);f.close();}
 }
 uint32_t count=std::min<uint32_t>(ramCount,120U);for(uint32_t i=0;i<count&&a.size()<6;++i){const Sample& row=ram[(ramCount-count+i)%120];if(row.id>through)add(row);}
 String text;serializeJson(d,text);return text;
}
