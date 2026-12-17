
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include "rf/receive_events.h"
#include "rf/game.h"
#include "rf/defense_kernel.h"
#include "rf/diagnostic_sampling.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <cwchar>

static_assert(sizeof(RfReceiveEvent)==64 && sizeof(RfReceiveReadReport)==64,"Windows x64 ABI 1");
namespace {
unsigned checks=0;
[[noreturn]] void Fail(const char* label) { std::fprintf(stderr,"FAIL receive_event_abi: %s\n",label); ExitProcess(1); }
#define CHECK(x) do { ++checks; if(!(x)) Fail(#x); } while(0)
template<class T> T Export(HMODULE dll,const char* name) {
    const auto address=GetProcAddress(dll,name); CHECK(address!=nullptr);
    T function{}; static_assert(sizeof(function)==sizeof(address),"x64 function pointer");
    std::memcpy(&function,&address,sizeof(function)); return function;
}
int decision=RF_ALLOW;
int Module(void*,u32,u8* packet,u32 length) { if(length)packet[0]=0x5A; return decision; }
}
int wmain(int argc,wchar_t** argv) {
    CHECK(argc==2 && std::wcslen(argv[1])>3 && argv[1][1]==L':');
    HMODULE dll=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(dll!=nullptr);
    const auto read=Export<decltype(&RfReadReceiveEvents)>(dll,"RfReadReceiveEvents");
    const auto read_sampling=Export<decltype(&RfReadDiagnosticSampling)>(dll,"RfReadDiagnosticSampling");
    const auto sampling=[&]() {
        RfDiagnosticSamplingReport value{};value.size=sizeof(value);value.version=1;
        CHECK(read_sampling(&value)==1 && value.size==sizeof(value) && value.version==1 && !value.reserved);
        CHECK((value.enabled_mask&RF_DIAGNOSTIC_RECEIVE_SAMPLED)!=0 && !value.receive.reserved);
        return value.receive;
    };
    const auto create=Export<decltype(&RfCreate)>(dll,"RfCreate");
    const auto destroy=Export<decltype(&RfDestroy)>(dll,"RfDestroy");
    const auto begin=Export<decltype(&RfBeginSession)>(dll,"RfBeginSession");
    const auto open=Export<decltype(&RfOpenPeer)>(dll,"RfOpenPeer");
    const auto inspect=Export<decltype(&RfInspect)>(dll,"RfInspect");
    const auto rewritten=Export<decltype(&RfInspectDefense)>(dll,"RfInspectDefense");
    const auto apply=Export<decltype(&RfApplyExtensions)>(dll,"RfApplyExtensions");
    const auto add=Export<decltype(&RfRegisterModule)>(dll,"RfRegisterModule");
    const auto remove=Export<decltype(&RfUnregisterModule)>(dll,"RfUnregisterModule");
    auto* context=create(); CHECK(context!=nullptr);
    CHECK(begin(context,11,22,1)==1);
    const RfPeerKey key{1,33,44,1}; CHECK(open(context,&key)==1);
    std::array<RfReceiveEvent,8> events{};
    RfReceiveReadReport report{};report.size=sizeof(report);report.version=1;
    CHECK(read(events.data(),8,&report)==1 && report.status==RF_RECEIVE_READ_OK && !report.count);
    for(u32 bad:{0u,63u,65u}) {
        report.size=bad; const auto before=report;
        CHECK(read(events.data(),8,&report)==0 && std::memcmp(&report,&before,sizeof(report))==0);
    }
    report.size=sizeof(report);report.version=2; const auto bad_version=report;
    CHECK(read(events.data(),8,&report)==0 && std::memcmp(&report,&bad_version,sizeof(report))==0);
    report.version=1;
    CHECK(read(nullptr,1,&report)==0 && read(events.data(),257,&report)==0 && read(events.data(),1,nullptr)==0);
    CHECK(read(reinterpret_cast<RfReceiveEvent*>(&report),1,&report)==0);
    const auto sampling_start=sampling();
    std::array<u8,0xB0> packet{};
    const std::array<int,4> expected{RF_ALLOW,RF_DROP,RF_DROP,RF_UNCOVERED};
    CHECK(inspect(context,&key,0x14,packet.data(),static_cast<u32>(packet.size()),nullptr)==RF_ALLOW);
    CHECK(inspect(context,&key,0x14,packet.data(),1,nullptr)==RF_DROP);
    CHECK(inspect(context,&key,0x27,packet.data(),1,nullptr)==RF_DROP);
    CHECK(inspect(context,nullptr,0x14,packet.data(),1,nullptr)==RF_UNCOVERED);
    CHECK(read(nullptr,0,&report)==1 && !report.count && report.pending==4 && report.consumed==0);
    CHECK(read(events.data(),8,&report)==1 && report.count==4 && report.pending==0);
    for(u32 i=0;i<4;++i) {
        CHECK(events[i].sequence==i+1 && events[i].stage==RF_RECEIVE_INSPECT);
        CHECK(events[i].decision==static_cast<u32>(expected[i]) && events[i].flags==7);
        CHECK(events[i].session_epoch==1 && events[i].thread_id==GetCurrentThreadId());
    }
    CHECK(events[0].output_bytes==packet.size() && !events[1].output_bytes && !events[3].output_bytes);
    CHECK(add(context,"journal-abi",Module,nullptr)==1);
    for(int value:std::array<int,4>{RF_MODIFY,RF_DROP,RF_UNCOVERED,99}) {
        packet.fill(0);decision=value;
        const auto result=apply(context,0x14,packet.data(),1);
        CHECK(result==(value==99?RF_ERROR:value));
        CHECK(packet[0]==(value==RF_MODIFY?0x5A:0));
        CHECK(read(events.data(),8,&report)==1 && report.count==1);
        CHECK(events[0].stage==RF_RECEIVE_EXTENSIONS && events[0].decision==static_cast<u32>(result));
        CHECK(events[0].input_bytes==1 && events[0].flags==7 && !events[0].session_epoch);
    }
    decision=RF_MODIFY;packet.fill(0);
    CHECK(inspect(context,&key,0x14,packet.data(),static_cast<u32>(packet.size()),nullptr)==RF_MODIFY);
    CHECK(read(events.data(),8,&report)==1 && report.count==1 && events[0].decision==RF_MODIFY);
    CHECK(packet[0]==0x5A);
    CHECK(remove(context,"journal-abi")==1);
    packet.fill(0);
    const auto batch_before=sampling();
    CHECK(rewritten(context,&key,0x14,packet.data(),static_cast<u32>(packet.size()),nullptr)==RF_ALLOW);
    CHECK(rewritten(context,&key,0x18,packet.data(),1,nullptr)==RF_DROP);
    RfDefenseFacts facts{};facts.size=sizeof(facts);facts.version=1;facts.reserved=1;
    CHECK(rewritten(context,&key,0x14,packet.data(),static_cast<u32>(packet.size()),&facts)==RF_ERROR);
    CHECK(rewritten(context,&key,1,packet.data(),1,nullptr)==RF_DROP);
    CHECK(rewritten(context,&key,1,packet.data(),10,nullptr)==RF_ALLOW);
    CHECK(read(events.data(),8,&report)==1 && report.count<=5 && !report.pending);
    const auto batch_after=sampling();
    CHECK(batch_after.observed==batch_before.observed+5 && batch_after.sampler_busy==batch_before.sampler_busy &&
        batch_after.journal_failed==batch_before.journal_failed);
    CHECK(batch_after.priority_seen==batch_before.priority_seen+3 && batch_after.priority_published==batch_before.priority_published+3);
    const std::array<u32,5> batch_decisions{RF_ALLOW,RF_DROP,RF_ERROR,RF_DROP,RF_ALLOW};
    const std::array<u32,5> batch_messages{0x14,0x18,0x14,1,1};
    const std::array<u32,5> batch_input{static_cast<u32>(packet.size()),1,static_cast<u32>(packet.size()),1,10};
    const std::array<u32,5> batch_output{static_cast<u32>(packet.size()),0,0,0,10};
    u32 retained=0,omitted=0,normal_retained=0;
    for(u32 index=0;index<5;++index) {
        const bool present=retained<report.count && events[retained].decision==batch_decisions[index] &&
            events[retained].message==batch_messages[index] && events[retained].input_bytes==batch_input[index];
        if(!present) {
            CHECK(batch_decisions[index]==RF_ALLOW);++omitted;continue;
        }
        const auto& event=events[retained++];
        CHECK(event.stage==RF_RECEIVE_INSPECT && event.output_bytes==batch_output[index] && event.flags==7);
        CHECK(event.session_epoch==1 && event.thread_id==GetCurrentThreadId());
        if(event.decision==RF_ALLOW)++normal_retained;
    }
    CHECK(retained==report.count && omitted+report.count==5);
    CHECK(batch_after.omitted==batch_before.omitted+omitted &&
        batch_after.normal_published==batch_before.normal_published+normal_retained);
    decision=RF_DROP;CHECK(add(context,"new-core-drop",Module,nullptr)==1);
    std::array<u8,0x1a4> profile{};
    CHECK(rewritten(context,&key,8,profile.data(),static_cast<u32>(profile.size()),nullptr)==RF_DROP);
    for(const auto byte:profile)CHECK(byte==0);
    CHECK(read(events.data(),8,&report)==1 && report.count==1 && events[0].decision==RF_DROP);
    destroy(context);
    CHECK(read(nullptr,0,&report)==1 && report.published==report.consumed && !report.pending && !report.lost_full && !report.lost_busy);
    const auto sampling_end=sampling();
    CHECK(sampling_end.observed==sampling_start.observed+15 &&
        sampling_end.sampler_busy==sampling_start.sampler_busy && sampling_end.journal_failed==sampling_start.journal_failed);
    CHECK(sampling_end.priority_seen==sampling_start.priority_seen+10 && sampling_end.priority_published==sampling_start.priority_published+10);
    CHECK(report.published==sampling_end.normal_published+sampling_end.priority_published &&
        sampling_end.observed==sampling_end.omitted+sampling_end.normal_published+sampling_end.priority_published);
    std::printf("{\"suite\":\"receive_event_production_abi\",\"result\":\"PASS\",\"checks\":%u,\"production_dll_loaded\":true,\"game_accessed\":false}\n",checks);
}
