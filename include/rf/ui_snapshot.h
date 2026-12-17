#pragma once
#include "rf/api.h"
#ifdef __cplusplus
extern "C" {
#endif






enum {
    RF_UI_ROLE_SHIFT = 24, RF_UI_ROLE_MASK = 7u << RF_UI_ROLE_SHIFT,
    RF_UI_ROLE_HOST = 1, RF_UI_ROLE_WHITE = 2, RF_UI_ROLE_DARK = 3
};
typedef struct RfUiPlayerValue {
    u64 identity,generation,ping_ms;
    u32 slot,flags,known,level,weapon,reserved;
    u16 character_name[18];
    
    u16 steam_name[128];
} RfUiPlayerValue;
typedef struct RfUiSnapshot {
    u32 size,version,count,enabled;
    u64 epoch,revision;
    RfUiPlayerValue players[16];
} RfUiSnapshot;
RF_API int RfGameReadUiSnapshot(RfUiSnapshot*);


typedef struct RfPlayerLogSnapshot {
    u32 size,version;
    RfUiSnapshot ui;
    u64 auth_owners[16];
    u32 auth_log_reasons[16]; 
} RfPlayerLogSnapshot;
RF_API int RfGameReadPlayerLogSnapshot(RfPlayerLogSnapshot*);
#ifdef __cplusplus
}
#endif
