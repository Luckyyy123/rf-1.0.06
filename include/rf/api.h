#pragma once
#include "core.h"
#if defined(_WIN32)
# if defined(RF_BUILD_DLL)
#  define RF_API __declspec(dllexport)
# else
#  define RF_API __declspec(dllimport)
# endif
#else
# define RF_API
#endif
#ifdef __cplusplus
extern "C" {
#endif
typedef struct RfContext RfContext;
typedef enum RfDecision {
    RF_ALLOW=0, RF_DROP=1, RF_MODIFY=2, RF_UNCOVERED=3, RF_ERROR=4
} RfDecision;
typedef struct RfPeerKey {
    u64 epoch, steam_id, transport, generation;
} RfPeerKey;




typedef int (*RfModuleFilter)(void *user, u32 message, u8 *packet, u32 length);
typedef struct RfStats {
    u64 inspected, allowed, dropped, modified, uncovered, errors;
} RfStats;
RF_API u32 RfApiVersion(void);
RF_API const char *RfBuildInfo(void);
RF_API RfContext *RfCreate(void);
RF_API void RfDestroy(RfContext *context);
RF_API int RfBeginSession(RfContext *, u64 lobby, u64 host, u64 epoch);
RF_API int RfOpenPeer(RfContext *, const RfPeerKey *);
RF_API int RfClosePeer(RfContext *, const RfPeerKey *);
RF_API void RfDefaultEnvironment(DispatchEnvironment *);
RF_API int RfMessageRegistered(u32 message);





RF_API int RfInspect(RfContext *, const RfPeerKey *, u32 message,
                     u8 *packet, u32 length, const DispatchEnvironment *);
RF_API int RfCopyPeer(RfContext *, const RfPeerKey *, ConnectionState *);
RF_API int RfRegisterModule(RfContext *, const char *name, RfModuleFilter, void *user);
RF_API int RfUnregisterModule(RfContext *, const char *name);
RF_API int RfGetStats(RfContext *, RfStats *);
#ifdef __cplusplus
}
#endif
