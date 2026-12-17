#pragma once
#include "rf/ui_snapshot.h"
#ifdef __cplusplus
extern "C" {
#endif

enum RfCheatReason {
    RF_CHEAT_ATTRIBUTE_RANGE=0, RF_CHEAT_LEVEL_MISMATCH=1,
    RF_CHEAT_EMPTY_NAME=2, RF_CHEAT_UNSAFE_NAME=3,
    RF_CHEAT_INVALID_ONLINE_ID=4, RF_CHEAT_ILLEGAL_ROLE=5,
    RF_CHEAT_ROLE_CHANGE=6, RF_CHEAT_DRAGON_ARMOUR=7,
    RF_CHEAT_WEAPON_UPGRADE=8, RF_CHEAT_FORBIDDEN_EVENT=9,
    RF_CHEAT_EVENT_HOST_ONLY=10, RF_CHEAT_EVENT_PERMISSION=11,
    RF_CHEAT_DUPLICATE_DEATH=12, RF_CHEAT_EVENT_NETWORK_ID=13,
    RF_CHEAT_PLAYER_DAMAGE_CHANNEL=14, RF_CHEAT_PROTECTED_NPC=15,
    RF_CHEAT_FORBIDDEN_BULLET=16, RF_CHEAT_UNKNOWN=17,
    RF_CHEAT_SPELL_WEAPON=18, RF_CHEAT_BOW_WEAPON=19, RF_CHEAT_SKILL_WEAPON=20,
    RF_CHEAT_REASON_COUNT=21
};
enum RfCheatReasonSource { RF_CHEAT_SOURCE_RAW=1, RF_CHEAT_SOURCE_CONSUME=2 };
typedef struct RfCheatReasonValue {
    u64 identity,generation,reasons;
    u32 source,flags;
} RfCheatReasonValue;


typedef struct RfCheatReasonSnapshot {
    u32 size,version;
    RfPlayerLogSnapshot players;
    u32 reason_count,reserved;
    RfCheatReasonValue reasons[32];
} RfCheatReasonSnapshot;
RF_API int RfGameReadCheatReasons(RfCheatReasonSnapshot*);
#ifdef __cplusplus
}
#endif
