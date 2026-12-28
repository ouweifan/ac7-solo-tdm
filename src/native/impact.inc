// Bind the physical locality of two offline AI to private records for the current life only.
// No online owner, client, room, session, ID or registration. Instrument local pilot shots and all supported pilot hits as well.
namespace impact {
using Set=void(*)(uintptr_t,uintptr_t);
using Resolve=uintptr_t(*)(uintptr_t);
using Allocate=uintptr_t(*)(size_t);
using Dispose=void*(*)(uintptr_t,unsigned);
static const auto bindPlane=reinterpret_cast<Set>(base+0x828a50);
static const auto setPawn=reinterpret_cast<Set>(base+0x588460);
static const auto resolve=reinterpret_cast<Resolve>(base+0x59e1a0);
static const auto weak=reinterpret_cast<Resolve>(base+0xbe2ee0);
static const auto dispose=reinterpret_cast<Dispose>(base+0x586f40);
static bool emptyWeak(uintptr_t p){return !object(p)||object(p)==0xffffffffULL;}

// Equivalent to the existing class ancestry checks in the original TDM damage method.
static unsigned derives(uintptr_t p,uintptr_t klass){
    const auto c=object(p+0x10);
    if(!readable(c,0x98)||!readable(klass,0x98))return 2;
    const auto level=small(klass+0x90);
    const auto chain=object(c+0x88);
    if(level>=64||level>small(c+0x90)||!readable(chain,8*(level+1)))return 3;
    return object(chain+8*level)==klass+0x88?1u:0u;
}
static void observeGate(FILE* log,uintptr_t m,uintptr_t p,uintptr_t src,uintptr_t e,uintptr_t w,unsigned phase){
    using ClassRef=uintptr_t(*)();
    using Test=unsigned char(*)(uintptr_t);
    if(object(object(p)+259*8)!=base+0x81f0b0||!local_actor::currentPlane(src)||
       !local_actor::currentPlane(p)||object(base+0x2718f38+212*8)!=base+0x7f81b0)return;
    auto test=reinterpret_cast<Test>(base+0x7f81b0);
    auto protection=reinterpret_cast<Test>(base+0x81f0b0);
    const auto sourceType=reinterpret_cast<ClassRef>(base+0x8d7de0)();
    const auto victimType=reinterpret_cast<ClassRef>(base+0x938fb0)();
    const auto i=object(src+0xa50),j=object(p+0xa50);
    fprintf(log,"DECISION\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        phase,flag(e+0xc),flag(p+0x169d),protection(p),flag(m+0xac8),object(w+0x3b8)==src,
        derives(src,sourceType),derives(p,victimType),i&&resolve(i)==i,j&&resolve(j)==j,
        i?small(i+0x2c):256,j?small(j+0x2c):256,test(src),test(p),isolated(m,table()));
    fflush(log);
}
#include "locality.inc"
#include "receiver.inc"
static void frameStage(FILE* log,unsigned i,const char* label){
    const auto a=trial.a;
    if(i&&i<8&&log&&trial.armed&&trial.thread==GetCurrentThreadId()&&
       readable(a,0x870)&&bridge::pool.ownsPilot(0,a+0x110)){
        fprintf(log,"FRAME_STAGE\t%u\t%s\t%u\t%u\n",i,label,unsigned(flag(a+0x1e0)),unsigned(flag(a+0x370)));
        fflush(log);
    }
}
struct Record {
    uintptr_t p{},q{},owner{};
    bool borrowed{};
    bool attach(uintptr_t pawn){
        if(!live(pawn)||object(pawn+0xa50))return false;
        p=pawn;
        if(!q){
        auto mem=reinterpret_cast<Allocate>(base+0x3b1b20)(2088);
        if(!mem)return false;
        auto made=reinterpret_cast<Resolve>(base+0x5867f0)(mem);
        if(made!=mem||!readable(made,2088)||object(made)!=base+0x263b080||
           !emptyWeak(made+0x80)||!emptyWeak(made+0x3a8))return false;
        q=made;
        }
        if(!live(p)||resolve(q)!=q||weak(q+0x80)||small(q+0x2c)!=0||
           small(q+0xb8)>=5||object(q+0x3b0)!=base+0x2637e10||object(q+0xc0)!=base+0x263ae00)return false;
        for(unsigned k=0;k<5;k++)if(object(q+0x3f0+216*k)!=base+0x263ae00)return false;
        owner=clientOf(p);
        if(!detached(q) || !owner)return false;
        const auto local=locality<unsigned>(p);
        if(local!=1)return false;
        *reinterpret_cast<unsigned*>(q+0x2c)=local;
        *reinterpret_cast<uintptr_t*>(q+0x20)=owner;
        bindPlane(p,q);
        if(object(p+0xa50)!=q)return false;
        setPawn(q,p);
        return connected();
    }
    bool connected() const {
        if(borrowed)return p&&q&&owner&&p==sides::roster[0]&&owner==bridge::room.client&&
            readable(p,0x1258)&&object(p+0xa50)==q&&sides::flightOwner(p,0)&&
            object(q+0x20)==owner&&clientOf(p,q)==owner&&resolve(q)==q;
        return q&&p&&object(p+0xa50)==q&&object(q)==base+0x263b080&&
            resolve(q)==q&&weak(q+0x80)==p&&small(q+0x2c)==1&&object(q+0x20)==owner&&linkedHere(q,p);
    }
    bool unlink(){
        if(!q||borrowed)return false;
        if(object(p+0xa50)==q)bindPlane(p,0);
        if(weak(q+0x80)==p)setPawn(q,0);
        if(object(p+0xa50)||weak(q+0x80)||!emptyWeak(q+0x80))return false;
        if(!owner || object(q+0x20)!=owner || object(q+0x18))return false;
        *reinterpret_cast<uintptr_t*>(q+0x20)=0;
        owner=0;
        const bool noOwner=detached(q);
        if(!noOwner)return false;
        *reinterpret_cast<unsigned*>(q+0x2c)=0;
        p=0;
        return true;
    }
};
// Steam 9855922: event 2 maps to class 3 and skips the 1/2-only pilot loss block.
// Compare the live instruction sequences read-only. A different build is ineligible.
static bool standardBranch(){
    static const unsigned char kind[]={0x3c,2,0x75,7,0xbe,3,0,0,0,0xeb,0x16};
    static const unsigned char test1[]={0x83,0xfe,1,0x75,0x21};
    static const unsigned char test2[]={0x83,0xfe,2,0x0f,0x85,0x25,5,0,0};
    return !std::memcmp(reinterpret_cast<const void*>(base+0x59b688),kind,sizeof kind) &&
           !std::memcmp(reinterpret_cast<const void*>(base+0x59badb),test1,sizeof test1) &&
           !std::memcmp(reinterpret_cast<const void*>(base+0x59bb01),test2,sizeof test2);
}
constexpr bool supportedDuration(unsigned seconds){return seconds==75 || seconds==180 || seconds==300;}
static_assert(supportedDuration(75) && supportedDuration(180) && !supportedDuration(0) && supportedDuration(300) && !supportedDuration(301));
constexpr unsigned fullHull(unsigned model,unsigned issued){
    return model==128 && issued==126 ? 1250u : model==109 && issued==70 ? 890u : model==140 && issued==150 ? 1200u : 0u;
}
constexpr bool validTarget(unsigned hull,unsigned hp){
    if(hull==1250)return hp==1250 || hp==850 || hp==450 || hp==50;
    return (hull==890 || hull==1200) && (hp==hull || hp==hull-400 || hp==hull-800);
}
constexpr bool testProfiles(){
    for(unsigned n=0;n<=1251;++n){
        if(validTarget(fullHull(109,70),n)!=(n==890 || n==490 || n==90))return false;
        if(validTarget(fullHull(140,150),n)!=(n==1200 || n==800 || n==400))return false;
        if(validTarget(fullHull(128,126),n)!=(n==1250 || n==850 || n==450 || n==50))return false;
        if(validTarget(0,n))return false;
    }
    return !fullHull(109,150) && !fullHull(140,70) && !fullHull(0,70) && !validTarget(1200,~0u);
}
static_assert(testProfiles());
#include "local-credit.inc"
// In the isolated round only, ask the actual TDM mode for the value of this
// hit's target. Only the transient aircraft's two equipment fields are scoped.
// Never modify the game manager, a registered participant, or a saved preset.
static int linkedBase(FILE* log,uintptr_t m,const Record& target,bool& suspended){
    const unsigned idx=sides::seat(target.p);
    if(idx>=8)return 0;
    const auto& item=cache.choices[idx];
    const unsigned model=item.model,slot=item.slot;
    const auto q=target.q, p=target.p;
    const auto catalog=object(base+0x3a59b20);
    if(!trial.armed || !sides::enabled || !single() || !isolated(m,table()) ||
       !local_catalog::allowed(model,item.count) || !target.connected() ||
       slot>2 ||
       !readable(p,0x1258) || !local_actor::currentPlane(p) || small(p+0xb48)!=model ||
       !readable(q,2088) || object(q+0x3b0)!=base+0x2637e10 || !part_trial::same(q,idx) || part_trial::fitted(p)!=int(flag(q+0x3d4)) ||
       small(m+0xda8)!=15 || !readable(object(m+0xda0),15*8) ||
       !readable(catalog,0x6b0) || !readable(object(catalog+0x30),0x40) ||
       !readable(object(catalog+0x38),0x40))return 0;
    using Lookup=int(*)(uintptr_t,uintptr_t,bool);
    using Price=int(*)(uintptr_t);
    unsigned short config[2]={static_cast<unsigned short>(model),static_cast<unsigned short>(slot)};
    const auto saved=readEquip(q);
    static_assert(sizeof(saved)==sizeof(config));
    auto* data=reinterpret_cast<void*>(q+0x3b8);
    const bool temporary=std::memcmp(data,config,sizeof(config))!=0;
    if(temporary)std::memcpy(data,config,sizeof(config));
    const int cost=reinterpret_cast<Price>(base+0x586f80)(q);
    const int points=(cost>0 && cost<=10000 && !memcmp(data,config,sizeof(config))) ?
        reinterpret_cast<Lookup>(base+0x59e930)(m,p,false) : 0;
    const bool intact=!memcmp(data,config,sizeof(config));
    if(temporary)std::memcpy(data,&saved,sizeof(saved));
    const bool restored=readEquip(q)==saved && part_trial::same(q,idx) && target.connected()
        && isolated(m,table()) && object(base+0x3a59b20)==catalog;
    fprintf(log,"EQUIP_RESTORE\t%u\t%u\t%u\n",used+1,saved,readEquip(q));
    fprintf(log,"LINKED_BASE\t%u\t%u\t%u\t%d\t%d\t%u\t%u\n",used+1,model,slot,cost,points,intact,restored);
    if(!restored || !intact)suspended=true;
    return intact && restored && points>0 && points<=100000 ? points : 0;
}
// At each verified spawn create one private, unregistered aircraft record.
#include "parts-observe.inc"
#include "presentation.inc"
// Stock TDM finalizes the newly possessed pawn in 5A7E34..5A7E40.
// RestartPlayerAtPlayerStart for the AI controller omits that last step.
// Do this once per new Bot life, before fitting. The local human already
// went through the game mode and must never be initialized here.
static bool finishBotSpawn(FILE* f,uintptr_t p,unsigned i,unsigned hull){
    if(!i||i>=8||!matchesSeat(p,i)||!live(p)||!hull||hull%10||health(p)!=hull||
       !single()||!isolated(trial.mode,table())||object(p+0xa50)||pool[i].q||
       p==object(trial.mode+0x478)||object(trial.mode+0x478)!=sides::roster[0]||
       !local_actor::currentPlane(p)||object(object(p)+0x778)!=base+0x825090||
       object(object(p)+0x7b8)!=base+0x828880||object(object(p)+0x7b0)!=base+0x828180||
       flag(base+0x5a7e3a)!=0xff||flag(base+0x825099)!=0xe8||!readable(trial.a,0x870)||
       flag(trial.a+0x370)||!bridge::pool.ownsPilot(i,bridge::pool.members[i]))return false;
    const auto maximum=*reinterpret_cast<const float*>(p+0x4c4);
    if(maximum!=float(hull)/10.0f)return false;
    reinterpret_cast<void(*)(uintptr_t)>(object(object(p)+0x778))(p);
    const bool ok=live(p)&&health(p)==hull&&matchesSeat(p,i)&&!object(p+0xa50)&&
        !flag(trial.a+0x370)&&object(trial.mode+0x478)==sides::roster[0]&&
        *reinterpret_cast<const float*>(p+0x4c4)==maximum;
    fprintf(f,"BOT_SPAWN_FINISHED\t%u\t%u\t%u\t%u\n",i,life[i],hull,ok);fflush(f);
    return ok;
}
static bool spawnFrameBody(FILE* f,uintptr_t mode,unsigned i,uintptr_t stamp){
    if(i>=8 || nested || trial.thread!=GetCurrentThreadId() || mode!=trial.mode ||
       cache.activeRound!=roundNumber || cache.sideRound!=roundNumber || !trial.armed ||
       !sides::enabled || !isolated(mode,table()) || !single() || !countdown::timer.active ||
       pool[i].q || !cache.states[i] || !supportedDuration(roundSeconds))return false;
    const auto p=sides::roster[i];
    const auto& item=cache.choices[i];
    const unsigned model=item.model,slot=item.slot,hull=item.hull;
    if(!hull || slot>2 ||
       !live(p) || !matchesSeat(p,i) || small(p+0xb48)!=model || health(p)!=hull ||
       object(base+0x263b080+32)!=base+0x586f40 || !readable(p,0x18d0))return false;
    if(i&&!finishBotSpawn(f,p,i,hull))return false;
    frameStage(f,i,"hull");
    Record local{};
    nested=true;
    auto& r=pool[i];
    const bool ready=acquire(f,local,p,i,true);
    frameStage(f,i,"acquire");
    int price=0,points=0;
    if(ready && local.connected() && single() && isolated(mode,table()) &&
       !flag(r.q+0x3d4) && small(mode+0xda8)==15 && readable(object(mode+0xda0),15*8)){
        const auto catalog=object(base+0x3a59b20);
        if(readable(catalog,0x6b0) && readable(object(catalog+0x30),0x40) && readable(object(catalog+0x38),0x40)){
            r.hull=hull;
            r.saved=readEquip(r.q);
            r.setup=packEquip(model,slot);
            if(!r.equipment.initialize(f,r.token,r.q,p,model,slot))r.setup=0;
            frameStage(f,i,"equipped");
            inspectSelection(f,r.token,p);
            fprintf(f,"LIFE_WORD\t%u\t%u\t%u\t%u\n",r.token,r.saved,r.setup,readEquip(r.q));

            if(r.setup)price=reinterpret_cast<int(*)(uintptr_t)>(base+0x586f80)(r.q);
            if(price>0 && price<=10000 && readEquip(r.q)==r.setup)
                points=reinterpret_cast<int(*)(uintptr_t,uintptr_t,bool)>(base+0x59e930)(mode,p,false);
            frameStage(f,i,"price");
            r.points=points;
        }
    }
    const bool keep=ready && r.setup && points>0 && points<=100000 && health(p)==hull &&
        local.connected() && single() && isolated(mode,table());
    const auto token=r.token;
    const bool captured=keep&&presentation::remember(i,r);
    const bool parked=local.q && park(f,local,i,keep&&captured);
    frameStage(f,i,"park");
    nested=false;
    const bool ok=parked && keep && captured && r.safe() && r.pawn==p && live(p) && matchesSeat(p,i);
    fprintf(f,"LIFE_READY\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%d\t%d\t%u\t%u\n",
        stamp,i,life[i],token,model,slot,hull,price,points,parked,ok);
    fflush(f);
    return ok;
}
static bool spawnFrame(FILE* f,uintptr_t mode,unsigned i,uintptr_t stamp){
    if(nested || i>=8)return false;
    const auto p=sides::roster[i];
    if(!readable(p,0x18d0))return false;
    const auto q=object(p+0xa50);
    if(q){
        // A true host receives a game-owned flight object at spawn. Never
        // attach scratch equipment to it, unlink it or run its destructor.
        const bool type=readable(q,2088)&&object(q)==base+0x263b080;
        const bool host=type&&sides::flightOwner(p,i);
        const bool bound=type&&weak(q+0x80)==p;
        const bool local=type&&small(q+0x2c)==1;
        const auto c=forSeat(cache,i);
        const bool ours=host&&clientOf(p,q)==bridge::room.client;
        const bool seatOK=host&&ours&&bound&&local&&!i&&mode==trial.mode&&
            bridge::temporary.seats[0].owner.client==bridge::room.client&&
            bridge::temporary.seats[0].owner.member==trial.a+0x110&&
            local_actor::currentPlane(p)&&flag(p+0x4e8)==1&&!flag(p+0x4e9)&&
            !pool[i].q&&cache.activeRound==roundNumber&&cache.sideRound==roundNumber&&
            small(p+0xb48)==cache.choices[i].model&&health(p)==cache.choices[i].hull;
        fprintf(f,"NATIVE_FRAME\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            i,type,host,bound,local,ours,seatOK,type&&object(q+0x18)==trial.b,
            type&&object(q+0x20)==bridge::room.client,type?small(q+0x14):999u,
            type?small(q+0x2c):999u,small(p+0xb48),cache.choices[i].model,health(p),cache.choices[i].hull);
        fflush(f);
        if(!seatOK)return false;
        auto& r=pool[i];
        r={q,0,trial.world,mode,c,cache.states[i],p,0,life[i],roundNumber,++issuedFrames,0};
        r.borrowed=true;r.hull=health(p);
        return true;
    }
    const auto client=clientOf(p);
    fprintf(f,"FRAME_OWNER\t%llu\t%u\t%u\n",stamp,i,unsigned(client!=0));fflush(f);
    if(!client)return false;
    bool success=false;
    __try{success=spawnFrameBody(f,mode,i,stamp);}
    __finally{
        nested=false;
        if(AbnormalTermination()){
            fprintf(f,"FRAME_ABORT\t%u\n",i);fflush(f);
        }
    }
    return success;
}
static float query(uintptr_t site,uintptr_t m,uintptr_t p,float amount,uintptr_t e,uintptr_t source,uintptr_t w,bool& attempted,Credit& credit,bool salvo){
    static bool suspended=false;
    const auto i=sides::seat(source),j=sides::seat(p);
    if(!j || !opponent(i,j) || suspended || i>=8 || j>=8)return tdm(m,p,amount,e,source,w);
    const bool gun=directFire(i,amount,e,w,source);
    const auto& shooterSpec=cache.choices[i];
    const auto& targetSpec=cache.choices[j];
    const auto hull=targetSpec.hull;
    if(hull && GetCurrentThreadId()==trial.thread && !nested && trial.armed && trial.mode==m &&
        isolated(m,table()) && live(p) && liveSource(source) && used<maxHits){
        FILE* diag=nullptr;
        if(!openEvidence(&diag,logfile)){
            fprintf(diag,"PROFILE_CHECK\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",used+1,i,j,
                    small(source+0xb48),small(p+0xb48),targetSpec.model,targetSpec.count,hull);
            fclose(diag);
        }
    }
    if(GetCurrentThreadId()!=trial.thread||nested||!supportedDuration(roundSeconds)||!roundNumber||cache.activeRound!=roundNumber||
       !trial.armed||m!=trial.mode||!hull||site!=base+0x7f8801||
       !countdown::timer.active||!sides::enabled||!weaponDose(amount)||
       !isolated(m,table())||!live(p)||!liveSource(source)||!liveSource(sides::roster[0])||
       sides::roster[0]!=object(m+0x478)||
       object(p+0x10)!=targetSpec.klass || object(source+0x10)!=shooterSpec.klass ||
       !readable(p,0x18d0)||!readable(source,0x18d0)||flag(p+0x110)!=3||flag(source+0x110)!=3||
       small(p+0xb48)!=targetSpec.model || small(source+0xb48)!=shooterSpec.model ||
       (!gun && (!readable(e,16)||flag(e+0xc)!=2||!readable(w,0x880)||
       (salvo ? (i!=0 || amount!=80 || cache.selectedModel!=140 || cache.slot!=0) : object(w)!=base+0x274c4c8)||
       object(w+0x3b8)!=source||object(w+0x418)!=p||!localMissile(w)))||
       object(base+0x263b080+16)!=base+0x17f14d0||object(base+0x263b080+24)!=base+0x5875b0||
       object(base+0x263b080+32)!=base+0x586f40||object(base+0x263b080+104)!=base+0x587650||
       object(base+0x2645ea0+288*8)!=base+0x59b5f0)
        return tdm(m,p,amount,e,source,w);
    if(!j && (!standardBranch() || !readable(m,0xc88) ||
       !local_actor::currentPlane(p) || object(object(p)+248*8)!=base+0x7f8310)){
        suspended=true;
        return tdm(m,p,amount,e,source,w);
    }
    FILE* log=nullptr;
    if(openEvidence(&log,logfile))return tdm(m,p,amount,e,source,w);
    nested=true;
    fprintf(log,"PAIR_BEGIN\t%u\t%u\t%.3f\t%.3f\t%u\t%u\t%u\n",i,j,countdown::timer.elapsed,amount,flag(e+0xc),used+1,life[j]);
    fflush(log);
    observeGate(log,m,p,source,e,w,0);
    const auto before=health(p);
    fprintf(log,"OWNERSHIP_CHECK\t%u\t%u\n",i,j);
    fflush(log);
    fprintf(log,"ELIGIBLE\t%u\t%u\t%u\t%u\t%u\t%u\n",single(),ownedHere(source,i),ownedHere(p,j),before,health(source),flag(m+0xac8));
    fflush(log);
    fprintf(log,"HULL_PROFILE\t%u\t%u\t%u\t%u\t%u\t%u\n",used+1,targetSpec.model,targetSpec.count,hull,small(source+0xb48),small(p+0xb48));
    unsigned paid=0;
    for(unsigned k=0;k<used;++k){
        const auto& h=applied[k];
        if(h.target==j && h.victim==p && h.life==life[j])paid+=static_cast<unsigned>(h.credited()*10.0f+0.5f);
    }
    if(!single() || !ownedHere(source,i) || !ownedHere(p,j) || paid>=hull || before!=hull-paid ||
       !(before==hull || (paid>0 && before>0)) ||
       health(source)>shooterSpec.hull || flag(m+0xac8) || flag(p+0x169d) ||
       object(trial.world+0xf0)!=m || GetTickCount64()-trial.started>=limitMs ||
       object(object(p)+259*8)!=base+0x81f0b0 || !locality<unsigned>(source) || !locality<unsigned>(p)){
        fprintf(log,"INELIGIBLE\n");
        fclose(log);nested=false;return tdm(m,p,amount,e,source,w);
    }
    settlement::traceInput(log,"enter",used+1);
    offline_snapshot::sample(log,900001);
    Record shooter{},victim{};
    const bool a=acquire(log,shooter,source,i);
    const bool b=a&&acquire(log,victim,p,j);
    bool ready=a&&b&&shooter.q!=victim.q&&shooter.connected()&&victim.connected()&&isolated(m,table());
    if(ready){
        const auto session=bridge::pool.session(),host=object(session+0x38);
        const bool ownShooter=host && host==shooter.owner;
        const bool ownTarget=host && host==victim.owner;
        const bool playerMatch=i<8 && j<8 && i!=j && shooter.owner && victim.owner &&
            shooter.owner!=victim.owner && bridge::pool.at(i)==shooter.owner &&
            bridge::pool.at(j)==victim.owner && ownShooter==(i==0) && ownTarget==(j==0);
        const bool noTargetKey=object(victim.q+8)==UINTPTR_MAX && !object(victim.q+0x18);
        const bool singlePass=host && host==bridge::pool.at(0) && host==object(session+0x40) &&
            object(m+0xa98)==session && playerMatch && noTargetKey &&
            bridge::pool.matchActivated(bridge::room.match);
        fprintf(log,"LOCAL_DISPATCH\t%u\t%u\t%u\t%u\t%u\t%u\n",
            used+1,ownShooter,ownTarget,playerMatch,noTargetKey,singlePass);
        // The local-native receiver always credits the host. Only an unregistered
        // target is safe on this route, including when the shooter is the host:
        // a registered target could receive a second damage application.
        ready=singlePass;
    }
    fprintf(log,"PAIR_STATE\t%u\t%u\t%u\t%u\t%u\n",a,b,ready,a?small(shooter.q+0x2c):256,b?small(victim.q+0x2c):256);
    fflush(log);
    float result=0;
    if(ready && single()){
        observeGate(log,m,p,source,e,w,1);
        const auto stamp=j?0:object(m+0xc80);
        fprintf(log,"PRE_IMPACT\t%u\t%u\t%.2f\t%.2f\t%u\t%u\n",i,j,
            *reinterpret_cast<const float*>(p+0x4c4),*reinterpret_cast<const float*>(p+0x4c8),
            health(p),unsigned(flag(p+0x4e9)));
        fflush(log);
        attempted=true;
        settlement::traceInput(log,"before",used+1,i);

        const auto local=bridge::pool.at(0),head=object(local+0x168);
        const bool empty=offline_snapshot::available(head,0x20) && object(head+8)==head &&
                         flag(head+0x19)!=0 && !object(local+0x170);
        fprintf(log,"HOST_CONTACT\t%llu\t%u\t%u\n",object(local+0x170),
          unsigned(bridge::Pool::indexed(local,bridge::room.match)),
          unsigned(bridge::Pool::indexed(local,bridge::pool.members[0])));
        fprintf(log,"CONTACT_INDEX\t%u\t%u\t%u\t%u\t%u\t%u\n",
           unsigned(bridge::pool.ownsPilot(0,bridge::pool.members[0])),unsigned(empty),
           unsigned(object(victim.q+8)!=UINTPTR_MAX),unsigned(object(victim.q+0x18)!=0),
           unsigned(object(shooter.q+8)!=UINTPTR_MAX),unsigned(object(shooter.q+0x18)!=0));fflush(log);

        result=receiver::apply(log,j,m,p,amount,e,source,w);
        settlement::traceInput(log,"after",used+1,i);
        if(!j){
            const bool same=stamp==object(m+0xc80);
            fprintf(log,"PILOT_STANDARD\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                    used+1,life[0],before,health(p),same,victim.connected(),flag(e+0xc));
            if(!same || !victim.connected())suspended=true;
        }
        fprintf(log,"HEALTH_DELTA\t%u\t%u\t%.3f\n",before,health(p),result);
        observeGate(log,m,p,source,e,w,2);
        fprintf(log,"PAIR_RESULT\t%.3f\t%u\t%u\t%u\n",result,shooter.connected(),victim.connected(),isolated(m,table()));
        fflush(log);
    }
    if(!suspended && ready && attempted && paidDose(amount,result,before,health(p)) && victim.connected() && shooter.connected()){
        credit.valid=collect(log,m,victim,i,j,float(before-health(p))/10.f,paid,hull,credit);
        if(!credit.valid)fprintf(log,"CREDIT_LOCAL_ONLY\t%u\n",used+1);
    }
    if(credit.valid && !suspended)credit.linked=linkedBase(log,m,victim,suspended);
    if(credit.valid && !suspended && pool[j].setup){
        auto& dst=pool[j];
        const auto& src=pool[i];
        fprintf(log,"CONFIG_HIT\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",used+1,
            src.token,dst.token,src.equipment.configured,dst.equipment.configured,
            src.equipment.same(src.q),dst.equipment.same(dst.q));
        const bool same=credit.linked>0 && dst.points==credit.linked && readEquip(dst.q)==dst.setup;
        if(!same)credit.linked=0;
        const bool input=src.borrowed ? (!i&&shooter.borrowed&&shooter.connected()&&
            object(src.q+0x3b0)==base+0x2637e10) : (src.setup&&readEquip(src.q)==src.setup);
        if(same && input &&
           src.equipment.same(src.q) && dst.equipment.same(dst.q) &&
           src.pawn==source && dst.pawn==p && src.q==shooter.q && dst.q==victim.q &&
           small(m+0xd98)==21 && readable(object(m+0xd90),21*8) &&
           shooter.connected() && victim.connected() && single() && isolated(m,table())){
            using Difference=float(*)(uintptr_t,uintptr_t,uintptr_t,bool);
            const float diff=reinterpret_cast<Difference>(base+0x59ee80)(m,source,p,false);
            if(diff>0 && diff<=10 && shooter.connected() && victim.connected() && isolated(m,table()) &&
               (src.borrowed?shooter.connected():readEquip(src.q)==src.setup) && readEquip(dst.q)==dst.setup)
                credit.difference=diff;
        }
        fprintf(log,"LIFE_HIT\t%u\t%u\t%u\t%u\t%u\t%d\t%u\t%.6f\n",used+1,i,j,src.token,dst.token,credit.linked,same,credit.difference);
    }
    const bool retain=credit.valid && !suspended && single() && isolated(m,table());
    // A lethal impact retires the aircraft record inside park(). Authenticate
    // both owners before that point and retain only this round's sequence tokens.
    if(retain && shooter.connected() && victim.connected()){
        const auto& round=bridge::temporary;
        auto matches=[&](unsigned seat,uintptr_t plane){
            const auto& rec=pool[seat];
            const auto view=round.find(seat,plane,rec.token);
            return view && rec.pawn==plane && rec.mode==m && rec.round==round.number &&
                round.mode==m && view->state==rec.state && view->controller==rec.controller &&
                view->life==rec.generation && view->life==life[seat];
        };
        if(matches(i,source) && matches(j,p)){
            credit.sourceToken=pool[i].token;
            credit.targetToken=pool[j].token;
        }
    }
    const bool freedTarget=park(log,victim,j,retain);
    const bool freedShooter=park(log,shooter,i,retain);
    fprintf(log,"PAIR_END\t%u\t%u\t%u\n",freedTarget,freedShooter,isolated(m,table()));
    settlement::traceInput(log,"exit",used+1);
    offline_snapshot::sample(log,900002);
    if(freedTarget&&freedShooter)observeGate(log,m,p,source,e,w,3);
    const unsigned after=health(p);
    if(suspended||!freedTarget||!freedShooter||!single()||!isolated(m,table())||!attempted||
       !paidDose(amount,result,before,after)){
        suspended=true;
        fprintf(log,"PAIR_SUSPEND\t%u\t%u\t%u\t%u\t%.3f\n",i,j,before,after,result);
    }
    fclose(log);
    nested=false;
    if(!attempted)return tdm(m,p,amount,e,source,w);
    return result;
}
}
