#pragma once
#include "rf/diagnostic_sampling.h"
namespace rf {
RfDiagnosticSamplingValues ReadReceiveSampling() noexcept;
RfDiagnosticSamplingValues ReadContractSampling() noexcept;
RfDiagnosticSamplingValues ReadStreamSampling() noexcept;
}
