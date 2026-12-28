// Included inside radar. Use AC7's existing mini-map projection and icon pool.
// The player-only missiles list and the live combat observer are independent.
// Never modify a missile's owner, guidance, collision, score or alert state.
struct Trail {
    uintptr_t missile{},owner{},root{};
    unsigned stamp{},seat{};
};
static struct Flights {
    Trail list[24]{};
    unsigned count{},last{},seen{},drawn{},native{},incoming{};
    double at{};
} flights;
static bool eligibleRound(const Trail& a,uintptr_t p){
    const auto q=a.missile;
    return a.seat<8 && a.owner && sides::roster[a.seat]==a.owner && readable(q,0x8a0) &&
        object(q)==base+0x274c4c8 && offline_snapshot::value(q+0x1c)==a.stamp &&
        object(q+0x3b8)==a.owner && object(q+0x160)==a.root && readable(a.root,0x240) &&
        (a.seat==0 ? a.owner==p : ((a.seat&1) && object(q+0x418)==p));
}
static void observe(uintptr_t p,const uintptr_t* rows){
    if(trial.thread!=GetCurrentThreadId()||!state.attached||state.stopped||
       !countdown::timer.active || p!=sides::roster[0] || rows[0]>24)return;
    flights.count=0;
    flights.at=countdown::timer.elapsed;
    for(unsigned i=0;i<rows[0];++i){
        const auto q=rows[1+i*2],seat=rows[2+i*2];
        if(seat>=8||!readable(q,0x8a0)||object(q)!=base+0x274c4c8)continue;
        Trail a{q,sides::roster[seat],object(q+0x160),offline_snapshot::value(q+0x1c),unsigned(seat)};
        if(eligibleRound(a,p))flights.list[flights.count++]=a;
    }
}
static bool listed(uintptr_t array,uintptr_t q){
    const auto n=offline_snapshot::value(array+8),cap=offline_snapshot::value(array+12);
    const auto data=object(array);
    if(n>cap || n>128 || (n && !readable(data,n*8ull)))return true;
    for(unsigned i=0;i<n;++i)if(object(data+i*8)==q)return true;
    return false;
}
static float fieldF(uintptr_t x){float v;std::memcpy(&v,reinterpret_cast<const void*>(x),4);return v;}
static bool projectRound(uintptr_t w,const Trail& a){
    // 4E7502, 4E7589, 4E7597..4E75CF and 4E767B..4E76E4.
    using Project=unsigned char(*)(uintptr_t,const float*,float*);
    using Icon=void(*)(uintptr_t,const float*,float,int,uintptr_t,const float*,uintptr_t,
                       uintptr_t,float,uintptr_t,uintptr_t,uintptr_t);
    alignas(16) float pos[4]{},point[4]{},color[4]{};
    std::memcpy(pos,reinterpret_cast<const void*>(a.root+0x190),12);
    const auto projection=object(source+0x468);
    if(projection<base+0x1000||projection>=base+0x2510000||
       !reinterpret_cast<Project>(projection)(w,pos,point) ||
       !(point[0]>fieldF(w+0x3d4)&&point[0]<fieldF(w+0x3dc)&&
         point[1]>fieldF(w+0x3d8)&&point[1]<fieldF(w+0x3e0)))return false;
    const auto layer=object(w+0x488),image=object(layer+0x2e0);
    if(!image || !readable(image,0x28))return false;
    std::memcpy(color,reinterpret_cast<const void*>(layer+0x458),16);
    if(a.seat)color[3]*=fieldF(a.missile+0x89c);
    // ComponentToWorld yaw from the root's quaternion, no update to AC7's cache.
    const auto q=a.root+0x180;
    const auto x=fieldF(q),y=fieldF(q+4),z=fieldF(q+8),t=fieldF(q+12);
    const auto angle=atan2f(2.f*(t*z+x*y),1.f-2.f*(y*y+z*z))*57.2957795f+
        fieldF(w+0x230)-(flag(w+0x25c)?fieldF(w+0x320):0.f);
    const auto before=small(w+0x370);
    if(!(angle>=-1440 && angle<=1440) || before>small(w+0x2b0) || before>=95)return false;
    reinterpret_cast<Icon>(base+0x4e6a60)(w,point,angle,10,image,color,0,base+0x3a98660,
        fieldF(base+0x2574494),0,0,0);
    return small(w+0x370)==before+1;
}
static void drawFlights(uintptr_t w,uintptr_t p){
    auto& f=flights;
    if(!f.count||countdown::timer.elapsed-f.at>0.55f||p!=state.pilot||
       !readable(p,0x1320)||object(w+0x308)!=p||object(w+0x488)!=state.layer||
       object(base+0x274c4c8+0x650)!=base+0x877970||
       object(base+0x274c4c8+0x7b8)!=base+0x877920||
       flag(base+0x4e76e4)!=0xe8 || flag(base+0x4e6a7f)!=0xe8)return;
    unsigned seen=0,added=0,stock=0,incoming=0;
    for(unsigned i=0;i<f.count;++i){
        auto &a=f.list[i];
        if(!eligibleRound(a,p))continue;
        const auto q=a.missile;
        ++seen;
        if(a.seat)++incoming;
        // The stock routine enumerates these three arrays on +210. Avoid
        // adding an icon if the same missile passes its normal owner gate.
        const bool queued=flag(w+0x25f)&&object(w+0x210)==p&&
            (listed(p+0x540,q)||listed(p+0x550,q)||listed(p+0x1260,q));
        using Permit=unsigned char(*)(uintptr_t);
        if(queued && reinterpret_cast<Permit>(base+(a.seat?0x877970:0x877920))(q)){
            ++stock;
            continue;
        }
        if(projectRound(w,a))++added;
    }
    f.seen+=seen;f.drawn+=added;f.native+=stock;f.incoming+=incoming;
    const auto key=(seen<<24)|(added<<16)|(stock<<8)|incoming;
    if(f.last!=key){
        f.last=key;
        FILE* log=nullptr;
        if(!openEvidence(&log,logfile)){
            fprintf(log,"RADAR_ROUNDS\t%.3f\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                countdown::timer.elapsed,seen,added,stock,incoming,flag(w+0x25f),
                unsigned(object(w+0x210)==p),small(w+0x370),small(w+0x2b0));
            fclose(log);
        }
    }
}
