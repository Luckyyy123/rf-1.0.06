#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <Windows.h>
#include <dinput.h>
#include "rf/volkov_plugin.hpp"
#include <cstring>
#include <cstdio>
template<class T>T Resolve(HMODULE module,const char* name){const auto raw=GetProcAddress(module,name);T result{};std::memcpy(&result,&raw,sizeof(result));return result;}
int wmain(int argc,wchar_t** argv){
    if(argc!=2)return 1;const auto module=LoadLibraryW(argv[1]);if(!module)return 2;
    using ReadStatus=int(*)(RfVolkovReport*);const auto read=Resolve<ReadStatus>(module,"RfReadVolkovStatus");
    using Create=HRESULT(WINAPI*)(HINSTANCE,DWORD,REFIID,LPVOID*,LPUNKNOWN);const auto create=Resolve<Create>(module,"DirectInput8Create");
    if(!read||!create)return 3;
    IDirectInput8W* input=nullptr;const auto result=create(GetModuleHandleW(nullptr),DIRECTINPUT_VERSION,IID_IDirectInput8W,reinterpret_cast<void**>(&input),nullptr);
    if(FAILED(result)||!input)return 4;input->Release();
    RfVolkovReport report{};report.size=sizeof(report);
    for(unsigned i=0;i<500;++i){if(!read(&report))return 5;if(report.state!=RF_VOLKOV_STARTING)break;Sleep(10);}
    if(report.state!=RF_VOLKOV_UNSUPPORTED||report.code_sites||report.iat_slots)return 6;
    std::puts("PASS production proxy forwarding and unsupported-host Volkov gate; no game process used");return 0;
}
