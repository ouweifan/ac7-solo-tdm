// Borrow the match already published by the standalone host. Ownership of
// the eight registered members remains with the primary session throughout.
namespace practice {
using Allocate=void*(*)(size_t);
using Construct=void*(*)(void*,uintptr_t);
using Destroy=void*(*)(void*,unsigned);
using Compare=unsigned(*)(const void*,unsigned);
using Reached=unsigned char(*)(const void*);

struct Active {
    uintptr_t p{},mode{};
    unsigned round{},stage{},baseline{},alpha{},bravo{},samples{},winner{},goal{};
    bool usable{};
    board::Series boardHistory{};
    offline_seats::Binding seats{};
} static live;
static unsigned get(uintptr_t p){unsigned n;std::memcpy(&n,reinterpret_cast<const void*>(p),4);return n;}
static bool scope(uintptr_t m){
    using namespace local_actor;
    return trial.armed && !trial.ticking && trial.thread==GetCurrentThreadId() &&
        isolated(m,table()) && (object(trial.b+0x40)==bridge::room.client) && bridge::owns(trial.a) &&
        object(trial.world+0xf0)==m && !flag(m+0xac8) && sides::enabled &&
        cache.seatMode==m && cache.activeRound==roundNumber &&
        object(base+0x3a5f378)==trial.a && object(base+0x3051780)==base+0x1d797c0 &&
        object(base+0x26395b8+4*8)==base+0x561d90 && object(base+0x26395b8+2*8)==base+0x5668d0 &&
        flag(base+0x564f79)==0xc3 && flag(base+0x5654cf)==0xc3 && flag(base+0x56dba7)==0xe9 &&
        get(base+0x3cd01b8+8)==UINT32_MAX;
}
static bool privateState(uintptr_t p,uintptr_t m){
    if(!readable(p,6872) || object(p)!=base+0x26395b8 || object(p+0x3a0)!=m ||
       !bridge::same(p) || object(p+0x3a8)!=base+0x2639438 ||
       !bridge::pool.matchActivated(p))return false;
    for(unsigned i=0;i<8;++i){
        if(object(p+0xa0+i*48)!=base+0x26391b8)return false;
        if(object(p+0x458+i*72)!=i)return false;
    }
    if(live.usable && !local_rules::matches(reinterpret_cast<const unsigned char*>(p),live.stage))return false;
    if(live.seats.round && (p!=live.p || !live.seats.valid(reinterpret_cast<const unsigned char*>(p),live.round,bridge::pool.session(),bridge::pool.at(0))))return false;
    return true;
}
static bool release(FILE* f,uintptr_t m,const char* why){
    if(!live.p)return true;
    auto s=live;
    if(s.mode!=m || s.round!=roundNumber || local_actor::trial.thread!=GetCurrentThreadId() ||
       !readable(s.p,6872) || object(s.p)!=base+0x26395b8 || !bridge::same(s.p) ||
       !readable(local_actor::trial.a,0x3a8) || object(local_actor::trial.a+0x3a0)!=s.p ||
       object(base+0x26395b8+4*8)!=base+0x561d90){
        if(f)fprintf(f,"PRACTICE_HELD\t%u\n",s.round);
        return false;
    }
    if(f){fprintf(f,"PRACTICE_RELEASE\t%u\t%s\t%u\n",s.round,why,s.samples);fflush(f);}
    if(!local_players::close(f,m,s.round,s.p))return false;
    live={};
    if(f){fprintf(f,"HAND_BACK\t%u\n",s.round);fflush(f);}
    return true;
}
static void stop(uintptr_t m){
    if(!live.p)return;
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))f=nullptr;
    release(f,m,"restore");
    if(f)fclose(f);
}
static bool begin(FILE* f,uintptr_t m,unsigned stage){
    using namespace local_actor;
    if(!local_players::empty() || live.p || !scope(m) || !countdown::timer.active || stage<1 || stage>6 || !scoreIsLocal())return false;
    const auto catalog=object(base+0x3a59b20);
    if(!readable(catalog,0x6b0) || !object(catalog+0xd0) || !object(catalog+0xd8))return false;
    fprintf(f,"PRACTICE_BEGIN\t%u\t%u\t%u\n",roundNumber,stage,roundSeconds);fflush(f);
    const auto p=bridge::room.match;
    if(!bridge::same(p) || !bridge::pool.verify(f,trial.a,p,m))return false;
    auto mem=reinterpret_cast<void*>(p);
    live.p=p;live.mode=m;live.round=roundNumber;live.stage=stage;
    if(!scope(m) || !privateState(p,m))return false;
    live.baseline=get(p+0xc8);
    for(unsigned i=1;i<8;++i)if(get(p+0xc8+48*i)!=live.baseline)return false;
    const auto compare=reinterpret_cast<Compare>(base+0x564f00);
    if(compare(mem,0)!=2 || compare(mem,1)!=2)return false;
    fprintf(f,"PRACTICE_DEFAULT\t%u\t8\t2\n",roundNumber);fflush(f);
    // The pre-travel room is already configured.

    if(!local_rules::matches(static_cast<const unsigned char*>(mem),stage))return false;
    fprintf(f,"CONFIGURED_MAP\t%u\t%u\t%u\t%u\t%u\n",roundNumber,flag(p+0x3f0),flag(p+0x3f6),flag(p+0x418),flag(p+0x41a));
    if(!scope(m) || !privateState(p,m) || flag(p+0x3f0)!=1 || flag(p+0x418)!=stage ||
       flag(p+0x419)!=0 || flag(p+0x3f7)!=8 || flag(p+0x3f3)>4 || flag(p+0x3f4) ||
       reinterpret_cast<Reached>(base+0x565490)(mem)!=0)return false;
    fprintf(f,"PRACTICE_RULES\t%u\t1\t%u\t8\t1\t0\n",roundNumber,stage);
    live.usable=true;
    return true;
}

// Time this actual round from the same local clock as the stock host tick.
// No forced finish signal, no changes to the real transport or the profile.

// The lobby normally reaches this path through 54E1E7..54E1F6.
// A direct map transfer does not. Call only the engine's collector initializer,
// before 5AA334 asks the same singleton to reset per-sortie observations.
static bool setupCollector(FILE* f,uintptr_t mode){
    using namespace local_actor;
    const auto gi=trial.gi;
    if(!scope(mode)||!readable(gi,0x600)||object(mode+0x450)!=gi||
       object(trial.a+0x78)!=gi||!readable(object(gi+0x5f8),0x5f8)||
       !readable(object(gi+0x4c0),0xa0)||!bridge::staging(flag(trial.a+0x1e0))||
       flag(base+0x55c500)!=0xc3||flag(base+0x55bee5)!=0x48||
       flag(base+0x54e1f6)!=0xe8||flag(base+0x5aa334)!=0xe8)return false;
    const auto data=object(gi+0x4c0);
    const auto c=reinterpret_cast<uintptr_t(*)()>(base+0x3cc610)();
    if(c!=base+0x3a4b5c0||!readable(c,0x328))return false;
    const auto prior=object(c+0x28);
    const bool tables=readable(object(data+0x80),0x30)&&readable(object(data+0x88),0x30)&&
                      readable(object(data+0x98),0x30);
    fprintf(f,"COLLECTOR_INIT\t%u\t%u\t%u\t%u\t%u\n",unsigned(prior!=0),unsigned(prior==gi),
        unsigned(tables),small(c+0x138),flag(c+0x20));fflush(f);
    if(!tables||(prior&&prior!=gi)||small(c+0x138)||flag(c+0x20))return false;
    if(!prior)reinterpret_cast<void(*)(uintptr_t,uintptr_t)>(base+0x55bed0)(c,gi);
    const bool ok=object(c+0x28)==gi&&scope(mode)&&!small(c+0x138)&&!flag(c+0x20);
    fprintf(f,"COLLECTOR_READY\t%u\n",unsigned(ok));fflush(f);
    return ok;
}
// Host eligibility belongs entirely to the native manager. If the
// registered owner stops being eligible there is no valid 8-pilot round.
static bool ownerReady(FILE* f,const char* stage,unsigned step=0){
    using namespace local_actor;
    const auto a=trial.a;
    if(!bridge::owns(a)||!readable(a,0x8e0)||!bridge::pool.ownsPilot(0,a+0x110))return false;
    const unsigned phase=flag(a+0x1e0);
    const unsigned omitted=flag(a+0x110+0x260);
    fprintf(f,"OWNER_STAGE\t%s\t%u\t%u\t%u\n",stage,step,phase,omitted);fflush(f);
    return !omitted;
}
// 9855922, TDM vtable slot 323. The entry checks manager+0x1e0
// before starting. A direct update of member zero to playing would skip
// the mode-specific initialization, history context and mission callback.
static bool startOwner(FILE* f,uintptr_t m,uintptr_t p,bool dispatch){
    using namespace local_actor;
    constexpr unsigned slot=323;
    const auto originalStart=base+0x5aa210;
    if(!scope(m)||!bridge::same(p)||object(m)!=table()||
       object(original+8*slot)!=originalStart||object(table()+8*slot)!=originalStart||
       object(m+0xa90)!=trial.a||object(m+0xa98)!=trial.b||
       object(trial.b+0x38)!=bridge::room.client||object(trial.b+0x40)!=bridge::room.client||
       object(trial.a+0x130)!=bridge::room.client||bridge::pool.members[0]!=trial.a+0x110||
       object(base+0x3a4b5c0+0x28)!=trial.gi||flag(trial.a+0x1e0)!=6||flag(m+0xac8)||object(m+0x450)!=trial.gi||
       object(p+0x400)==UINTPTR_MAX||object(p+0x408)<=object(p+0x400)||
       object(m+0xab0)!=object(p+0x400)||object(m+0xaa8)!=object(p+0x408)||
       !bridge::pool.matchActivated(p)||!bridge::localSession.current(GetCurrentThreadId(),roundNumber)||
       bridge::localSession.state()!=offline_session::Stage::playing||
       bridge::temporary.assigned!=255||!scoreIsLocal())return false;
    const auto plane=object(m+0x478);
    if(!plane||plane!=sides::roster[0]||!readable(plane,0x11b0)||!readable(trial.gi,0x600)||
       !readable(object(trial.gi+0x5f8),0x160))return false;
    const auto loadout=object(plane+0x11a8);
    if(!readable(loadout,0x268)||!readable(object(loadout+0x260),0xf8))return false;
    fprintf(f,"START_GATE\t%u\t%u\t%u\t%u\n",unsigned(dispatch),flag(trial.a+0x1e0),
        unsigned(bridge::localSession.state()),unsigned(bridge::temporary.assigned));fflush(f);
    if(!dispatch)return true;
    for(unsigned i=1;i<8;++i)if(flag(bridge::pool.members[i]+0xd0)!=9)return false;
    if(!ownerReady(f,"pre-start"))return false;
    fprintf(f,"NATIVE_START_REQUEST\t6\t7\n");fflush(f);
    using Start=void(*)(uintptr_t);
    reinterpret_cast<Start>(object(table()+slot*8))(m);
    const bool ok=scope(m)&&bridge::same(p)&&ownerReady(f,"started")&&flag(trial.a+0x1e0)==9;
    fprintf(f,"NATIVE_START_ACCEPT\t%u\n",unsigned(ok));fflush(f);
    return ok;
}
// Only the seven remote seats receive a direct playing notification.
static bool advancePilots(FILE* f,uintptr_t m,uintptr_t p,unsigned char from,unsigned char to){
    using namespace local_actor;
    board::Snapshot seats{};
    if(!bridge::same(p) || !bridge::primary(trial.a,trial.b) || object(m+0xa98)!=bridge::pool.session() ||
       !bridge::pool.verify(f,trial.a,p,m) || standings::readSeats(m,seats) || flag(m+0xac8))return false;
    auto eligible=reinterpret_cast<unsigned char(*)(uintptr_t)>(base+0x565180);
    fprintf(f,"SYNC_BEFORE\t%u\t%u\t%u\n",unsigned(from),unsigned(to),unsigned(eligible(p)));fflush(f);
    auto canAdvance=[from,to](unsigned state){
        return from==0&&to==6?bridge::staging(state):(from==6&&to==9&&(state==6||state==9));
    };
    // A native callback may have advanced a member first. Never send it
    // backwards or dispatch the same transition twice.
    for(auto member:bridge::pool.members){
        const auto state=flag(member+0xd0);
        if(!canAdvance(state)){fprintf(f,"UNEXPECTED_PILOT_PHASE\t%u\t%u\t%u\n",from,to,state);return false;}
    }
    if(!((from==0&&to==6)||(from==6&&to==9)))return false;
    const bool starting=to==9;
    if(starting&&flag(trial.a+0x1e0)==from&&!startOwner(f,m,p,false)){
        fprintf(f,"START_PREREQUISITES_MISSING\n");return false;
    }
    for(unsigned step=0;step<8;++step){
        const unsigned i=starting?(step+1)%8:step;
        const auto member=bridge::pool.members[i];
        if(!bridge::same(p) || !bridge::primary(trial.a,trial.b) || object(member+0x20)!=bridge::pool.at(i) ||
           object(member+0xa0)!=m || !bridge::pool.ownsPilot(i,member) || flag(m+0xac8))return false;
        const auto state=flag(member+0xd0);
        if(state!=to){
            if(!canAdvance(state))return false;
            if(starting&&!i){
                if(!startOwner(f,m,p,true))return false;
            }else{
                reinterpret_cast<void(*)(uintptr_t,unsigned char)>(base+0x58a600)(member,to);
            }
            if(!trial.armed||!bridge::same(p)||!bridge::pool.ownsPilot(i,member))return false;
        }
        fprintf(f,"SYNC_PILOT\t%u\t%u\t%u\n",i,unsigned(flag(member+0xd0)),unsigned(flag(member+0x260)));fflush(f);
        if(flag(member+0xd0)!=to)return false;
    }
    bool ok=eligible(p)!=0;
    fprintf(f,"SYNC_AFTER\t%u\t%u\n",unsigned(to),unsigned(ok));fflush(f);
    return ok;
}
static bool beginGameTime(FILE* f,uintptr_t m,uintptr_t p){
    using namespace local_actor;
    auto q=bridge::pool.session();
    if(!bridge::owns(trial.a) || !bridge::primary(trial.a,trial.b) ||
       !bridge::same(p) || object(m+0xa98)!=q || object(p+0x18)!=q ||
       object(q+0x38)!=object(q+0x40) || object(p+0x20)!=object(q+0x38) ||
       !bridge::pool.matchActivated(p) || object(p+0x400)!=UINTPTR_MAX || object(p+0x408)!=UINTPTR_MAX ||
       object(m+0xac0)!=UINTPTR_MAX || flag(m+0xac8) || !countdown::timer.active ||
       small(m+0x408)!=1 || small(m+0x40c)!=7 || small(trial.a+0x388)!=8 ||
       !bridge::pool.verify(f,trial.a,p,m) || object(q+0xc68) || !path::impact::supportedDuration(roundSeconds))return false;
    if(!ownerReady(f,"before-collector"))return false;
    if(!setupCollector(f,m)){fprintf(f,"COLLECTOR_UNAVAILABLE\n");return false;}
    if(!ownerReady(f,"collector")||!advancePilots(f,m,p,0,6)||!ownerReady(f,"ready"))return false;
    // Spawn-time ownership is known at ready (6). Do not start the clock,
    // then require a playing-only callback to have already run.
    if(bridge::localSession.state()!=offline_session::Stage::travelled||bridge::temporary.assigned)return false;
    unsigned mask=0;
    for(unsigned seat=0;seat<8;++seat){
        if(local_players::lookup::pilot(seat)!=seat || !local_players::current(seat) ||
           !path::impact::spawnFrame(f,m,seat,3000) || !local_players::airframe(f,m,seat)){
            fprintf(f,"FRAME_INIT_ERROR\t%u\n",seat);fflush(f);
            break;
        }
        if(!ownerReady(f,"airframe",seat))return false;
        mask|=1u<<seat;
    }
    fprintf(f,"LIFE_SEATS\t3000\t%u\n",mask);fflush(f);
    if(mask!=255 || bridge::temporary.assigned!=255 ||
       bridge::localSession.state()!=offline_session::Stage::playing)return false;
    const auto ticks=reinterpret_cast<uintptr_t(*)()>(base+0x1d66580)();
    const auto clock=object(ticks+0x20);
    const auto start=reinterpret_cast<uintptr_t(*)(uintptr_t)>(object(object(clock)+0x18))(clock);
    const auto duration=1000ull*roundSeconds;
    if(!start || start>UINTPTR_MAX-duration || zeroMs!=duration+3000ull)return false;
    const auto end=start+duration;
    fprintf(f,"NATIVE_CLOCK_REQUEST\t%u\n",roundSeconds);fflush(f);
    reinterpret_cast<void(*)(uintptr_t,uintptr_t,uintptr_t)>(base+0x56e130)(p,start,end);
    if(object(p+0x400)==start && object(p+0x408)==end && !object(m+0xaa8) && !object(m+0xab0)){
        *reinterpret_cast<uintptr_t*>(m+0xab0)=start;
        *reinterpret_cast<uintptr_t*>(m+0xaa8)=end;
    }
    const bool ok=object(p+0x400)==start && object(p+0x408)==end && bridge::same(p) &&
        object(m+0xab0)==start && object(m+0xaa8)==end;
    fprintf(f,"NATIVE_CLOCK_ACCEPT\t%u\n",unsigned(ok));fflush(f);
    return ok && ownerReady(f,"clock") && advancePilots(f,m,p,6,9);
}
static bool sync(FILE* f, const uintptr_t* data, unsigned stage){
    const auto m=data[0],t=data[1];
    if(t==3000 && !begin(f,m,stage)){
        fprintf(f,"PRACTICE_REJECT\t%llu\topen\n",t);
        release(f,m,"rejected");return false;
    }
    auto& s=live;
    if(!s.p || !s.usable)return false;
    const auto p=s.p;
    if(!stage && !data[30])return false;
    if(stage!=s.stage || s.mode!=m || !scope(m) || !privateState(p,m) || s.round!=roundNumber ||
       data[31]>999999 || data[32]>999999 || data[31]<s.alpha || data[32]<s.bravo){
        fprintf(f,"PRACTICE_REJECT\t%llu\tstate\n",t);s.usable=false;return false;
    }
    board::Snapshot actual{};
    auto reason=standings::readSeats(m,actual);
    if(!reason)reason=s.boardHistory.accept(roundNumber,actual,static_cast<unsigned>(data[31]),static_cast<unsigned>(data[32]));
    fprintf(f,"LIVE_BOARD\t%u\t%llu\t%u\t%u\t%u\t%u\t",roundNumber,t,s.samples+1,reason,actual.totals[0],actual.totals[1]);
    for(auto i:actual.order)fprintf(f,"%u",i);
    for(auto points:actual.scores)fprintf(f,"\t%u",points);
    fputc('\n',f);
    if(reason){
        fprintf(f,"PRACTICE_REJECT\t%llu\tboard\n",t);
        s.usable=false;
        return false;
    }
    auto bytes=reinterpret_cast<unsigned char*>(p);
    if(!s.samples){
        s.seats=bridge::pool.seats;
        bool ordered=s.round==s.seats.round;
        for(unsigned j=0;j<8;j++)
            if(actual.order[j]!=j || cache.tags[j]!=j || s.seats.index[j]!=j)ordered=false;
        if(!ordered){
            fprintf(f,"PRACTICE_REJECT\t%llu\tseat_open\n",t);s.usable=false;return false;
        }
        fprintf(f,"LOCAL_BIND\t%u\t%u\t%llu\n",s.round,stage,t);
    }
    if(!privateState(p,m) || !scope(m) || !s.seats.round || !local_result::methods() ||
       flag(base+0x564efa)!=0xc3 || flag(base+0x565175)!=0xc3 || flag(base+0x5652c2)!=0xc3){
        fprintf(f,"PRACTICE_REJECT\t%llu\tseat_guard\n",t);s.usable=false;return false;
    }
    // The local game's side lookup drives team totals on every observed event.
    if((!s.samples && !local_players::open(f,m,p,actual,s.seats)) ||
       !local_players::sync(f,m,p,actual,s.seats,s.samples,t)){
        fprintf(f,"MEMBER_ERROR\tsync\t%u\t%llu\n",roundNumber,t);
        s.usable=false;return false;
    }
    if(!s.samples && !beginGameTime(f,m,p)){
        fprintf(f,"NATIVE_CLOCK_UNAVAILABLE\n");fflush(f);
        s.usable=false;return false;
    }
    const auto sideOf=reinterpret_cast<local_index::Find>(base+0x564ed0);
    unsigned totals[2]{},counts[2]{},mask=0;
    for(unsigned j=0;j<8;j++){
        const unsigned i=local_players::lookup::pilot(j);
        const auto side=sideOf(bytes,j);
        if(i>=8 || i!=actual.order[j] || s.seats.index[i]!=j || s.seats.tag[i]!=cache.tags[i] ||
           side>1 || side!=cache.mapped[i])break;
        ++counts[side];totals[side]+=local_players::points(i);mask|=1u<<j;
    }
    if(mask!=255 || counts[0]!=4 || counts[1]!=4 || totals[0]!=actual.totals[0] ||
       totals[1]!=actual.totals[1] || !privateState(p,m) || !scope(m)){
        fprintf(f,"PRACTICE_REJECT\t%llu\tseat_lookup\n",t);s.usable=false;return false;
    }
    ++s.seats.checks;
    s.alpha=totals[0];s.bravo=totals[1];
    fprintf(f,"LOCAL_ROSTER\t%u\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\n",
            s.round,t,s.seats.checks,mask,counts[0],counts[1],s.alpha,s.bravo);
    // The native match owns its scores. Observe the native comparison alone.
    const auto mem=reinterpret_cast<const void*>(p);
    const auto compare=reinterpret_cast<Compare>(base+0x564f00);
    const auto left=compare(mem,0),right=compare(mem,1);
    const unsigned goal=reinterpret_cast<Reached>(base+0x565490)(mem);
    if(left>2 || right>2 || goal>1 || !scope(m) || !privateState(p,m)){
        fprintf(f,"PRACTICE_REJECT\t%llu\trules\n",t);s.usable=false;return false;
    }
    ++s.samples;s.winner=left;s.goal=goal;
    fprintf(f,"PRACTICE_TICK\t%u\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%llu\n",
        s.round,t,s.samples,s.alpha,s.bravo,left,right,goal,data[30]);
    return true;
}
}
