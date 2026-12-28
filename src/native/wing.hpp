// Per-instance extension of the Bot TDM actor. The independent session
// adapter is owned by primary.cpp. Shared tables are untouched. Game thread only.
namespace local_actor {
constexpr size_t count=339, tickSlot=128, leaveSlot=294;
using Tick=void(*)(uintptr_t,float);
using Leave=void(*)(uintptr_t,unsigned char);
static const auto original=base+0x2645ea0;
static const auto nativeTick=reinterpret_cast<Tick>(base+0x5aaeb0);
static const auto nativeLeave=reinterpret_cast<Leave>(base+0x59c140);
struct Trial {
    uintptr_t table[count+2]{};
    uintptr_t mode{},gi{},world{},a{},b{},state{},mission{};
    DWORD thread{};
    ULONGLONG started{};
    unsigned ticks{},requests{},tailCalls{},singleTail{},before{};
    bool ticking{},armed{},restored{},returned{},heldThisTick{};
    unsigned previousQueue{~0u},previousResult{~0u};
    bool waitReported{};
} static trial;
static uintptr_t table(){return reinterpret_cast<uintptr_t>(trial.table+1);}
static bool exchange(uintptr_t m,uintptr_t before,uintptr_t after){
    return InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(m),reinterpret_cast<void*>(after),
            reinterpret_cast<void*>(before))==reinterpret_cast<void*>(before);
}
// The real local pilot is the embedded member. The stock state callback
// updates both member+0xd0 and manager+0x1e0 (the same byte). Only the
// pre-start, ready and playing phases are flight phases in this profile.
static bool flightPhase(const Trial& t){
    if(bridge::room.member!=t.a+0x110||object(t.b+0x40)!=bridge::room.client)return false;
    const auto phase=flag(t.a+0x1e0);
    return bridge::staging(phase)||phase==9;
}
static bool isolated(uintptr_t m,uintptr_t expected,const Trial& t=trial){
    return m==t.mode && t.thread==GetCurrentThreadId() && readable(m,0x17c8) && object(m)==expected &&
        readable(t.world,0x148) && object(t.world+0x140)==t.gi && object(m+0x450)==t.gi &&
        readable(t.gi,0x38) && readable(object(t.gi+0x30),8) && flag(object(t.gi+0x30))==1 &&
        readable(t.a,0x870) && readable(t.b,0x48) && object(t.a)==base+0x263fbc8 &&
        object(m+0xa90)==t.a && bridge::correct(m,t.b) && object(t.a+0x68)==t.b &&
        object(t.a+0x78)==t.gi && object(t.a+0x80)==m && object(t.a+0x90)==m &&
        bridge::owns(t.a) && bridge::primary(t.a,t.b) &&
        flightPhase(t) && !flag(t.a+0x860) && !flag(t.a+0x861) && !flag(t.a+0x863) && !flag(t.a+0x6cb);
}
static void mark(const char* tag,unsigned detail){
    FILE* f=nullptr;
    auto& t=trial;
    if(openEvidence(&f,logfile))return;
    const auto a=t.a;
    if(readable(a,0x870)&&readable(t.mode,0x17c8)&&readable(t.b,0x48))
        fprintf(f,"ACTOR\t%s\t%u\t%u\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",tag,t.ticks,t.requests,
          GetTickCount64()-t.started,detail,flag(a+0x863),flag(t.mode+0x17c4),small(t.b+0x20),
          flag(a+0x1e0),object(a+0x3a0)?1u:0u,object(t.mode)==original?1u:0u);
    fclose(f);
}

#include "settlement.inc"
namespace path {namespace impact {namespace receiver {
static void syncAudio(bool);
}}}
#include "long-time.inc"
namespace radar {static void detach();}
namespace path { namespace impact { static void drain(uintptr_t); } }

namespace flightLog {
    static PVOID callback{};
    static HANDLE file=INVALID_HANDLE_VALUE;
    static volatile LONG recording{};
    static LONG CALLBACK observe(PEXCEPTION_POINTERS e){
        if(!trial.armed || GetCurrentThreadId()!=trial.thread || file==INVALID_HANDLE_VALUE ||
           !e || !e->ExceptionRecord || e->ExceptionRecord->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION)
            return EXCEPTION_CONTINUE_SEARCH;
        auto loc=reinterpret_cast<uintptr_t>(e->ExceptionRecord->ExceptionAddress);
        if(loc<base || loc>=base+0x2500000 || InterlockedExchange(&recording,1))
            return EXCEPTION_CONTINUE_SEARCH;
        DWORD data[3]={trial.ticks,static_cast<DWORD>(loc-base),static_cast<DWORD>(e->ExceptionRecord->ExceptionCode)};
        DWORD n{};
        WriteFile(file,data,sizeof(data),&n,nullptr);
        InterlockedExchange(&recording,0);
        return EXCEPTION_CONTINUE_SEARCH;
    }
    static void begin(){
        file=CreateFileW(AC7_FILE(L"flight-errors.bin"),GENERIC_WRITE,FILE_SHARE_READ,nullptr,
                          CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,nullptr);
        if(file!=INVALID_HANDLE_VALUE)callback=AddVectoredExceptionHandler(0,observe);
    }
    static void stop(){
        if(callback){RemoveVectoredExceptionHandler(callback);callback=nullptr;}
        if(file!=INVALID_HANDLE_VALUE){CloseHandle(file);file=INVALID_HANDLE_VALUE;}
    }
}

static void restore(uintptr_t m){
    if(trial.armed && m==trial.mode && readable(m,8)){

        path::impact::receiver::syncAudio(false);
        flightLog::stop();
        settlement::report("release");
        path::impact::drain(m);
        mark("PART_END",part_trial::end(m,trial.gi)?1u:0u);
        // Normal close disposes the context. Teardown also covers aborted rounds.
        practice::stop(m);
        const bool closed=bridge::shutdown(nullptr);
        mark("FLIGHT_BINDINGS_CLOSED",unsigned(closed&&bridge::localSession.cleared()));
        radar::detach();
        countdown::finish(m,false);
        const bool ok=exchange(m,table(),original);
        if(ok && !flag(trial.a+0x1e0))bridge::run(2);
        else if(ok)mark("DEFER_NATIVE_RELEASE",flag(trial.a+0x1e0));
        trial.armed=false;
        trial.restored=ok;
        mark("RESTORE",ok?1u:0u);
    }
}
__declspec(noinline) static void leave(uintptr_t m,unsigned char reason){
    auto& t=trial;
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    const auto here=reinterpret_cast<uintptr_t>(&leave);
    MEMORY_BASIC_INFORMATION owner{},site{};
    const bool fromTick=VirtualQuery(reinterpret_cast<void*>(here),&owner,sizeof(owner)) &&
        VirtualQuery(reinterpret_cast<void*>(caller),&site,sizeof(site)) &&
        owner.AllocationBase==site.AllocationBase && t.ticking;
    if(t.armed && t.mode==m && GetCurrentThreadId()==t.thread){
        if(fromTick && reason==0)settlement::sample(1);
        ++t.requests;
        if(fromTick && reason==0)++t.tailCalls;
        if(t.requests<=3)mark(fromTick?"TAIL":caller==base+0x5abb11?"SECOND":"OTHER",reason);
        // Only the observed tail request from this local actor's own tick is deferred.
        // No lobby event, user-requested travel or nonlocal mode is handled here.
        if(fromTick && reason==0 && isolated(m,table()) && GetTickCount64()-t.started<limitMs &&
            t.ticks<limitFrames && flag(m+0x17c4)==1){
            t.heldThisTick=true;
            if(t.requests==1)mark("LOCAL_HOLD",0);
            return;
        }
        local_players::observeDebriefs(m);
        mark("PASS",reason);
        restore(m);
    }
    nativeLeave(m,reason);
    if(m==t.mode){t.returned=true;mark("RETURN",reason);}
}
namespace seeker {static void advance(uintptr_t,float);}

#include "exit-path.inc"
namespace afterRound {
static bool owned(uintptr_t m){
    const auto& t=trial;
    if(!t.armed || !t.mode || t.mode!=m || t.thread!=GetCurrentThreadId() ||
       !readable(m,0x1800) || object(m)!=table() || !readable(t.world,0x148) ||
       object(t.world+0xf0)!=m || object(t.world+0x140)!=t.gi ||
       !readable(t.gi,0x38) || !readable(object(t.gi+0x30),8) || flag(object(t.gi+0x30))!=1 ||
       object(m+0x450)!=t.gi || !readable(t.a,0x870) || !readable(t.b,0x16d0) ||
       !bridge::owns(t.a) || !bridge::same(bridge::room.match) ||
       object(t.a+0x80)!=m || object(t.a+0x90)!=m || object(t.a+0x78)!=t.gi ||
       object(m+0xa90)!=t.a || object(m+0xa98)!=bridge::pool.session() ||
       !bridge::primary(t.a,t.b) ||
       object(bridge::room.client+8)!=object(t.a+0x868) || flag(t.b+0x1a8) || flag(t.a+0x863) ||
       flag(t.a+0x6cb) || !flag(m+0xac8) || countdown::timer.elapsed+0.5<roundSeconds)
       return false;
    const unsigned phase=flag(t.a+0x1e0);
    return phase>=10 && phase<=16;
}
static void report(const char* label){
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return;
    auto a=trial.a,m=trial.mode;

    // Compare only the game-local row associations. No names or numeric keys are logged.
    const auto n=small(m+0x1708),cap=small(m+0x170c);
    const auto first=object(m+0x1700);
    const auto q=bridge::pool.session();
    const auto self=object(a+0x130);
    unsigned unique=0,seen=0,other=0,duplicates=0,local=0,ready=0,linked=0,active=0;
    if((n==7||n==8) && cap>=n && cap<=256 && readable(first,152*n) && small(q+0x34)==8 &&
       readable(object(q+0x28),64) && readable(self,16) && object(a+0x868)!=UINTPTR_MAX){
        for(unsigned i=0;i<n;i++){
            const auto r=first+152*i;
            const auto id=object(r+0x28);
            local+=id==object(a+0x868);
            unsigned j=0;
            while(j<8 && (!readable(bridge::pool.at(j),16) || object(bridge::pool.at(j)+8)!=id))++j;
            if(j==8){++other;continue;}
            if(seen&(1u<<j)){++duplicates;continue;}
            seen|=1u<<j;
            ++unique;
            auto member=bridge::pool.members[j];
            if(!readable(member,624))continue;
            linked+=object(member+0x20)==bridge::pool.at(j);
            active+=flag(member+0xd0)>=9 && !flag(member+0x260);
            ready+=object(member+0x18)==q;
        }
        const auto host=bridge::pool.members[0];
        const auto home=bridge::pool.at(0);
        if(readable(home,608))fprintf(f,"HOST_POST\t%u\t%llu\t%u\t%u\n",trial.ticks,
           object(home+0x170),unsigned(bridge::Pool::indexed(home,bridge::room.match)),
           unsigned(bridge::Pool::indexed(home,host)));
        if(readable(host,624))fprintf(f,"PILOT_REPORT\t%u\t%u\t%u\t%u\t%u\t%u\n",
            trial.ticks,unsigned(bridge::pool.ownsPilot(0,host)),small(host+0x14),
            unsigned(object(host+8)!=UINTPTR_MAX),unsigned(flag(host+0xd0)),unsigned(flag(host+0x260)));
        fprintf(f,"ROW_LINKS\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
          trial.ticks,unique,duplicates,other,local,linked,active,ready,unsigned(object(self+8)==object(a+0x868)),
          unsigned(object(bridge::pool.members[0]+0x20)==self),unsigned(object(trial.b+0x40)!=0),
          unsigned(object(q+0x38)==object(q+0x40) && object(q+0x40)!=0));
    }

    auto input=settlement::snapshotInput();
    const auto role=bridge::localSession.local(GetCurrentThreadId(),a,a+0x110,self);
    fprintf(f,"SESSION_ORIGIN\t%u\t%u\t%u\t%u\t%u\n",trial.ticks,
        unsigned(role.registered()==bridge::pool.members[0]),
        unsigned(role.client && role.client==object(q+0x40)),
        unsigned(role.client && role.client==self),
        unsigned(role.client && role.client==object(trial.b+0x40)));
    // Do not treat adapter ownership as proof of native ownership.
    if(f)fprintf(f,"BORROW_POST\t%u\t%u\t%u\t%u\n",trial.ticks,
        unsigned(role.member==a+0x110),unsigned(bridge::pool.members[0]==a+0x110),
        unsigned(self && object(trial.b+0x40)==self));
    unsigned playing=0,ended=0;
    for(auto member:bridge::pool.members)if(readable(member,624)){
        playing+=flag(member+0xd0)==9;
        ended+=flag(member+0xd0)==10;
    }
    fprintf(f,"POST_ROUND\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        label,trial.ticks,flag(a+0x1e0),small(m+0x1708),small(m+0xf48),flag(m+0xac8),
        unsigned(input.state),input.length,input.processed,playing,ended,bridge::history(trial.gi),
        unsigned(object(a+0x68)==trial.b),unsigned(flag(m+0x16f9)));
    fclose(f);
}
static unsigned lastPhase=0;
static void observe(uintptr_t m){
    if(!owned(m))return;
    const unsigned phase=flag(trial.a+0x1e0);
    if(phase!=lastPhase){
        report("native");
        lastPhase=phase;
    }
}
}

__declspec(noinline) static void tick(uintptr_t m,float dt){
    auto& t=trial;
    if(!t.ticking && afterRound::owned(m)){
        ++t.ticks;
        flight_interval::activity();
        t.ticking=true;
        afterRound::observe(m);
        // The human report must already exist. Normal AC7 Tick performs
        // the full-roster check, aggregation and departure after reception.
        local_players::receiveDebriefs(m);
        const unsigned oldPhase=flag(t.a+0x1e0);
        if(oldPhase!=10 && t.ticks%60==0)mark("RESULT_TICK",oldPhase);
        exitPath::observeTick(m,dt);
        if(t.armed&&oldPhase!=flag(t.a+0x1e0))mark("RESULT_STEP",flag(t.a+0x1e0));
        if(t.armed)local_players::observeDebriefs(m);
        t.ticking=false;
        if(t.armed && t.ticks%120==0 && afterRound::owned(m)){
            afterRound::report("poll");
            bridge::run(0);
        }
        if(t.armed && afterRound::owned(m)){
            const auto waiting=static_cast<unsigned>(save_queue::status(t.gi,readable));
            const unsigned outcome=flag(m+0x17cc)+2u*flag(m+0x17cd);
            if(waiting!=t.previousQueue || outcome!=t.previousResult){
                mark("SAVE_QUEUE",waiting);
                mark("SAVE_NOTICE",outcome);
                t.previousQueue=waiting;
                t.previousResult=outcome;
            }
            // A timeout is diagnostic, never permission to request a menu
            // transition. Let the original results flow issue leave itself.
            if(!t.waitReported&&(t.ticks>=limitFrames||GetTickCount64()-t.started>=limitMs)){
                t.waitReported=true;
                mark("WAIT_NATIVE_LEAVE",flag(t.a+0x1e0));
                afterRound::report("awaiting-leave");
            }
        }
        return;
    }
    if(!t.armed || !isolated(m,table()) || t.ticking){
        if(t.thread==GetCurrentThreadId())restore(m);
        nativeTick(m,dt);
        return;
    }
    ++t.ticks;
    flight_interval::activity();
    if(countdown::timer.active)path::impact::receiver::syncAudio(true);
    if(t.ticks==1)mark("BEGIN",0);
    settlement::sample(0);
    local_players::captureFlight(m);
    t.heldThisTick=false;
    t.before=t.tailCalls;
    t.ticking=true;
    exitPath::observeTick(m,dt);
    t.ticking=false;
    if(t.armed)settlement::sample(2);
    if(t.tailCalls==t.before+1)++t.singleTail;
    countdown::advance(m,dt);
    seeker::advance(m,dt);
    if(countdown::timer.done)radar::detach();
    if(t.ticks==1)mark("END",0);
    if(t.armed && (t.ticks==1 || t.ticks%300==0))bridge::run(0);
    // Only a tail already deferred by this tick can own the handoff.
    // The next native leave must pass through. Never assert returned here.
    if(t.armed){
        // The stock tick can enter its first results state exactly on the timeout frame.
        if(afterRound::owned(m))return;
        const auto elapsed=GetTickCount64()-t.started;
        if(t.ticks>=limitFrames)restore(m);
        else if(elapsed>=limitMs){
            if(t.heldThisTick && t.tailCalls==t.before+1 && elapsed-limitMs<100 && isolated(m,table()))
                mark("HANDOFF",static_cast<unsigned>(elapsed-limitMs));
            else restore(m);
        }
    }
}
// In a single isolated local TDM instance, supply only missing same-side relationships.
#include "side-rule.inc"
namespace sides {
using Relation=unsigned char(*)(uintptr_t,uintptr_t,uintptr_t);
static const auto native=reinterpret_cast<Relation>(base+0x5a3460);
static uintptr_t roster[8]{};
static unsigned totals[9][9][2]{};
static unsigned calls=0,answered=0;
static unsigned supplied[8][8]{};
static bool enabled=false;
static DWORD location[9][9]{};
static bool paired(unsigned i,unsigned j);
static bool flightOwner(uintptr_t p,unsigned i){
    if(i>=8||roster[i]!=p)return false;
    const auto q=object(p+0xa50);
    if(!q)return true;
    return !i && object(trial.mode+0x478)==p && readable(q,2088) &&
        object(q)==base+0x263b080 && object(q+0x18)==trial.b &&
        object(q+0x20)==bridge::room.client && object(trial.b+0x40)==bridge::room.client;
}
static unsigned seat(uintptr_t p){
    if(p)for(unsigned i=0;i<8;++i)if(roster[i]==p)return i;
    return 8;
}
__declspec(noinline) static unsigned char query(uintptr_t m,uintptr_t x,uintptr_t y){
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    auto ans=native(m,x,y);
    if(trial.armed && m==trial.mode && trial.thread==GetCurrentThreadId()){
        const auto i=seat(x),j=seat(y);
        if(enabled && !ans && i<8 && j<8 && i!=j && GetTickCount64()-trial.started<limitMs &&
            trial.ticks<limitFrames && isolated(m,table()) && object(m+0x478)==roster[0] &&
            readable(x,0xa58) && readable(y,0xa58) && local_actor::currentPlane(x) && local_actor::currentPlane(y) &&
            flightOwner(x,i) && flightOwner(y,j) && flag(x+0x4e8)==1 && flag(y+0x4e8)==1 && paired(i,j)){
            ++answered;
            ++supplied[i][j];
            ans=1;
        }
        ++calls;
        ++totals[i][j][ans?1:0];
        if(!location[i][j] && caller>=base+0x1000 && caller<base+0x2510000)location[i][j]=static_cast<DWORD>(caller-base);
    }
    return ans;
}
static void report(FILE* f,uintptr_t t){
    fprintf(f,"OBS\t%llu\t%u\n",t,calls);
    fprintf(f,"LOCAL\t%llu\t%u\t%u\n",t,enabled?1u:0u,answered);
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<8;++j)
        if(supplied[i][j])fprintf(f,"SIDE\t%llu\t%u\t%u\t%u\n",t,i,j,supplied[i][j]);
    for(unsigned i=0;i<=8;++i)for(unsigned j=0;j<=8;++j)
        if(totals[i][j][0]||totals[i][j][1])
            fprintf(f,"QUERY\t%llu\t%u\t%u\t%u\t%u\t%lX\n",t,i,j,totals[i][j][0],totals[i][j][1],location[i][j]);
}
}
// The selector's HUD-only tick normally invokes this update with (component, world delta).
// Reuse that exact native update for a live local non-human plane. Do not write locks.
namespace seeker {
struct Pilot {
    uintptr_t selector{},own{},other{},weapon{};
    unsigned updates{},stopped{};
    double seconds{};
    bool running{};
};
static Pilot fleet[8]{};
static unsigned capacity{};
// Use each airframe's verified loadout, including after respawn.
static constexpr unsigned selectorSlots(unsigned id,unsigned slot){
    if(id==109)return slot==2 ? 2u : slot==0 ? 4u : 0u;
    if(id==128 && slot==1)return 2;
    if(id==140 && slot==0)return 12;
    return 0;
}
static_assert(selectorSlots(109,0)==4 && selectorSlots(109,2)==2 && selectorSlots(128,1)==2 &&
              selectorSlots(140,0)==12 && !selectorSlots(109,1) && !selectorSlots(128,0) &&
              !selectorSlots(140,2) && !selectorSlots(0,0));
static unsigned perSeat(unsigned i,uintptr_t p){
    if(i>=8 || !capacity || !p || sides::roster[i]!=p || !readable(p,0x1248))return 0;
    const auto& choice=cache.choices[i];
    if(!choice.hull || small(p+0xb48)!=choice.model || small(p+0xb4c)!=choice.slot ||
       object(p+0x10)!=choice.klass)return 0;
    const auto slots=cache.sockets[i];
    return (i || slots==capacity) ? slots : 0;
}
static bool validArray(uintptr_t selector,uintptr_t array,unsigned slots){
    return (slots>=1 && slots<=12) && small(selector+0x470)==slots &&
        readable(array,slots*sizeof(uintptr_t));
}
static bool matches(const Pilot& q,unsigned i){
    const auto p=q.own,x=q.selector,y=q.other;
    if(!i||i>=8||!sides::enabled||p!=sides::roster[i]||!y||sides::seat(y)>=8||sides::seat(y)==i||sameLocalSide(i,sides::seat(y))||x==0)return false;
    if(!readable(p,0x1248)||!readable(y,0x1248)||!readable(x,0x850)||!readable(q.weapon,0x3a0))return false;
    if(!local_actor::currentPlane(p)||!local_actor::currentPlane(y)||object(x)!=base+0x25fadd0||
       object(p+0xa50)||object(y+0xa50)||object(x+0x378)!=p||object(x+0x390)!=q.weapon||
       object(p+0x11a8)!=q.weapon||object(x+0x418)||object(x+0x248)!=y||flag(x+0x455)!=1||
       flag(p+0x4e8)!=1||flag(y+0x4e8)!=1||flag(p+0x4ee)||flag(p+0xe15))return false;
    const auto arr=object(x+0x468);
    const unsigned slots=perSeat(i,p);
    if(!validArray(x,arr,slots))return false;
    for(unsigned j=0;j<slots;++j){
        const auto s=object(arr+j*8);
        if(!readable(s,0x128)||object(s+0x30)!=x||object(s+0x28)!=p)return false;
        if(!j && object(s+0x38)!=y)return false;
    }
    return true;
}
static void advance(uintptr_t m,float dt){
    if(!trial.armed||!(dt>0.0f&&dt<0.1f)||!sides::enabled||GetTickCount64()-trial.started>=limitMs||
        !isolated(m,table())||object(m+0x478)!=sides::roster[0])return;
    for(unsigned i=1;i<8;++i){
        auto& q=fleet[i];
        if(!q.running)continue;
        if(!matches(q,i)||q.seconds>=roundSeconds+3.0){q.running=false;++q.stopped;continue;}
        const auto update=reinterpret_cast<void(*)(uintptr_t,float)>(base+0x4cb5d0);
        update(q.selector,dt);
        ++q.updates;
        q.seconds+=dt;
    }
}
static void logState(FILE* f,const uintptr_t* data,unsigned i){
    const auto t=data[1],p=data[2+3*i],x=data[3+3*i],w=data[4+3*i];
    const auto a=object(x+0x468);
    const unsigned slots=perSeat(i,p);
    if(t==100 || t==1176000+i)
        fprintf(f,"SEAT_SEEKER\t%llu\t%u\t%u\t%u\t%u\n",t,i,slots,small(x+0x470),validArray(x,a,slots)?1u:0u);
    if(!validArray(x,a,slots)||!readable(object(a),0x128))return;
    const auto s=object(a);
    auto& q=fleet[i];
    if(t==2000 && i>0){
        q.selector=x;q.own=p;q.other=object(x+0x248);q.weapon=w;
        q.running=matches(q,i);
    }
    if(t>=zeroMs+500 && t<=zeroMs+18000)q.running=false;
    if(i>0 && t==1178000+i && sides::seat(object(x+0x248))<8 && !sameLocalSide(i,sides::seat(object(x+0x248)))){
        q={};
        q.selector=x;q.own=p;q.other=object(x+0x248);q.weapon=w;
        q.running=matches(q,i);
        fprintf(f,"REARMED\t%u\t%u\n",i,q.running?1u:0u);
    }
    fprintf(f,"GUIDE\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%.4f\t%u\n",t,i,
        object(s+0x28)==p?1u:0u,object(s+0x30)==x?1u:0u,flag(s+0x40),sides::seat(object(s+0x38)),
        q.running?1u:0u,q.updates,q.seconds,q.stopped);
}
}
#include "long-hit.inc"
static bool currentPlane(uintptr_t p){
    return object(p)==base+0x2718f38||path::impact::receiver::ownsAudio(p);
}
#include "radar.inc"
static bool start(FILE* f,const uintptr_t* row){
    auto& t=trial;
    if(t.mode || row[7]!=1)return false;
    t.mode=row[0];t.gi=row[1];t.state=row[2];t.mission=row[3];t.world=row[5];
    t.thread=GetCurrentThreadId();
    t.a=object(t.mode+0xa90);t.b=object(t.mode+0xa98);
    if(readable(t.a,0x870)&&readable(t.b,0x48)&&readable(t.mission,0x5c2)){
        fprintf(f,"FLIGHT_CHECK\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%llu\n",
            isolated(t.mode,original),bridge::owns(t.a),bridge::primary(t.a,t.b),flightPhase(t),flag(t.a+0x1e0),
            flag(t.a+0x860),flag(t.a+0x861),flag(t.a+0x863),flag(t.a+0x6cb),flag(t.mission+0x5c1),
            flag(t.mode+0x17c4),object(t.a+0x90)==t.mode,bridge::pool.activationFaults(bridge::room.match),row[8]);
        fflush(f);
    }
    // A stock sortie queues its transition on the first world tick. That
    // tick can already have finished when MissionStateStack becomes readable.
    const bool firstTickDone=flag(t.mode+0x17c4)==1 && readable(t.mission,0x853) &&
        flag(t.mission+0x852)==1 && readable(t.a,0x870) &&
        flag(t.a+0x1e0)>=4 && flag(t.a+0x1e0)<=6 && !bridge::pool.activationFaults(bridge::room.match);
    if(!isolated(t.mode,original) || !readable(t.state,0x29) || !readable(t.mission,0x5c2) ||
       object(t.state)!=base+0x262bd38 || flag(t.mission+0x5c1) || (flag(t.mode+0x17c4) && !firstTickDone) ||
       object(original+tickSlot*8)!=base+0x5aaeb0 || object(original+leaveSlot*8)!=base+0x59c140 ||
       object(original+324*8)!=base+0x59f070 || object(original+338*8)!=base+0x59a6f0 || object(original+339*8))return false;
    if(object(original+287*8)!=base+0x5a3460)return false;
    std::memcpy(t.table,reinterpret_cast<const void*>(original-8),sizeof t.table);
    t.table[tickSlot+1]=reinterpret_cast<uintptr_t>(&tick);
    t.table[leaveSlot+1]=reinterpret_cast<uintptr_t>(&leave);
    t.table[288]=reinterpret_cast<uintptr_t>(&sides::query);
    if(object(original+288*8)!=base+0x59b5f0)return false;
    t.table[289]=reinterpret_cast<uintptr_t>(&path::apply);
    if(!schedule(f,row[8]))return false;
    t.started=GetTickCount64();
    if(!bridge::connect(f,t.mode,t.a,t.b))return false;
    t.armed=exchange(t.mode,original,table());
    if(!t.armed)bridge::pool.unbind(f,t.b);
    else flightLog::begin();
    fprintf(f,"INSTALL\t%u\n",t.armed?1u:0u);
    return t.armed;
}
}
