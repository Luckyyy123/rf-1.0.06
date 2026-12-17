#define RF_BUILD_DLL
#include "rf/contract_journal.hpp"
#include "rf/message_contracts.hpp"
#include "rf/receive_event_journal.h"
#include <cstddef>
#include <cstdint>
namespace {
bool Overlap(const void* a,std::size_t bytes,const void* b,std::size_t other_bytes) noexcept {
    if(!bytes || !other_bytes)return false;
    const auto x=reinterpret_cast<std::uintptr_t>(a),y=reinterpret_cast<std::uintptr_t>(b);
    return x<=y?y-x<bytes:x-y<other_bytes;
}
}
int RfGetMessageContract(u32 message,RfMessageContract* out) {
    if(!out || out->size!=sizeof(*out) || out->version!=1)return 0;
    const auto* contract=rf::FindMessageContract(message);
    if(!contract)return 0;
    *out=*contract;return 1;
}

int RfReadContractEvents(RfContractEvent* events,u32 capacity,RfContractReadReport* out) {
    if(!out || out->size!=sizeof(*out) || out->version!=1 || capacity>RF_CONTRACT_EVENT_CAPACITY ||
        (capacity && !events) || Overlap(events,static_cast<std::size_t>(capacity)*sizeof(*events),out,sizeof(*out)))return 0;
    RfContractReadReport report{};report.size=sizeof(report);report.version=1;
    report.status=rf::GameReceiveEventReadPreflight();
    if(report.status==RF_RECEIVE_READ_OK && !rf::SharedContractJournal().Read(events,capacity,report))report.status=RF_RECEIVE_READ_BUSY;
    *out=report;return 1;
}
