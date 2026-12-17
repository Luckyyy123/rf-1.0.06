#pragma once
#include "rf/api.h"
#ifdef __cplusplus
extern "C" {
#endif

enum RfDiagnosticSamplingChannel {
    RF_DIAGNOSTIC_RECEIVE_SAMPLED=1,
    RF_DIAGNOSTIC_CONTRACT_SAMPLED=2,
    RF_DIAGNOSTIC_STREAM_SAMPLED=4
};
typedef struct RfDiagnosticSamplingValues {
    u64 observed, omitted, normal_published, priority_published;
    u64 priority_seen, sampler_busy, journal_failed, reserved;
} RfDiagnosticSamplingValues;
typedef struct RfDiagnosticSamplingReport {
    u32 size,version,enabled_mask,reserved;
    RfDiagnosticSamplingValues receive,contract,stream;
} RfDiagnosticSamplingReport;







RF_API int RfReadDiagnosticSampling(RfDiagnosticSamplingReport*);
#ifdef __cplusplus
}
#endif
