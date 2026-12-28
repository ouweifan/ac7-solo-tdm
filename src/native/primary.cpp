// Dedicated standalone Bot process. Stock factory and code pages are untouched.
#include "provider/primary-view.hpp"
#include <cstring>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "paths.hpp"
#include <cstdio>
#include <ctime>

struct lua_State;
namespace {
using namespace bot_tdm;
const Ref image=reinterpret_cast<Ref>(GetModuleHandleW(nullptr));
const auto tokenPath=AC7_FILE(L"local.txt");
const auto logPath=AC7_FILE(L"session.tsv");
bool available(Ref p,std::size_t n){
    MEMORY_BASIC_INFORMATION v{};
    return p>=65536 && p+n>p && VirtualQuery(reinterpret_cast<const void*>(p),&v,sizeof v) &&
           v.State==MEM_COMMIT && !(v.Protect&(PAGE_GUARD|PAGE_NOACCESS)) &&
           (v.Protect&(PAGE_READONLY|PAGE_READWRITE|PAGE_WRITECOPY)) &&
           p+n<=reinterpret_cast<Ref>(v.BaseAddress)+v.RegionSize;
}
Ref object(Ref p){return *reinterpret_cast<const Ref*>(p);}
unsigned number(Ref p){return *reinterpret_cast<const unsigned*>(p);}
#include "host.inc"
#include "entry.inc"

#include "flight-link.inc"
