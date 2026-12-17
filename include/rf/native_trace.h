#pragma once
#include "rf/api.h"


// RVA 0x78b2e0 runs after conversion from event+0x20.



typedef struct RfNativeTrace {
    u64 sequence, timestamp_ms, call_id, manager, identity, route, mutation;
    u32 thread_id, kind, phase, message, capacity, result, original_bytes;
} RfNativeTrace;
typedef struct RfNativeTraceReport {
    u32 size, version, status, count;
    u64 lost, pending;
} RfNativeTraceReport;
#ifdef __cplusplus
extern "C" {
#endif
RF_API int RfReadNativeTrace(RfNativeTrace*,u32,RfNativeTraceReport*);
#ifdef __cplusplus
}
namespace rf {










void NativeTraceActivityEnter(u32 kind) noexcept;
void NativeTraceActivityLeave(u32 kind) noexcept;
u64 PublishNativeTrace(u32 kind,u32 phase,u64 call,void* manager,void* identity,
    u64 route,u32 message=0,u32 capacity=0,u32 result=0,u32 original=0) noexcept;
bool ReadNativeTrace(RfNativeTrace*,u32,RfNativeTraceReport&) noexcept;
}
#endif
