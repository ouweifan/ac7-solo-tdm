#include <capstone/capstone.h>
struct lua_State;
static const auto library=AC7_FILE(L"capstone.dll");
template<typename T> T load(HMODULE module,const char* key){
    auto proc=GetProcAddress(module,key);
    T value{};
    static_assert(sizeof(value)==sizeof(proc));
    std::memcpy(&value,&proc,sizeof value);
    return value;
}
struct Survey {
    decltype(&cs_open) open;
    decltype(&cs_option) option;
    decltype(&cs_disasm) decode;
    decltype(&cs_free) release;
    decltype(&cs_close) close;
    decltype(&cs_reg_name) regname;
    csh handle{};
    bool init(HMODULE mod) {
        open=load<decltype(open)>(mod,"cs_open");
        option=load<decltype(option)>(mod,"cs_option");
        decode=load<decltype(decode)>(mod,"cs_disasm");
        release=load<decltype(release)>(mod,"cs_free");
        close=load<decltype(close)>(mod,"cs_close");
        regname=load<decltype(regname)>(mod,"cs_reg_name");
        if(!open||!option||!decode||!release||!close||!regname)return false;
        if(open(CS_ARCH_X86,CS_MODE_64,&handle)!=CS_ERR_OK)return false;
        return option(handle,CS_OPT_DETAIL,CS_OPT_ON)==CS_ERR_OK;
    }
};

#include "verify-readers.inc"
static void verifyHudReaders(FILE* f){
    if(object(base+0x28c08a8+139*8)!=base+0x4cd0b0 ||
       object(base+0x27b8e18+88*8)!=base+0x4a0000)return;
    HMODULE mod=LoadLibraryExW(library,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!mod)return;
    Survey s{};
    if(s.init(mod)){
        verifiedReaders=readersSafe(s,f);
    }
    if(s.handle)s.close(&s.handle);
    FreeLibrary(mod);
}
static void timerObservation(FILE* f,uintptr_t m,uintptr_t ms){
    if(!readable(m,0x1800))return;
    const auto widget=object(m+0x4b8);
    if(!readable(widget,0x528)||object(widget)!=base+0x28c08a8 || object(widget+0x288)!=m)return;
    const auto rank=[](uintptr_t val){return val==0?0u:val==UINTPTR_MAX?1u:2u;};
    fprintf(f,"TIME_DATA\t%llu\t%u\t%u\t%u\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\n",
        ms,rank(object(m+0xaa8)),rank(object(m+0xab0)),rank(object(m+0xab8)),object(m+0x468),
        *reinterpret_cast<const unsigned*>(m+0x17f0),flag(m+0x17f4),flag(m+0x17f6),
        flag(m+0x16f9),object(widget+0x2b0)?1u:0u,object(widget+0x2b8)?1u:0u);
}

static void startClockAnimation(FILE* f,uintptr_t m,uintptr_t ms){
    auto& played=cache.played;
    if(ms!=3000 && ms!=41500)return;
    const unsigned bit=ms==3000?1u:2u;
    if((played&bit) || !readable(m,0x1800) || object(m+0xaa8) || object(m+0xab0) ||
       object(m+0xab8)!=UINTPTR_MAX || object(m+0x468)!=15)return;
    played|=bit;
    const auto h=object(m+0x4b8);
    if(!readable(h,0x528) || object(h)!=base+0x28c08a8 || object(h+0x288)!=m ||
       !readable(object(h+0x2b0),0x100) || !readable(object(h+0x2b8),0x100))return;
    const auto normal=object(h+0x230),finishing=object(h+0x238);
    if(!readable(normal,0x30) || !readable(finishing,0x30) || normal==finishing ||
       object(normal)!=object(finishing) || object(normal+0x10)!=object(finishing+0x10))return;
    if(object(base+0x28c08a8+90*8)!=base+0x4a0800 || object(base+0x28c08a8+139*8)!=base+0x4cd0b0)return;
    fprintf(f,"ANIM_BEFORE\t%llu\n",ms);
    fflush(f);
    // Original TDM call at 5AC268 uses (mode.InGameHudWidget, 1) for FinishingTimeLeft.
    using Play=void(*)(uintptr_t,unsigned char);
    reinterpret_cast<Play>(base+0x49fb70)(h,ms==3000?0:1);
    fprintf(f,"ANIM_AFTER\t%llu\n",ms);
}

static void inspectNotice(FILE* f,const uintptr_t* data){
    const auto manager=object(base+0x3a5cae0);
    if(!readable(manager,0x370))return;
    const auto layer=object(manager+0x368);
    if(!readable(layer,0x870))return;
    const auto notice=object(layer+0x868);
    const auto cls=[](uintptr_t p)->DWORD{
        if(!readable(p,0x30))return 0;
        const auto v=object(p);
        return v>base+0x2510000 && v<base+0x3559000?static_cast<DWORD>(v-base):0;
    };
    fprintf(f,"DISPLAY_LINK\t%llu\t%lX\t%lX\t%lX\t%u\t%u\t%u\t%u\n",data[1],cls(manager),cls(layer),cls(notice),
        layer==data[26]?1u:0u,layer==data[27]?1u:0u,readable(data[26],0x470)&&object(data[26]+0x468)==data[27]?1u:0u,
        readable(notice,0x30)&&object(notice+0x20)==layer?1u:0u);
}
