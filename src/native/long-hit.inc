// Only this mode instance is extended. Aircraft and projectile method tables are untouched.
#include "hit-rule.inc"
namespace path {
using Handler=float(*)(uintptr_t,uintptr_t,float,uintptr_t,uintptr_t,uintptr_t);
static const auto tdm=reinterpret_cast<Handler>(base+0x59b5f0);
#include "native-factors.inc"
struct Credit { unsigned sourceToken{},targetToken{}; unsigned sums[8]{}; /* tenths of HP */ bool valid{}; int linked{}; float difference{}; };
struct Hit {
    uintptr_t missile,shooter,victim;
    DWORD namePart;
    unsigned target,source;
    float amount,tdmResult,parentResult;
    unsigned priorUse,life;
    double at;
    uintptr_t flightSource{},flightTarget{};
    double observed{};
    Factors factors{};
    Credit credit{};
    unsigned before10{},after10{};
    float credited() const {
        if(tdmResult>0 && parentResult==0)return tdmResult;
        if(parentResult>0 && tdmResult==0)return parentResult;
        return 0;
    }
};
#include "ordnance.inc"
static Hit applied[maxHits]{};
static uintptr_t guns[8]{}, specials[8]{};
// e.kind indicates the engine damage type. Match the equipped class for
// special actors. Pulse shots use a distinct transient projectile on some jets.
constexpr bool ownedDirect(unsigned kind,bool gun,bool special,bool pilot) {
    return (kind==3 && gun) || (pilot && (kind==5 || (special && kind>=3 && kind<=15)));
}
static_assert(ownedDirect(5,false,false,true)&&ownedDirect(3,true,false,false)&&
    ownedDirect(7,false,true,true)&&!ownedDirect(2,false,true,true)&&
    !ownedDirect(6,false,false,true)&&!ownedDirect(5,false,false,false));
// A rocket or beam emitted by the equipped launcher may have its own
// UClass. The direct owner link, native event kind and active slot must agree.
constexpr bool childShot(unsigned slot,unsigned kind){
    if(kind==4)return slot==1022||slot==1212||slot==1260||slot==1300||slot==1310;
    return kind==3 && (slot==1061||slot==1072||slot==1120||slot==1121||slot==1291||slot==1381);
}
static_assert(childShot(1061,3)&&childShot(1212,4)&&!childShot(1062,3)&&!childShot(1061,2));
// AC7 grants damage only through its own weapon callback. A fired pulse or
// beam can generate several events on the same weapon actor. That actor is not
// a missile, so a target handle and a new missile allocation are not required.
static bool directFire(unsigned i,float a,uintptr_t event,uintptr_t w,uintptr_t source){
    if(i>=8||!weaponDose(a)||!readable(event,16)||!readable(w,0x3c0)||
       !source||w==source||object(w+0x3b8)!=source||!object(w+0x10))return false;
    const auto kind=flag(event+0xc);
    const bool pilot=i==0 && cache.activeRound==roundNumber && cache.slot<=2 &&
        sides::roster[0]==source && cache.selectedModel==cache.choices[0].model;
    const auto klass=object(w+0x10);
    const unsigned code=cache.selectedModel*10u+cache.slot;
    const bool child=pilot && specials[i] && childShot(code,kind);
    return object(w)!=base+0x274c4c8 && (child||ownedDirect(kind,klass==guns[i],klass==specials[i],pilot));
}
static unsigned life[8]{};
static unsigned used{},visits{},rejected{},repeated{};
static bool nested{},renewed[8]{};
static bool live(uintptr_t pawn){
    return readable(pawn,0x1258) && local_actor::currentPlane(pawn) &&
        !object(pawn+0xa50) && flag(pawn+0x4e8)==1 && !flag(pawn+0x4e9);
}
// Only the host has a persistent game-owned flight record. Never allow
// a host *target* into the unregistered-target path.
static bool liveSource(uintptr_t p){
    return live(p)||(p&&p==sides::roster[0]&&readable(p,0x1258)&&local_actor::currentPlane(p)&&
        flag(p+0x4e8)==1&&!flag(p+0x4e9)&&object(p+0xa50)&&sides::flightOwner(p,0));
}
static bool localMissile(uintptr_t weapon){
    // A network-mode projectile can still be owned by our standalone room.
    // Neither flag alone proves a hit. Require the native damage callback,
    // both actor links, opposing seats and a single verified health delta.
    const auto net=flag(weapon+0x5be);
    return flag(weapon+0x42c)==1&&(!net||(net==1&&
        bridge::localSession.state()==offline_session::Stage::playing&&
        bridge::temporary.assigned==255&&bridge::pool.managed()));
}
// Evidence is stored on the latest accepted hit of this identity, not on the
// plane. A later hit creates its own record with no transferable permission.
static void observe(FILE* log,const uintptr_t* data){
    if(!countdown::timer.active || !sides::enabled || data[35]>64)return;
    const auto now=countdown::timer.elapsed;
    for(unsigned k=0;k<data[35];++k){
        const auto w=data[36+k*3],i=data[37+k*3],j=data[38+k*3];
        const auto family=data[38+3*data[35]+k];
        const auto klass=data[39+4*data[35]];
        const bool salvo=!i && family==80 && cache.selectedModel==140 && cache.slot==0;
        if(i>=8 || j>=8 || (i%2)==(j%2) || !readable(w,0x880) ||
           (salvo ? (!klass || object(w+0x10)!=klass || !object(w) || object(w)==base+0x274c4c8) :
                    object(w)!=base+0x274c4c8) || object(w+0x3b8)!=sides::roster[i] ||
           object(w+0x418)!=sides::roster[j] || !liveSource(sides::roster[i]) || !live(sides::roster[j]))continue;
        const auto part=*reinterpret_cast<const DWORD*>(w+0x1c);
        if(family==60){
            // Lua identified a moving standard missile with parts and this target.
            // Match the actor's identity again at impact. Never infer a hit from proximity.
            Projectile* freeSlot=nullptr;
            for(auto& q:boosted){
                if(q.w==w&&q.part==part){freeSlot=&q;break;}
                if(!freeSlot&&(!q.w||now-q.at>=1.0))freeSlot=&q;
            }
            if(freeSlot){
                if(freeSlot->w!=w||freeSlot->part!=part||now-freeSlot->at>1.0)
                    fprintf(log,"STANDARD_TRACK\t%llu\t%llu\t%u\t%.4f\n",i,j,life[j],now);
                *freeSlot={w,part,sides::roster[i],sides::roster[j],life[j],60,now};
            }
        }else if(family!=40){
            if(i || (family!=50 && family!=80) || !observedSpecial(cache.selectedModel,cache.slot,static_cast<float>(family)))continue;
            for(auto& q:flights){
                if(q.w && (q.w!=w || q.part!=part) && now-q.at<1.0)continue;
                q={w,part,sides::roster[i],sides::roster[j],life[j],static_cast<unsigned>(family),now,salvo?klass:0,salvo?object(w):0};
                fprintf(log,"SP_TRACK\t%llu\t%llu\t%llu\t%u\t%.5f\n",i,j,family,life[j],now);
                break;
            }
        }
        for(unsigned n=used;n>0;--n){
            auto& h=applied[n-1];
            if(h.missile!=w || h.namePart!=part)continue;
            if(now>h.at+((h.source==0 && cache.selectedModel==140 && h.amount==80)?11.25:10.75)){
                h.flightSource=sides::roster[i];h.flightTarget=sides::roster[j];h.observed=now;
                fprintf(log,"REUSE_OBS\t%u\t%llu\t%llu\t%.5f\t%.5f\n",n,i,j,h.at,now);
            }
            break;
        }
    }
}
#include "impact.inc"
__declspec(noinline) static float apply(uintptr_t m,uintptr_t p,float a,uintptr_t event,uintptr_t source,uintptr_t w){
    const auto callSite=reinterpret_cast<uintptr_t>(_ReturnAddress());
    if(GetCurrentThreadId()!=trial.thread || !trial.armed || trial.mode!=m)return tdm(m,p,a,event,source,w);
    ++visits;
    const auto i=sides::seat(source),j=sides::seat(p);

    if(visits<256 && !nested && countdown::timer.active && sides::enabled && isolated(m,table())){
        FILE* f=nullptr;
        if(!openEvidence(&f,logfile)){
            const bool missile=readable(w,0x880);
            fprintf(f,"DAMAGE_SOURCE\t%u\t%u\t%u\t%.1f\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                visits,i,j,a,unsigned(callSite==base+0x7f8801),unsigned(opponent(i,j)),unsigned(liveSource(source)),unsigned(live(p)),
                unsigned(readable(p,0x140) && flag(p+0x110)==3 && (flag(p+0x13c)&2)),
                unsigned(readable(event,16) && flag(event+0xc)==2),unsigned(missile && object(w)==base+0x274c4c8),
                unsigned(missile && object(w+0x3b8)==source),unsigned(missile && object(w+0x418)==p),
                unsigned(missile && localMissile(w)),unsigned(object(m+0x478)==sides::roster[0]),
                unsigned(j<8 && damageLimit(cache.choices[j].hull)>0));
            fclose(f);
        }
    }

    // Diagnostic only. Reuse the existing per-world handler, do not alter handling.
    const bool pilotEvent=!i && j<8 && !nested && countdown::timer.active && sides::enabled &&
        isolated(m,table()) && readable(w,0x880) && readable(event,16) && liveSource(source) && live(p);
    if(pilotEvent){
        FILE* trace=nullptr;
        if(!openEvidence(&trace,logfile)){
            fprintf(trace,"PILOT_DAMAGE_EVENT\t%u\t%u\t%u\t%.5f\t%.4f\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                visits,i,j,countdown::timer.elapsed,a,callSite==base+0x7f8801,flag(event+0xc),
                object(w)==base+0x274c4c8,object(w+0x3b8)==source,object(w+0x418)==p,
                flag(w+0x5be),flag(w+0x42c),impact::health(p));
            fclose(trace);
        }
    }
    const bool gun=directFire(i,a,event,w,source);
    unsigned family=0;
    bool salvo=false;
    if(a==60&&i<8&&j<8&&opponent(i,j)&&!nested&&countdown::timer.active&&readable(w,0x880)&&
       object(w)==base+0x274c4c8&&object(w+0x3b8)==source&&object(w+0x418)==p){
        const auto stamp=*reinterpret_cast<const DWORD*>(w+0x1c);
        for(const auto& q:boosted)if(sameBoosted(q,w,stamp,source,p,life[j],countdown::timer.elapsed)){
            family=60;
            break;
        }
    }
    if(pilotEvent && observedSpecial(cache.selectedModel,cache.slot,a) && cache.activeRound==roundNumber){
        const auto stamp=*reinterpret_cast<const DWORD*>(w+0x1c);
        for(const auto& q:flights)if(q.matches(w,stamp,source,p,life[j],cache.slot,a,countdown::timer.elapsed,cache.selectedModel) &&
            q.classMatch(cache.selectedModel,object(w+0x10),object(w))){
            family=q.family;
            salvo=q.admmClass!=0;
            break;
        }
    }
    if(!countdown::timer.active || nested || !sides::enabled || callSite!=base+0x7f8801 || !weaponDose(a) ||
       !opponent(i,j) || used>=maxHits ||
       !isolated(m,table()) || GetTickCount64()-trial.started>=limitMs ||
       object(m+0x478)!=sides::roster[0] || object(trial.world+0xf0)!=m ||
       !live(p) || !liveSource(source) || flag(p+0x110)!=3 || !(flag(p+0x13c)&2) ||
       (!gun && (!readable(event,16) || flag(event+0xc)!=2 || !readable(w,0x880) ||
       (!salvo && object(w)!=base+0x274c4c8) || object(w+0x3b8)!=source || object(w+0x418)!=p ||
       !localMissile(w))) ||
       object(base+0x26357d0+288*8)!=base+0x3d1ea0 ||
       object(base+0x2587d40+288*8)!=base+0x3d1ea0){
        ++rejected;
        if(!nested && countdown::timer.active && sides::enabled && isolated(m,table()) &&
           j<8 && live(p) && visits<=2400){
            const auto token=visits;
            const auto before=impact::health(p);
            const auto kind=readable(event,16)?flag(event+0xc):255;
            const auto origin=callSite>=base && callSite<base+0x3000000?unsigned(callSite-base):0;
            const bool owned=i<8 && readable(w,0x3c0) && object(w+0x3b8)==source;
            const bool missile=owned&&readable(w,0x880)&&object(w)==base+0x274c4c8;
            const auto x=missile?flag(w+0x5be):255u;
            const auto y=missile?flag(w+0x42c):255u;
            const auto stock=tdm(m,p,a,event,source,w);
            FILE* trace=nullptr;
            if(!openEvidence(&trace,logfile)){
                fprintf(trace,"WEAPON_MODE\t%u\t%u\t%u\t%u\t%u\n",token,i,j,x,y);
                fprintf(trace,"OTHER_DAMAGE\t%u\t%u\t%u\t%.5f\t%.4f\t%x\t%u\t%u\t%u\t%u\t%.5f\t%u\n",
                    token,i,j,countdown::timer.elapsed,a,origin,kind,w==source,owned,before,stock,
                    (sides::seat(p)==j && readable(p,0x1258))?impact::health(p):~0u);
                fclose(trace);
            }
            return stock;
        }
        if(!pilotEvent)return tdm(m,p,a,event,source,w);
        const auto token=visits;
        const auto stock=tdm(m,p,a,event,source,w);
        FILE* trace=nullptr;
        if(!openEvidence(&trace,logfile)){
            fprintf(trace,"PILOT_PASSTHROUGH\t%u\t%.5f\t%u\n",token,stock,
                (sides::seat(p)==j && readable(p,0x1258))?impact::health(p):~0u);
            fclose(trace);
        }
        return stock;
    }
    // A repeated collision cannot consume the same observed flight twice.
    unsigned priorUse=0;
    const auto part=*reinterpret_cast<const DWORD*>(w+0x1c);
    if(gun && used){
        const auto& last=applied[used-1];
        if(last.missile==w && last.namePart==part && last.shooter==source && last.victim==p &&
           last.life==life[j] && last.at==countdown::timer.elapsed && last.amount==a){
            ++repeated;return tdm(m,p,a,event,source,w);
        }
    }
    for(unsigned n=used;!gun && n>0;--n){
        const unsigned k=n-1;
        const auto& prev=applied[k];
        if(prev.missile!=w || prev.namePart!=part)continue;
        // A second, different SASM component may arrive at the exact same game tick.
        if(family==50 && prev.source==0 && prev.target==j && prev.shooter==source && prev.victim==p &&
           prev.life==life[j] && prev.tdmResult>0 &&
           companion(prev.amount,a,prev.at,countdown::timer.elapsed))break;
        if(prev.flightSource==source && prev.flightTarget==p && prev.observed>prev.at+((prev.source==0 && cache.selectedModel==140 && prev.amount==80)?11.25:10.75) &&
           countdown::timer.elapsed>=prev.observed && countdown::timer.elapsed-prev.observed<1.0){
            priorUse=n;
            break;
        }
        FILE* trace=nullptr;
        if(!openEvidence(&trace,logfile)){
            fprintf(trace,"REPEAT_CHECK\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%.4f\n",k+1,i,j,
                applied[k].source,applied[k].target,applied[k].shooter==source,applied[k].victim==p,countdown::timer.elapsed);
            fclose(trace);
        }
        ++repeated;
        return tdm(m,p,a,event,source,w);
    }
    // Count confirmed damage against this airframe, not the previous occupant of a slot.
    // Local mortality probe: each slot can take a full sequence of missile strikes.
    unsigned received=0;
    for(unsigned k=0;k<used;++k)if(applied[k].target==j && applied[k].life==life[j] && applied[k].victim==p && applied[k].credited()>0)++received;
    const auto cap=cache.choices[j].hull/10u;
    if(!cap || received>=cap){
        ++rejected;
        return tdm(m,p,a,event,source,w);
    }
    // One engine call, after duplicate and lifetime checks. A real stock
    // hit is committed only if the health observed on the same aircraft agrees.
    const auto before=impact::health(p);
    bool attempted=false;
    Credit credit{};
    const auto result=impact::query(callSite,m,p,a,event,source,w,attempted,credit,salvo);
    const auto after=impact::health(p);
    if(!attempted || !(result>0))return result;
    // Native damage and health getters can differ by a few float ULPs.
    // The committed record uses the verified integer delta, never nominal damage.
    const bool validWorld=isolated(m,table()) && !object(p+0xa50) && sides::flightOwner(source,i) &&
        used<maxHits && impact::single() && sides::seat(source)==i && sides::seat(p)==j;
    if(!validWorld || !paidDose(a,result,before,after) ||
       !credit.valid || !credit.sourceToken || !credit.targetToken){
        FILE* log=nullptr;
        if(!openEvidence(&log,logfile)){
            fprintf(log,"DELTA_REJECT\t%u\t%u\t%u\t%u\t%.9f\t%.9f\t%u\t%u\t%u\t%u\n",
                    i,j,before,after,a,result,validWorld,credit.valid,credit.sourceToken,credit.targetToken);
            fclose(log);
        }
        return result;
    }
    // A rejected native event must never run a second damage handler or
    // advance the local ledger. A collision alone is not a confirmed hit.
    auto& hit=applied[used++];
    hit={w,source,p,part,j,i,float(tenths(a))/10.f,float(before-after)/10.f,0.0f,priorUse,life[j],countdown::timer.elapsed};
    hit.credit=credit;hit.before10=before;hit.after10=after;
    if(!after){
        for(auto& q:seeker::fleet)if(q.own==p || q.other==p)q.running=false;
    }
    // No Lua callback in a native damage event. Relay only successful local hits
    // to the next game-thread poll. Identity never leaves the world.
    if(hit.credited()>0 && isolated(m,table())){
        ::local_players::confirmed(m,used,i,j,source,p,before,after,w);
        hit.factors=measureFactors(m,source,p);
        // Do not compare against the no-aircraft default. The linked
        // cost calculation has the actual slots/parts of both planes.
        if(hit.credit.difference>0 && hit.factors.basePoints>0)
            hit.factors.cost=hit.credit.difference;
        const int detachedBase=hit.factors.basePoints;
        if(detachedBase>0 && hit.credit.linked>0)hit.factors.basePoints=hit.credit.linked;
        FILE* f=nullptr;
        if(!openEvidence(&f,logfile)){
            fprintf(f,"BASE_PAIR\t%u\t%d\t%d\t%d\n",used,hit.credit.linked,detachedBase,hit.factors.basePoints);
            if(gun || !i)fprintf(f,"LOCAL_WEAPON\t%u\t%u\t%u\t%u\t%u\t%.3f\t%.3f\t%u\t%u\n",used,i,j,cache.choices[i].model,flag(event+0xc),a,result,before,after);
            if(gun && flag(event+0xc)==3 && readable(w,0x18) && object(w+0x10)==guns[i])fprintf(f,"GUN_APPLIED\t%u\t%u\t%u\t%.3f\t%.3f\t%u\t%u\n",used,i,j,a,result,before,after);
            if(family==60)fprintf(f,"STANDARD_APPLIED\t%u\t%u\t%u\t%.3f\t%.3f\t%u\t%u\n",used,i,j,a,result,before,after);
            else if(family)fprintf(f,"SP_APPLIED\t%u\t%u\t%u\t%.3f\t%.3f\t%u\t%u\n",used,j,family,a,result,before,after);
            if(priorUse)fprintf(f,"REUSE_HIT\t%u\t%u\t%u\t%u\t%.5f\t%.5f\n",
                used,priorUse,i,j,applied[priorUse-1].observed,hit.at);
            fprintf(f,"NATIVE_FACTORS\t%u\t%u\t%u\t%d\t%.9f\t%.9f\n",
                    used,i,j,hit.factors.basePoints,hit.factors.cost,hit.factors.placing);
            fprintf(f,"CONFIRM\t%u\t%u\t%u\t%.3f\n",used,i,j,hit.credited());
            fclose(f);
        }
    }
    return result;
}
static void report(FILE* f){
    fprintf(f,"LOG_STATUS\t%u\t%u\n",evidenceOpens,evidenceFailures);
    fprintf(f,"DISPATCH\t%u\t%u\t%u\t%u\n",visits,used,rejected,repeated);
    for(unsigned k=0;k<used;++k){
        const auto& h=applied[k];
        if(h.priorUse)fprintf(f,"RECYCLED\t%u\t%u\t%u\t%u\n",k+1,h.priorUse,h.source,h.target);
        fprintf(f,"HIT\t%u\t%u\t%u\t%.3f\t%.3f\t%.3f\n",k+1,h.source,h.target,h.amount,h.tdmResult,h.parentResult);
    }
}
}
