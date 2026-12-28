// A two-word loadout is not a small bounded diagnostic count.
static unsigned readEquip(uintptr_t record){
    unsigned result{};
    static_assert(sizeof(result)==4);
    std::memcpy(&result,reinterpret_cast<const void*>(record+0x3b8),sizeof(result));
    return result;
}
static constexpr unsigned packEquip(unsigned model,unsigned slot){
    return model|(slot<<16);
}
static_assert(packEquip(128,1)==65664 && packEquip(109,2)==131181 && packEquip(140,0)==140);
static bool clearHeader(uintptr_t q,uintptr_t head){
    return head && object(q+0x88)==head && !object(q+0x90) && readable(head,48) &&
        object(head)==head && object(head+8)==head && object(head+16)==head && flag(head+25)==1;
}
// The allocation remains private and unbound between callbacks. Neither
// the damage table nor the local seat index represents a network identity.
static bool matchesSeat(uintptr_t,unsigned);
#include "instance-selection.inc"
struct Frame {
    uintptr_t q{},head{},world{},mode{},controller{},state{},pawn{},context{};
    unsigned generation{},round{},token{},hits{};
    unsigned setup{},saved{},hull{};
    int points{};
    LocalEquipment equipment{};
    bool borrowed{};
    bool safe() const {
        return !borrowed && q && readable(q,2088) && object(q)==base+0x263b080 && detached(q) &&
            (!setup || (equipment.same(q) && readEquip(q)==setup)) && !small(q+0x2c) && emptyWeak(q+0x80) && object(q+0x3a8)==context &&
            object(q+0x88)==head && readable(head,48) && object(q+0x90)<=4;
    }
};
static Frame pool[8]{};
static unsigned issuedFrames{},disposedFrames{};
static bool emptyPool(){
    for(const auto& r:pool)if(r.q)return false;
    return issuedFrames==disposedFrames;
}
static bool retire(FILE* f,unsigned seat,unsigned reason){
    if(seat>=8 || GetCurrentThreadId()!=trial.thread)return false;
    auto& r=pool[seat];
    if(!r.q)return true;
    if(r.borrowed){
        // This frame is an observation. Its owner may already have released it.
        if(seat || r.mode!=trial.mode || r.round!=roundNumber || r.world!=trial.world)return false;
        if(f)fprintf(f,"NATIVE_FRAME_RETURN\t%u\t%u\n",r.token,reason);
        ++disposedFrames;r=Frame{};return true;
    }
    if(!r.safe() || r.mode!=trial.mode || r.world!=trial.world || r.round!=roundNumber ||
       r.generation!=life[seat] || flag(base+0x58ad95)!=0xc3 || flag(base+0x58ad99)!=0xc3)return false;
    const unsigned n=static_cast<unsigned>(object(r.q+0x90));
    using Clear=void(*)(uintptr_t);
    reinterpret_cast<Clear>(base+0x58ad40)(r.q);
    const bool clean=clearHeader(r.q,r.head) && r.safe();
    if(!clean)return false;
    if(r.setup){
        if(r.equipment.configured){
            const bool restored=r.equipment.restore(r.q);
            if(f)fprintf(f,"INSTANCE_RELEASE\t%u\t%u\n",r.token,restored);
            if(!restored)return false;
        }else std::memcpy(reinterpret_cast<void*>(r.q+0x3b8),&r.saved,sizeof(r.saved));
        if(readEquip(r.q)!=r.saved)return false;
        if(f)fprintf(f,"LIFE_WORD_END\t%u\t%u\t%u\n",r.token,r.saved,readEquip(r.q));
        if(f)fprintf(f,"LIFE_RESTORE\t%u\t%u\t%u\n",seat,r.generation,r.token);
    }
    dispose(r.q,1);
    ++disposedFrames;
    if(f)fprintf(f,"AIRFRAME_END\t%u\t%u\t%u\t%u\t%u\t%u\n",seat,r.generation,r.token,reason,r.hits,n);
    r=Frame{};
    return true;
}
static void drain(uintptr_t m){
    if(nested || m!=trial.mode || GetCurrentThreadId()!=trial.thread)return;
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))f=nullptr;
    for(unsigned i=0;i<8;++i)retire(f,i,2);
    if(f){
        fprintf(f,"AIRFRAME_TOTAL\t%u\t%u\t%u\t%u\n",roundNumber,issuedFrames,disposedFrames,emptyPool()?1u:0u);
        fclose(f);
    }
    if(emptyPool())issuedFrames=disposedFrames=0;
}
static bool matchesSeat(uintptr_t p,unsigned i){
    return i<8 && cache.states[i] && ownedHere(p,i) && object(p+0x388)==cache.states[i] &&
           object(forSeat(cache,i)+0x388)==cache.states[i];
}
static bool acquire(FILE* f,Record& rec,uintptr_t p,unsigned i,bool start=false){
    if(!matchesSeat(p,i) || !liveSource(p))return false;
    if(pool[i].borrowed){
        const auto& host=pool[i];
        if(i||start||host.generation!=life[i]||host.world!=trial.world||host.mode!=trial.mode||
            host.round!=roundNumber||host.controller!=cache.pilot||host.pawn!=p||
            host.state!=cache.states[0]||object(p+0xa50)!=host.q||
            !bridge::temporary.find(0,p,host.token))return false;
        rec={p,host.q,bridge::room.client,true};
        return rec.connected();
    }
    auto& r=pool[i];
    const bool reuse=r.q!=0;
    if(start && reuse)return false;
    if(reuse){
        if(!r.safe() || r.generation!=life[i] || r.world!=trial.world || r.mode!=trial.mode ||
           r.round!=roundNumber || r.controller!=forSeat(cache,i) || r.pawn!=p || r.state!=cache.states[i])return false;
        rec.q=r.q;
    }
    const bool linked=rec.attach(p);
    if(!rec.q)return false;
    if(!reuse){
        r={rec.q,object(rec.q+0x88),trial.world,trial.mode,forSeat(cache,i),cache.states[i],p,
           object(rec.q+0x3a8),life[i],roundNumber,++issuedFrames,0};
    }
    fprintf(f,start?"LIFE_NEW\t%u\t%u\t%u\t%u\t%u\t%u\n":"AIRFRAME_CALL\t%u\t%u\t%u\t%u\t%u\t%u\n",used+1,i,life[i],r.token,reuse?1u:0u,r.hits);
    return linked && object(r.q+0x88)==r.head && object(r.q+0x3a8)==r.context &&
           (r.hits ? object(r.q+0x90)>0 && object(r.q+0x90)<=r.hits : clearHeader(r.q,r.head));
}
static bool park(FILE* f,Record& rec,unsigned i,bool keep){
    auto& r=pool[i];
    if(r.borrowed||rec.borrowed){
        const bool ok=!i&&r.borrowed&&rec.borrowed&&r.q==rec.q&&r.pawn==rec.p&&rec.connected();
        rec={};return ok;
    }
    if(!rec.q || rec.q!=r.q || !rec.unlink() || !r.safe())return false;
    rec.q=0;
    if(!keep)return retire(f,i,4);
    if(!health(r.pawn))return retire(f,i,1);
    if(!live(r.pawn) || !matchesSeat(r.pawn,i)){retire(f,i,4);return false;}
    fprintf(f,"AIRFRAME_PARK\t%u\t%u\t%u\t%u\t%u\n",used+1,i,life[i],r.token,r.hits);
    return true;
}

static bool collect(FILE* f,uintptr_t m,const Record& victim,unsigned source,unsigned target,
                    float amount,unsigned paid,unsigned hull,Credit& output){
    const auto q=victim.q;
    if(!q || !readable(q,2088) || !victim.connected() || !single() || !isolated(m,table()) ||
       !trial.armed || cache.activeRound!=roundNumber || cache.sideRound!=roundNumber ||
       cache.seatMode!=m || object(trial.b+0x40)!=bridge::room.client || object(trial.world+0xf0)!=m ||
       used>=maxHits || source>=8 || target>=8 || cache.mapped[source]==cache.mapped[target] ||
       victim.p!=sides::roster[target] || !(amount>0 && amount<=200) || !sameDose(amount,tenths(amount)) ||
       paid+tenths(amount)>hull || flag(base+0x58ad36)!=0xc3 ||
       flag(base+0x58ad95)!=0xc3 || flag(base+0x58ad99)!=0xc3 || flag(base+0x58b40d)!=0xc3 ||
       flag(base+0x58a966)!=0xc3 || flag(base+0x58aaaa)!=0xc3)return false;
    const auto head=object(q+0x88);
    auto& frame=pool[target];
    if(frame.q!=q || head!=frame.head || !readable(head,48) || object(q+0x90)>4)return false;
    const auto gs=object(m+0x3c0);
    if(!readable(gs,0x390) || small(gs+0x388)!=8 || small(gs+0x38c)<8)return false;
    const auto list=object(gs+0x380);
    if(!readable(list,64))return false;
    unsigned index[8]{},seen=0;
    for(unsigned i=0;i<8;++i){
        unsigned j=0;
        if(!cache.states[i])return false;
        while(j<8 && object(list+8*j)!=cache.states[i])++j;
        if(j>=8 || (seen&(1u<<j)))return false;
        index[i]=j;
        seen|=1u<<j;
    }
    unsigned owners[200]{},doses[200]{},expected[8]{},entries=0,prior=0;
    for(unsigned k=0;k<used;++k){
        const auto& h=applied[k];
        if(h.target!=target || h.life!=life[target])continue;
        if(entries+1>=hull/10u || entries+1>=200u || h.victim!=victim.p || h.source>=8 ||
           cache.mapped[h.source]==cache.mapped[target] || !(h.credited()>0 && h.credited()<=200) ||
           !sameDose(h.credited(),tenths(h.credited())))return false;
        owners[entries]=h.source;
        doses[entries]=tenths(h.credited());
        prior+=doses[entries++];
    }
    if(seen!=255 || prior!=paid)return false;
    owners[entries]=source;
    doses[entries++]=tenths(amount);
    using Add=void(*)(uintptr_t,uint64_t,float);
    using Find=float(*)(uintptr_t,uint64_t);
    const auto add=reinterpret_cast<Add>(base+0x58ac80);
    const auto find=reinterpret_cast<Find>(base+0x58ad50);
    unsigned distinct=0;
    for(unsigned k=0;k+1<entries;++k){
        const auto i=owners[k];
        if(!expected[i])++distinct;
        expected[i]+=doses[k];
    }
    // History is a cross-check only. Never insert a previous hit.
    if(frame.hits+1!=entries || object(q+0x90)!=distinct || (!distinct && !clearHeader(q,head)))return false;
    for(unsigned i=0;i<8;++i)if(!sameDose(find(q,index[i]),expected[i]))return false;
    if(!expected[source])++distinct;
    expected[source]+=doses[entries-1];
    add(q,index[source],amount);
    ++frame.hits;
    bool ok=object(q+0x88)==head && object(q+0x90)==distinct;
    fprintf(f,"CREDIT_STEP\t%u\t%u\t%u\t%u\t%.1f\t%.1f\t%u\n",used+1,frame.token,source,target,prior/10.,doses[entries-1]/10.,frame.hits);
    for(unsigned i=0;i<8 && ok;++i){
        const auto share=find(q,index[i]);
        if(!sameDose(share,expected[i]))ok=false;
        else output.sums[i]=expected[i];
    }
    const bool clean=object(q+0x88)==head && object(q+0x90)==distinct && victim.connected() && single() && isolated(m,table());
    fprintf(f,"CREDIT_TABLE\t%u\t%u\t%u\t%u\t%u\t%u\t%u",used+1,target,life[target],entries,distinct,ok?1u:0u,clean?1u:0u);
    for(auto value:output.sums)fprintf(f,"\t%.1f",value/10.);
    fputc('\n',f);
    return ok && clean;
}
