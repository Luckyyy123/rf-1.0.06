#include "rf/defense_kernel.h"
#include <cstdio>
static int audit(void *user,u32,u8 *,u32) {++*static_cast<u64 *>(user);return RF_ALLOW;}
int main() {
    std::puts(RfBuildInfo());
    RfContext *c=RfCreate();if(!c)return 1;
    RfPeerKey peer{1,11,22,1};u64 count=0;
    if(!RfBeginSession(c,101,11,1) || !RfOpenPeer(c,&peer) ||
       !RfRegisterModule(c,"example.audit-counter",audit,&count)){RfDestroy(c);return 1;}
    u8 packet[0xb0]{};
    const int result=RfInspectDefense(c,&peer,0x14,packet,sizeof(packet),nullptr);
    std::printf("Offline fixture: decision=%d, module_calls=%llu\n",result,count);
    RfDestroy(c);return result==RF_ALLOW && count==1 ? 0:1;
}
