#pragma once
#include "rf/api.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { RF_CONTRACT_REVISION=1, RF_CONTRACT_EVENT_CAPACITY=256, RF_CONTRACT_MAX_PAYLOAD=1024*1024 };
enum RfContractCoverage { RF_CONTRACT_LEGACY_ONLY=0, RF_CONTRACT_EXPLAINED=1 };
enum RfContractFamily { RF_CONTRACT_OTHER=0, RF_CONTRACT_EVENT_ROUTE=1, RF_CONTRACT_BULLET_LIST=2, RF_CONTRACT_NPC_LIST=3 };
enum RfContractFormat { RF_CONTRACT_LEGACY_FORMAT=0, RF_CONTRACT_SELF_SIZED=1, RF_CONTRACT_COUNTED_FIXED=2, RF_CONTRACT_NPC_VARIABLE=3 };
enum RfContractScope { RF_CONTRACT_SCOPE_UNSPECIFIED=0, RF_CONTRACT_WORLD_EVENT=1, RF_CONTRACT_PROJECTILES=2, RF_CONTRACT_NPC_TARGETS=3 };
enum RfContractMissingPolicy { RF_CONTRACT_KEEP_LEGACY=0, RF_CONTRACT_REPORT_UNCOVERED=1,
    RF_CONTRACT_NO_FACTS_REQUIRED=2 };
enum RfContractStateEffect { RF_CONTRACT_STATE_EFFECT_UNSPECIFIED=0,
    RF_CONTRACT_NO_STATE_EFFECT=1, RF_CONTRACT_MAY_MARK_DENIED_BULLET=2 };
enum RfContractCheck { RF_CONTRACT_CHECK_INPUT=1, RF_CONTRACT_CHECK_LENGTH=2, RF_CONTRACT_CHECK_FORMAT=4,
    RF_CONTRACT_CHECK_VALUES=8, RF_CONTRACT_CHECK_FACTS=16, RF_CONTRACT_CHECK_ROLE_BRANCH=32, RF_CONTRACT_CHECK_TARGETS=64 };
enum RfContractFlags { RF_CONTRACT_EXISTING_POLICY=1, RF_CONTRACT_REQUIRE_ANY=2,
    RF_CONTRACT_PEER_FLAG_CHANGED=4, RF_CONTRACT_TRAILING_BYTES=8 };
enum RfContractReason { RF_CONTRACT_REASON_NONE=0, RF_CONTRACT_ALLOWED=1,
    RF_CONTRACT_INVALID_BUFFER=2, RF_CONTRACT_INVALID_FACTS=3, RF_CONTRACT_BAD_LENGTH=4,
    RF_CONTRACT_BAD_MARKER=5, RF_CONTRACT_BAD_DECLARED_LENGTH=6,
    RF_CONTRACT_BLOCKED_EVENT=7, RF_CONTRACT_MISSING_MAP=8, RF_CONTRACT_NON_HOST=9,
    RF_CONTRACT_INVALID_MAP=10, RF_CONTRACT_MAP_ROUTE_UNKNOWN=11, RF_CONTRACT_MAP_MODE_MISMATCH=12,
    RF_CONTRACT_BULLET_COUNT_MISMATCH=13, RF_CONTRACT_DENIED_BULLET=14,
    RF_CONTRACT_NPC_STRUCTURE_INVALID=15, RF_CONTRACT_MISSING_NPC_ROLE=16,
    RF_CONTRACT_MISSING_NPC_TARGETS=17, RF_CONTRACT_PROTECTED_NPC=18,
    RF_CONTRACT_RF_SPELL_BULLET=19, RF_CONTRACT_REASON_COUNT=20 };





typedef struct RfMessageContract {
    u32 size,version,message,revision;
    u32 coverage,family,format,scope;
    u32 min_bytes,max_bytes,potential_facts,missing_policy;
    u32 state_effects,reserved[3];
} RfMessageContract;






typedef struct RfContractDecision {
    u32 size,version,decision,reason;
    u32 checks,passed,missing_facts,flags;
    u32 available_facts,format_status,contract_revision,reserved;
} RfContractDecision;



typedef struct RfContractEvent {
    u64 sequence,timestamp_ms;
    u32 message,input_bytes,decision,reason;
    u32 checks,passed,missing_facts,flags;
    u32 available_facts,format_status,contract_revision,reserved;
} RfContractEvent;
typedef struct RfContractReadReport {
    u32 size,version,status,count;
    u64 published,consumed,lost_full,lost_busy;
    u32 pending,capacity;
    u64 next_sequence;
} RfContractReadReport;





RF_API int RfGetMessageContract(u32 message,RfMessageContract*);
RF_API int RfReadContractEvents(RfContractEvent*,u32 capacity,RfContractReadReport*);
#ifdef __cplusplus
}
#endif
