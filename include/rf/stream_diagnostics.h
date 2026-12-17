#pragma once
#include "rf/api.h"
#ifdef __cplusplus
extern "C" {
#endif

enum RfStreamPhase { RF_STREAM_ENTER=1, RF_STREAM_RETURNED=2, RF_STREAM_UNWOUND=3 };
enum RfStreamOriginReason {
    RF_STREAM_ORIGIN_AVAILABLE=0, RF_STREAM_NO_BATCH=1,
    RF_STREAM_BATCH_UNAVAILABLE=2, RF_STREAM_NO_LOOKUP=3,
    RF_STREAM_STACK_MISMATCH=4, RF_STREAM_ARGUMENT_MISMATCH=5,
    RF_STREAM_RECORD_CHANGED=6, RF_STREAM_PAYLOAD_UNAVAILABLE=7,
    RF_STREAM_RECORD_UNAVAILABLE=8, RF_STREAM_ALLOCATION_CHANGED=9,
    RF_STREAM_REASON_COUNT=10
};
enum RfStreamEventFlags {
    RF_STREAM_ORIGIN_CAPTURED=1, RF_STREAM_ORIGIN_CURRENT_AT_EXIT=2,
    RF_STREAM_LENGTH_HIGH_BITS=4, RF_STREAM_RETURN_KNOWN=8
};
enum RfStreamCapability { RF_STREAM_CALL_STAGES=1, RF_STREAM_INPUT_LENGTH=2 };
enum { RF_STREAM_EVENT_CAPACITY=256, RF_STREAM_ACTIVE_CAPACITY=64 };





typedef struct RfStreamEvent {
    u64 sequence,call_id,timestamp_ms,observation_epoch;
    u32 phase,origin_reason,input_bytes,transport_kind;
    u32 thread_id,flags,native_boolean,reserved;
} RfStreamEvent;






typedef struct RfGameStreamReport {
    u32 size,version,status,capabilities;
    u64 entries,returned,unwound,return_zero,return_nonzero;
    u64 origin_available,origin_unavailable;
    u64 active_calls,active_input_bytes,peak_calls,peak_input_bytes;
    u64 total_input_bytes,max_input_bytes,missed_entries,unknown_exits;
    u64 reasons[RF_STREAM_REASON_COUNT];
} RfGameStreamReport;

typedef struct RfStreamReadReport {
    u32 size,version,status,count;
    u64 published,consumed,lost_full,lost_busy;
    u32 pending,capacity;
    u64 next_sequence;
} RfStreamReadReport;





RF_API int RfGameReadStream(RfGameStreamReport*);
RF_API int RfReadStreamEvents(RfStreamEvent*,u32 capacity,RfStreamReadReport*);
#ifdef __cplusplus
}
#endif
