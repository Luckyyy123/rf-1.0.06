#define RF_BUILD_DLL
#include "rf/stream_diagnostics.hpp"
#include "rf/receive_event_journal.h"
#include <cstdio>
#include <initializer_list>
#include <cstring>
namespace { u32 preflight=0;unsigned checks=0; }
namespace rf { u32 GameReceiveEventReadPreflight() noexcept {return preflight;} }
#define CHECK(x) do {++checks;if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);return 1;}} while(0)
int main() {
    RfGameStreamReport stats{};stats.size=sizeof(stats);stats.version=1;
    CHECK(RfGameReadStream(&stats)==1 && stats.status==0 && stats.capabilities==3);
    const auto previous=stats;stats.version=2;const auto invalid=stats;
    CHECK(RfGameReadStream(&stats)==0 && !std::memcmp(&stats,&invalid,sizeof(stats)));
    CHECK(RfGameReadStream(nullptr)==0);
    stats=previous;
    RfStreamReadReport read{};read.size=sizeof(read);read.version=1;
    RfStreamEvent event{};event.phase=RF_STREAM_ENTER;event.origin_reason=RF_STREAM_NO_BATCH;
    event.input_bytes=10;event.timestamp_ms=1;
    const auto id=rf::SharedStreamDiagnostics().Begin(event);
    CHECK(id!=0);
    RfStreamEvent buffer[2];std::memset(buffer,0xA5,sizeof(buffer));
    const auto unchanged=buffer[0];const auto old_read=read;
    CHECK(RfReadStreamEvents(nullptr,1,&read)==0 && !std::memcmp(&read,&old_read,sizeof(read)));
    CHECK(RfReadStreamEvents(buffer,257,&read)==0 && !std::memcmp(&buffer[0],&unchanged,sizeof(unchanged)));
    alignas(RfStreamEvent) unsigned char overlap[128]{};
    auto* overlapping=reinterpret_cast<RfStreamReadReport*>(overlap);
    overlapping->size=sizeof(*overlapping);overlapping->version=1;
    CHECK(RfReadStreamEvents(reinterpret_cast<RfStreamEvent*>(overlap),1,overlapping)==0);
    for(const u32 status:{u32{RF_RECEIVE_READ_CALLBACK},u32{RF_RECEIVE_READ_RECOVERY}}) {
        preflight=status;stats=previous;stats.entries=999;
        CHECK(RfGameReadStream(&stats)==1 && stats.status==status && stats.entries==0 && stats.capabilities==0);
        read=old_read;read.published=999;
        CHECK(RfReadStreamEvents(buffer,2,&read)==1 && read.status==status && read.count==0 && read.published==0);
        CHECK(!std::memcmp(&buffer[0],&unchanged,sizeof(unchanged)));
    }
    preflight=0;read=old_read;
    CHECK(RfReadStreamEvents(nullptr,0,&read)==1 && read.count==0 && read.pending==1);
    rf::SharedStreamDiagnostics().End(id,RF_STREAM_RETURNED,true,0,2);
    CHECK(RfReadStreamEvents(buffer,2,&read)==1 && read.count==2 && buffer[0].call_id==id && buffer[1].call_id==id);
    CHECK(buffer[1].native_boolean==1 && (buffer[1].flags&RF_STREAM_RETURN_KNOWN));
    CHECK(RfGameReadStream(&stats)==1 && stats.active_calls==0 && stats.returned==1);
    std::printf("stream API: %u checks PASS (offline)\n",checks);return 0;
}
