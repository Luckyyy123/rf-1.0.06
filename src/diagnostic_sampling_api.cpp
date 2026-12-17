#define RF_BUILD_DLL
#include "rf/diagnostic_sampling.hpp"

static_assert(sizeof(RfDiagnosticSamplingValues)==64,"Sampling counters ABI 1");
static_assert(sizeof(RfDiagnosticSamplingReport)==208,"Sampling report ABI 1");


int RfReadDiagnosticSampling(RfDiagnosticSamplingReport* output) {
    if(!output || output->size!=sizeof(*output) || output->version!=1)return 0;
    RfDiagnosticSamplingReport value{};value.size=sizeof(value);value.version=1;
    value.enabled_mask=RF_DIAGNOSTIC_RECEIVE_SAMPLED|RF_DIAGNOSTIC_CONTRACT_SAMPLED|RF_DIAGNOSTIC_STREAM_SAMPLED;
    value.receive=rf::ReadReceiveSampling();
    value.contract=rf::ReadContractSampling();
    value.stream=rf::ReadStreamSampling();
    *output=value;return 1;
}
