#include <cmath>
#include <cstddef>
#include "local.hpp"
#include "paths.hpp"
#include "catalog.inc"
#include "evidence-log.hpp"
// Only process-scoped callback registrations survive map travel.
struct AirChoice {unsigned model{},count{},slot{},hull{};uintptr_t klass{};};
struct MatchCache {
    unsigned sockets[8]{},parts[8][8]{},partCount[8]{};
    AirChoice choices[8]{};
    unsigned activeRound{},decisionRound{},event{},alpha{},bravo{};
    uintptr_t registered[7]{};
    uintptr_t states[8]{},seatMode{};
    unsigned boardRound{},boardScore[8]{};
    unsigned tags[8]{};
    unsigned alphaMask{},sideRound{},mapped[8]{},nativePairs[8][8]{},fallback{},refreshes{},unresolved{};
    LONG calls{};
    bool tried{},done{},shown{};
    unsigned played{},selectedModel{},issuedCount{},slot{};
    uintptr_t priorPanel{},priorPawn{},pilot{},sensor{},first{},screen{},initial[4]{};
};
static MatchCache cache;
static unsigned roundNumber=1;
#include "notice.hpp"
static const auto datafile=AC7_FILE(L"transfer.tmp");
static const auto logfile=AC7_FILE(L"wing-meta.tsv");
// One verified length per local instance. Timed samples never overlap lifecycle events.
static ULONGLONG zeroMs{},limitMs{};
static unsigned limitFrames{},roundSeconds{};
static constexpr unsigned maxHits=512;
static bool schedule(FILE* f,uintptr_t seconds){
    if(roundSeconds || (seconds!=75 && seconds!=180 && seconds!=300))return false;
    roundSeconds=static_cast<unsigned>(seconds);
    zeroMs=3000ull+1000ull*roundSeconds;
    limitMs=zeroMs+37100;
    limitFrames=(roundSeconds+52u)*360u;
    fprintf(f,"DURATION\t%u\t%llu\t%llu\t%u\n",roundSeconds,zeroMs,limitMs,limitFrames);
    return true;
}

namespace local_actor {static bool currentPlane(uintptr_t p);}
#include "seat-life.inc"
#include "local-rules.inc"
#include <initializer_list>
#include "round.hpp"
#include "credit-event.hpp"
#include "primary-round.hpp"
#include "local-result.hpp"
#include "report-link.hpp"
#include <cmath>

namespace bridge {
static offline_session::FlightBindings localSession;
static auto& temporary=localSession.round;
static bool shutdown(FILE* f){
    const bool done=localSession.close(GetCurrentThreadId(),f);
    if(f)fprintf(f,"SESSION_CLEAN\t%u\t%u\n",unsigned(done),unsigned(localSession.cleared()));
    return done;
}
}
namespace local_players {
static void confirmed(uintptr_t,unsigned,unsigned,unsigned,uintptr_t,uintptr_t,unsigned,unsigned,uintptr_t);
static void closeTemporary(FILE*);
static void dispatchScore();
static void receiveDebriefs(uintptr_t);
static void observeDebriefs(uintptr_t);
static void captureFlight(uintptr_t);
}
#include "save-queue.hpp"
#include "room.inc"

#include "snapshot.inc"
#include "seat-counts.inc"
#include "participant.inc"
namespace practice {static void stop(uintptr_t);}
#include "parts-session.inc"
namespace flight_interval { static void activity(); }
#include "wing.hpp"
extern "C" __declspec(dllexport) int resultsPre(lua_State*){local_actor::settlement::report("preEnd");return 0;}
extern "C" __declspec(dllexport) int resultsPost(lua_State*){local_actor::settlement::report("postEnd");return 0;}
extern "C" __declspec(dllexport) int resultsView(lua_State*){local_actor::settlement::report("results");return 0;}
#include "native-starts.inc"
#include "damage-list.inc"
#include "local-price.inc"
#include "standings.inc"
#include "team-input.inc"
#include "local-index.inc"


namespace local_players {
static unsigned number(uintptr_t p){unsigned v;std::memcpy(&v,reinterpret_cast<void*>(p),4);return v;}
#include "member-life.inc"
}
#include "temporary.inc"
#include "receive-debriefs.inc"
#include "practice.inc"
// Only native TDM may decide and announce an outcome.
#include "level-observe.inc"
#include "bot-init.inc"
static void pauseState(FILE* f,const char* tag,uintptr_t ms,uintptr_t id){
    if(!readable(ms,0x8b8))return;
    const auto sm=object(ms+0x858),sf=object(ms+0x8a8);
    if(!readable(sm,0xb8)||!readable(sf,0x58)||object(sm)!=base+0x262d058||
        object(sf)!=base+0x2621180||object(sm+0x28)!=sf)return;
    const auto pause=object(sf+0x28);
    if(!readable(pause,0x50))return;
    using Value=unsigned char(*)(uintptr_t);
    using Test=unsigned char(*)(uintptr_t,unsigned char);
    const auto level=reinterpret_cast<Value>(base+0x537310)(sf);
    const auto alt=reinterpret_cast<Value>(base+0x3df440)(pause);
    auto read=reinterpret_cast<Test>(base+(alt?0x3df3e0:0x3df430));
    fprintf(f,"PAUSE\t%s\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            tag,id,level,alt,read(pause,0),read(pause,1),read(pause,2),read(pause,3),
            flag(ms+0x860),small(sf+0x40),flag(sf+0x44),flag(sf+0x48),flag(sf+0x4c),flag(sf+0x50),
            small(sm+0x40),small(sm+0x50),small(sm+0x60),flag(sm+0xb0));
}
// The same end-of-setup operation dispatched by the native multiplayer mission
// after launch. Keep pause ownership and frame timing with the game.
static void displayLocal(FILE* log){
    const auto& t=local_actor::trial;
    if(object(t.state)!=base+0x262bd38 || !readable(t.mission,0x8b8))return;
    const auto pawn=object(t.mode+0x478);
    if(!readable(pawn,0x18d0)||!local_actor::currentPlane(pawn)||
       (object(pawn+0xa50)&&(!readable(object(pawn+0xa50),2088)||
            object(object(pawn+0xa50))!=base+0x263b080||
            object(object(pawn+0xa50)+0x18)!=t.b||
            object(object(pawn+0xa50)+0x20)!=bridge::room.client))||
       object(t.mission+0x638)!=pawn||flag(pawn+0x4e8)!=1)return;
    const auto control=object(pawn+0x18c8);
    if(!readable(control,0x80)||object(control)!=base+0x2715a30)return;
    const auto hud=object(control+0x30);
    const bool link=readable(hud,0x140)&&object(t.mission+0x468)==hud;
    fprintf(log,"HUD_LINK\t%u\t%u\t%u\t%u\n",link,object(control+0x38)==t.mission,flag(control+0x60),flag(control+0x61));
    if(!link || object(control+0x38)!=t.mission || flag(control+0x60))return;
    const auto note=[&](const char* stage){
        fprintf(log,"HUD_MODE\t%s\t%u\t%u\t%u\t%u\t%u\t%u\n",stage,
            flag(control+0x70),flag(control+0x71),flag(control+0x72),flag(control+0x78),
            flag(control+0x79),flag(control+0x7a));
        fflush(log);
    };
    note("initial");
    reinterpret_cast<void(*)(uintptr_t,unsigned char)>(base+0x80f4f0)(control,2);
    note("applied");
    // Only the visibility operation from the end of the stock StartGameSimulation.
    const auto w=object(t.mode+0x4b8);
    if(!readable(w,0x540)||object(w)!=base+0x28c08a8||object(w+0x288)!=t.mode||
        object(w+0x290)!=t.a||object(w+0x298)!=t.b||!readable(object(w+0x2a8),0x40))return;
    reinterpret_cast<void(*)(uintptr_t,unsigned char)>(base+0x4a18e0)(w,1);
    fprintf(log,"START_VISIBLE\t1\n");
}
static void ready(FILE* f){
    const auto& t=local_actor::trial;
    if(!t.armed||!local_actor::isolated(t.mode,local_actor::table())||!readable(t.mission,0x8b8))return;
    const auto sm=object(t.mission+0x858),sf=object(t.mission+0x8a8);
    if(!readable(sm,0xb8)||!readable(sf,0x58)||object(sm)!=base+0x262d058||
       object(sf)!=base+0x2621180||object(sm+0x28)!=sf||!readable(object(sf+0x28),0x50)||
       !readable(object(sf+0x30),0x28)||!readable(object(sm+0x38),8)||small(sm+0x40)!=1||
       object(object(sm+0x38))!=t.state||flag(sf+0x50)!=1||flag(sf+0x51)||flag(t.mission+0x5c1))return;
    fprintf(f,"RELEASE_SETUP\t%u\t%u\n",flag(t.mission+0x852),flag(sf+0x50));
    fflush(f);
    displayLocal(f);
    reinterpret_cast<void(*)(uintptr_t)>(base+0x537590)(sf);
    pauseState(f,"release",t.mission,0);
}
// Select the built-in local mission transition factory variant during one allocation.
// Do not touch mission flags, session data, match metadata, identities or results.
struct Selection {
    uintptr_t mode, mission, factory;
    DWORD thread;
} static pending{};
static void selectState(FILE* log,const uintptr_t* row){
    const auto m=row[0], gi=row[1], factory=row[2], ms=row[3];
    if(pending.factory || local_actor::trial.mode || !readable(m,0x17c8) ||
        !readable(ms,0x8b8) || !readable(factory,0x30) || !readable(row[5],0x148))return;
    local_actor::Trial temp{};
    temp.mode=m;temp.gi=gi;temp.world=row[5];temp.thread=GetCurrentThreadId();
    temp.a=object(m+0xa90);temp.b=object(m+0xa98);
    const bool solo=local_actor::isolated(m,local_actor::original,temp) && object(temp.world+0xf0)==m;
    if(solo)level_observer::sample(log,"setup",0,temp.world,m,gi);
    const bool owner=object(ms+0x8b0)==factory && object(factory+0x20)==ms;
    const bool types=object(ms)==base+0x2615e40 && object(factory)==base+0x262e388;
    const bool local=object(m+0x478)==row[6] && row[6] && !object(ms+0x858);
    fprintf(log,"CHOOSE\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",solo,owner,types,local,
        small(factory+0x28),small(factory+0x2c),flag(ms+0x852));
    if(!solo||!owner||!types||!local||small(factory+0x28)!=1||small(factory+0x2c)||flag(ms+0x852))return;
    if(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(factory+0x2c),1,0)!=0)return;
    pending={m,ms,factory,temp.thread};
    fprintf(log,"FACTORY_LOCAL\t1\n");
}
static void restoreState(FILE* log,const uintptr_t* row){
    const auto ms=row[3];
    if(!ms || !readable(ms,0x8b8))return;
    const auto f=object(ms+0x8b0);
    if(!readable(f,0x30)||object(f)!=base+0x262e388||object(f+0x20)!=ms)return;
    fprintf(log,"OBSERVED\t%u\t%u\t%u\t%u\n",small(f+0x28),small(f+0x2c),flag(ms+0x852),
        readable(row[2],0x29)&&object(row[2])==base+0x262bd38?1u:0u);
    if(f!=pending.factory || pending.mission!=ms || pending.mode!=row[0] || pending.thread!=GetCurrentThreadId())return;
    if(InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(f+0x2c),0,1)==1){
        fprintf(log,"FACTORY_RESTORED\t%u\n",small(f+0x2c));
        pending={};
    }
}
static void examine(FILE* log,LONG n,const uintptr_t* row){
    const auto m=row[0],gi=row[1];
    if(!readable(m,0xad8))return;
    __try{
        if(n==1){
            if(!lobby(log,m,gi))fprintf(log,"NOT_MENU\n");else if(roundNumber==1)verifyHudReaders(log);
            else fprintf(log,"REUSE_WIDGET_SURVEY\t%u\n",roundNumber);
            return;
        }
        if(row[7]==3){selectState(log,row);return;}
        if(n>2)restoreState(log,row);
        if(object(m)==base+0x2645ea0 && object(m+0x450)==gi)pauseState(log,"mode",row[3],n);
        if(m==local_actor::trial.mode && row[7]==2)local_actor::restore(m);
        if(object(m)!=base+0x2645ea0){fprintf(log,"TABLE_CHANGED\n");return;}
        if(row[7]==1){
            if(local_actor::start(log,row)){
                if(row[9]==0x55)cache.alphaMask=static_cast<unsigned>(row[9]);
                ready(log);
            }else fprintf(log,"REFUSED\n");
        }
        if(row[7]==2)local_actor::path::report(log);
        if(row[7]==2){local_actor::sides::report(log,9999);local_index::report(log);}
        if(row[7]==2)fprintf(log,"FINAL_TABLE\t%u\t%u\t%u\n",object(m)==base+0x2645ea0?1u:0u,
            local_actor::trial.ticks,local_actor::trial.requests);
    }__except(EXCEPTION_EXECUTE_HANDLER){fprintf(log,"NO_DATA\t%ld\n",n);}
}
// Only detach on the game thread, after the original leave returned and
// the instance table was verified. No reads of the retired world on replay.
namespace radio_observe { static bool clean(); static bool retire(FILE*); }
static void retireLocal(FILE* f, const uintptr_t* row){
    using namespace local_actor;
    const auto& timer=countdown::timer;
    // The stock clock may reach zero between two local frames (e.g.
    // 74.99266 -> postmatch). Use the same sub-frame allowance as
    // afterRound::owned, only on the verified normal return (phase 17).
    const bool finalTick=timer.elapsed>=timer.span || timer.byScore ||
        (timer.elapsed+0.5>=timer.span && timer.span==roundSeconds &&
         trial.a==bridge::room.manager && readable(trial.a,0x870) &&
         bridge::owns(trial.a) && flag(trial.a+0x1e0)==17);
    fprintf(f,"RETIRE_CLOCK\t%u\t%.6f\t%.6f\t%u\n",
        roundNumber,timer.elapsed,timer.span,unsigned(finalTick));
    if(trial.thread!=GetCurrentThreadId() || !trial.mode || trial.mode!=row[0] ||
       trial.gi!=row[1] || trial.world!=row[5] || trial.armed || trial.ticking ||
       pending.factory || path::nested || !readable(row[0],8) || object(row[0])!=original ||
       !timer.done || timer.active || timer.last!=0 || !finalTick ||
       !local_players::bot_debrief::processedAll || !trial.restored || !bridge::localSession.cleared()){
        fprintf(f,"REPLAY_DENIED\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            roundNumber,trial.armed,trial.ticking,!!pending.factory,path::nested,timer.done,timer.active,
            cache.done,local_players::bot_debrief::processedAll,trial.restored,bridge::localSession.cleared(),object(row[0])==original);
        return;
    }
    if(!local_players::empty() || !path::impact::emptyPool() || practice::live.p || radar::state.attached || radar::state.busy){fprintf(f,"REPLAY_DENIED\trefs\t%u\t%u\t%u\t%u\t%u\n",!local_players::empty(),!path::impact::emptyPool(),!!practice::live.p,radar::state.attached,radar::state.busy);return;}
    if(!radio_observe::retire(f)){fprintf(f,"REPLAY_DENIED\tradio\n");return;}
    if(!bridge::pool.unbind(f,trial.b)){fprintf(f,"REPLAY_DENIED\towner\n");return;}
    radar::state={};
    trial={};countdown::timer={};
    sides::enabled=false;
    sides::calls=sides::answered=0;
    std::memset(sides::roster,0,sizeof sides::roster);
    std::memset(sides::location,0,sizeof sides::location);
    std::memset(sides::totals,0,sizeof sides::totals);
    std::memset(sides::supplied,0,sizeof sides::supplied);
    for(auto& p:seeker::fleet)p={};
    seeker::capacity=0;
    for(auto& h:path::applied)h={};
    for(auto& q:path::flights)q={};
    std::memset(path::renewed,0,sizeof path::renewed);
    std::memset(path::life,0,sizeof path::life);
    path::used=path::visits=path::rejected=path::repeated=0;
    // No UObject owned by the outgoing world may survive as a local
    // dispatch target. Persistent code tables remain process-scoped.
    for(auto& q:path::boosted)q={};
    for(auto& q:path::guns)q=0;
    for(auto& q:path::specials)q=0;
    for(auto& q:path::impact::presentation::shots)q={};
    for(auto& q:path::impact::presentation::titles)q=0;
    path::impact::presentation::submitted=false;
    path::impact::receiver::resetCounters();
    afterRound::lastPhase=0;
    settlement::history={};
    settlement::playerHits={};
    local_players::bot_debrief::resetRound();
    zeroMs=limitMs=0; limitFrames=roundSeconds=0;
    fprintf(f,"RELEASE_VERDICT\t%u\t%u\t%u\t%u\n",
        cache.decisionRound,cache.alpha,cache.bravo,cache.event);
    cache={};
    bool clean=local_players::empty() && !practice::live.seats.round && !practice::live.p && !practice::live.boardHistory.round && !practice::live.boardHistory.samples &&
        !cache.boardRound && !cache.seatMode && !cache.activeRound;
    for(unsigned i=0;i<8;i++)clean=clean && !cache.boardScore[i] && !cache.states[i] && !practice::live.boardHistory.last[i];
    fprintf(f,"BOARD_RESET\t%u\t%u\n",roundNumber,unsigned(clean));
    if(!clean){fprintf(f,"REPLAY_DENIED\tboard\n");return;}
    fprintf(f,"RETIRED_LOCAL\t%u\t%lu\n",roundNumber++,GetCurrentProcessId());
}
extern "C" __declspec(dllexport) int sample(lua_State*){
    auto& index=cache.calls;
    const LONG n=InterlockedIncrement(&index);
    if(n>15)return 0;
    FILE* f=nullptr;
    if(_wfopen_s(&f,datafile,L"rb"))return 0;
    uintptr_t row[10]{};
    const int count=fscanf_s(f,"%llx%llx%llx%llx%llx%llx%llx%llx%llx",&row[0],&row[1],&row[2],&row[3],&row[4],&row[5],&row[6],&row[7],&row[8]);
    if(count==9 && row[7]==1 && fscanf_s(f,"%llx",&row[9])!=1)row[9]=0;
    fclose(f);
    if(count!=9)return 0;
    // AC7 can travel directly from the results screen without invoking
    // Leave on the instance. The PRE callback still owns the old world.
    // Release BEFORE taking the exclusive diagnostics writer.
    if(row[7]==2 && command(row[4])==0x8f2970){
        auto& t=local_actor::trial;
        if(t.armed && !t.ticking && row[0]==t.mode && row[1]==t.gi && row[5]==t.world &&
           t.thread==GetCurrentThreadId() && readable(t.mode,0x17d0) &&
           object(t.mode)==local_actor::table() && object(t.mode+0x450)==t.gi &&
           readable(t.a,0x870) && bridge::owns(t.a)){
            local_actor::mark("PRE_TRAVEL_CLEAN",flag(t.a+0x1e0));
            local_actor::restore(t.mode);
        }
    }
    if(!openEvidence(&f,logfile)){
        if(command(row[4])==0x8f2970){
            if(n==1){
                using namespace local_actor;
                const auto& timer=countdown::timer;
                bool fresh=local_players::empty() && path::impact::emptyPool() && !practice::live.seats.round && !practice::live.p && roundNumber && radio_observe::clean() && !cache.activeRound && !cache.boardRound && !practice::live.boardHistory.round && !practice::live.boardHistory.samples && !cache.decisionRound && !cache.event &&
                    !cache.alpha && !cache.bravo && !cache.done && !cache.shown && !trial.armed &&
                    !trial.mode && !trial.world && !timer.active && !timer.done && !timer.elapsed &&
                    !path::used && !path::nested && !sides::enabled && !radar::state.attached &&
                    !radar::state.busy && !roundSeconds && !seeker::capacity;
                for(unsigned i=0;i<8 && fresh;++i)
                    fresh=!cache.boardScore[i] && !practice::live.boardHistory.last[i] && !cache.states[i] && !path::life[i] && !path::renewed[i] && !sides::roster[i];
                if(fresh)cache.activeRound=roundNumber;
                fprintf(f,"FRESH_ROUND\t%u\t%u\n",roundNumber,fresh?1u:0u);
            }
            if(n==1)fprintf(f,"ROUND_BEGIN\t%u\t%lu\t%u\t%u\t%u\t%u\t%u\n",roundNumber,
                GetCurrentProcessId(),local_actor::path::used,local_actor::trial.armed,
                local_actor::sides::enabled,roundSeconds,local_actor::seeker::capacity);
            examine(f,n,row);
            if(row[7]==2)retireLocal(f,row);
        }
        else fprintf(f,"BUILD_MISMATCH\t%ld\n",n);
        fclose(f);
    }
    return 0;
}
// No writes to components or aircraft. No calls through inspected table entries.
static DWORD method(uintptr_t obj,DWORD k){
    const auto v=object(obj);
    if(v<base+0x2510000 || v>base+0x3557000 || v%8)return 0;
    const auto ptr=object(v+k*8);
    return (ptr>=base+0x1000 && ptr<base+0x2510000)?static_cast<DWORD>(ptr-base):0;
}

#include "hydrate.inc"
// Deliver only the local HUD time-up notification through the game's own event receiver.
// It is independent of session progress, results and rewards. The caller checks the Lua enum.

// Confirm the exact empty-session branch of the stock GameSession callback.
// Never call a session end function, change a session, or change the check result.
static void localFinishCheck(FILE* f,const uintptr_t* data){
    using namespace local_actor;
    const auto m=data[0],ms=data[1];
    if(!data[34] || ms<zeroMs+3500 || ms>zeroMs+16500 || ms%500!=0 || !isolated(m,table()) || !trial.armed || !countdown::timer.done ||
       (!countdown::timer.byScore && countdown::timer.elapsed<countdown::timer.span) || countdown::timer.last!=0 ||
       object(table()+258*8)!=base+0x1792c80 || object(table()+261*8)!=base+0x17a7d50 ||
       object(table()+262*8)!=base+0x17a0740 || object(table()+265*8)!=base+0x179a6f0)return;
    for(unsigned i=0;i<8;++i){
        const auto p=data[2+i*3];
        if(p!=sides::roster[i] || !readable(p,0x1258) || !local_actor::currentPlane(p) ||
           object(p+0xa50)||flag(p+0x4e8)!=1||flag(p+0xe15)!=1)return;
    }
    const auto session=object(m+0x3b8);
    if(!readable(session,0x380) || session!=data[29] || object(session)!=base+0x2d62280 ||
       object(object(session)+222*8)!=base+0x179a750 || object(object(session)+39*8)!=base+0x15632f0)return;
    using World=uintptr_t(*)(uintptr_t);
    const auto w=reinterpret_cast<World>(base+0x15632f0)(session);
    if(w!=trial.world)return;
    using GetInterface=uintptr_t(*)();
    const auto iface=reinterpret_cast<GetInterface>(base+0x189d010)();
    if(!readable(iface,0x28) || object(iface)!=base+0x3187a08 ||
       object(object(iface)+84*8)!=base+0x2151770)return;
    using Exists=unsigned char(*)(uintptr_t,uintptr_t,uintptr_t);
    const auto present=reinterpret_cast<Exists>(base+0x2151770)(iface,w,object(session+0x378));
    fprintf(f,"SESSION_TEST\t%llu\t%u\t%u\n",ms,static_cast<unsigned>(present),isolated(m,table())?1u:0u);
}

static void timeUp(FILE* f,const uintptr_t* data){
    using namespace local_actor;
    // This branch only observes the timer. Never publish a local winner or end a match.
    if(!cache.done && data[1]>=zeroMs && countdown::timer.done && data[0]==trial.mode){
        cache.done=true;
        fprintf(f,"LOCAL_CLOCK_OBSERVED\t%llu\t%u\n",data[1],unsigned(flag(trial.mode+0xac8)));
    }
}
#include "state-watch.inc"
#include "radio-observe.inc"
#include "local-limit.inc"

static bool reconnectLocalPilot(FILE* f,const uintptr_t* data){
    using namespace local_actor;
    const auto& t=trial;
    const uintptr_t m=data[0],p=data[2],pc=data[33],state=cache.states[0];
    if(data[1]!=1176000 || !t.armed || t.ticking || GetCurrentThreadId()!=t.thread ||
       !countdown::timer.active || countdown::timer.done || t.mode!=m || !readable(m,0x1800) ||
       object(m)!=table() || bridge::pool.liveMode!=m || object(m+0xa90)!=t.a ||
       !readable(t.world,0x148) || object(t.world+0xf0)!=m || object(t.world+0x140)!=t.gi ||
       object(m+0x450)!=t.gi || !readable(t.gi,0x38) || !readable(object(t.gi+0x30),8) ||
       flag(object(t.gi+0x30))!=1 || flag(m+0xac8) || !bridge::primary(t.a,t.b) ||
       !bridge::owns(t.a) || !bridge::same(bridge::room.match) || object(t.a+0x80)!=m ||
       object(t.a+0x90)!=m || flag(t.a+0x863) || flag(t.a+0x6cb) ||
       small(m+0x408)!=1 || small(m+0x40c)!=7 || !pc || pc!=cache.pilot ||
       !readable(p,0x18d0) || !readable(pc,0x390) || !state || p==sides::roster[0] ||
       object(pc+0x370)!=p || object(p+0x3a0)!=pc || object(pc+0x388)!=state ||
       object(p+0x388)!=state || object(m+0x478)!=p || !local_actor::currentPlane(p))return false;
    auto q=bridge::pool.session(),g=bridge::room.match;
    if(object(g+0x18)!=q || object(g+0x400)==UINTPTR_MAX || object(g+0x408)==UINTPTR_MAX ||
       small(q+0x34)!=8 || object(q+0x38)!=object(q+0x40) ||
       !bridge::pool.verify(f,t.a,g,m))return false;
    bool reset=object(m+0xa98)==t.b;
    if(!reset)return false;
    const bool ok=isolated(m,table());
    fprintf(f,"PILOT_ROOM\t%u\t%u\t%u\n",t.ticks,unsigned(reset),unsigned(ok));fflush(f);
    return ok;
}

// Local map travel skips AC7's menu -> gameplay timer notifications.
// Pair the stock notifications around an actual standalone match. Leave
// room limits, periods spent in the lobby and all other sessions alone.
namespace flight_interval {
static unsigned ownerRound{};
static bool supported(uintptr_t a){
    if(!bridge::owns(a)||!bridge::same(bridge::room.match)||!bridge::Stock::version())return false;
    static const unsigned char enter[]={0x80,0x79,0x08,0x00,0x74,0x33,0x80,0x79,0x30,0x00,0x75,0x2d};
    static const unsigned char leave[]={0x80,0x79,0x08,0x00,0x74,0x45,0x80,0x79,0x30,0x00,0x74,0x3f};
    return !std::memcmp(reinterpret_cast<void*>(base+0x555570),enter,sizeof enter)&&
           !std::memcmp(reinterpret_cast<void*>(base+0x555840),leave,sizeof leave)&&
           flag(a+0x6d8)==1&&flag(a+0x700)<=1;
}
// During a local flight, AC7 can finish the menu's own interval at a
// later handoff (sortie, spawn, debrief). Follow that transition only
// while we still own the outgoing match. Never refresh an idle lobby.
static unsigned calls{},previousPhase{},sampled{};
static void activity(){
    const auto& t=local_actor::trial;
    const auto& timer=local_actor::countdown::timer;
    const auto a=t.a;
    if(!t.armed||t.ticking||(!timer.active&&!timer.done)||t.thread!=GetCurrentThreadId()||
       t.mode!=bridge::pool.liveMode||cache.activeRound!=roundNumber||
       (ownerRound&&ownerRound!=roundNumber))return;
    const unsigned phase=flag(a+0x1e0);
    if(phase<9||phase>16)return;
    const bool edge=flag(a+0x700)==0;
    if(!edge&&phase==previousPhase&&t.ticks-sampled<3600)return;
    if(!supported(a))return;
    if(edge){
        reinterpret_cast<void(*)(uintptr_t)>(base+0x555570)(a+0x6d0);
        if(!flag(a+0x700))return;
        ownerRound=roundNumber;
        ++calls;
    }
    if((edge&&calls<6)||phase!=previousPhase||t.ticks-sampled>=3600){
        previousPhase=phase;sampled=t.ticks;
        FILE* f=nullptr;
        if(!openEvidence(&f,logfile)){
            if(edge&&calls==1)fprintf(f,"FLIGHT_INTERVAL_BEGIN\t%u\t1\n",roundNumber);
            fprintf(f,"ROOM_ACTIVITY\t%u\t%u\t%u\t%.3f\t%.3f\t%llu\t%llu\n",roundNumber,phase,calls,
                timer.elapsed,*reinterpret_cast<const double*>(a+0x6e0),object(a+0x6f0),object(a+0x6f8));
            fclose(f);
        }
    }
}
static bool leave(FILE* f,uintptr_t a){
    if(!ownerRound)return true;
    if(ownerRound!=bridge::localSession.generation||ownerRound+1!=roundNumber||!supported(a))return false;
    if(flag(a+0x700))reinterpret_cast<void(*)(uintptr_t)>(base+0x555840)(a+0x6d0);
    if(flag(a+0x700))return false;
    fprintf(f,"FLIGHT_INTERVAL_END\t%u\t%llu\n",ownerRound,object(a+0x6f0));
    ownerRound=0;calls=previousPhase=sampled=0;
    return true;
}
}
static void view(FILE* log,const uintptr_t* data){
    __try{
        const auto mode=data[0];
        if(data[1]==1176000 && !reconnectLocalPilot(log,data)){fprintf(log,"PILOT_ROOM_SKIPPED\n");fflush(log);}
        if(!local_actor::trial.armed || !local_actor::isolated(mode,local_actor::table()) || object(mode+0x478)!=data[2])return;
        if(data[1]==100)local_actor::path::impact::presentation::catalog(log,data+112+4*data[35]);
        if(data[1]==1179000){
            if(data[2]!=local_actor::sides::roster[0] || !local_actor::countdown::timer.active || !data[35])return;
            for(unsigned k=0;k<data[35];++k)if(!data[37+3*k] || !data[38+3*k])return;
            fprintf(log,"LOSS_FLIGHTS\t%.5f\t%llu\n",local_actor::countdown::timer.elapsed,data[35]);
            local_actor::path::observe(log,data);
            return;
        }
        local_actor::path::observe(log,data);
        stateWatch(log,data);
        radio_observe::record(log,data);
        level_observer::sample(log,"live",data[1],local_actor::trial.world,mode,local_actor::trial.gi);
        local_actor::countdown::begin(log,mode,data[1]);
        local_actor::countdown::sample(log,mode,data[1]);
        timerObservation(log,mode,data[1]);
        if(data[1]>=2000)inspectNotice(log,data);
        if(local_actor::countdown::timer.active && local_actor::isolated(mode,local_actor::table()))startClockAnimation(log,mode,data[1]);
        pauseState(log,"time",local_actor::trial.mission,data[1]);
        const auto& t=local_actor::trial;
        // Observe the menu/game manager identity without invoking its lazy getter.
        // No object addresses or identifier values go into the log.
        const uintptr_t global=base+0x3a5f378;
        MEMORY_BASIC_INFORMATION page{};
        unsigned match=2;
        if(VirtualQuery(reinterpret_cast<void*>(global),&page,sizeof page) &&
            page.Type==MEM_IMAGE && page.AllocationBase==reinterpret_cast<void*>(base) &&
            page.State==MEM_COMMIT && !(page.Protect&PAGE_GUARD) &&
            ((page.Protect&255)==PAGE_READWRITE || (page.Protect&255)==PAGE_WRITECOPY ||
             (page.Protect&255)==PAGE_READONLY) &&
            global+8<=reinterpret_cast<uintptr_t>(page.BaseAddress)+page.RegionSize)
            match=object(global)==t.a?1u:0u;
        fprintf(log,"MODE_FLOW\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",data[1],
            match,t.ticks,t.requests,t.tailCalls,t.singleTail,flag(t.a+0x860),flag(t.a+0x861),
            flag(t.a+0x863),flag(mode+0xb40));
        const auto hasTime=[](uintptr_t stamp)->unsigned{return stamp && stamp!=UINTPTR_MAX ? 1u:0u;};
        fprintf(log,"MATCH_INPUT\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",data[1],
            object(t.a+0x3a0)?1u:0u,flag(t.a+0x1e0),small(t.b+0x20),small(t.b+0x34),
            hasTime(object(mode+0xab0)),hasTime(object(mode+0xaa8)),object(mode+0xea8)?1u:0u,flag(t.mission+0x852));

        local_actor::settlement::accuracy(log,"sample",static_cast<unsigned>(data[1]),local_actor::settlement::snapshotInput());
        sampleParticipant(log,"clock",static_cast<unsigned>(data[1]),mode,t.a,t.b);
        offline_snapshot::sample(log,static_cast<unsigned>(data[1]));
        unsigned attached=0;
        for(const auto ai:cache.registered)if(ai && readable(ai,0x390) && object(ai+0x370) && object(ai+0x388))++attached;
        fprintf(log,"ENGINE_ROSTER\t%llu\t%u\t%u\t%u\t%u\t%u\n",data[1],
           small(mode+0x408),small(mode+0x40c),small(mode+0x404),small(mode+0x414),attached);
        auto& priorPanel=cache.priorPanel; auto& priorPawn=cache.priorPawn;
        for(unsigned i=0;i<8;++i){
            const auto p=data[2+i*3],x=data[3+i*3],w=data[4+i*3];
            if(!readable(p,0x1248)||!readable(x,0x850)||!readable(w,0x3a0)||object(x+0x390)!=w||object(p+0x11a8)!=w)return;
            if(!local_actor::currentPlane(p) || object(x)!=base+0x25fadd0 || object(x+0x378)!=p)return;
            auto& selectedModel=cache.selectedModel; auto& issuedCount=cache.issuedCount;
            if(!i && data[1]==100 && !selectedModel && !issuedCount){
                const unsigned id=small(p+0xb48), issued=small(w+0x138);
                fprintf(log,"PLANE_START\t%u\t%u\n",id,issued);
                if(local_catalog::allowed(id,issued)){
                    selectedModel=id;issuedCount=issued;
                    const auto sw=data[37+3*data[35]];
                    if(sw>2)return;
                    cache.slot=static_cast<unsigned>(sw);
                    const unsigned size=small(x+0x470);
                    fprintf(log,"SELECTOR_MEASURED\t%u\t%u\n",id,size);
                    const unsigned expected=size>=1 && size<=12 ? size : 0;
                    if(small(x+0x470)==expected){
                        local_actor::seeker::capacity=expected;
                        fprintf(log,"SELECTOR_SIZE\t%u\t%u\n",id,expected);
                    }
                }
            }
            auto& pilot=cache.pilot; auto& sensor=cache.sensor; auto& first=cache.first; auto& screen=cache.screen;
            if(data[1]==100 || data[1]==1176000+i){
                auto& item=cache.choices[i];
                const unsigned model=small(p+0xb48),count=small(w+0x138),slot=small(p+0xb4c);
                const unsigned hull=local_actor::path::impact::health(p);
                const auto gun=data[40+data[35]*4+i];
                const auto ownedGun=gun && object(w+0x250)==p && readable(gun,32) && gun==object(w+0x120);
                fprintf(log,"GUN_TYPE\t%u\t%u\t%u\t%u\n",i,model,ownedGun,gun==object(w+0x120));
                local_actor::path::guns[i]=ownedGun?gun:0;
                // PlayerWeaponActivator.SpecialWeaponClass (UE property offset 504).
                const auto sp=readable(w,0x258)&&object(w+0x250)==p?object(w+0x1f8):0;
                local_actor::path::specials[i]=sp&&readable(sp,32)?sp:0;
                fprintf(log,"SPECIAL_TYPE\t%u\t%u\t%u\t%u\n",i,model,slot,local_actor::path::specials[i]!=0);
                fprintf(log,"SEAT_PLANE\t%llu\t%u\t%u\t%u\t%u\t%u\n",data[1],i,model,count,slot,hull);
                if(!local_catalog::allowed(model,count) || slot>2 || hull<500 || hull>2000 || hull%10)return;
                const unsigned slots=small(x+0x470);
                if(slots<1 || slots>12)return;
                if(data[1]==100){
                    cache.sockets[i]=slots;
                    const auto itemList=data+48+data[35]*4+8*i;
                    if(!part_trial::parse(i,model,itemList))return;
                    fprintf(log,"EQUIP_PLAN\t%u\t%u\t%u\t%u\t%u\n",i,model,slot,slots,cache.partCount[i]);
                }else if(cache.sockets[i]!=slots || item.hull!=hull)return;
                if(data[1]==100){
                    item={model,count,slot,hull,object(p+0x10)};
                    local_actor::sides::roster[i]=p;
                }else if(item.model!=model || item.count!=count || item.slot!=slot || item.klass!=object(p+0x10))return;
            }
            if(!i && ((data[1]==3000 && !pilot) || (data[1]==1177001 && pilot==data[33] && screen==data[26] &&
               local_actor::sides::roster[0]==p && object(x+0x410)==mode && readable(p,0x18d0) &&
               readable(object(p+0x18c8),0x80) && object(object(p+0x18c8)+0x30)==screen)) && readable(data[33],0x378) && object(data[33]+0x370)==p &&
               readable(data[26],0x470) && object(x+0x418)==data[26] && object(t.mission+0x638)==p){
                if(data[1]==1177001)local_actor::radar::rebind(log,p,x);
                pilot=data[33];sensor=x;first=p;screen=data[26];
                priorPawn=p;
                if(readable(p,0x18d0))priorPanel=object(p+0x18c8);
                fprintf(log,"OWNER_CACHE\t%u\t%u\t%u\n",object(x+0x410)==mode,object(p+0x3a0)==pilot,object(w+0x258)==screen);
            }
            if(data[1]==1176000+i && local_actor::sides::roster[i]!=p){
                if(!i && (!readable(t.mission,0x640)||object(t.mission+0x638)!=p||
                   object(mode+0x478)!=p||!selectedModel||!issuedCount||small(p+0xb48)!=selectedModel||small(w+0x138)!=issuedCount||
                   first!=local_actor::sides::roster[0] || pilot!=data[33] || screen!=data[26]))return;
                unsigned hits=0,damage=0;
                local_actor::path::LifeHealth health{cache.choices[i].hull};
                for(unsigned k=0;k<local_actor::path::used;++k){
                    const auto& h=local_actor::path::applied[k];
                    if(h.target==i && h.life==local_actor::path::life[i] && h.victim==local_actor::sides::roster[i] && h.credited()>0){
                        ++hits;
                        health.observe(h.before10,h.after10,h.amount,h.credited());
                        damage+=static_cast<unsigned>(h.credited()*10.0f+0.5f);
                    }
                }
                const auto hull=cache.choices[i].hull;
                fprintf(log,"RESPAWN_BALANCE\t%u\t%u\t%u\t%u\t%u\n",i,local_actor::path::life[i],hits,damage,hull);
                fprintf(log,"RESPAWN_HISTORY\t%u\t%u\t%u\t%u\n",i,health.count,health.left,unsigned(health.consistent));
                if(damage!=hull || !health.depleted(hull,hits) || local_actor::sides::seat(p)!=8 || flag(p+0x4e8)!=1 ||
                    object(p+0xa50) || object(w+0x250)!=p)return;
                if(!local_actor::path::impact::retire(log,i,3))return;
                local_actor::sides::roster[i]=p;
                local_actor::path::renewed[i]=true;
                ++local_actor::path::life[i];
                fprintf(log,"LIFE\t%u\t%u\n",i,local_actor::path::life[i]);
                fprintf(log,"REBOUND\t%u\n",i);
                if(!i && pilot && pilot==data[33] && screen==data[26] && readable(sensor,0x850) &&
                  readable(first,0x1248) && readable(pilot,0x378) && readable(screen,0x470) &&
                  object(sensor)==object(x) && sensor!=x && first!=p && object(sensor+0x378)==first){
                    fprintf(log,"OWNER_RECHECK\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                      object(sensor+0x410)==mode,object(sensor+0x418)==screen,object(x+0x410)==0,object(x+0x418)==0,
                      object(pilot+0x370)==p,object(p+0x3a0)==pilot,object(w+0x258)==screen,flag(first+0x4e8));
                    fflush(log);
                    fprintf(log,"CACHE_KIND\t%u\t%u\t%u\t%u\n",object(sensor+0x410)==0,object(sensor+0x410)==mode,object(sensor+0x410)==t.gi,object(sensor+0x410)==t.mission);
                    if(object(sensor+0x410)==mode && object(sensor+0x418)==screen && !object(x+0x410) &&
                       !object(x+0x418) && object(pilot+0x370)==p && object(p+0x3a0)==pilot &&
                       object(w+0x258)==screen && !flag(first+0x4e8) && object(t.mission+0x468)==screen &&
                       object(base+0x25fadd0+93*8)==base+0x4c2dd0){
                        // Same TDM mode and seven FLinearColor values cached at component BeginPlay.
                        std::memcpy(reinterpret_cast<void*>(x+0x500),reinterpret_cast<const void*>(sensor+0x500),0x70);
                        *reinterpret_cast<uintptr_t*>(x+0x410)=mode;
                        fprintf(log,"SENSOR_OWNER\t1\n");
                        fflush(log);
                    }
                }
            }
            if(local_actor::sides::roster[i]!=p)return;
            fprintf(log,"LINK\t%llu\t%u\t%u\n",data[1],i,object(p+0xa50)?1u:0u);
            if(!readable(w,0x440))return;
            const auto rack=object(w+0x260);
            const bool ok=object(w+0x250)==p && readable(rack,0x100) && small(rack+0xf8)>=3
                && small(rack+0xf8)<32 && readable(object(rack+0xf0),0x198)
                && !flag(w+0x2a0) && !flag(w+0x2a1) && !flag(p+0x4ee);
            fprintf(log,"RACK\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",data[1],i,ok?1u:0u,
                object(w+0x250)==p?1u:0u,readable(rack,0x100)?small(rack+0xf8):0u,
                flag(w+0x2a0),flag(w+0x2a1),flag(w+0x2a5),flag(p+0xb52),object(w+0x410)?1u:0u,object(w+0x430)?1u:0u);
            if(ok){
                const auto row=object(rack+0xf0)+0x88;
                fprintf(log,"LOADOUT\t%llu\t%u\t%d\t%d\t%d\t%d\t%d\t%u\t%u\t%u\t%u\n",data[1],i,
                    *reinterpret_cast<const int*>(w+0x128),*reinterpret_cast<const int*>(w+0x138),
                    *reinterpret_cast<const int*>(w+0x200),*reinterpret_cast<const int*>(row+8),
                    *reinterpret_cast<const int*>(row+12),object(row+0x40)?1u:0u,object(w+0x258)?1u:0u,
                    object(w+0x398)?1u:0u,object(p+0xa50)?1u:0u);
            }
            local_actor::seeker::logState(log,data,i);
            const auto ref=object(x+0x378);
            fprintf(log,"BIND\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",data[1],i,
                ref==p?1u:ref?2u:0u,object(x+0x418)?1u:0u,small(x+0x470),small(x+0x3a0),flag(p+0x4e8),flag(p+0x4ee),
                flag(p+0xe15),flag(x+0x455),flag(x+0x6dc),small(x+0x3b8),small(x+0x3d8));
            if(data[1]==600){
                fprintf(log,"CLASS\t%u\t%llX\t%llX\t%lX\t%lX\t%lX\n",i,object(p)-base,object(x)-base,
                    method(p,212),method(p,249),method(p,279));
            }
        }
        if(data[1]==100 || (data[1]>=1176000 && data[1]<=1176007) || data[30]==255){
            local_index::refresh(log,mode,data[1]);
        }
        if(data[1]==100) local_actor::sides::enabled=true;
        if(data[1]==1177000 && local_actor::path::renewed[0] && object(t.mission+0x638)==data[2] &&
          object(data[3]+0x410)==mode && object(data[3]+0x418)==data[26] && readable(data[2],0x18d0)){
            const auto control=object(data[2]+0x18c8);
            if(readable(control,0x80)){
                fprintf(log,"REJOIN_PANEL\t%u\t%u\t%u\t%u\n",object(control)==base+0x2715a30,
                  object(control+0x30)==data[26],object(control+0x38)==t.mission,flag(control+0x60));
                fflush(log);
                const auto hud=data[26];
                if(readable(priorPawn,0x18d0) && !flag(priorPawn+0x4e8) && priorPanel==object(priorPawn+0x18c8) &&
                   readable(priorPanel,0x80) && priorPanel!=control && object(priorPanel)==base+0x2715a30 &&
                   object(control)==object(priorPanel) && object(priorPanel+0x30)==hud && !object(control+0x30) &&
                   flag(control+0x60)==1 && object(control+0x38)==t.mission && object(priorPanel+0x38)==t.mission &&
                   object(t.mission+0x468)==hud && readable(hud,0x470) && object(hud+0x468)==data[27] &&
                   readable(data[33],0x378) && object(data[33]+0x370)==data[2] && object(data[2]+0x3a0)==data[33]){
                    // PlayerHUDModeManager's native delegate unbind/bind and local display policy.
                    auto bind=reinterpret_cast<void(*)(uintptr_t,uintptr_t)>(base+0x80f560);
                    bind(priorPanel,0);
                    fprintf(log,"PANEL_DETACH\t%u\n",!object(priorPanel+0x30));fflush(log);
                    if(!object(priorPanel+0x30) && local_actor::isolated(mode,local_actor::table())){
                        bind(control,hud);
                        fprintf(log,"PANEL_BIND\t%u\n",object(control+0x30)==hud);fflush(log);
                        if(object(control+0x30)==hud)
                            reinterpret_cast<void(*)(uintptr_t,unsigned char)>(base+0x80f880)(control,0);
                    }
                }
                displayLocal(log);
            }
        }
        if(data[1]==600){
            hydrate(log,mode);
            starts::collect(log,mode);
        }
        if(data[1]>=5000 && data[1]<=9500){
            for(unsigned k=0;k<local_actor::path::used;++k){
                const auto& h=local_actor::path::applied[k];
                if(h.credited()>0)
                    fprintf(log,"APPLIED\t%llu\t%u\t%u\t%u\t%.3f\n",data[1],k+1,h.source,h.target,h.credited());
            }
        }


        local_actor::radar::sync(log,data[36+3*data[35]],data[1],data[3]);
        if(data[1]>=3000 && data[1]<183000)
            local_actor::radar::observe(data[2],data+119+4*data[35]);
        const auto stage=static_cast<unsigned>(data[38+4*data[35]]);
        const bool tracked=data[1]>=3000 && !cache.shown && practice::sync(log,data,stage);
        if(tracked && data[1]>=1176000 && data[1]<=1176007){
            unsigned mask=0;
            if(!bridge::same(practice::live.p) ||
               !bridge::pool.verify(log,local_actor::trial.a,practice::live.p,mode)){
                fprintf(log,"FRAME_ROSTER_MISMATCH\t%llu\n",data[1]);
                return;
            }
            if(!local_actor::countdown::timer.active && local_actor::countdown::timer.done)
                fprintf(log,"POST_CLOCK_LIFE\t%llu\n",data[1]);
            else for(unsigned seat=0;seat<8;++seat){
                if(data[1]!=1176000+seat)continue;
                if(local_actor::path::impact::spawnFrame(log,mode,seat,data[1])){
                    mask|=1u<<seat;
                    if(!local_players::airframe(log,mode,seat)){
                        fprintf(log,"MEMBER_ERROR\tframe\t%u\n",seat);
                        practice::live.usable=false;
                    }
                }
            }
            fprintf(log,"LIFE_SEATS\t%llu\t%u\n",data[1],mask);
        }
        // Only the native mode decides and announces the outcome.
        // Return verified totals until the actual local end. Lua also checks
        // the mode state, HUD ownership and visibility before any render call.
        if(tracked && !cache.shown && data[1]>=5000 && data[1]<=zeroMs+16500 && data[1]%500==0){
            const auto& s=practice::live;
            FILE* response=nullptr;
            if(!_wfopen_s(&response,AC7_FILE(L"planes.tmp"),L"wb")){
                fprintf(response,"METER %u %llu %u %u %u %u\n",s.round,data[1],s.alpha,s.bravo,s.winner,s.goal);
                fclose(response);
            }
        }
        if(data[30]==254 && (!tracked || practice::live.goal==1))pointLimit(log,data);
        timeUp(log,data);
        localFinishCheck(log,data);
        local_actor::sides::report(log,data[1]);
    }__except(EXCEPTION_EXECUTE_HANDLER){fprintf(log,"READ_FAILED\n");}
}
extern "C" __declspec(dllexport) int compare(lua_State*){
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"planes.tmp"),L"rb"))return 0;
    uintptr_t data[120+64*4+24*2]{};
    for(unsigned k=0;k<36;++k)if(fscanf_s(f,"%llx",&data[k])!=1){fclose(f);return 0;}
    if(data[35]>64){fclose(f);return 0;}
    const auto next=120+4*data[35];
    for(unsigned k=36;k<next;++k)if(fscanf_s(f,"%llx",&data[k])!=1){fclose(f);return 0;}
    if(data[next-1]>24){fclose(f);return 0;}
    for(auto k=next;k<next+2*data[next-1];++k)if(fscanf_s(f,"%llx",&data[k])!=1){fclose(f);return 0;}
    fclose(f);
    if(!openEvidence(&f,logfile)){
        view(f,data);
        fclose(f);
    }
    return 0;
}

// A return to the room is not a request to create or destroy an SNL
// client. Rebuild the per-flight bindings with a new serial and the eight
// already owned pairs. Do not touch the retired game mode here.
namespace bridge {
// A retained host does not repeat the normal create-room path. Let AC7
// retire the eight processed reports and reload its evaluation tables.
// Only after the old world retired, the save went idle and a checkpoint
// was confirmed. Never rewrite a report, history entry, or result flag.
static bool newCollectorRound(FILE* f,Ptr gi){
    if(!gi||!available(gi,0x600)||!available(object(gi+0x4c0),0xa0)||
       !available(object(gi+0x5f8),0x5f8)||byteAt(base+0x55c500)!=0xc3||
       byteAt(base+0x55bee5)!=0x48||byteAt(base+0x54e1f6)!=0xe8||
       byteAt(base+0x55bee9)!=0xe8)return false;
    const auto data=object(gi+0x4c0);
    const auto c=reinterpret_cast<Ptr(*)()>(base+0x3cc610)();
    if(c!=base+0x3a4b5c0||!available(c,0x328)||object(c+0x28)!=gi||
       !available(object(data+0x80),0x30)||!available(object(data+0x88),0x30)||
       !available(object(data+0x98),0x30))return false;
    const auto length=value(c+0x138),cap=value(c+0x13c);
    const auto done=byteAt(c+0x20);
    fprintf(f,"REPORTS_AT_RETURN\t%u\t%u\t%u\t%u\n",roundNumber-1,length,cap,done);
    fflush(f);
    if(length>cap||cap>4096)return false;
    if(length||done){
        if(length!=8||done!=1||!pool.managed())return false;
        reinterpret_cast<void(*)(Ptr,Ptr)>(base+0x55bed0)(c,gi);
    }
    const bool ok=object(c+0x28)==gi&&!value(c+0x138)&&!byteAt(c+0x20)&&pool.managed();
    fprintf(f,"REPORTS_NEXT\t%u\t%u\t%u\t%u\n",roundNumber,value(c+0x138),byteAt(c+0x20),unsigned(ok));
    fflush(f);
    return ok;
}
static unsigned resumeRoom(FILE* f){
    if(room.owner!=GetCurrentThreadId()||!room.entered||room.released||stableReturns!=2||
       !owns(room.manager)||!localSession.cleared()||!startingInstance)return 1;
    const auto a=room.manager,b=room.session,p=room.match,h=room.client,m=object(a+0x80);
    if(!available(m,0x1050)||object(m)!=base+0x266fae0||object(m+0xa90)!=a||object(m+0xa98)!=b||
       object(a+0x78)!=startingInstance||byteAt(a+0x1e0)!=2||!same(p)||!Stock::version()||
       save_queue::status(startingInstance,available)!=save_queue::State::idle)return 2;
    const unsigned total=history(startingInstance);
    fprintf(f,"POST_HISTORY\t%u\t%u\t%u\t%lu\n",localSession.generation,baseline,total,GetCurrentProcessId());
    fprintf(f,"REARM_CHECK\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        roundNumber,localSession.generation,!!pool.liveMode,byteAt(a+0x370),byteAt(a+0x310),byteAt(m+0xffc),
        unsigned(object(a+0x1b0)==m),unsigned(object(h+0x170)),pool.activationFaults(p),byteAt(p+0x3f7),byteAt(p+0x418));
    fflush(f);
    if(total==UINT32_MAX||roundNumber!=localSession.generation+1||pool.liveMode||pool.preTravelOnly||
       byteAt(a+0x370)||local_actor::trial.armed||cache.activeRound||roundSeconds)return 3;
    if(!pool.verify(f,a,p,m))return 4;
    offline_seats::Binding seats{};
    if(!seats.bind(reinterpret_cast<const unsigned char*>(p),roundNumber,b,h))return 5;
    per_match::Owner owners[8]{};
    Ptr players[8]{},clients[8]{};
    if(!local_snl::members(players,clients))return 6;
    for(unsigned i=0;i<8;i++){
        if(clients[i]!=pool.at(i)||players[i]!=pool.members[i]||!pool.ownsPilot(i,players[i]))return 7;
        owners[i]={clients[i],players[i]};
        fprintf(f,"REARM_SEAT\t%u\t%u\t%u\n",i,byteAt(players[i]+0xd0),byteAt(players[i]+0x200));
    }
    offline_session::FlightBindings next{};
    next.generation=roundNumber;
    if(!next.prepare(GetCurrentThreadId(),a,b,p,h,owners))return 8;
    if(!flight_interval::leave(f,a))return 17;
    if(!newCollectorRound(f,startingInstance))return 16;
    if(!local_snl::rearm(a,b,p,m,roundNumber))return 9;
    // Only the same stock lobby preparation used at first admission.
    // No registration, rank data or player history is written here.
    if(!pool.managed()||byteAt(base+0x56d9e1)!=0xc3||byteAt(base+0x566515)!=0xe9)return 10;
    reinterpret_cast<void(*)(Ptr,unsigned char)>(base+0x56d980)(p,1);
    if(!pool.managed()||byteAt(p+0x3f8)!=1)return 11;
    reinterpret_cast<void(*)(Ptr)>(base+0x566410)(p);
    if(!pool.managed()||byteAt(b+0x1a8))return 12;
    for(unsigned i=1;i<8;i++){
        const Ptr u=players[i];
        if(!pool.ownsPilot(i,u)||object(u+0xa0)!=m)return 13;
        if(byteAt(u+0xd0)!=2)reinterpret_cast<void(*)(Ptr,unsigned char)>(base+0x58a600)(u,2);
        if(!pool.managed()||!pool.ownsPilot(i,u)||byteAt(u+0xd0)!=2)return 14;
    }
    if(!pool.verify(f,a,p,m))return 15;
    localSession=next;
    pool.seats=seats;
    pool.preTravelOnly=true;
    pool.descriptor=object(p+0x3b0);pool.descriptorTail=object(p+0x3b8);
    baseline=total;stableReturns=0;
    return 0;
}
}
extern "C" __declspec(dllexport) int restartRound(lua_State*){
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"room.tsv"),L"ab"))return 0;
    const unsigned why=bridge::resumeRoom(f);
    fprintf(f,"REARM_RESULT\t%u\t%u\t%lu\n",roundNumber,why,GetCurrentProcessId());
    fclose(f);return 0;
}
