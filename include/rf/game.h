#pragma once
#include "api.h"
#ifdef __cplusplus
extern "C" {
#endif
enum RfGameState { RF_GAME_COLD=0, RF_GAME_PREPARED=1, RF_GAME_INSTALLED=2,
    RF_GAME_STOPPED=3, RF_GAME_CONFLICT=4, RF_GAME_RECOVERY=5, RF_GAME_ERROR=6 };
typedef struct RfGameReport {
    u32 size,version,state,enabled,hook_count,failed_rva,system_error,live_validated;
    u64 game_base,seen,dropped,modified,unavailable,ingress_seen,ingress_dropped;
} RfGameReport;



typedef struct RfGameExecutionReport {
    u32 size,version,state,enabled,hook_count,supplement_active;
    u32 native_crypto_bound,native_members_bound,native_facts_bound,reserved;
    u64 raw_entries,raw_deliveries,raw_boundary_drops,owned_policy_calls;
    u64 consume_entries,ingress_entries,core_seen,core_dropped,core_modified,ingress_dropped;
    u64 drain_entries,drain_reads,yield_entries,yield_budget_exits,copy_active,copy_skipped;
} RfGameExecutionReport;
RF_API int RfGameReadExecution(RfGameExecutionReport *);


typedef struct RfGameCryptoReport {
    u32 size,version,installed,enabled;
    u64 entries,original_calls,native_failures,checked,dropped,modified,uncovered,stale;
} RfGameCryptoReport;
RF_API int RfGameReadCrypto(RfGameCryptoReport *);

typedef struct RfGameRawCryptoReport {
    u32 size,version,configured,installed;
    u64 attempts,source_unavailable,decode_unavailable,decoded,uncovered,dropped,reencoded,stale;
} RfGameRawCryptoReport;
RF_API int RfGameReadRawCrypto(RfGameRawCryptoReport *);


typedef struct RfGameEquipmentReport {
    u32 size,version,installed,reserved;
    u64 checks,ring_slot_updates,glitch_marks,timestamp_updates,anomaly_marks,team_rewrites;
} RfGameEquipmentReport;
RF_API int RfGameReadEquipment(RfGameEquipmentReport *);

typedef struct RfGameProtocolReplyReport {
    u32 size,version,bound,enabled;
    u64 requested,native_true,native_false,unavailable,stale,faulted;
} RfGameProtocolReplyReport;
RF_API int RfGameReadProtocolReplies(RfGameProtocolReplyReport *);



typedef struct RfGameGlobalBlockListReport {
    u32 size,version,state,error;
    u64 entries,bytes,revision;
} RfGameGlobalBlockListReport;
RF_API int RfGameReadGlobalBlockList(RfGameGlobalBlockListReport *);


typedef struct RfGameAuthReport {u32 size,version,state,error;u64 callbacks,applied,ignored;} RfGameAuthReport;
RF_API int RfGameReadAuth(RfGameAuthReport *);


typedef struct RfGameLobbyReport {u32 size,version,state,error;u64 callbacks,seeded,ignored;} RfGameLobbyReport;
RF_API int RfGameReadLobby(RfGameLobbyReport *);


typedef struct RfGameLobbyChangesReport {u32 size,version,state,error;u64 callbacks,joined,removed,ignored;} RfGameLobbyChangesReport;
RF_API int RfGameReadLobbyChanges(RfGameLobbyChangesReport *);

typedef struct RfGameSessionReport {u32 size,version,active,reserved;u64 entered;} RfGameSessionReport;
RF_API int RfGameReadSession(RfGameSessionReport *);



typedef struct RfGameKickReport {
    u32 size,version,selected,attempted,native_true,native_false,stale,unavailable,faulted,local_disconnect;
} RfGameKickReport;
RF_API int RfGameKickFlagged(RfGameKickReport*);






typedef struct RfGameMemberObservationReport {
    u32 size,version,policy_bound,active,pending,reserved;
    u64 epoch,additions,removals,clears,matched,unavailable,stale,full,missed;
} RfGameMemberObservationReport;
RF_API int RfGameReadMemberObservations(RfGameMemberObservationReport *);

RF_API int RfGameReadSelectedRawMembers(RfGameMemberObservationReport *);







RF_API int RfGameProbe(RfGameReport *);
RF_API int RfGameInstall(void);


RF_API int RfGameConfigurePolicy(u32 flags);
RF_API int RfGameStop(void);

RF_API void RfGamePollSupplement(void);


RF_API RfContext *RfGameExtensions(void);
RF_API int RfApplyExtensions(RfContext *,u32,u8 *,u32);
#ifdef RF_GAME_TESTING

int RfGameTestUseImage(void *base);
u32 RfGameTestConsume(void *,void *,u32,u8 *,u32);
void RfGameTestOriginal(NativeConsumeOriginal);
#endif
#ifdef __cplusplus
}
#endif
