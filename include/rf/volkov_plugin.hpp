#pragma once
#include <cstddef>
#include <cstdint>
enum RfVolkovState : std::uint32_t {
    RF_VOLKOV_COLD=0, RF_VOLKOV_STARTING=1, RF_VOLKOV_READY=2,
    RF_VOLKOV_UNSUPPORTED=3, RF_VOLKOV_ERROR=4, RF_VOLKOV_PARTIAL=5,
    RF_VOLKOV_DISABLED=6
};
struct RfVolkovReport {
    std::uint32_t size,version,state,error,code_sites,iat_slots,handlers,passthrough;
    std::uint64_t context_reads,exception_calls;
};
extern "C" __declspec(dllexport) int RfReadVolkovStatus(RfVolkovReport*);
namespace rf::volkov {

void Schedule() noexcept;
void Wait() noexcept;
bool Scheduled() noexcept;
}
#ifdef RF_VOLKOV_TESTING
#include <Windows.h>
namespace rf::volkov {
struct TestApi {
    BOOL (WINAPI*context)(HANDLE,LPCONTEXT);
    PVOID (WINAPI*add)(ULONG,PVECTORED_EXCEPTION_HANDLER);
    ULONG (WINAPI*remove)(PVOID);
};
bool InstallOwnedImageForTest(unsigned char*,std::size_t,const TestApi&) noexcept;
bool SwapOwnedSlotForTest(void**,void*,void*,bool&) noexcept;
}
#endif
