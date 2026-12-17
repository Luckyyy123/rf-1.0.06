#include "rf/message_contracts.hpp"
#include "rf/cheat_reasons.hpp"
#include "rf/item_packet_guard.hpp"
#include "rf/npc_batch_parser.h"
#include "rf/rf_live_params.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include "static_tables.inc"

namespace rf {
namespace {
constexpr u32 BlockedRemoteAnriEvent=13705644;
constexpr RfMessageContract Legacy(u32 message) noexcept {
    return {sizeof(RfMessageContract),1,message,RF_CONTRACT_REVISION,
        RF_CONTRACT_LEGACY_ONLY,RF_CONTRACT_OTHER,RF_CONTRACT_LEGACY_FORMAT,RF_CONTRACT_SCOPE_UNSPECIFIED,
        0,RF_CONTRACT_MAX_PAYLOAD,0,RF_CONTRACT_KEEP_LEGACY,RF_CONTRACT_STATE_EFFECT_UNSPECIFIED,{0,0,0}};
}
constexpr RfMessageContract Pilot(u32 message,u32 family,u32 format,u32 scope,
    u32 minimum,u32 maximum,u32 potential,u32 effects=RF_CONTRACT_NO_STATE_EFFECT,
    u32 missing_policy=RF_CONTRACT_REPORT_UNCOVERED) noexcept {
    return {sizeof(RfMessageContract),1,message,RF_CONTRACT_REVISION,
        RF_CONTRACT_EXPLAINED,family,format,scope,minimum,maximum,potential,
        missing_policy,effects,{0,0,0}};
}
constexpr std::array<RfMessageContract,23> Contracts{{
    Legacy(1),Legacy(4),Legacy(8),Legacy(0xb),Legacy(0xc),Legacy(0xe),Legacy(0x12),Legacy(0x13),
    Legacy(0x14),Legacy(0x15),Legacy(0x18),Legacy(0x1c),Legacy(0x1f),Legacy(0x24),Legacy(0x27),
    Legacy(items::Message),
    Pilot(0x31,RF_CONTRACT_EVENT_ROUTE,RF_CONTRACT_SELF_SIZED,RF_CONTRACT_WORLD_EVENT,
        0x19,RF_CONTRACT_MAX_PAYLOAD,RF_FACT_MAP),
    Legacy(0x3d),
    Pilot(0x3f,RF_CONTRACT_BULLET_LIST,RF_CONTRACT_COUNTED_FIXED,RF_CONTRACT_PROJECTILES,
        1,1+127*0xd0,0,RF_CONTRACT_MAY_MARK_DENIED_BULLET,RF_CONTRACT_NO_FACTS_REQUIRED),
    Pilot(0x40,RF_CONTRACT_BULLET_LIST,RF_CONTRACT_COUNTED_FIXED,RF_CONTRACT_PROJECTILES,
        1,1+127*0x100,0,RF_CONTRACT_MAY_MARK_DENIED_BULLET,RF_CONTRACT_NO_FACTS_REQUIRED),
    
    
    Pilot(0x46,RF_CONTRACT_NPC_LIST,RF_CONTRACT_NPC_VARIABLE,RF_CONTRACT_NPC_TARGETS,
        5,RF_CONTRACT_MAX_PAYLOAD,RF_FACT_NPC|RF_FACT_NPC_HOST_ROLE),
    Legacy(0x48),Legacy(0x49)
}};
template<class T>T Load(const u8* bytes,u32 offset) noexcept {
    T value{};std::memcpy(&value,bytes+offset,sizeof(value));return value;
}
void Visit(RfContractDecision& trace,u32 check,bool passed) noexcept {
    trace.checks|=check;if(passed)trace.passed|=check;
}
void Finish(RfContractDecision& trace,int decision,u32 reason) noexcept {
    trace.decision=static_cast<u32>(decision);trace.reason=reason;
}

void EventContract(const u8* bytes,u32 length,const RfDefenseFacts* facts,RfContractDecision& trace) noexcept {
    Visit(trace,RF_CONTRACT_CHECK_LENGTH,length>=0x19);
    if(length<0x19){Finish(trace,RF_DROP,RF_CONTRACT_BAD_LENGTH);return;}
    Visit(trace,RF_CONTRACT_CHECK_FORMAT,false);
    if(Load<u16>(bytes,0)){Finish(trace,RF_DROP,RF_CONTRACT_BAD_MARKER);return;}
    
    if(Load<u32>(bytes,4)!=length-0x18){Finish(trace,RF_DROP,RF_CONTRACT_BAD_DECLARED_LENGTH);return;}
    trace.passed|=RF_CONTRACT_CHECK_FORMAT;
    Visit(trace,RF_CONTRACT_CHECK_VALUES,false);
    const auto id=Load<u32>(bytes,8);
    if(id==BlockedRemoteAnriEvent){Finish(trace,RF_DROP,RF_CONTRACT_BLOCKED_EVENT);return;}
    trace.passed|=RF_CONTRACT_CHECK_VALUES;
    Visit(trace,RF_CONTRACT_CHECK_FACTS,false);
    
    if(!facts || !(facts->available&RF_FACT_MAP)) {
        trace.missing_facts=RF_FACT_MAP;Finish(trace,RF_UNCOVERED,RF_CONTRACT_MISSING_MAP);return;
    }
    trace.passed|=RF_CONTRACT_CHECK_FACTS;
    Visit(trace,RF_CONTRACT_CHECK_ROLE_BRANCH,true);
    if(!facts->map.is_host){Finish(trace,RF_ALLOW,RF_CONTRACT_NON_HOST);return;}
    Visit(trace,RF_CONTRACT_CHECK_TARGETS,false);
    if(!facts->map.valid){Finish(trace,RF_DROP,RF_CONTRACT_INVALID_MAP);return;}
    for(const auto& rule:rf_map_events)if(rule.area==facts->map.area && rule.id==id) {
        const auto mode=Load<u16>(bytes,2);const auto n=Load<u32>(bytes,4);
        if((mode==1 && n==8)||(mode==2 && n==12)) {
            trace.passed|=RF_CONTRACT_CHECK_TARGETS;Finish(trace,RF_ALLOW,RF_CONTRACT_ALLOWED);
        }else Finish(trace,RF_DROP,RF_CONTRACT_MAP_MODE_MISMATCH);
        return;
    }
    Finish(trace,RF_DROP,RF_CONTRACT_MAP_ROUTE_UNKNOWN);
}

void BulletContract(ConnectionState* peer,const u8* bytes,u32 length,u32 stride, std::uintptr_t repository_slot,
    RfContractDecision& trace) noexcept {
    
    
    Visit(trace,RF_CONTRACT_CHECK_LENGTH,length>=1 && length<=stride*128+1);
    if(length<1 || length>stride*128+1){Finish(trace,RF_DROP,RF_CONTRACT_BAD_LENGTH);return;}
    Visit(trace,RF_CONTRACT_CHECK_FORMAT,false);
    const u32 count=Load<u8>(bytes,0);
    if(count>=128 || length!=1+count*stride) {
        Finish(trace,RF_DROP,RF_CONTRACT_BULLET_COUNT_MISMATCH);return;
    }
    trace.passed|=RF_CONTRACT_CHECK_FORMAT;
    Visit(trace,RF_CONTRACT_CHECK_VALUES,false);
    for(u32 i=0;i<count;++i) {
        const auto id=Load<u32>(bytes,i*stride+0xa9);
        for(const auto denied:rf_denied_bullets)if(id==denied) {
            
            if(peer && peer->active) {
                const auto before=peer->profile.flags;MarkCheating(peer->profile,RF_CHEAT_FORBIDDEN_BULLET);
                if(before!=peer->profile.flags)trace.flags|=RF_CONTRACT_PEER_FLAG_CHANGED;
            }
            Finish(trace,RF_DROP,RF_CONTRACT_DENIED_BULLET);return;
        }
        
        
    }
    if(stride==0xd0)for(u32 i=0;i<count;++i) {
        const auto* record=bytes+1+i*stride;
        const int bullet_id=Load<int>(record,0xa8);
        const int spell_id=Load<int>(record,0xa0);
        
        if(rf::LoadedMismatch(repository_slot,bullet_id,spell_id) &&
           rf::LoadedMismatch(repository_slot,bullet_id,spell_id)){
            Finish(trace,RF_DROP,RF_CONTRACT_RF_SPELL_BULLET);return;
        }
    }
    trace.passed|=RF_CONTRACT_CHECK_VALUES;Finish(trace,RF_ALLOW,RF_CONTRACT_ALLOWED);
}
void NpcContract(const u8* bytes,u32 length,const RfDefenseFacts* facts,RfContractDecision& trace) noexcept {
    Visit(trace,RF_CONTRACT_CHECK_LENGTH,length>4);
    Visit(trace,RF_CONTRACT_CHECK_FORMAT,false);
    npc::NpcBatch batch{};const auto parsed=npc::DecodeNpcBatch(bytes,length,batch);
    trace.format_status=static_cast<u32>(parsed.status);
    if(parsed.status!=npc::ParseStatus::Ok){Finish(trace,RF_DROP,RF_CONTRACT_NPC_STRUCTURE_INVALID);return;}
    trace.passed|=RF_CONTRACT_CHECK_FORMAT;
    if(parsed.trailing)trace.flags|=RF_CONTRACT_TRAILING_BYTES;
    
    
    (void)npc::InspectNpcBatchValuesDetailed(bytes,length,facts,&trace);
}
}

const RfMessageContract* FindMessageContract(u32 message) noexcept {
    for(const auto& contract:Contracts)if(contract.message==message)return &contract;
    return nullptr;
}
std::size_t MessageContractCount() noexcept {return Contracts.size();}
const RfMessageContract* MessageContractAt(std::size_t index) noexcept {
    return index<Contracts.size()?&Contracts[index]:nullptr;
}
const char* ContractReasonName(u32 reason) noexcept {
    constexpr const char* Names[]{"none","allowed","invalid_buffer","invalid_facts","bad_length",
        "bad_marker","bad_declared_length","blocked_event","missing_map","non_host","invalid_map",
        "map_route_unknown","map_mode_mismatch","bullet_count_mismatch","denied_bullet",
        "npc_structure_invalid","missing_npc_role","missing_npc_targets","protected_npc","rf_spell_bullet"};
    static_assert(sizeof(Names)/sizeof(Names[0])==RF_CONTRACT_REASON_COUNT);
    return reason<RF_CONTRACT_REASON_COUNT?Names[reason]:"unknown";
}

bool TryInspectMessageContract(ConnectionState* peer,u32 message,u8* bytes,u32 length,
    const RfDefenseFacts* facts,RfContractDecision& output,std::uintptr_t repository_slot) noexcept {
    const auto* contract=FindMessageContract(message);
    if(!contract || contract->coverage!=RF_CONTRACT_EXPLAINED)return false;
    RfContractDecision trace{};trace.size=sizeof(trace);trace.version=1;
    trace.contract_revision=RF_CONTRACT_REVISION;trace.flags=RF_CONTRACT_EXISTING_POLICY;
    trace.available_facts=facts?facts->available:0;
    Visit(trace,RF_CONTRACT_CHECK_INPUT,false);
    
    if(!DefenseFactsValid(facts))Finish(trace,RF_ERROR,RF_CONTRACT_INVALID_FACTS);
    else if(length && !bytes)Finish(trace,RF_DROP,RF_CONTRACT_INVALID_BUFFER);
    else if(length>RF_CONTRACT_MAX_PAYLOAD)Finish(trace,RF_DROP,RF_CONTRACT_BAD_LENGTH);
    else {
        trace.passed|=RF_CONTRACT_CHECK_INPUT;
        switch(contract->family) {
        case RF_CONTRACT_EVENT_ROUTE:EventContract(bytes,length,facts,trace);break;
        case RF_CONTRACT_BULLET_LIST:BulletContract(peer,bytes,length,message==0x3f?0xd0:0x100,repository_slot?repository_slot:rf::CurrentRepositorySlot(),trace);break;
        case RF_CONTRACT_NPC_LIST:NpcContract(bytes,length,facts,trace);break;
        default:return false;
        }
    }
    output=trace;return true;
}
}
