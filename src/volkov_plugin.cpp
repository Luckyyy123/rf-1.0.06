#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <bcrypt.h>
#include "rf/volkov_plugin.hpp"
#include "rf/volkov_patch_specs.hpp"
#include "rf/local_patch.h"
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <iterator>
#include <utility>

namespace {
using U32=std::uint32_t;
using GetContext=BOOL(WINAPI*)(HANDLE,LPCONTEXT);
using AddHandler=PVOID(WINAPI*)(ULONG,PVECTORED_EXCEPTION_HANDLER);
using RemoveHandler=ULONG(WINAPI*)(PVOID);
struct Api {GetContext context=nullptr;AddHandler add=nullptr;RemoveHandler remove=nullptr;} api;
std::atomic<U32> state{RF_VOLKOV_COLD},failure{0},code_count{0},iat_count{0},handler_count{0},passthrough{0};
std::atomic<std::uint64_t> context_reads{0},exception_calls{0};
std::atomic<U32> queued{0};std::atomic<HANDLE> startup_thread{nullptr};
constexpr std::size_t HandlerCapacity=128;
struct HandlerSlot {std::atomic<PVECTORED_EXCEPTION_HANDLER> callback{nullptr};std::atomic<PVOID> handle{nullptr};};
std::array<HandlerSlot,HandlerCapacity> handlers;
std::atomic<std::size_t> next_handler{0};
static_assert(sizeof(CONTEXT)==0x4d0 && offsetof(CONTEXT,Dr0)==0x48 && offsetof(CONTEXT,LastBranchToRip)==0x4b0,"Windows AMD64 context ABI");
struct DebugFields {DWORD64 dr0,dr1,dr2,dr3,dr6,dr7,to,from,exception_to,exception_from;};
DebugFields Capture(const CONTEXT& c) noexcept {
    return {c.Dr0,c.Dr1,c.Dr2,c.Dr3,c.Dr6,c.Dr7,c.LastBranchToRip,c.LastBranchFromRip,c.LastExceptionToRip,c.LastExceptionFromRip};
}
void Mask(CONTEXT& c) noexcept {
    c.Dr0=c.Dr1=c.Dr2=c.Dr3=c.Dr6=c.Dr7=0;
    c.LastBranchToRip=c.LastBranchFromRip=c.LastExceptionToRip=c.LastExceptionFromRip=0;
}
void Restore(CONTEXT& c,const DebugFields& d) noexcept {
    c.Dr0=d.dr0;c.Dr1=d.dr1;c.Dr2=d.dr2;c.Dr3=d.dr3;c.Dr6=d.dr6;c.Dr7=d.dr7;
    c.LastBranchToRip=d.to;c.LastBranchFromRip=d.from;c.LastExceptionToRip=d.exception_to;c.LastExceptionFromRip=d.exception_from;
}
LONG Handle(std::size_t index,EXCEPTION_POINTERS* e) {
    const auto callback=handlers[index].callback.load(std::memory_order_acquire);
    if(!callback || !e || !e->ContextRecord)return EXCEPTION_CONTINUE_SEARCH;
    auto* c=e->ContextRecord;const auto saved=Capture(*c);LONG result=EXCEPTION_CONTINUE_SEARCH;
    exception_calls.fetch_add(1,std::memory_order_relaxed);
    
    __try {Mask(*c);result=callback(e);}
    __finally {Restore(*c,saved);}
    return result;
}
template<std::size_t I> LONG WINAPI Handler(EXCEPTION_POINTERS* e){return Handle(I,e);}
template<std::size_t... I> constexpr auto Thunks(std::index_sequence<I...>){return std::array<PVECTORED_EXCEPTION_HANDLER,sizeof...(I)>{{&Handler<I>...}};}
constexpr auto thunks=Thunks(std::make_index_sequence<HandlerCapacity>{});
BOOL WINAPI Context(HANDLE thread,LPCONTEXT c) {
    const BOOL result=api.context(thread,c);const DWORD error=GetLastError();
    if(result){Mask(*c);context_reads.fetch_add(1,std::memory_order_relaxed);}
    SetLastError(error);return result;
}
PVOID WINAPI Add(ULONG first,PVECTORED_EXCEPTION_HANDLER callback) {
    if(!callback)return api.add(first,callback);
    auto index=next_handler.load(std::memory_order_relaxed);
    while(index<HandlerCapacity && !next_handler.compare_exchange_weak(index,index+1,std::memory_order_acq_rel)){}
    if(index>=HandlerCapacity){passthrough.fetch_add(1,std::memory_order_relaxed);return api.add(first,callback);}
    handlers[index].callback.store(callback,std::memory_order_release);
    const auto handle=api.add(first,thunks[index]);const auto error=GetLastError();
    handlers[index].handle.store(handle,std::memory_order_release);
    if(handle)handler_count.fetch_add(1,std::memory_order_relaxed);
    
    SetLastError(error);return handle;
}
ULONG WINAPI Remove(PVOID handle) {
    const auto result=api.remove(handle);const auto error=GetLastError();
    if(result)for(auto& slot:handlers){auto expected=handle;if(handle)slot.handle.compare_exchange_strong(expected,nullptr,std::memory_order_acq_rel);}
    SetLastError(error);return result;
}
bool Read(const void* address,void* out,std::size_t n) noexcept {
    SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),address,out,n,&got)&&got==n;
}
template<class T> bool At(unsigned char* base,std::size_t size,std::size_t rva,T& out) noexcept {
    return rva<=size && sizeof(out)<=size-rva && Read(base+rva,&out,sizeof(out));
}
bool Text(unsigned char* base,std::size_t size,U32 rva,char* out,std::size_t capacity) noexcept {
    if(rva>=size)return false;
    for(std::size_t i=0;i<capacity && i<size-rva;++i){if(!Read(base+rva+i,out+i,1))return false;if(!out[i])return true;}
    return false;
}
struct Slots {std::array<void* volatile*,3> at{};std::array<void*,3> before{};};
bool FindSlots(unsigned char* base,std::size_t size,const Api& methods,Slots& slots,DWORD& why) noexcept {
    why=ERROR_REVISION_MISMATCH;
    IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!At(base,size,0,dos)||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<0||!At(base,size,static_cast<std::size_t>(dos.e_lfanew),nt)||
       nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||
       nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC||nt.OptionalHeader.NumberOfRvaAndSizes<=IMAGE_DIRECTORY_ENTRY_IMPORT)return false;
    const auto directory=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if(directory.VirtualAddress>=size || directory.Size>size-directory.VirtualAddress)return false;
    constexpr const char* names[]{"GetThreadContext","AddVectoredExceptionHandler","RemoveVectoredExceptionHandler"};
    const std::array<void*,3> expected{{reinterpret_cast<void*>(methods.context),reinterpret_cast<void*>(methods.add),reinterpret_cast<void*>(methods.remove)}};
    for(std::size_t index=0;index<512 && (index+1)*sizeof(IMAGE_IMPORT_DESCRIPTOR)<=directory.Size;++index){
        IMAGE_IMPORT_DESCRIPTOR desc{};if(!At(base,size,directory.VirtualAddress+index*sizeof(desc),desc))return false;
        if(!desc.Name)break;char module[64]{};if(!Text(base,size,desc.Name,module,sizeof(module)))return false;
        if(_stricmp(module,"KERNEL32.DLL"))continue;
        if(!desc.OriginalFirstThunk)return false;
        for(std::size_t i=0;i<8192;++i){
            IMAGE_THUNK_DATA64 thunk{};if(!At(base,size,desc.OriginalFirstThunk+i*sizeof(thunk),thunk))return false;
            if(!thunk.u1.AddressOfData)break;if(IMAGE_SNAP_BY_ORDINAL64(thunk.u1.Ordinal))continue;
            if(thunk.u1.AddressOfData>MAXDWORD-2)return false;char name[64]{};
            if(!Text(base,size,static_cast<U32>(thunk.u1.AddressOfData)+2,name,sizeof(name)))return false;
            for(std::size_t n=0;n<3;++n)if(!std::strcmp(name,names[n])){
                const auto rva=static_cast<std::size_t>(desc.FirstThunk)+i*sizeof(void*);void* prior=nullptr;
                
                if(slots.at[n]||!At(base,size,rva,prior)){why=0x1308;return false;}
                if(prior!=expected[n]){why=0x1309;return false;}
                slots.at[n]=reinterpret_cast<void* volatile*>(base+rva);slots.before[n]=prior;
            }
        }
    }
    return slots.at[0]&&slots.at[1]&&slots.at[2];
}
DWORD Swap(void* volatile* at,void* before,void* after,bool& changed) noexcept {
    changed=false;DWORD protection=0;
    if(!VirtualProtect(const_cast<void**>(at),sizeof(void*),PAGE_READWRITE,&protection))return GetLastError();
    
    
    // 对齐的槽用原子交换；4 字节对齐的槽退化为比较后单次写入（安装只发生一次，不存在并发写者）。
    if(!(reinterpret_cast<std::uintptr_t>(at)&7u)){const auto prior=InterlockedCompareExchangePointer(at,after,before);changed=prior==before;}
    else{const auto prior=*at;changed=prior==before;if(changed)*at=after;}
    DWORD ignored=0;const BOOL restored=VirtualProtect(const_cast<void**>(at),sizeof(void*),protection,&ignored);
    if(!restored)return GetLastError();return changed?ERROR_SUCCESS:ERROR_REVISION_MISMATCH;
}
bool InstallImage(unsigned char* base,std::size_t size,const Api& methods) noexcept {
    if(code_count.load(std::memory_order_acquire))return state.load()==RF_VOLKOV_READY;
    state=RF_VOLKOV_STARTING;failure=0;Slots slots{};
    for(const auto& p:rf::volkov::StatusEntryGuards){std::array<unsigned char,20> bytes{};
        if(p.rva>size||p.length>size-p.rva||!Read(base+p.rva,bytes.data(),p.length)||std::memcmp(bytes.data(),p.original.data(),p.length)){
            failure=ERROR_REVISION_MISMATCH;state=RF_VOLKOV_ERROR;return false;
        }
    }
    for(const auto& p:rf::volkov::Patches){std::array<unsigned char,20> bytes{};
        if(p.rva>size||p.length>size-p.rva||!Read(base+p.rva,bytes.data(),p.length)||std::memcmp(bytes.data(),p.original.data(),p.length)){
            failure=ERROR_REVISION_MISMATCH;state=RF_VOLKOV_ERROR;return false;
        }
    }
    DWORD slot_error=ERROR_REVISION_MISMATCH;
    if(!methods.context||!methods.add||!methods.remove||!FindSlots(base,size,methods,slots,slot_error)){failure=slot_error;state=RF_VOLKOV_ERROR;return false;}
    HMODULE pinned{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&RfReadVolkovStatus),&pinned)){
        failure=GetLastError();state=RF_VOLKOV_ERROR;return false;
    }
    auto* relay=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!relay){failure=GetLastError();state=RF_VOLKOV_ERROR;return false;}
    std::array<rf::CodePatch,rf::volkov::Patches.size()> patches{};constexpr unsigned char entry_only[]{0};
    for(std::size_t i=0;i<patches.size();++i){
        const auto& p=rf::volkov::Patches[i];auto* gate=relay+i*64;gate[0]=0xff;gate[1]=0x25;
        std::memset(gate+2,0,4);const auto site=reinterpret_cast<std::uintptr_t>(base+p.rva);std::memcpy(gate+6,&site,8);
        
        patches[i]={base+p.rva,p.original.data(),p.replacement.data(),p.length,gate,entry_only,1,false};
    }
    DWORD old=0;if(!VirtualProtect(relay,4096,PAGE_EXECUTE_READ,&old)){failure=GetLastError();VirtualFree(relay,0,MEM_RELEASE);state=RF_VOLKOV_ERROR;return false;}
    FlushInstructionCache(GetCurrentProcess(),relay,4096);api=methods;
    const auto outcome=rf::ApplyLocalPatchesOutcome(patches.data(),patches.size(),true,0x564f4c4b4f56ULL);
    while(rf::LocalPatchRecoveryRequired()){(void)rf::RecoverLocalPatchTransaction();Sleep(1);}
    if(!outcome.committed){failure=outcome.result==rf::PatchResult::Conflict?ERROR_REVISION_MISMATCH:ERROR_BUSY;VirtualFree(relay,0,MEM_RELEASE);state=RF_VOLKOV_ERROR;return false;}
    code_count=static_cast<U32>(patches.size()); 
    const std::array<void*,3> hooks{{reinterpret_cast<void*>(&Context),reinterpret_cast<void*>(&Add),reinterpret_cast<void*>(&Remove)}};
    for(std::size_t i=0;i<3;++i){bool changed=false;const auto error=Swap(slots.at[i],slots.before[i],hooks[i],changed);
        if(changed)iat_count.fetch_add(1);
        if(error){failure=error;state=RF_VOLKOV_PARTIAL;return false;}
    }
    state.store(RF_VOLKOV_READY,std::memory_order_release);return true;
}
bool FileHash(const wchar_t* path) noexcept {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;bool okay=false;
    std::array<unsigned char,1024> object{};std::array<unsigned char,65536> bytes{};std::array<unsigned char,32> digest{};
    DWORD length=0,returned=0;
    if(BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
       BCryptGetProperty(algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&length),sizeof(length),&returned,0)>=0 && length<=object.size() &&
       BCryptCreateHash(algorithm,&hash,object.data(),length,nullptr,0,0)>=0){
        std::uint64_t total=0;okay=true;
        for(;;){DWORD count=0;if(!ReadFile(file,bytes.data(),static_cast<DWORD>(bytes.size()),&count,nullptr)){okay=false;break;}
            if(!count)break;total+=count;if(total>512ULL*1024*1024||BCryptHashData(hash,bytes.data(),count,0)<0){okay=false;break;}}
        if(okay)okay=BCryptFinishHash(hash,digest.data(),static_cast<ULONG>(digest.size()),0)>=0;
        constexpr char hex[]="0123456789abcdef";
        if(okay)for(std::size_t i=0;i<digest.size();++i)okay=okay && rf::volkov::GameSha256[i*2]==hex[digest[i]>>4] && rf::volkov::GameSha256[i*2+1]==hex[digest[i]&15];
    }
    if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);CloseHandle(file);return okay;
}
template<class T>T Resolve(HMODULE module,const char* name) noexcept {auto raw=GetProcAddress(module,name);T value=nullptr;static_assert(sizeof(value)==sizeof(raw));std::memcpy(&value,&raw,sizeof(value));return value;}
bool VolkovSwitchEnabled(const wchar_t* exe) noexcept {
    wchar_t ini[32768]{};
    const wchar_t* slash=std::wcsrchr(exe,L'\\');if(!slash)return true;
    if(swprintf_s(ini,std::size(ini),L"%.*s\\垃圾软件\\垃圾文件.ini",static_cast<int>(slash-exe),exe)<0)return true;
    
    return GetPrivateProfileIntW(L"MOD",L"Volkov",0,ini)!=0;
}
DWORD WINAPI Startup(void*) {
    wchar_t path[32768]{};const DWORD count=GetModuleFileNameW(nullptr,path,static_cast<DWORD>(std::size(path)));
    const auto* name=std::wcsrchr(path,L'\\');name=name?name+1:path;
    // 非游戏进程优先报 UNSUPPORTED，避免把宿主不对误报成用户关闭。
    if(!count||count>=std::size(path)||_wcsicmp(name,L"DarkSoulsIII.exe")){failure=ERROR_REVISION_MISMATCH;state=RF_VOLKOV_UNSUPPORTED;return 0;}
    if(!VolkovSwitchEnabled(path)){state=RF_VOLKOV_DISABLED;return 0;}
    auto* base=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));IMAGE_DOS_HEADER dos{};IMAGE_NT_HEADERS64 nt{};
    if(!count||count>=std::size(path)||_wcsicmp(name,L"DarkSoulsIII.exe")||!Read(base,&dos,sizeof(dos))||dos.e_magic!=IMAGE_DOS_SIGNATURE||dos.e_lfanew<0||dos.e_lfanew>0x100000||
       !Read(base+dos.e_lfanew,&nt,sizeof(nt))||nt.Signature!=IMAGE_NT_SIGNATURE||nt.FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||
       nt.FileHeader.TimeDateStamp!=rf::volkov::GameStamp||nt.OptionalHeader.SizeOfImage!=rf::volkov::GameImageSize||!FileHash(path)){
        failure=ERROR_REVISION_MISMATCH;state=RF_VOLKOV_UNSUPPORTED;return 0;
    }
    const auto kernel=GetModuleHandleW(L"kernel32.dll");
    if(!kernel){failure=ERROR_MOD_NOT_FOUND;state=RF_VOLKOV_ERROR;return 0;}
    const Api methods{Resolve<GetContext>(kernel,"GetThreadContext"),Resolve<AddHandler>(kernel,"AddVectoredExceptionHandler"),Resolve<RemoveHandler>(kernel,"RemoveVectoredExceptionHandler")};
    (void)InstallImage(base,nt.OptionalHeader.SizeOfImage,methods);return 0;
}
}
namespace rf::volkov {

void Schedule() noexcept {
    U32 expected=0;if(!queued.compare_exchange_strong(expected,1,std::memory_order_acq_rel))return;
    state=RF_VOLKOV_STARTING;HMODULE self{};
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,reinterpret_cast<LPCWSTR>(&RfReadVolkovStatus),&self)){
        failure=GetLastError();state=RF_VOLKOV_ERROR;queued.store(2,std::memory_order_release);return;
    }
    const HANDLE thread=CreateThread(nullptr,0,Startup,nullptr,0,nullptr);
    startup_thread.store(thread,std::memory_order_release);
    if(!thread){failure=GetLastError();state=RF_VOLKOV_ERROR;}
    queued.store(2,std::memory_order_release);
}
void Wait() noexcept {
    Schedule();while(queued.load(std::memory_order_acquire)==1)Sleep(0);
    const HANDLE thread=startup_thread.load(std::memory_order_acquire);
    if(thread)WaitForSingleObject(thread,INFINITE);
}
bool Scheduled() noexcept {return queued.load(std::memory_order_acquire)!=0;}
#ifdef RF_VOLKOV_TESTING
bool SwapOwnedSlotForTest(void** slot,void* before,void* after,bool& changed) noexcept {
    return Swap(reinterpret_cast<void* volatile*>(slot),before,after,changed)==ERROR_SUCCESS;
}
bool InstallOwnedImageForTest(unsigned char* base,std::size_t size,const TestApi& methods) noexcept {
    return InstallImage(base,size,{methods.context,methods.add,methods.remove});
}
#endif
}
extern "C" int RfReadVolkovStatus(RfVolkovReport* out) {
    if(!out||out->size!=sizeof(*out))return 0;
    *out={sizeof(*out),1,state.load(std::memory_order_acquire),failure.load(),code_count.load(),iat_count.load(),handler_count.load(),passthrough.load(),context_reads.load(),exception_calls.load()};return 1;
}
