// Native 442 TDM already draws all eight participants. Only scope the
// per-target blink flag to the pilot's locked set while AC7 refreshes its map.
namespace radar {
// All 169 entries point into the build's code section. Entry 169 is data, not a null sentinel.
constexpr unsigned count=169;
static const auto source=base+0x26013a0;
struct Local {
    uintptr_t slots[count+2]{};
    uintptr_t widget{},layer{},pilot{},selector{};
    unsigned calls{},frames{},painted{},peak{},lastMask{},lastInput{};
    bool busy{},attached{},stopped{};
} static state;
static uintptr_t copy(){return reinterpret_cast<uintptr_t>(state.slots+1);}
using Refresh=void(*)(uintptr_t);
static bool livePlane(uintptr_t p){
    return path::liveSource(p) && readable(p,0x1320) && object(p+0x160) &&
        readable(object(p+0x160),0x1a0) && flag(p+0x110)==3 && (flag(p+0x13c)&2) &&
        *reinterpret_cast<const int*>(p+0xb30)>0;
}
static bool ready(uintptr_t w, uintptr_t p){
    return countdown::timer.active && sides::enabled && countdown::eligible(trial.mode) &&
        readable(w,0x620) && flag(w+0x4c0)==1 && flag(w+0x25d)==1 &&
        object(w+0x308)==p && object(trial.mode+0x478)==p && livePlane(p) &&
        readable(object(w+0x418),0x28) && readable(object(w+0x2c8),0x28) &&
        readable(object(w+0x2d0),0x28) && readable(object(w+0x488),0x540) &&
        object(object(w+0x488))==base+0x26008e0 && small(w+0x370)<=small(w+0x2b0) && small(w+0x2b0)<96;
}
static void detach(){
    auto& s=state;
    if(!s.attached || s.busy || trial.thread!=GetCurrentThreadId())return;
    const bool ok=readable(s.widget,8) && exchange(s.widget,copy(),source);
    s.attached=!ok;s.stopped=true;
    FILE* f=nullptr;
    if(!openEvidence(&f,logfile)){
        fprintf(f,"RADAR_CLOSE\t%u\t%u\t%u\t%u\t%u\n",ok?1u:0u,s.calls,s.frames,s.painted,s.peak);
        fclose(f);
    }
}
// The search radar keeps a separate unreflected local plane cache. Only rebind
// at the existing post-respawn HUD checkpoint, after the controller and mission.
static void rebind(FILE* f,uintptr_t p,uintptr_t x){
    auto& s=state;
    if(!s.attached || s.stopped || s.busy || !countdown::eligible(trial.mode) ||
       !livePlane(p) || sides::roster[0]!=p || p==s.pilot || !readable(x,0x460) ||
       object(x+0x378)!=p || object(trial.mode+0x478)!=p || !readable(s.widget,0x620) ||
       object(s.widget)!=copy() || object(s.widget+0x488)!=s.layer)return;
    const auto cached=object(s.widget+0x308);
    const bool success=cached==p || (cached==s.pilot && exchange(s.widget+0x308,s.pilot,p));
    if(success){s.pilot=p;s.selector=x;}
    fprintf(f,"RADAR_REBIND\t%u\t%u\t%u\t%u\n",success?1u:0u,cached==p?1u:0u,
        ready(s.widget,p)?1u:0u,s.frames);
}
#include "map-flight.inc"
static void refresh(uintptr_t w){
    auto& s=state;
    const auto native=reinterpret_cast<Refresh>(base+0x4e2660);
    if(s.busy || !s.attached || trial.thread!=GetCurrentThreadId() || w!=s.widget){native(w);return;}
    const auto p=sides::roster[0],x=s.selector;
    if(s.stopped||!ready(w,p)||!readable(x,0x460)||object(x+0x378)!=p||object(p+0x1310)!=x||
       object(w)!=copy()||object(w+0x488)!=s.layer){native(w);return;}
    const auto locked=object(x+0x398);
    const auto num=offline_snapshot::value(x+0x3a0),capacity=offline_snapshot::value(x+0x3a4);
    if(num>capacity||num>32||capacity>256||(num&&!readable(locked,num*8ull))){native(w);return;}
    uintptr_t plane[8]{};unsigned char previous[8]{};
    unsigned input=0,mask=0,changed=0;
    // 4C91C5 sets bIsPlayerTarget even for a Bot's selector. The stock
    // renderer (4E6F27..4E6F3F) combines this bit with the human blink phase.
    for(unsigned i=1;i<8;++i){
        const auto q=sides::roster[i];
        if(!q||!readable(q,0x1320)||!local_actor::currentPlane(q)||q==p||
           object(q+0x388)!=cache.states[i]||sides::seat(q)!=i||flag(q+0x6b8)>1)continue;
        plane[i]=q;
        previous[i]=static_cast<unsigned char>(flag(q+0x6b8));
        input|=unsigned(previous[i])<<i;
        if((i&1)&&livePlane(q)){
            for(unsigned j=0;j<num;++j)if(object(locked+j*8)==q){mask|=1u<<i;break;}
        }
    }
    s.busy=true;
    ++s.calls;
    __try{
        for(unsigned i=1;i<8;++i)if(plane[i]&&previous[i]!=((mask>>i)&1)){
            *reinterpret_cast<unsigned char*>(plane[i]+0x6b8)=static_cast<unsigned char>((mask>>i)&1);
            changed|=1u<<i;
        }
        native(w);
        drawFlights(w,p);
        ++s.frames;
    }__finally{
        for(unsigned i=1;i<8;++i)if((changed>>i)&1){
            const auto q=plane[i];
            if(readable(q,0x1320)&&sides::roster[i]==q&&object(q+0x388)==cache.states[i]&&
               flag(q+0x6b8)==((mask>>i)&1))*reinterpret_cast<unsigned char*>(q+0x6b8)=previous[i];
        }
        s.busy=false;
    }
    if(changed)++s.painted;
    s.peak|=mask;
    if(s.calls<3||s.lastInput!=input||s.lastMask!=mask||s.frames%300==0){
        FILE* f=nullptr;
        if(!openEvidence(&f,logfile)){
            fprintf(f,"RADAR_LOCKS\t%.3f\t%u\t%u\t%u\t%u\t%u\n",
                countdown::timer.elapsed,num,input,mask,changed,flag(x+0x45b));
            fclose(f);
        }
    }
    s.lastMask=mask;s.lastInput=input;

}
static void sync(FILE* f,uintptr_t w,uintptr_t ms,uintptr_t x){
    auto& s=state;
    if(s.attached || s.stopped || !w || ms<4000 || ms>12000 || !readable(w,0x620))return;
    auto p=sides::roster[0];
    auto l=object(w+0x488);
    fprintf(f,"RADAR_TEST\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",ms,
        object(w)==source,flag(w+0x4c0),flag(w+0x25d),object(w+0x308)==p,
        readable(object(w+0x418),0x28),readable(object(w+0x2c8),0x28),readable(object(w+0x2d0),0x28),
        readable(l,0x540)&&object(l)==base+0x26008e0,livePlane(p),ready(w,p));
    if(object(w)!=source || !ready(w,p) || object(source+140*8)!=base+0x4e2660 ||
        object(source+147*8)!=base+0x4e0030 || object(source+90*8)!=base+0x4ec690 ||
        object(source+166*8)!=base+0x138b060 || object(source+167*8)!=base+0x1386d50 ||
        object(source+168*8)!=base+0x13b54e0 || object(base+0x2718f38+0x818)!=base+0x81f0b0 ||
        object(base+0x2718f38+0x8b8)!=base+0x7f6f30)return;
    for(unsigned k=0;k<=count;++k){
        const auto fn=object(source+k*8);
        if((fn>=base+0x1000 && fn<base+0x2510000)!=(k<count))return;
    }
    fprintf(f,"RADAR_TABLE\t%u\n",count);
    for(unsigned i=0;i<8;++i){
        const auto q=sides::roster[i];
        if(!q||!readable(q,0x1320)||!local_actor::currentPlane(q))return;
        fprintf(f,"RADAR_CANDIDATE\t%u\t%u\t%u\t%u\t%u\t%u\n",i,flag(q+0x857),flag(q+0x858),
            flag(q+0x6b8),flag(q+0x660),flag(q+0x6c0));
    }
    std::memcpy(s.slots,reinterpret_cast<const void*>(source-8),sizeof s.slots);
    s.slots[141]=reinterpret_cast<uintptr_t>(&refresh);
    if(!readable(x,0x460)||object(x+0x378)!=p)return;
    s.widget=w;s.layer=l;s.pilot=p;s.selector=x;
    s.attached=exchange(w,source,copy());
    fprintf(f,"RADAR_OPEN\t%llu\t%u\n",ms,s.attached?1u:0u);
    fflush(f);
}
}
