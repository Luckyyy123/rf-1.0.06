#pragma once
#include "api.h"
#ifdef __cplusplus
extern "C" {
#endif


typedef struct RfGameNotification {
    u32 tag,message,flags,reserved;
    u64 sequence,member_generation;
} RfGameNotification;
typedef struct RfGameNotificationReport {
    u32 size,version,pending,count;
    u64 published,delivered,stale,full;
} RfGameNotificationReport;

RF_API int RfGameReadNotifications(RfGameNotification*,u32 capacity,RfGameNotificationReport*);
#ifdef __cplusplus
}
#endif
