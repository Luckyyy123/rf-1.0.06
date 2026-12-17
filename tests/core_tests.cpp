#include "rf/api.h"
#include <Windows.h>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

static u64 checks=0;
#define CHECK(x) do {++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static void put(u8 *p,u32 value){std::memcpy(p,&value,4);}
static u32 get(const u8 *p){u32 v;std::memcpy(&v,p,4);return v;}
static int count_module(void *p,u32,u8 *,u32){++*static_cast<u64 *>(p);return RF_ALLOW;}
static int rewrite_module(void *,u32,u8 *p,u32 n){if(n)p[0]=77;return RF_MODIFY;}
static int drop_module(void *,u32,u8 *,u32){return RF_DROP;}
static int unknown_module(void *,u32,u8 *,u32){return RF_UNCOVERED;}
static int invalid_module(void *,u32,u8 *,u32){return 88;}
struct Reentry {RfContext *context;RfPeerKey key;bool checked{};};
static int reenter(void *p,u32,u8 *,u32){
    auto *r=static_cast<Reentry *>(p);u8 packet[0xb0]{};
    r->checked=RfInspect(r->context,&r->key,0x14,packet,sizeof(packet),nullptr)==RF_ERROR &&
               RfBeginSession(r->context,1,1,2)==0 &&
               RfUnregisterModule(r->context,"reentry")==0;
    return RF_ALLOW;
}
int main(){
    CHECK(sizeof(void *)==8);
    CHECK(connection_table_size()==sizeof(ConnectionTable));
    CHECK(connection_state_size()==sizeof(ConnectionState));
    CHECK(dispatch_environment_size()==sizeof(DispatchEnvironment));
    CHECK(sizeof(DispatchEnvironment)==288);
    CHECK(native_lifecycle_context_size()==sizeof(NativeLifecycleContext));
    CHECK(fixed_experimental_size()==sizeof(FixedExperimental));
    CHECK(native_dispatch_context_size()==sizeof(NativeDispatchContext));
    CHECK(connection_inbox_size()==sizeof(ConnectionInbox));
    CHECK(frame_stream_size()==sizeof(FrameStream));
    CHECK(filtered_stream_size()==sizeof(FilteredStream));
    CHECK(native_consume_bridge_size()==sizeof(NativeConsumeBridge));
    CHECK(native_consume_cleanup_size()==sizeof(NativeConsumeCleanup));
    CHECK(native_identity_lease_size()==sizeof(NativeIdentityLease));
    CHECK(datagram_adapter_size()==sizeof(DatagramAdapter));
    CHECK(datagram_bindings_size()==sizeof(DatagramBindings));
    CHECK(local_snapshot_size()==sizeof(LocalSnapshot));
    CHECK(actor_snapshot_size()==sizeof(ActorSnapshot));
    RfContext *c=RfCreate();CHECK(c);
    RfPeerKey key{1,11,22,1};u8 packet[0x300]{};
    CHECK(!RfOpenPeer(c,&key));CHECK(!RfBeginSession(c,0,11,1));
    CHECK(RfBeginSession(c,100,11,1));CHECK(RfOpenPeer(c,&key));
    CHECK(RfOpenPeer(c,&key));CHECK(!RfBeginSession(c,100,12,1));
    CHECK(RfInspect(nullptr,&key,0x14,packet,0xb0,nullptr)==RF_ERROR);
    CHECK(RfInspect(c,&key,0x14,nullptr,1,nullptr)==RF_DROP);
    CHECK(RfInspect(c,&key,0x14,packet,0x100001,nullptr)==RF_DROP);
    CHECK(RfInspect(c,&key,0x01,packet,0,nullptr)==RF_UNCOVERED);
    u32 registered=0;for(u32 id=0;id<256;++id)registered+=static_cast<u32>(RfMessageRegistered(id));
    CHECK(registered==22);
    
    for(u32 n=0;n<0x300;++n){
        CHECK(RfInspect(c,&key,0x14,packet,n,nullptr)==(n==0xb0?RF_ALLOW:RF_DROP));
        CHECK(RfInspect(c,&key,0x27,packet,n,nullptr)==RF_DROP);
        CHECK(RfInspect(c,&key,0x24,packet,n,nullptr)==(n==12?RF_ALLOW:RF_DROP));
    }
    for(u32 effect: {0u,1u,0xc12u,0xc14u,3600u,3610u,0xffffffffu}){
        put(packet+8,effect);
        CHECK(RfInspect(c,&key,0x24,packet,12,nullptr)==
              ((effect==0xc12||effect==0xc14)?RF_DROP:RF_ALLOW));
        put(packet+4,effect);put(packet+12,3600);
        const bool rejected=effect==0xc12||effect==0xc14;
        CHECK(RfInspect(c,&key,0x3d,packet,16,nullptr)==(rejected?RF_MODIFY:RF_ALLOW));
        CHECK(get(packet+4)==(rejected?0xffffffffu:effect));
    }
    DispatchEnvironment env{};RfDefaultEnvironment(&env);
    CHECK(env.event_count==133&&env.map_event_count==623&&env.denied_bullet_count==13);
    for(u32 stride:{0xd0u,0x100u}){
        for(u32 n:{0u,1u,2u,63u,126u,127u,128u,255u}){
            for(u32 tail:{0u,1u,stride-1}){
                const u32 length=1+n*stride+tail;
                std::vector<u8> bullets(length,0);bullets[0]=static_cast<u8>(n);
                for(u32 i=0;i<n;++i)put(bullets.data()+i*stride+0xa9,1000);
                const bool valid=n<128 && length<=stride*128+1;
                const u32 message=stride==0xd0?0x3f:0x40;
                CHECK(RfInspect(c,&key,message,bullets.data(),length,nullptr)==(valid?RF_ALLOW:RF_DROP));
                if(n && n<128){
                    put(bullets.data()+0xa9,env.denied_bullets[0]);
                    CHECK(RfInspect(c,&key,message,bullets.data(),length,nullptr)==RF_DROP);
                }
            }
        }
    }
    u64 calls=0;
    CHECK(RfRegisterModule(c,"counter",count_module,&calls));
    CHECK(!RfRegisterModule(c,"counter",count_module,&calls));
    CHECK(RfInspect(c,&key,0x27,packet,0,nullptr)==RF_DROP);CHECK(calls==0);
    CHECK(RfInspect(c,&key,0x01,packet,0,nullptr)==RF_UNCOVERED);CHECK(calls==0);
    std::memset(packet,0,sizeof(packet));
    CHECK(RfRegisterModule(c,"rewrite",rewrite_module,nullptr));
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_MODIFY&&packet[0]==77);
    CHECK(RfRegisterModule(c,"drop",drop_module,nullptr));packet[0]=9;
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_DROP&&packet[0]==9);
    CHECK(RfUnregisterModule(c,"drop"));
    CHECK(RfRegisterModule(c,"unknown",unknown_module,nullptr));
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_UNCOVERED&&packet[0]==9);
    CHECK(RfUnregisterModule(c,"unknown"));
    CHECK(RfRegisterModule(c,"invalid",invalid_module,nullptr));
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_ERROR&&packet[0]==9);
    CHECK(RfUnregisterModule(c,"invalid"));CHECK(RfUnregisterModule(c,"rewrite"));
    Reentry r{c,key};CHECK(RfRegisterModule(c,"reentry",reenter,&r));
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_ALLOW&&r.checked);
    CHECK(RfUnregisterModule(c,"reentry"));CHECK(RfUnregisterModule(c,"counter"));
    
    std::atomic<u32> failures{0};std::vector<std::thread> workers;
    for(int i=0;i<4;++i)workers.emplace_back([&]{
        std::array<u8,0xb0> data{};
        for(int j=0;j<500;++j)if(RfInspect(c,&key,0x14,data.data(),0xb0,nullptr)!=RF_ALLOW)++failures;
    });
    for(auto &t:workers)t.join();CHECK(failures==0);
    RfStats stats{};CHECK(RfGetStats(c,&stats));
    CHECK(stats.inspected==stats.allowed+stats.dropped+stats.modified+stats.uncovered+stats.errors);
    CHECK(stats.allowed>=2000);
    ConnectionState state{};CHECK(RfCopyPeer(c,&key,&state));CHECK(state.active==1);
    CHECK(RfBeginSession(c,100,11,2));CHECK(!RfOpenPeer(c,&key));
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_UNCOVERED);
    CHECK(!RfBeginSession(c,100,11,1));
    key.epoch=2;CHECK(RfOpenPeer(c,&key));CHECK(RfClosePeer(c,&key));
    CHECK(RfInspect(c,&key,0x14,packet,0xb0,nullptr)==RF_UNCOVERED);
    
    SYSTEM_INFO si{};GetSystemInfo(&si);const auto page=si.dwPageSize;
    auto *memory=static_cast<u8 *>(VirtualAlloc(nullptr,page*2,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    CHECK(memory);DWORD previous{};CHECK(VirtualProtect(memory+page,page,PAGE_NOACCESS,&previous));
    u8 *last=memory+page-1;
    for(u32 h=0;h<256;++h){
        *last=static_cast<u8>(h);
        const bool allowed=(h&7)<=3 && !(h&0x40);
        CHECK(transport_receive_bounds(last,1,1)==(allowed?0u:1u));
        CHECK(transport_receive_bounds(memory+page,2,1)==1);
        CHECK(transport_receive_bounds(memory+page,0,0)==1);
    }
    CHECK(VirtualFree(memory,0,MEM_RELEASE));RfDestroy(c);
    std::printf("{\"result\":\"PASS\",\"checks\":%llu,\"concurrent_calls\":2000,\"live_game\":false}\n",checks);
    return 0;
}
