// Build-specific helpers for the standalone UE4SS GameMode.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>
struct lua_State;
static const uintptr_t base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
static bool readable(uintptr_t p,uintptr_t size){
    MEMORY_BASIC_INFORMATION m{};
    if(p<65536 || p%8 || !VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof m) ||
       m.State!=MEM_COMMIT || (m.Protect&0xff)!=PAGE_READWRITE || (m.Protect&PAGE_GUARD))return false;
    return p+size>p && p+size<=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;
}
static uintptr_t object(uintptr_t p){return *reinterpret_cast<const uintptr_t*>(p);}
static unsigned flag(uintptr_t p){return *reinterpret_cast<const unsigned char*>(p);}
static unsigned small(uintptr_t p){
    const auto value=*reinterpret_cast<const unsigned*>(p);
    return value<256?value:256;
}
static bool lobby(FILE* log,uintptr_t mode,uintptr_t gi){
    __try{
        if(!readable(mode,0xad8))return false;
        if(object(mode)!=base+0x266fae0 || object(mode+0x450)!=gi)return false;
        const auto a=object(mode+0xa90),b=object(mode+0xa98);
        fprintf(log,"AVAILABLE\t%u\t%u\n",readable(a,0x864)?1u:0u,readable(b,0x24)?1u:0u);
        if(readable(b,0x40)&&readable(a,0x864)&&object(a+0x68)==b){
            fprintf(log,"PARTICIPANTS\t%u\t%u\t%u\t%u\n",small(b+0x34),object(b+0x28)?1u:0u,object(b+0x38)?1u:0u,object(a+0x3a0)?1u:0u);
        }
        if(readable(a,0x864)&&readable(b,0x24))
            fprintf(log,"LOBBY\t%u\t%u\t%u\t%u\t%u\t%u\n",object(a+0x68)==b?1u:0u,
                small(b+0x20),flag(a+0x1e0),flag(a+0x6cb),flag(a+0x863),object(a+0x3a0)?1u:0u);
        return true;
    }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
static DWORD command(uintptr_t fn){
    if(!readable(fn,0xb8))return 0;
    __try{
        const auto v=object(fn);
        if(v<base+0x2510000||v>=base+0x3559000)return 0;
        const auto p=object(fn+0xb0);
        if(p<base+0x1000||p>=base+0x250ff00)return 0;
        return static_cast<DWORD>(p-base);
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
