template<typename T> static T locality(uintptr_t pawn){
    using Test=unsigned char(*)(uintptr_t);
    if(!liveSource(pawn)||!local_actor::currentPlane(pawn)||object(base+0x2718f38+212*8)!=base+0x7f81b0)return 0;
    return static_cast<T>(reinterpret_cast<Test>(base+0x7f81b0)(pawn));
}
static unsigned health(uintptr_t p){return *reinterpret_cast<const unsigned*>(p+0xb30);}
static constexpr uintptr_t forSeat(const MatchCache& list,unsigned seat){
    if(!seat)return list.pilot;
    if(seat>7)return 0;
    return list.registered[seat-1];
}
static constexpr bool seatTests(){
    MatchCache test{};
    test.pilot=101;
    for(unsigned i=0;i<7;++i)test.registered[i]=102+i;
    for(unsigned i=0;i<8;++i)if(forSeat(test,i)!=101+i)return false;
    return !forSeat(test,8) && !forSeat(test,~0u);
}
static_assert(seatTests());
static bool ownedHere(uintptr_t pawn,unsigned slot){
    const auto c=forSeat(cache,slot);
    if(!c || sides::seat(pawn)!=slot)return false;
    if(!slot && (sides::roster[0]!=pawn || object(trial.mode+0x478)!=pawn))return false;
    return readable(c,0x390)&&object(c+0x370)==pawn&&object(pawn+0x3a0)==c&&
        object(c+0x388)&&locality<unsigned>(pawn)==1;
}
static bool detached(uintptr_t q){
    return object(q+8)==UINTPTR_MAX && !small(q+0x14) && !object(q+0x18) &&
        !object(q+0x20) && !flag(q+0x28) && !small(q+0x30);
}
static bool single(){
    const auto a=trial.a,b=trial.b;
    return object(base+0x3a5f378)==a && readable(b,0xac8) && object(b+0x38) &&
        bridge::primary(a,b) && object(a+0x128)==b && object(a+0x130)==object(b+0x38) && !offline_snapshot::count(b,0xab8,a+0x110);
}


static uintptr_t clientOf(uintptr_t p,uintptr_t attached=0){
    const unsigned i=sides::seat(p);
    if(i>=8 || !trial.armed || trial.thread!=GetCurrentThreadId() ||
       !isolated(trial.mode,table()) || !single() || !readable(p,0x1258) || object(p+0xa50)!=attached ||
       !bridge::owns(trial.a) || !bridge::same(bridge::room.match) ||
       bridge::pool.made!=8 || bridge::pool.liveMode!=trial.mode ||
       !cache.states[i] || object(p+0x388)!=cache.states[i] ||
       cache.activeRound!=roundNumber || cache.mapped[i]!=(i&1))return 0;
    const auto controller=forSeat(cache,i);
    if(!readable(controller,0x390) || object(controller+0x370)!=p ||
       object(p+0x3a0)!=controller || object(controller+0x388)!=cache.states[i] ||
       (!i && object(trial.mode+0x478)!=p))return 0;
    if(!attached && !ownedHere(p,i))return 0;
    if(attached && (!readable(attached,2088) || object(attached)!=base+0x263b080 ||
        small(attached+0x2c)!=1 || weak(attached+0x80)!=p))return 0;
    auto session=bridge::pool.session();
    if(object(trial.mode+0xa98)!=session || object(bridge::room.match+0x18)!=session ||
       small(session+0x34)!=8 || !readable(object(session+0x28),64))return 0;
    auto member=bridge::pool.members[i],client=bridge::pool.at(i);
    if(!readable(member,624) || object(member)!=base+0x263b240 || object(member+0xa0)!=trial.mode ||
       object(member+0x20)!=client || !bridge::pool.ownsPilot(i,member) ||
       (flag(member+0xd0)!=9 && !(flag(member+0xd0)==6 && flag(trial.a+0x1e0)==6 &&
           bridge::localSession.state()==offline_session::Stage::travelled &&
           !(bridge::temporary.assigned&(1u<<i)))) ||
       !readable(client,608) || object(client)!=base+0x30506f0 ||
       object(client+0x40)!=session || object(client+8)!=i)return 0;
    return client;
}
static bool linkedHere(uintptr_t q,uintptr_t p){
    if(!readable(q,2088) || !object(q+0x20) || object(q+0x18) || small(q+0x14) ||
       flag(q+0x28) || small(q+0x30) || object(q+8)!=UINTPTR_MAX)return false;
    return object(q+0x20)==clientOf(p,q);
}
