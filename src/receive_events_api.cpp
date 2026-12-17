
#define RF_BUILD_DLL
#include "rf/receive_event_journal.h"
#include <cstddef>
#include <cstdint>

static_assert(offsetof(RfReceiveEvent, stage) == 24 && offsetof(RfReceiveEvent, return_value) == 60,
    "Receive event field offsets must remain stable");
static_assert(offsetof(RfReceiveReadReport, published) == 16 && offsetof(RfReceiveReadReport, next_sequence) == 56,
    "Receive report field offsets must remain stable");
namespace {
bool Overlap(const void* a, std::size_t a_size, const void* b, std::size_t b_size) noexcept {
    if (!a_size || !b_size) return false;
    const auto x = reinterpret_cast<std::uintptr_t>(a), y = reinterpret_cast<std::uintptr_t>(b);
    return x <= y ? y - x < a_size : x - y < b_size;
}
}

int RfReadReceiveEvents(RfReceiveEvent* events, u32 capacity, RfReceiveReadReport* output) {
    
    if (!output || output->size != sizeof(*output) || output->version != 1 ||
        capacity > rf::ReceiveEventJournal::Capacity || (capacity && !events) ||
        Overlap(events, static_cast<std::size_t>(capacity) * sizeof(*events), output, sizeof(*output))) return 0;
    RfReceiveReadReport report{}; report.size = sizeof(report); report.version = 1;
#ifdef RF_WITH_GAME_ADAPTER
    report.status = rf::GameReceiveEventReadPreflight();
    
    if (report.status != RF_RECEIVE_READ_OK) { *output = report; return 1; }
#endif
    if (!rf::SharedReceiveEvents().Read(events, capacity, report)) report.status = RF_RECEIVE_READ_BUSY;
    *output = report; return 1;
}

#include "rf/native_trace.h"

int RfReadNativeTrace(RfNativeTrace* events,u32 capacity,RfNativeTraceReport* output) {
    if(!output || output->size!=sizeof(*output) || output->version!=1 || capacity>1024 ||
       (capacity && !events) || Overlap(events,static_cast<std::size_t>(capacity)*sizeof(*events),output,sizeof(*output)))return 0;
    RfNativeTraceReport report{};report.size=sizeof(report);report.version=1;
#ifdef RF_WITH_GAME_ADAPTER
    report.status=rf::GameReceiveEventReadPreflight();
    if(report.status!=RF_RECEIVE_READ_OK){*output=report;return 1;}
#endif
    if(!rf::ReadNativeTrace(events,capacity,report))report.status=RF_RECEIVE_READ_BUSY;
    *output=report;return 1;
}
