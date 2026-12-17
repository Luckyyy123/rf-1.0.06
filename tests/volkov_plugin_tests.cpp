#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include "rf/volkov_plugin.hpp"
#include "rf/volkov_patch_specs.hpp"
#include <array>
#include <cstring>
#include <cstdio>
#include <stdexcept>
namespace {
unsigned checks=0,adds=0,calls_one=0,calls_two=0;bool fail_context=false,masked=false;
std::array<PVECTORED_EXCEPTION_HANDLER,256> callbacks{};
void Check(bool value,const char* text){++checks;if(!value)throw std::runtime_error(text);}
BOOL WINAPI Get(HANDLE,LPCONTEXT c){
    if(fail_context){SetLastError(ERROR_ACCESS_DENIED);return FALSE;}
    c->Dr0=1;c->Dr1=2;c->Dr2=3;c->Dr3=4;c->Dr6=6;c->Dr7=7;c->LastBranchToRip=8;c->LastBranchFromRip=9;c->LastExceptionToRip=10;c->LastExceptionFromRip=11;
    c->Rip=123;c->EFlags=0x202;SetLastError(1234);return TRUE;
}
PVOID WINAPI Register(ULONG,PVECTORED_EXCEPTION_HANDLER p){callbacks[adds]=p;++adds;SetLastError(2345);return reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1000+adds));}
ULONG WINAPI Unregister(PVOID){SetLastError(3456);return 1;}
bool IsMasked(const CONTEXT& c){return !c.Dr0&&!c.Dr1&&!c.Dr2&&!c.Dr3&&!c.Dr6&&!c.Dr7&&!c.LastBranchToRip&&!c.LastBranchFromRip&&!c.LastExceptionToRip&&!c.LastExceptionFromRip;}
LONG WINAPI One(EXCEPTION_POINTERS* e){++calls_one;masked=IsMasked(*e->ContextRecord);e->ContextRecord->Rip+=16;e->ContextRecord->EFlags^=4;return EXCEPTION_CONTINUE_EXECUTION;}
LONG WINAPI Two(EXCEPTION_POINTERS* e){++calls_two;masked=IsMasked(*e->ContextRecord);return EXCEPTION_CONTINUE_SEARCH;}
template<class T>void Put(unsigned char* base,std::size_t offset,const T& value){std::memcpy(base+offset,&value,sizeof(value));}
template<class T>T Function(unsigned char* base,std::size_t offset){T result{};std::memcpy(&result,base+offset,sizeof(result));return result;}
void Byte(unsigned char* base,std::size_t offset,unsigned char value){DWORD old=0;Check(VirtualProtect(base+offset,1,PAGE_READWRITE,&old)!=FALSE,"fixture protection");base[offset]=value;DWORD ignored=0;Check(VirtualProtect(base+offset,1,old,&ignored)!=FALSE,"fixture protection restored");}
unsigned char* Image(){
    auto* base=static_cast<unsigned char*>(VirtualAlloc(nullptr,rf::volkov::GameImageSize,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));Check(base!=nullptr,"allocate owned fixture");
    IMAGE_DOS_HEADER dos{};dos.e_magic=IMAGE_DOS_SIGNATURE;dos.e_lfanew=0x100;Put(base,0,dos);
    IMAGE_NT_HEADERS64 nt{};nt.Signature=IMAGE_NT_SIGNATURE;nt.FileHeader.Machine=IMAGE_FILE_MACHINE_AMD64;nt.FileHeader.TimeDateStamp=rf::volkov::GameStamp;
    nt.OptionalHeader.Magic=IMAGE_NT_OPTIONAL_HDR64_MAGIC;nt.OptionalHeader.SizeOfImage=rf::volkov::GameImageSize;nt.OptionalHeader.NumberOfRvaAndSizes=16;
    nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]={0x1000,40};Put(base,0x100,nt);
    IMAGE_IMPORT_DESCRIPTOR desc{};desc.Name=0x1100;desc.OriginalFirstThunk=0x1200;desc.FirstThunk=0x1300;Put(base,0x1000,desc);std::memcpy(base+0x1100,"KERNEL32.DLL",13);
    constexpr const char* names[]{"GetThreadContext","AddVectoredExceptionHandler","RemoveVectoredExceptionHandler"};
    const std::array<void*,3> functions{{reinterpret_cast<void*>(&Get),reinterpret_cast<void*>(&Register),reinterpret_cast<void*>(&Unregister)}};
    for(std::size_t i=0;i<3;++i){IMAGE_THUNK_DATA64 thunk{};thunk.u1.AddressOfData=0x1400+i*80;Put(base,0x1200+i*8,thunk);Put(base,0x1300+i*8,functions[i]);std::memcpy(base+0x1402+i*80,names[i],std::strlen(names[i])+1);}
    for(const auto& spec:rf::volkov::Patches)std::memcpy(base+spec.rva,spec.original.data(),spec.length);
    for(const auto& spec:rf::volkov::StatusEntryGuards)std::memcpy(base+spec.rva,spec.original.data(),spec.length);
    DWORD old=0;Check(VirtualProtect(base,rf::volkov::GameImageSize,PAGE_EXECUTE_READ,&old)!=FALSE,"publish data fixture with transaction protections");
    return base;
}
}
int main(){try{
    Check(!RfReadVolkovStatus(nullptr),"reject null report");RfVolkovReport bad{};Check(!RfReadVolkovStatus(&bad),"reject bad report size");
    auto* image=Image();const rf::volkov::TestApi api{Get,Register,Unregister};const auto& first=rf::volkov::Patches.front();
    const auto& guard=rf::volkov::StatusEntryGuards.front();Byte(image,guard.rva,0xc3);
    Check(!rf::volkov::InstallOwnedImageForTest(image,rf::volkov::GameImageSize,api),"foreign RET at unmodified status entry refuses installation");
    for(const auto& p:rf::volkov::Patches)Check(!std::memcmp(image+p.rva,p.original.data(),p.length),"legacy RET failure leaves all patch sites untouched");
    Byte(image,guard.rva,guard.original.front());
    Byte(image,first.rva,0xcc);Check(!rf::volkov::InstallOwnedImageForTest(image,rf::volkov::GameImageSize,api),"foreign code refuses whole installation");
    RfVolkovReport report{};report.size=sizeof(report);Check(RfReadVolkovStatus(&report)&&!report.code_sites&&!report.iat_slots,"no partial writes on preflight failure");
    for(std::size_t i=1;i<rf::volkov::Patches.size();++i){const auto& p=rf::volkov::Patches[i];Check(!std::memcmp(image+p.rva,p.original.data(),p.length),"other patch sites untouched");}
    Check(Function<decltype(api.context)>(image,0x1300)==Get,"foreign failure leaves IAT unchanged");Byte(image,first.rva,first.original.front());
    Check(rf::volkov::InstallOwnedImageForTest(image,rf::volkov::GameImageSize,api),"install into owned image only");
    Check(RfReadVolkovStatus(&report)&&report.state==RF_VOLKOV_READY&&report.code_sites==rf::volkov::Patches.size()&&report.iat_slots==3,"complete install report");
    Check(rf::volkov::InstallOwnedImageForTest(image,rf::volkov::GameImageSize,api),"idempotent completed install");
    for(const auto& p:rf::volkov::Patches)Check(!std::memcmp(image+p.rva,p.replacement.data(),p.length),"all recovered code effects installed");
    for(const auto& p:rf::volkov::StatusEntryGuards)Check(!std::memcmp(image+p.rva,p.original.data(),p.length),"other status entries remain untouched");
    Check(image[0x1b30a90]==0xc3 && image[0x1b30a91]==0x90 && image[0x1b2fac0]==0xc3 && image[0x1b2fac1]==0x90,"exact two RET patches installed");
    for(const auto& patch:rf::volkov::Patches)Check(patch.rva!=0x229db8e && patch.rva!=0x22a7f29,"no field62 omission patch");
    const auto get=Function<decltype(api.context)>(image,0x1300);const auto add=Function<decltype(api.add)>(image,0x1308);const auto remove=Function<decltype(api.remove)>(image,0x1310);
    CONTEXT context{};Check(get(nullptr,&context)&&IsMasked(context)&&context.Rip==123&&context.EFlags==0x202&&GetLastError()==1234,"context masks only recovered fields, preserving result and last error");
    context.Dr0=99;fail_context=true;Check(!get(nullptr,&context)&&context.Dr0==99&&GetLastError()==ERROR_ACCESS_DENIED,"failed context reads are unchanged");fail_context=false;
    const auto one=add(1,One);Check(one&&GetLastError()==2345,"real VEH handle and error preserved");const auto two=add(0,Two);Check(two&&one!=two&&callbacks[0]!=callbacks[1],"distinct callbacks retain separate slots");
    Get(nullptr,&context);const auto original=context;EXCEPTION_RECORD exception{};EXCEPTION_POINTERS pointers{&exception,&context};
    Check(callbacks[0](&pointers)==EXCEPTION_CONTINUE_EXECUTION&&masked&&calls_one==1&&!calls_two,"first VEH dispatch and return preserved");
    Check(context.Dr0==original.Dr0&&context.Dr7==original.Dr7&&context.LastBranchToRip==original.LastBranchToRip&&context.LastExceptionFromRip==original.LastExceptionFromRip,"debug fields restored after game handler");
    Check(context.Rip==original.Rip+16&&context.EFlags==(original.EFlags^4u),"legitimate instruction/flag repairs survive callback");
    Check(callbacks[1](&pointers)==EXCEPTION_CONTINUE_SEARCH&&calls_two==1&&masked,"second VEH is not overwritten by first");
    Check(remove(one)==1&&GetLastError()==3456,"real removal result preserved");
    Check(callbacks[0](&pointers)==EXCEPTION_CONTINUE_EXECUTION&&calls_one==2,"already-dispatched removed handler still retains identity");
    for(unsigned i=0;i<129;++i)Check(add(0,Two)!=nullptr,"registration remains functional at capacity");
    Check(RfReadVolkovStatus(&report)&&report.handlers==128&&report.passthrough==3,"bounded overflow transparently retains native registration");
    {
        auto* page=static_cast<unsigned char*>(VirtualAlloc(nullptr,4096,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));Check(page!=nullptr,"allocate swap fixture");
        void* baseline=reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x1111));
        void* installed=reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x2222));
        void* stale_value=reinterpret_cast<void*>(static_cast<std::uintptr_t>(0x3333));
        const std::size_t offsets[2]={0x100,0x104};
        for(const std::size_t offset:offsets){
            void** slot=reinterpret_cast<void**>(page+offset);*slot=baseline;bool changed=false;
            Check(rf::volkov::SwapOwnedSlotForTest(slot,baseline,installed,changed)&&changed&&*slot==installed,"slot swap installs at any alignment");
            changed=false;Check(!rf::volkov::SwapOwnedSlotForTest(slot,stale_value,baseline,changed)&&!changed&&*slot==installed,"stale compare leaves slot untouched");
            changed=false;Check(rf::volkov::SwapOwnedSlotForTest(slot,installed,baseline,changed)&&changed&&*slot==baseline,"slot rollback restores original");
        }
        Check(VirtualFree(page,0,MEM_RELEASE)!=FALSE,"release swap fixture");
    }
    std::printf("PASS %u Volkov owned-image assertions; no game code or original DLL executed.\n",checks);
    
    return 0;
}catch(const std::exception& e){std::fprintf(stderr,"FAIL Volkov: %s\n",e.what());return 1;}}
