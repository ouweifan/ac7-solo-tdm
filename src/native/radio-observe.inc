// The actor owns the subscriptions and removes them at EndPlay (slot 94).
// No event dispatch, no participants, no changes to the game's session.
namespace own_radio {
static constexpr unsigned lists[3]={0x13c0,0x1430,0x14a0};
static constexpr unsigned receivers[3]={0x8083f0,0x8083a0,0x8082b0};
// References to retired planes are equality tokens only. Never dereference them.
struct Subscription {
    unsigned round,life;
    uintptr_t mode,plane,component,weak,handles[3];
};
static Subscription last{};
static unsigned refused{};
static uintptr_t callback(uintptr_t m,unsigned i,unsigned index){
    auto box=m+lists[i];
    auto count=small(box+0x50),cap=small(box+0x54);
    auto buf=object(box+0x40);
    if(small(box+0x64)||count>cap||cap>32||index>=count||count>2||(!buf && count>1))return 0;
    const auto node=(buf?buf:box)+64*index;
    if(!readable(node,64)||small(node+0x30)!=3)return 0;
    const auto fun=object(node+0x20);
    return readable(fun,0x30)?fun:0;
}
// Only this build's original first entry and our own verified local callbacks are allowed.
static bool exact(uintptr_t m,const Subscription* s,unsigned mask){
    if(mask>7u || (mask && (!s||s->mode!=m||!s->weak)))return false;
    const auto ui=callback(m,0,0);
    if(!ui||object(ui)!=base+0x2d638d0||object(ui+0x10)!=base+0x721c50||
       object(base+0x2d638d0+0x68)!=base+0x1a72cd0)return false;
    for(unsigned i=0;i<3;++i){
        const auto box=m+lists[i];
        const unsigned present=(mask>>i)&1;
        if(small(box+0x64)||small(box+0x50)!=present+(i==0)||small(box+0x54)>32)return false;
        if(!present)continue;
        auto fun=callback(m,i,i==0?1u:0u);
        const auto id=s->handles[i];
        if(!id||id==UINTPTR_MAX||!fun||object(fun)!=base+0x25872e8||
            object(base+0x25872e8+0x68)!=base+0x83b6d0||object(fun+0x10)!=base+receivers[i]||
            object(fun+8)!=s->weak||object(fun+0x28)!=id)return false;
        for(unsigned j=0;j<i;++j)if(s->handles[j]==id)return false;
    }
    return true;
}
static bool capture(uintptr_t m,uintptr_t p,uintptr_t r,unsigned life){
    auto first=callback(m,0,1);
    if(!first||object(r+0x158)!=m||small(r+0x118)!=1)return false;
    Subscription now{roundNumber,life,m,p,r,object(first+8),
        {object(r+0x160),object(r+0x168),object(r+0x170)}};
    if(!exact(m,&now,7))return false;
    if(life){
        if(now.weak==last.weak)return false;
        for(auto id:now.handles)for(auto old:last.handles)if(id==old)return false;
    }
    last=now;
    return true;
}
static bool detach(FILE* f,uintptr_t m,uintptr_t ms,unsigned life){
    using namespace local_actor;
    // 807C00 unregisters in reverse order. Do not call the component's EndPlay.
    using Remove=void(*)(uintptr_t,uintptr_t);
    if(!exact(m,&last,7))return false;
    for(int j=2;j>=0;--j){
        if(!isolated(m,table())||trial.ticking)return false;
        reinterpret_cast<Remove>(base+0x71a040)(m+lists[j],last.handles[j]);
        const auto ok=exact(m,&last,(1u<<j)-1);
        fprintf(f,"RADIO_REMOVE\t%llu\t%u\t%d\t%u\n",ms,life,j,ok?1u:0u);
        fflush(f);
        if(!ok)return false;
    }
    return true;
}

// Only hand a replacement aircraft the previous local listeners in the settled
// interval before UE EndMatch. Initial setup still requires the live clock.
static bool overtimeWindow(uintptr_t ms,uintptr_t zero,bool replacement,bool active,bool ended,
                           bool byScore,double elapsed,double duration,float remaining,
                           bool settled,bool announced,bool decided){
    if(!zero || ms<zero || ms-zero<3500 || ms-zero>16500 || ms%500 || !replacement ||
       active || !ended || remaining!=0 || !settled || !announced || decided)return false;
    return duration>0 && elapsed>=0 && (byScore||elapsed>=duration);
}
static bool inUse{};
static void inspect(FILE* f,const uintptr_t* data,uintptr_t p,uintptr_t r){
    using namespace local_actor;
    const auto m=data[0],ms=data[1],pc=data[33];
    if(!readable(r,0x188)||object(r)!=base+0x2711fa8 || object(object(r)+94*8)!=base+0x807c00 ||
       object(r+0xe0)!=p||object(r+0x100)!=p||object(r+0x108)!=p||object(r+0x110)||
       !readable(pc,0x390)||object(pc+0x370)!=p||object(p+0x3a0)!=pc||object(m+0x478)!=p||
       object(trial.world+0xf0)!=m || object(p+0xa50)||!isolated(m,table())||trial.ticking||inUse)return;
    const auto kind=small(r+0x118);
    unsigned empty=0,quiet=0,freeID=0,match=0;
    bool originalPresent=false;
    unsigned details=0;
    for(unsigned i=0;i<3;++i){
        const auto box=m+lists[i],id=object(r+0x160+i*8);
        const auto n=small(box+0x50),cap=small(box+0x54);
        if(!id)freeID|=1u<<i;
        if(!small(box+0x64))quiet|=1u<<i;
        if(!n)empty|=1u<<i;
        if(small(box+0x64)||n>cap||cap>32||n>2)continue;
        const auto ptr=object(box+0x40);
        if(!ptr && n>1)continue;
        for(unsigned j=0;j<n;++j){
            const auto entry=(ptr?ptr:box)+j*64;
            if(!readable(entry,0x40)||small(entry+0x30)!=3)continue;
            const auto fun=object(entry+0x20);
            if(!readable(fun,0x30))continue;
            if(i==0 && !j && object(fun)==base+0x2d638d0 &&
               object(base+0x2d638d0+0x68)==base+0x1a72cd0 && object(fun+0x10)==base+0x721c50){
                originalPresent=true;
                // A different delegate implementation. Its payload is opaque.
                details=1u|(object(fun+0x18)?2u:0u)|(object(fun+0x28)?4u:0u);
            }
            if(id && object(fun)==base+0x25872e8 && object(fun+0x10)==base+receivers[i] &&
               object(fun+0x28)==id)match|=1u<<i;
        }
    }
    fprintf(f,"OWN_LIST\t%llu\t%u\n",ms,details);
    fprintf(f,"OWN_RADIO\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",ms,
        path::life[0],kind,empty,quiet,freeID,object(r+0x158)!=0,object(r+0x158)==m,match);
    const unsigned life=path::life[0];
    const bool replacement=life>0;
    if(refused==roundNumber||!originalPresent||empty!=(replacement?0u:6u)||quiet!=7||freeID!=7||
       object(r+0x158)||small(r+0x180)!=2||small(m+0x408)!=1||small(m+0x40c)!=7||
       !readable(p,0x18d0)||!object(pc+0x388)||object(p+0x11a8)!=data[4]||
       object(original+329*8)!=base+0x5a4e00||object(object(p)+212*8)!=base+0x7f81b0)return;
    const auto& clock=countdown::timer;
    const bool late=overtimeWindow(ms,zeroMs,replacement,clock.active,clock.done,clock.byScore,
                                  clock.elapsed,clock.span,clock.last,data[34]==1,cache.done,cache.shown);
    if(!clock.active && !late)return;
    if(!replacement){
        if(ms!=4000||last.round==roundNumber||kind!=1||small(m+0x1414)!=1||
           object(m+0x1400)||small(m+0x1484)||small(m+0x14f4)||!exact(m,nullptr,0))return;
    }else{
        if(last.round!=roundNumber||last.mode!=m||life!=last.life+1||
           last.plane==p||last.component==r||kind!=2||ms<10000||!zeroMs||(!late&&ms>=zeroMs)||ms%500)return;
        if(late){
            if(data[30] || !data[29] || object(m+0x3b8)!=data[29] || !scoreIsLocal() ||
               object(p+0xf48)!=r || flag(p+0xe15)!=1 || !countdown::eligible(m) || !exact(m,&last,7))return;
            fprintf(f,"RADIO_SETTLED\t%llu\t%u\t%llu\n",ms,life,zeroMs);
        }
    }
    refused=roundNumber; // fail closed on any partial update
    inUse=true;
    fprintf(f,"RADIO_SWAP\t%llu\t%u\t%u\t%u\n",ms,life,kind,replacement?1u:0u);
    fflush(f);
    bool ok=!replacement||detach(f,m,ms,life);
    if(ok && isolated(m,table()) && object(pc+0x370)==p && object(m+0x478)==p &&
       object(p+0xf48)==r && !object(r+0x158) && !object(p+0xa50) && exact(m,nullptr,0)){
        fprintf(f,"OWN_BEGIN\t%llu\n",ms);
        fflush(f);
        using Start=void(*)(uintptr_t);
        reinterpret_cast<Start>(base+0x808160)(r);
        ok=capture(m,p,r,life)&&!object(p+0xa50)&&isolated(m,table());
        fprintf(f,"OWN_DONE\t%llu\t%u\t%u\t%u\n",ms,object(r+0x158)==m,
            !object(p+0xa50),isolated(m,table())?1u:0u);
    }else ok=false;
    inUse=false;
    if(ok)refused=0;
    fprintf(f,"RADIO_BOUND\t%llu\t%u\t%u\n",ms,life,ok?1u:0u);
    fflush(f);
}
}
namespace radio_observe {
struct Seen {
    unsigned round{};
    uintptr_t plane{},radio{},ids[3]{};
};
static Seen history[8];
static void sample(FILE* f,const uintptr_t* data){
    using namespace local_actor;
    const auto m=data[0],t=data[1];
    if(!trial.armed || trial.mode!=m || trial.ticking || GetCurrentThreadId()!=trial.thread ||
       !sides::enabled || !isolated(m,table()) || !readable(m,0x1800) ||
       !roundNumber || cache.activeRound!=roundNumber || object(m+0x478)!=data[2])return;
    const auto global=object(base+0x3a5cae0);
    const bool broadcaster=readable(global,0x538)&&object(global)==base+0x2622308;
    uintptr_t planes[8]{},radios[8]{},seen[24]{};
    unsigned distinct=0,bound=0,component=0,owner=0;
    for(unsigned i=0;i<8;++i){
        const auto p=data[2+i*3];
        if(p!=sides::roster[i] || !readable(p,0x1258) || !local_actor::currentPlane(p) ||
           object(p+0x11a8)!=data[4+i*3] || object(p+0xa50))return;
        planes[i]=p;
        for(unsigned j=0;j<i;++j)if(p==planes[j])return;
    }
    if(broadcaster)own_radio::inspect(f,data,planes[0],object(planes[0]+0xf48));
    for(unsigned i=0;i<8;++i){
        const auto p=planes[i],r=object(p+0xf48);
        auto& s=history[i];
        bool known=s.round==roundNumber;
        unsigned relation=0,unique=0,kept=0,assigned=0,stored=99;
        if(readable(r,0x188) && object(r)==base+0x2711fa8){
            ++component;
            radios[i]=r;
            unique=1;
            for(unsigned j=0;j<i;++j)if(r==radios[j])unique=0;
            if(object(r+0xe0)==p)relation|=1;
            if(object(r+0x100)==p)relation|=2;
            if(object(r+0x108)==p)relation|=4;
            if(object(r+0x158)==m)relation|=8;
            if(!object(r+0x110))relation|=16;
            if(relation==31 && unique)++owner;
            const auto value=small(r+0x180);
            stored=value<=3?value:(value==0xffffffffu?98u:99u);
            for(unsigned j=0;j<3;++j){
                const auto h=object(r+0x160+8*j);
                if(h && h!=UINTPTR_MAX){
                    assigned|=1u<<j;
                    if(known && s.ids[j]==h)kept|=1u<<j;
                    bool duplicate=false;
                    for(unsigned k=0;k<distinct;++k)if(seen[k]==h)duplicate=true;
                    if(!duplicate)seen[distinct++]=h;
                }
                s.ids[j]=h;
            }
            if(assigned==7 && relation==31 && unique)++bound;
        }
        fprintf(f,"RADIO_SLOT\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            t,i,path::life[i],relation,unique,assigned,kept,known?1u:0u,
            known&&s.plane==p?1u:0u,known&&s.radio==radios[i]?1u:0u,stored);
        s.plane=p;s.radio=radios[i];s.round=roundNumber;
    }
    fprintf(f,"RADIO_SUMMARY\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\n",t,
        broadcaster?1u:0u,component,owner,bound,distinct,object(trial.a+0x3a0)?1u:0u);
}
static void record(FILE* f,const uintptr_t* data){
    __try{sample(f,data);}__except(EXCEPTION_EXECUTE_HANDLER){fprintf(f,"RADIO_UNAVAILABLE\n");}
}
}
// Only clear mod-local tracking after normal world leave. No old UObject access.
namespace radio_observe {
static bool clean(){
    const auto& s=own_radio::last;
    if(s.round||s.life||s.mode||s.plane||s.component||s.weak||own_radio::refused||own_radio::inUse||
       level_observer::opening.seq)return false;
    for(auto h:s.handles)if(h)return false;
    for(auto& e:history){
        if(e.round||e.plane||e.radio)return false;
        for(auto h:e.ids)if(h)return false;
    }
    return true;
}
static bool retire(FILE* f){
    const auto& s=own_radio::last;
    if(own_radio::inUse||(s.round && s.round!=roundNumber))return false;
    unsigned count=0;
    for(auto& e:history)if(e.round==roundNumber)++count;
    const unsigned prev=s.round,life=s.life,refused=own_radio::refused;
    own_radio::last={};
    own_radio::refused=0;
    for(auto& e:history)e={};
    level_observer::opening={};
    const bool ok=clean();
    fprintf(f,"RADIO_RELEASE\t%u\t%u\t%u\t%u\t%u\t%u\n",roundNumber,prev,life,count,refused,ok?1u:0u);
    return ok;
}
}
