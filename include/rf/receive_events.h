
#pragma once
#include "rf/api.h"
#ifdef __cplusplus
extern "C" {
#endif

enum RfReceiveEventStage {
    RF_RECEIVE_INSPECT = 1, RF_RECEIVE_EXTENSIONS = 2,
    RF_RECEIVE_NATIVE_CONSUME = 3, RF_RECEIVE_NATIVE_INGRESS = 4,
    RF_RECEIVE_NATIVE_RAW = 5
};


enum RfReceiveEventDecision { RF_RECEIVE_CONTINUE = 5, RF_RECEIVE_NO_DELIVERY = 6 };
enum RfReceiveEventFlags {
    RF_RECEIVE_POLICY_RESULT = 1, RF_RECEIVE_INPUT_KNOWN = 2,
    RF_RECEIVE_OUTPUT_KNOWN = 4
};
enum RfReceiveReadStatus {
    RF_RECEIVE_READ_OK = 0, RF_RECEIVE_READ_BUSY = 1,
    RF_RECEIVE_READ_RECOVERY = 2, RF_RECEIVE_READ_CALLBACK = 3
};

typedef struct RfReceiveEvent {
    u64 sequence, timestamp_ms, session_epoch;
    u32 stage, decision, message, channel, buffer_capacity;
    u32 input_bytes, output_bytes, flags, thread_id, return_value;
} RfReceiveEvent;

typedef struct RfReceiveReadReport {
    u32 size, version, status, count;
    u64 published, consumed, lost_full, lost_busy;
    u32 pending, capacity;
    u64 next_sequence;
} RfReceiveReadReport;











RF_API int RfReadReceiveEvents(RfReceiveEvent* events, u32 capacity,
    RfReceiveReadReport* report);
#ifdef __cplusplus
}
#endif
