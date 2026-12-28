// Read only the persistent map of the verified local game. No handles are persisted.
namespace level_observer {
// Set only by the validated seventh local Bot initialization.
struct MapStart {uintptr_t world,mode,gi,manager,session;DWORD thread;unsigned seq;};
static MapStart opening{};
static void remember(uintptr_t w,uintptr_t m,uintptr_t gi,uintptr_t a,uintptr_t b){
    opening={w,m,gi,a,b,GetCurrentThreadId(),roundNumber};
}
// Local mode only. No handles, weak IDs or absolute addresses in output.
static unsigned code(uintptr_t p){
    if(p<base+0x380000 || p>=base+0x250fa50)return 0;
    return static_cast<unsigned>(p-base);
}
// This build's .rdata is separate from game heap. Require immutable module pages.
static bool immutableTable(uintptr_t v){
    MEMORY_BASIC_INFORMATION m{};
    return v>=base+0x2510000 && v<=base+0x3558936-0x70 && !(v%8) &&
        VirtualQuery(reinterpret_cast<void*>(v),&m,sizeof m) &&
        m.Type==MEM_IMAGE && reinterpret_cast<uintptr_t>(m.AllocationBase)==base &&
        m.State==MEM_COMMIT && (m.Protect&PAGE_GUARD)==0 && (m.Protect&0xff)==PAGE_READONLY &&
        v+0x70<=reinterpret_cast<uintptr_t>(m.BaseAddress)+m.RegionSize;
}
static void listeners(FILE* f,const char* step,uintptr_t t,uintptr_t m){
    for(unsigned i=0;i<3;++i){
        const auto q=m+0x13c0+i*0x70;
        const auto n=small(q+0x50),cap=small(q+0x54),busy=small(q+0x64);
        const auto heap=object(q+0x40);
        fprintf(f,"WATCH_LIST\t%s\t%llu\t%u\t%u\t%u\t%u\t%u\n",step,t,i,n,cap,busy,heap?1u:0u);
        if(!n||busy||n>cap||cap>32||(!heap && n>1))continue;
        const auto entries=heap?heap:q;
        if(!readable(entries,n*64))continue;
        for(unsigned j=0;j<n;++j){
            const auto a=entries+j*64;
            if(!small(a+0x30))continue;
            const auto ext=object(a+0x20);
            const auto d=ext?ext:a;
            if(!readable(d,0x20))continue;
            const auto v=object(d);
            if(!immutableTable(v)){
                fprintf(f,"WATCH_UNKNOWN\t%s\t%llu\t%u\t%u\t%u\t%u\n",step,t,i,j,small(a+0x30),ext?1u:0u);
                continue;
            }
            fprintf(f,"WATCH_ENTRY\t%s\t%llu\t%u\t%u\t%u\t%u\t%X\t%X\t%X\t%X\n",
              step,t,i,j,small(a+0x30),ext?1u:0u,static_cast<unsigned>(v-base),
              code(object(v+0x68)),code(object(d+0x10)),code(object(d+0x18)));
        }
    }
}
static void read(FILE* f,const char* step,uintptr_t t,uintptr_t w,uintptr_t m,uintptr_t gi){
    if(!readable(w,0x148) || object(w+0xf0)!=m || object(w+0x140)!=gi ||
        !readable(m,0x17c8) || (object(m)!=local_actor::original && !(local_actor::trial.armed && local_actor::trial.mode==m && local_actor::isolated(m,local_actor::table()))) || !readable(gi,0x38) ||
        !readable(object(gi+0x30),8))return;
    listeners(f,step,t,m);
    const auto level=object(w+0x30);
    if(!readable(level,0x308))return;
    const auto script=object(level+0xf0),settings=object(level+0x300);
    const bool root=readable(script,0x3a8)&&object(script)==base+0x2589d28;
    const bool ok=readable(settings,0x8f3)&&object(settings)==base+0x2596be0 && object(object(settings)+199*8)==base+0x3f1340;
    const auto b=object(m+0xa98),p=object(m+0x478);
    fprintf(f,"MAP_CHAIN\t%s\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
       step,t,root?1u:0u,ok?1u:0u,root?flag(script+0x380):999u,root?flag(script+0x381):999u,
       root?flag(script+0x382):999u,root?flag(script+0x383):999u,
       ok?flag(settings+0x54b):999u,ok?flag(settings+0x8f0):999u,ok?flag(settings+0x8f1):999u,
       ok?flag(settings+0x8f2):999u,flag(object(gi+0x30)),readable(b,0x38)?small(b+0x20):999u,
       p?1u:0u,readable(p,0xa58)?(object(p+0xa50)?1u:0u):999u,
       ok && object(settings+0x5c8)?1u:0u);
}
static void sample(FILE* f,const char* step,uintptr_t t,uintptr_t w,uintptr_t m,uintptr_t gi){
    __try{read(f,step,t,w,m,gi);}__except(EXCEPTION_EXECUTE_HANDLER){fprintf(f,"MAP_SKIP\n");}
}
}
static int mapCallback(const char* step){
    using namespace local_actor;
    auto saved=level_observer::opening;
    if(saved.thread!=GetCurrentThreadId() || saved.seq!=roundNumber || trial.armed || trial.ticking)return 0;
    if(std::strcmp(step,"ready")==0)level_observer::opening={};
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return 0;
    __try{
        const auto a=saved.manager,b=saved.session,m=saved.mode;
        if(!readable(m,0x17c8) || object(m)!=original || !readable(saved.world,0x148) ||
           object(saved.world+0xf0)!=m || object(saved.world+0x140)!=saved.gi ||
           !readable(saved.gi,0x38) || object(base+0x3a5f378)!=a ||
           !readable(a,0x870) || object(a)!=base+0x263fbc8 || object(a+0x78)!=saved.gi ||
           object(a+0x68)!=b || !readable(b,0x48) || !bridge::primary(a,b) || !bridge::stagingHost(a) ||
           flag(a+0x860) || flag(a+0x861) || flag(a+0x863) || flag(a+0x6cb) ||
           (object(m+0xa98) && object(m+0xa98)!=b)){
            fprintf(f,"MAP_DENIED\t%s\n",step);
        }else{
            level_observer::sample(f,step,0,saved.world,m,saved.gi);
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){fprintf(f,"MAP_SKIP\n");}
    fclose(f);
    return 0;
}
extern "C" __declspec(dllexport) int atAnnouncer(lua_State*){return mapCallback("announcer");}
extern "C" __declspec(dllexport) int atOverlay(lua_State*){return mapCallback("overlay");}
extern "C" __declspec(dllexport) int atMapReady(lua_State*){return mapCallback("ready");}
extern "C" __declspec(dllexport) int atMapBegin(lua_State*){return mapCallback("begin");}
extern "C" __declspec(dllexport) int atModeBegin(lua_State*){return mapCallback("mode");}
