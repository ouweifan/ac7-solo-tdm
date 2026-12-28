// Independent standalone menu reader. No gameplay callbacks.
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
struct Item {unsigned stage,a,b;};
static unsigned sample(FILE* f,uintptr_t instance,uintptr_t world,uintptr_t mode,uintptr_t type,uintptr_t info,unsigned when){
    if(!available(world,0x148)||address(world+0xf0)!=mode||address(world+0x140)!=instance||
       !available(instance,0x600)||!type||address(instance+0x10)!=type||!info||address(instance+0x4c0)!=info)return 1;
    const auto manager=address(base+0x3a5f378);
    if(!available(manager,0x870)||address(manager)!=base+0x263fbc8)return 2;
    if(!available(mode,0x1000)||address(mode)!=base+0x266fae0||address(manager+0x80)!=mode)return 10;
    const unsigned state=*reinterpret_cast<const unsigned char*>(manager+0x1e0);
    const auto nPlayers=number(manager+0x388);
    const bool match=address(manager+0x3a0)!=0;
    fprintf(f,"CONTEXT\t%u\t%u\t%u\t%u\n",when,state,nPlayers,unsigned(match));
    // A returned UI can still have eight private entries. Never follow any of them.
    if(when>1 || state>when || match || (nPlayers && (!when||nPlayers!=8)))return 2;
    fprintf(f,"MENU_OWNER\t1\n");
    const auto room=address(manager+0x68);
    if(!available(room,0x48)||address(room)!=base+0x3051e78||number(room+0x20)!=1||number(room+0x34)||address(room+0x28)||address(room+0x40))return 3;
    fprintf(f,"STANDALONE\t1\t0\t0\t0\n");
    if(available(mode,0x1000) && address(mode)==base+0x266fae0 && address(manager+0x110)==base+0x263b240 &&
       address(manager+0x1b8)==base+0x263b140 && address(manager+0x2e8)==base+0x263a840){
        FILE* entry=nullptr;
        if(!_wfopen_s(&entry,AC7_FILE(L"menu-state.tsv"),L"ab")){
            fprintf(entry,"MENU_STATE\t%u\t%u\t%u\t%u\t%u\t%u\n",
                unsigned(*reinterpret_cast<const unsigned char*>(manager+0x1e0)),
                unsigned(*reinterpret_cast<const unsigned char*>(manager+0x310)),
                number(manager+0x388),number(manager+0x38c),unsigned(address(manager+0x1b0)==mode),number(mode+0xffc));
            fclose(entry);
        }
    }
    const auto profile=address(instance+0x5f8);
    if(!available(profile,0x628))return 4;
    const auto array=profile+1384+0xb0;
    const auto data=address(array);
    const unsigned n=number(array+8),cap=number(array+12);
    if(n!=6 || n>cap || cap>64 || (n && !available(data,n*56u)))return 5;
    fprintf(f,"LENGTH\t%u\n",n);
    Item items[12]{};
    unsigned ids=0;
    for(unsigned i=0;i<n;i++){
        const auto row=data+56u*i;
        auto& v=items[i];
        v.stage=number(row);
        if(v.stage<1 || v.stage>6 || (ids&(1u<<v.stage)))return 6;
        ids|=1u<<v.stage;
        v.a=number(row+12);
        v.b=number(row+16);
        if(v.a>100000 || v.b>100000)return 7;
    }
    if(address(instance+0x5f8)!=profile||address(array)!=data||number(array+8)!=n||number(array+12)!=cap)return 8;
    for(unsigned i=0;i<n;i++){
        const auto row=data+56u*i;
        const auto& v=items[i];
        if(number(row)!=v.stage || number(row+12)!=v.a || number(row+16)!=v.b)return 9;
    }
    for(unsigned i=0;i<n;i++)fprintf(f,"STAGE\t%u\t%u\t%u\n",items[i].stage,items[i].a,items[i].b);
    return 0;
}
}
extern "C" __declspec(dllexport) int observeMenu(lua_State*){
    FILE* input=nullptr;
    if(_wfopen_s(&input,AC7_FILE(L"history-read.tmp"),L"rb"))return 0;
    uintptr_t gi=0,w=0,m=0,t=0,info=0;
    unsigned when=2;const int n=fscanf_s(input,"%llx %llx %llx %llx %llx %u",&gi,&w,&m,&t,&info,&when);
    fclose(input);
    if(n!=6 || when>1)return 0;
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"sorties.tsv"),L"ab"))return 0;
    __try{
        const unsigned status=sample(f,gi,w,m,t,info,when);
        fprintf(f,"STATUS\t%u\n",status);

    }
    __except(EXCEPTION_EXECUTE_HANDLER){fprintf(f,"UNAVAILABLE\n");}
    fclose(f);
    return 0;
}

extern "C" __declspec(dllexport) int observeQueue(lua_State*){
    FILE* input=nullptr;
    if(_wfopen_s(&input,AC7_FILE(L"history-read.tmp"),L"rb"))return 0;
    uintptr_t gi=0,w=0,m=0;
    const int n=fscanf_s(input,"%llx %llx %llx",&gi,&w,&m);
    fclose(input);
    if(n!=3)return 0;
    auto code=save_queue::State::unavailable;
    __try{
        if(available(w,0x148) && address(w+0xf0)==m && address(w+0x140)==gi &&
            available(m,0x1000) && address(m)==base+0x266fae0){
            const auto a=address(base+0x3a5f378);
            if(available(a,0x870)&&address(a)==base+0x263fbc8&&address(a+0x80)==m){
                const auto q=address(a+0x68);
                if(available(q,0x48)&&address(q)==base+0x3051e78&&number(q+0x20)==1&&
                    !number(q+0x34)&&!address(q+0x28)&&!address(q+0x40))
                    code=save_queue::status(gi,available);
            }
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){code=save_queue::State::unavailable;}
    FILE* f=nullptr;
    if(!_wfopen_s(&f,AC7_FILE(L"save-queue.tsv"),L"ab")){
        fprintf(f,"QUEUE\t%u\n",static_cast<unsigned>(code));
        fclose(f);
    }
    return 0;
}
