#include <cstring>
// Fast boot for the explicit standalone Bot profile. No platform, UI input or save APIs.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "paths.hpp"
#include <cstdint>
#include <cstdio>
#include <cstddef>
struct lua_State;
namespace {
const auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
bool available(uintptr_t p,size_t len){
    MEMORY_BASIC_INFORMATION v{};
    return p>=65536 && p+len>p && VirtualQuery(reinterpret_cast<const void*>(p),&v,sizeof v) &&
           v.State==MEM_COMMIT && !(v.Protect&(PAGE_GUARD|PAGE_NOACCESS)) &&
           (v.Protect&(PAGE_READONLY|PAGE_READWRITE|PAGE_WRITECOPY)) &&
           p+len<=reinterpret_cast<uintptr_t>(v.BaseAddress)+v.RegionSize;
}
uintptr_t address(uintptr_t p){return *reinterpret_cast<const uintptr_t*>(p);}
unsigned number(uintptr_t p){return *reinterpret_cast<const unsigned*>(p);}
#include "save-queue.hpp"

unsigned flag(uintptr_t p){return *reinterpret_cast<const unsigned char*>(p);}
static bool booted{};
static unsigned begin(FILE* f,uintptr_t gi,uintptr_t world,uintptr_t mode,uintptr_t type,uintptr_t info,uintptr_t screen){
    if(booted||!available(world,0x148)||address(world+0xf0)!=mode||address(world+0x140)!=gi||
       !available(gi,0x600)||!type||address(gi+0x10)!=type||!info||address(gi+0x4c0)!=info||
       !available(mode,0xaa0)||address(mode)!=base+0x266fae0||address(mode+0x450)!=gi)return 1;
    const auto manager=address(base+0x3a5f378);
    if(!available(manager,0x870)||address(manager)!=base+0x263fbc8||address(manager+0x3a0)||
       flag(manager+0x1e0)||address(manager+0x80)!=mode||number(manager+0x388)||
       address(mode+0xa90)!=manager)return 2;
    const auto room=address(manager+0x68);
    if(!available(room,0x16c8)||address(room)!=base+0x3051e78||address(mode+0xa98)!=room||
       number(room+0x20)!=1||number(room+0x34)||address(room+0x28)||address(room+0x40)||
       number(room+0x1580)||address(room+0x16c0)||address(room+0x15b8))return 3;
    if(!available(screen,0x508)||address(screen)!=base+0x27ea828||
       address(address(screen)+132*8)!=base+0x65e2d0||address(address(screen)+138*8)!=base+0x65d7d0||
       address(screen+0x290)!=gi)return 4;
    const auto state=number(screen+0x4c8);
    fprintf(f,"TITLE_READY\t%u\t%u\t%u\n",state,flag(screen+0x3b0),flag(screen+0x3c5));
    if(state!=2||!flag(screen+0x3b0)||flag(screen+0x3c5)||
        save_queue::status(gi,available)!=save_queue::State::idle)return 5;
    // The title view registers this game-local handler at 65DB15. It takes
    // only the current widget and the one-byte request. It leaves file IO
    // and any error, ownership or setup prompts to the normal title tick.
    int32_t rel{};
    memcpy(&rel,reinterpret_cast<const void*>(base+0x65db18),4);
    if(flag(base+0x65db15)!=0x48||flag(base+0x65db16)!=0x8d||
        flag(base+0x65db17)!=0x05||0x65db1c+rel!=0x65e6a0||
        flag(base+0x65e6ee)!=0xc3)return 6;
    booted=true;
    fprintf(f,"LOCAL_BOOT_REQUEST\n");fflush(f);
    const unsigned char request=1;
    using Start=void(*)(uintptr_t,uintptr_t,const unsigned char*);
    reinterpret_cast<Start>(base+0x65e6a0)(screen,0,&request);
    return number(screen+0x4c8)==3?0u:7u;
}
}
extern "C" __declspec(dllexport) int beginStandalone(lua_State*){
    FILE* input=nullptr;
    if(_wfopen_s(&input,AC7_FILE(L"title.tmp"),L"rb"))return 0;
    uintptr_t row[6]{};
    int n=0;
    while(n<6&&fscanf_s(input,"%llx",&row[n])==1)++n;
    fclose(input);
    if(n!=6)return 0;
    FILE* file=nullptr;
    if(_wfopen_s(&file,AC7_FILE(L"title.tsv"),L"ab"))return 0;
    __try{
        const auto status=begin(file,row[0],row[1],row[2],row[3],row[4],row[5]);
        fprintf(file,"BOOT_STATUS\t%u\n",status);
    }__except(EXCEPTION_EXECUTE_HANDLER){fprintf(file,"BOOT_ERROR\n");}
    fclose(file);
    return 0;
}
