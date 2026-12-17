#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include "rf/defense_kernel.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <stdexcept>

namespace {
unsigned checks=0, calls=0;
[[noreturn]] void Fail(const char* expression) {
    std::fprintf(stderr,"FAIL defense_kernel_abi: %s\n",expression);ExitProcess(1);
}
#define CHECK(x) do {++checks;if(!(x))Fail(#x);}while(0)
template<class T> T Load(HMODULE dll,const char* name) {
    const auto address=GetProcAddress(dll,name);CHECK(address);
    T function{};static_assert(sizeof(function)==sizeof(address),"Windows x64");
    std::memcpy(&function,&address,sizeof(function));return function;
}
template<class T,std::size_t N> void Put(std::array<u8,N>& bytes,std::size_t offset,T value) {
    CHECK(offset<=N && sizeof(value)<=N-offset);std::memcpy(bytes.data()+offset,&value,sizeof(value));
}
int mode=RF_ALLOW;
int Module(void*,u32,u8* bytes,u32 length) {
    ++calls;if(length)bytes[0]=0x5a;
    if(mode==99)throw std::runtime_error("owned test callback");
    return mode;
}
}
int wmain(int argc,wchar_t** argv) {
    CHECK(argc==2 && argv[1][0] && argv[1][1]==L':');
    const auto dll=LoadLibraryExW(argv[1],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(dll);
    const auto create=Load<decltype(&RfCreate)>(dll,"RfCreate");
    const auto destroy=Load<decltype(&RfDestroy)>(dll,"RfDestroy");
    const auto begin=Load<decltype(&RfBeginSession)>(dll,"RfBeginSession");
    const auto open=Load<decltype(&RfOpenPeer)>(dll,"RfOpenPeer");
    const auto close=Load<decltype(&RfClosePeer)>(dll,"RfClosePeer");
    const auto inspect=Load<decltype(&RfInspectDefense)>(dll,"RfInspectDefense");
    const auto copy=Load<decltype(&RfCopyPeer)>(dll,"RfCopyPeer");
    const auto add=Load<decltype(&RfRegisterModule)>(dll,"RfRegisterModule");
    const auto remove=Load<decltype(&RfUnregisterModule)>(dll,"RfUnregisterModule");
    const auto stats=Load<decltype(&RfGetStats)>(dll,"RfGetStats");
    auto* context=create();CHECK(context);
    CHECK(begin(context,11,22,1)==1);
    RfPeerKey key{1,33,44,1};CHECK(open(context,&key)==1);
    RfDefenseFacts facts{};facts.size=sizeof(facts);facts.version=1;
    for(u32 reported:{1u,2u}) {
        auto* stats_context=create();CHECK(stats_context && begin(stats_context,11,22,1)==1);
        RfPeerKey stats_key{1,77,88,1};CHECK(open(stats_context,&stats_key)==1);
        std::array<u8,0x1a4> stats_bytes{};
        for(u32 at:{0x2cu,0x30u,0x34u,0x38u,0x3cu,0x40u,0x44u,0x48u,0x50u})Put<u32>(stats_bytes,at,10);
        Put<u32>(stats_bytes,0x4c,0xffffffffu);Put<u32>(stats_bytes,0x54,reported);Put<u16>(stats_bytes,0x5c,'A');
        CHECK(inspect(stats_context,&stats_key,8,stats_bytes.data(),static_cast<u32>(stats_bytes.size()),nullptr)==RF_MODIFY);
        ConnectionState stats_peer{};CHECK(copy(stats_context,&stats_key,&stats_peer)==1);
        CHECK(((stats_peer.profile.flags&0x100000)!=0)==(reported!=1));destroy(stats_context);
    }
    {
        
        auto grab=facts;grab.available=RF_FACT_GRAB;grab.grab.valid=1;
        grab.grab.online_id=7;grab.grab.local_sid=0xd002;
        std::array<u8,0x30> frame{};Put<u16>(frame,0x20,0xd007);Put<u16>(frame,0x22,0xd002);
        CHECK(inspect(context,&key,0x12,frame.data(),static_cast<u32>(frame.size()),&grab)==RF_ALLOW);
        Put<u32>(frame,0,0x7fc00001);const auto bad=frame;
        CHECK(inspect(context,&key,0x12,frame.data(),static_cast<u32>(frame.size()),&grab)==RF_DROP && frame==bad);
        Put<float>(frame,0,3.0f);
        CHECK(inspect(context,&key,0x12,frame.data(),static_cast<u32>(frame.size()),&grab)==RF_ALLOW);
        Put<float>(frame,16,3.0f);
        CHECK(inspect(context,&key,0x12,frame.data(),0x30,&grab)==RF_ALLOW);
        Put<float>(frame,20,0.25f);
        CHECK(inspect(context,&key,0x12,frame.data(),0x30,&grab)==RF_DROP);
        Put<float>(frame,16,0.0f);Put<float>(frame,20,0.0f);
        grab.grab.peer_position[1]=3.01f;
        CHECK(inspect(context,&key,0x12,frame.data(),0x30,&grab)==RF_DROP);
    }
    std::array<u8,0x78> action{};Put<u16>(action,4,0xd003);Put<u32>(action,0x10,2);
    const auto original=action;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),nullptr)==RF_MODIFY);
    auto sanitized=original;Put<u32>(sanitized,0x10,1);CHECK(action==sanitized);
    action=original;
    facts.available=RF_FACT_LOCAL_ACTOR;facts.local_valid=1;facts.local_sid=0xd002;
    const auto facts_before=facts;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_MODIFY);
    CHECK(action[0x10]==1 && std::memcmp(&facts,&facts_before,sizeof(facts))==0);
    action=original;facts.local_sid=0xd003;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_DROP);
    CHECK(action==original);
    facts.local_sid=0xd002;facts.local_valid=0;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_DROP);
    CHECK(action==original);
    facts.local_valid=1;
    for(u32 invalid:{0u,static_cast<u32>(sizeof(facts)-1),static_cast<u32>(sizeof(facts)+1)}) {
        facts.size=invalid;
        CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_ERROR);
        CHECK(action==original);
    }
    facts.size=sizeof(facts);facts.version=2;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_ERROR);
    facts.version=1;facts.available|=0x80000000;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_ERROR);
    facts.available=RF_FACT_LOCAL_ACTOR;
    CHECK(add(context,"transaction",Module,nullptr)==1);
    for(int decision:std::array<int,3>{RF_DROP,RF_UNCOVERED,99}) {
        mode=decision;action=original;const auto before=calls;
        CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==(decision==99?RF_ERROR:decision));
        CHECK(action==original && calls==before+1);
    }
    mode=RF_ALLOW;action=original;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_MODIFY);
    CHECK(action[0]==0x5a && action[0x10]==1);
    const auto calls_before=calls;
    facts.available=0;action=original;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_MODIFY);
    CHECK(calls==calls_before+1 && action[0]==0x5a && action[0x10]==1);
    action=original;
    facts.available=RF_FACT_LOCAL_ACTOR;facts.local_sid=0xd003;
    CHECK(inspect(context,&key,0x1c,action.data(),static_cast<u32>(action.size()),&facts)==RF_DROP);
    CHECK(calls==calls_before+1 && action==original);
    CHECK(remove(context,"transaction")==1);

    
    
    std::array<u8,4> role{};Put<u32>(role,0,5);
    CHECK(inspect(context,&key,0xb,role.data(),4,nullptr)==RF_ALLOW);
    ConnectionState peer{};CHECK(copy(context,&key,&peer)==1 && peer.character_type==5 && (peer.profile.flags&0x40));
    CHECK(begin(context,11,22,1)==1 && copy(context,&key,&peer)==1 && peer.character_type==5);
    Put<u32>(role,0,6);
    CHECK(inspect(context,&key,0xb,role.data(),4,nullptr)==RF_DROP);
    CHECK(copy(context,&key,&peer)==1 && (peer.profile.flags&0x100000) && peer.character_type==5);
    CHECK(close(context,&key)==1);
    CHECK(inspect(context,&key,0xb,role.data(),4,nullptr)==RF_UNCOVERED);
    key.generation=2;CHECK(open(context,&key)==1);
    CHECK(copy(context,&key,&peer)==1 && !(peer.profile.flags&0x40));
    CHECK(inspect(context,&key,0xb,role.data(),4,nullptr)==RF_ALLOW);
    const auto old_key=key;
    CHECK(begin(context,12,22,2)==1);
    CHECK(inspect(context,&old_key,0xb,role.data(),4,nullptr)==RF_UNCOVERED);
    CHECK(begin(context,11,22,1)==0);
    key.epoch=2;CHECK(open(context,&key)==1);
    CHECK(copy(context,&key,&peer)==1 && !(peer.profile.flags&0x100000));
    RfStats counts{};CHECK(stats(context,&counts)==1);
    CHECK(counts.allowed && counts.dropped && counts.modified && counts.uncovered && counts.errors);
    CHECK(counts.inspected==counts.allowed+counts.dropped+counts.modified+counts.uncovered+counts.errors);
    destroy(context);CHECK(FreeLibrary(dll));
    std::printf("{\"suite\":\"defense_kernel_production_abi\",\"result\":\"PASS\",\"checks\":%u,\"production_dll_loaded\":true,\"game_accessed\":false,\"live_validated\":false}\n",checks);
}
