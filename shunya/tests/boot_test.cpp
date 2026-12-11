#include "../Shunya/boot_recovery.h"
#include <cassert>
#include <iostream>
using namespace recovery;
int main(){
 Record r{};assert(!valid(r));assert(!boot(r,1,true)&&r.bootCount==1);
 assert(!boot(r,4,false)&&r.streak==1);assert(!boot(r,4,false)&&r.streak==2);assert(boot(r,4,false)&&r.streak==3&&r.latched);
 assert(boot(r,3,false)&&r.streak==3);assert(!milestone(r,900000)&&r.latched); // safe uptime cannot clear latch
 restart(r,true);assert(!boot(r,3,false)&&r.latched);assert(boot(r,4,false)&&r.streak==4);
 restart(r,true);assert(!boot(r,3,false));assert(!milestone(r,29999));assert(milestone(r,30000));assert(boot(r,4,false)&&r.streak==4);
 restart(r,true);assert(!boot(r,3,false));assert(milestone(r,59999)&&r.latched);assert(milestone(r,60000)&&!r.latched&&!r.streak);assert(!milestone(r,60001));
 restart(r,false);assert(!boot(r,3,false)&&!r.streak);
 for(int i=0;i<3;++i)boot(r,4,false);assert(r.latched);assert(!boot(r,1,true)&&r.bootCount==1&&!r.streak);
 History h;for(unsigned i=0;i<25;++i)append(h,r,i,i%2);assert(valid(h)&&h.count==10&&h.sequence==25);for(unsigned i=0;i<10;++i)assert(h.entries[(h.next+i)%10].reason==15+i);
 auto copy=h;copy.entries[0].reason^=1;assert(!valid(copy));r.crc^=1;assert(!valid(r));r=h.checkpoint;assert(valid(r)); // durable fallback
 std::cout<<"PASS: three failures, warm/cold resets, 30/60-second boundaries, single recovery attempts, checkpoint and 10-entry ring\n";
}
