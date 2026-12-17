#define RF_BUILD_DLL
#include "rf/stream_diagnostics.hpp"
#include "rf/receive_event_journal.h"
#include <cstddef>
#include <cstdint>

namespace {
bool Overlap(const void* a,std::size_t n,const void* b,std::size_t m) noexcept {
    if(!n || !m)return false;
    const auto x=reinterpret_cast<std::uintptr_t>(a),y=reinterpret_cast<std::uintptr_t>(b);
    return x<=y?y-x<n:x-y<m;
}
}

int RfGameReadStream(RfGameStreamReport* out) {
    if(!out || out->size!=sizeof(*out) || out->version!=1)return 0;
    RfGameStreamReport fresh{};fresh.size=sizeof(fresh);fresh.version=1;
    fresh.status=rf::GameReceiveEventReadPreflight();
    if(fresh.status==RF_RECEIVE_READ_OK && !rf::SharedStreamDiagnostics().Snapshot(fresh))
        fresh.status=RF_RECEIVE_READ_BUSY;
    *out=fresh;return 1;
}
int RfReadStreamEvents(RfStreamEvent* events,u32 capacity,RfStreamReadReport* out) {
    if(!out || out->size!=sizeof(*out) || out->version!=1 || capacity>RF_STREAM_EVENT_CAPACITY ||
        (capacity && !events) || Overlap(events,static_cast<std::size_t>(capacity)*sizeof(*events),out,sizeof(*out)))return 0;
    RfStreamReadReport fresh{};fresh.size=sizeof(fresh);fresh.version=1;
    fresh.status=rf::GameReceiveEventReadPreflight();
    if(fresh.status==RF_RECEIVE_READ_OK && !rf::SharedStreamDiagnostics().Read(events,capacity,fresh))
        fresh.status=RF_RECEIVE_READ_BUSY;
    *out=fresh;return 1;
}
