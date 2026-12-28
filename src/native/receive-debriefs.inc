// Called on the owning thread between two native TDM ticks, in standalone
// play only. No direct calls to aggregation, rewards, saves or platform APIs.
namespace local_players {
namespace bot_debrief {
using Ref=uintptr_t;
using Data=local_snl::Debrief;
static bool consumed{},receivedAll{},processedAll{};
static unsigned lastFlyingTick{};
static unsigned previous=~0u;
static void resetRound(){
    consumed=receivedAll=processedAll=false;
    lastFlyingTick=0;previous=~0u;
    for(auto& rec:pilot)rec={};
}
static void note(unsigned stage,unsigned count=0,unsigned detail=0){
    if(previous==stage&&stage<100)return;
    previous=stage;
    FILE* file=nullptr;
    if(openEvidence(&file,logfile))return;
    fprintf(file,"BOT_REPORTS\t%u\t%u\t%u\t%u\n",local_actor::trial.ticks,stage,count,detail);
    fclose(file);
}
// Cache only samples from the actual registered life. On death the pawn can
// disappear before the next results frame. Never reuse an older life.
static bool sample(unsigned j,const per_match::View& v){
    if(!j||j>=8||!v.token||v.slot>=8||v.owner.member!=bridge::pool.members[j]||
       v.owner.client!=bridge::pool.at(j)||!v.pawn||v.pawn!=local_actor::sides::roster[v.slot]||
       !readable(v.pawn,0x1258)||!readable(v.controller,0x390)||!readable(v.state,0x390)||
       object(v.controller+0x370)!=v.pawn||object(v.controller+0x388)!=v.state||
       object(v.pawn+0x3a0)!=v.controller||object(v.pawn+0x388)!=v.state)return false;
    float values[7]{};
    std::memcpy(values,reinterpret_cast<const void*>(v.pawn+0xd78),sizeof values);
    for(float x:values)if(!std::isfinite(x))return false;
    // The six pilot values have a separate native altitude helper. Its
    // zero-duration path uses the actor root rather than a division by zero.
    const auto root=object(v.pawn+0x160);
    if(values[4]<0.0001f&&(!root||!readable(root,0x1a0)))return false;
    const auto average=reinterpret_cast<float(*)(Ref)>(base+0x55b540)(v.pawn);
    if(!std::isfinite(average))return false;
    values[6]=average;
    auto& obs=pilot[j];
    std::memcpy(obs.flight,values,sizeof values);
    obs.token=v.token;obs.life=v.life;obs.current=true;obs.sampleTick=local_actor::trial.ticks;
    return true;
}

// All offsets here describe transient objects allocated by the mod, not
// writable fields in a native player, the host collector, or a save file.
struct alignas(8) Incoming {
    unsigned char body[176]{};
    template<typename V> void set(unsigned offset,V value){
        std::memcpy(body+offset,&value,sizeof value);
    }
    Ref address(){return reinterpret_cast<Ref>(body);}
    bool make(Ref key,const Data& d,unsigned modeBit){
        if(!key||key>=8||modeBit>1||d.round!=roundNumber||!d.token||d.points>0x7fffffff||
           d.downs>512||d.losses>512||d.downs>d.contacts||!d.flightValid)return false;
        // Same typed constructor as the native receive path. It owns no
        // dynamic payload at this point. Build only the observed fields.
        using Construct=Ref(*)(Ref,Ref);
        const auto a=address();
        if(reinterpret_cast<Construct>(base+0x58c1e0)(a,key)!=a||
           object(a)!=base+0x26367c8||object(a+8)||object(a+0x10)||object(a+0x28)!=key)return false;
        set(0x30,static_cast<unsigned char>(modeBit));
        set(0x34,d.points);
        set(0x38,static_cast<unsigned short>(d.downs));
        set(0x48,d.firstDown);
        set(0x50,d.lastDown);
        set(0x5a,static_cast<unsigned short>(d.losses));
        for(unsigned i=0;i<4;++i)set(0x80+4*i,d.flight[i]);
        const float ratio=d.flight[4]>=0.0001f?d.flight[5]/d.flight[4]:0.0f;
        if(!std::isfinite(ratio))return false;
        set(0x90,ratio);set(0x94,d.flight[5]);set(0x98,d.flight[6]);
        if(d.downs)set(0xa4,static_cast<float>(d.points)/static_cast<float>(d.downs));
        // Unobserved weapon and award-specific fields retain the constructor
        // defaults. No fallback to the local user's data, no award claims.
        return true;
    }
};
static_assert(sizeof(Incoming)==176);
struct Pending {
    Incoming item[7]{};
    unsigned count{};
    Pending()=default;
    Pending(const Pending&)=delete;
    ~Pending(){
        using End=void(*)(Ref);
        while(count){
            auto a=item[--count].address();
            if(!object(a+8))reinterpret_cast<End>(base+0x1d66890)(a);
        }
    }
};
static bool localOnly(Ref m){
    using namespace local_actor;
    const auto& ctx=bridge::temporary;
    return !trial.returned&&trial.armed&&!trial.restored&&afterRound::owned(m)&&
        roundNumber&&(roundSeconds==75||roundSeconds==180||roundSeconds==300)&&ctx.mode==m&&ctx.number==roundNumber&&
        ctx.match==bridge::room.match&&ctx.room==trial.b&&ctx.host==bridge::room.client&&
        ctx.assigned==255&&!ctx.facts.bad&&ctx.facts.owned==255&&ctx.facts.seen==255&&
        object(trial.b+0x38)==ctx.host&&object(trial.b+0x40)==ctx.host&&
        object(trial.a+0x130)==ctx.host&&object(trial.a+0x868)==object(ctx.host+8)&&
        object(trial.a+0x868)==0&&flag(trial.a+0x1e0)==10&&!flag(trial.a+0x6cd)&&
        !flag(trial.b+0x1578)&&!object(trial.b+0x15b8)&&!object(trial.b+0x16c0)&&
        !number(trial.b+0x1580)&&flag(m+0xac8)&&
        // 59D279 sends the host report and 59D2A5 marks host notification sent.
        flag(m+0x16f9)==1&&
        bridge::pool.managed()&&bridge::pool.matchActivated(ctx.match)&&
        local_rules::matches(reinterpret_cast<const unsigned char*>(ctx.match),local_snl::selectedMap())&&
        bridge::localSession.state()==offline_session::Stage::playing&&
        bridge::localSession.current(GetCurrentThreadId(),roundNumber);
}
static unsigned ctxMask(Ref m){
    using namespace local_actor;
    auto& ctx=bridge::temporary;
    return flag(m+0x16f9)+2u*(ctx.assigned==255)+4u*(!ctx.facts.bad)+8u*(ctx.mode==m)+
           16u*(ctx.facts.seen==255)+32u*(ctx.facts.owned==255)+64u*bridge::pool.managed()+
           128u*bridge::pool.matchActivated(bridge::room.match)+
           256u*bridge::localSession.current(GetCurrentThreadId(),roundNumber)+
           512u*(bridge::localSession.state()==offline_session::Stage::playing)+
           1024u*local_rules::matches(reinterpret_cast<const unsigned char*>(bridge::room.match),local_snl::selectedMap());
}
static bool inbox(unsigned n,const offline_session::LocalResult& summary){
    using namespace local_actor::settlement;
    const auto actual=snapshotInput();
    if(actual.state!=ReadStatus::ready||actual.processed||actual.length!=n||
       actual.members!=8||n<1||n>8)return false;
    const auto first=object(base+0x3a4b5c0+0x130);
    if(!readable(first,176*n))return false;
    for(unsigned j=0;j<n;++j){
        const auto r=first+176*j;
        if(object(r)!=base+0x26367c8||object(r+0x28)!=j||
           number(r+0x34)!=summary.lines[j].points)return false;
    }
    return true;
}
static bool factsFor(unsigned j,const offline_session::LocalResult& summary,Data& d){
    const auto& ctx=bridge::temporary;
    const auto& v=ctx.seats[j];
    const auto& obs=pilot[j];
    const auto& record=ctx.facts.members[j];
    // A destroyed pawn may no longer exist. Accept a final observation
    // only from this life and at most one sampling interval before its end.
    const unsigned end=record.lost?obs.lossTick:lastFlyingTick;
    if(!end||!obs.sampleTick||(end>obs.sampleTick&&end-obs.sampleTick>8)||
       !v.slot||v.slot>=8||record.token!=v.token||v.life!=record.life||
       obs.downs!=record.downs||obs.badTime||!obs.current||obs.token!=v.token||obs.life!=v.life||
       obs.assists>record.contributions||record.losses!=v.life+unsigned(record.lost)||
       (obs.downs&&(!obs.first||obs.last<obs.first))||!v.owner.same(
       bridge::localSession.participant(GetCurrentThreadId(),roundNumber,j,
                                        bridge::pool.at(j),bridge::pool.members[j])))return false;
    const auto& line=summary.lines[j];
    d.round=roundNumber;d.token=v.token;d.life=v.life;
    d.points=line.points;d.contacts=line.contacts;d.damage10=line.damage10;
    d.downs=line.downs;d.losses=line.losses;d.assists=obs.assists;
    d.firstDown=obs.first;d.lastDown=obs.last;
    d.flightValid=1;
    std::memcpy(d.flight,obs.flight,sizeof d.flight);
    return true;
}
}

static void captureFlight(uintptr_t m){
    using namespace local_actor;
    const auto& ctx=bridge::temporary;
    if(bot_debrief::consumed||!trial.armed||trial.ticking||trial.thread!=GetCurrentThreadId()||
       ctx.assigned!=255||ctx.mode!=m||ctx.facts.bad||!countdown::timer.active||
       flag(trial.a+0x1e0)!=9||flag(m+0xac8))return;
    bot_debrief::lastFlyingTick=trial.ticks;
    if(trial.ticks%8)return;
    for(unsigned j=1;j<8;++j)if(!ctx.facts.members[j].lost)bot_debrief::sample(j,ctx.seats[j]);
}
static void receiveDebriefs(uintptr_t m){
    using namespace local_actor;
    using namespace bot_debrief;
    if(!trial.ticking||GetCurrentThreadId()!=trial.thread)return;
    // A cinematic is possible even if aggregation is still waiting. All
    // presentation entries are independent of the statistics receiver.
    if(flag(trial.a+0x1e0)==10&&afterRound::owned(m))path::impact::presentation::complete(m);
    if(consumed)return;
    if(!localOnly(m)){
        unsigned checks=(ctxMask(m));
        note(1,flag(trial.a+0x1e0),checks);return;
    }
    const auto input=settlement::snapshotInput();
    if(input.state!=settlement::ReadStatus::ready||input.processed||input.length!=1){
        note(2,input.length,unsigned(input.processed));return;
    }
    bridge::MatchRoom view{};
    const auto& ctx=bridge::temporary;
    unsigned byRow[8]{};
    if(!view.load(trial.a,ctx.match)||!view.localKey||!view.endKey||view.own!=1||
       !view.primaryHost||!view.sameRoom||!debriefOrder(m,view,byRow)){
        if(previous!=3){
            const auto n=number(m+0x1708);const auto head=object(m+0x1700);
            unsigned mask=0,phase=0,active=0;
            if(n<=8&&readable(head,n*152))for(unsigned k=0;k<n;++k){
                auto key=object(head+k*152+0x28);
                if(key<8)mask|=1u<<key;
            }
            for(unsigned i=0;i<8;++i){
                if(flag(bridge::pool.members[i]+0xd0)>=9)phase|=1u<<i;
                if(!flag(bridge::pool.members[i]+0x260))active|=1u<<i;
            }
            note(3,view.step,(mask<<16)|(phase<<8)|active);
        }
        return;
    }
    const auto& pump=scoring::pump;
    offline_session::LocalResult summary{};
    if(pump.busy||pump.stopped||ctx.facts.seq!=path::used||pump.next!=ctx.facts.seq||
       !pump.same(ctx.match)||(pump.next&&!pump.native.check(ctx.match))||
       !summary.collect(bridge::localSession,byRow,pump.scores,GetCurrentThreadId(),roundNumber,pump.next)){
        note(4,pump.next,path::used);return;
    }
    // Native host must have reported itself first. This also verifies that
    // the mode and the live point ledger agree for the local participant.
    if(!inbox(1,summary)){note(5);return;}
    const auto modeBit=flag(m+0xb40);
    if(modeBit>1||flag(object(base+0x3a4b5c0+0x130)+0x30)!=modeBit){note(6);return;}
    Data source[7]{};
    for(unsigned j=1;j<8;++j){
        if(!ctx.facts.members[j].lost)sample(j,ctx.seats[j]);
        if(!factsFor(j,summary,source[j-1])){note(7,j);return;}
    }
    // No retries once a datagram has been issued. Prepare all seven before
    // delivering the first one to the game. Only local SNL knows the sender.
    consumed=true;
    note(99,1);
    Pending reports;
    for(unsigned j=1;j<8;++j){
        Data wire{};
        if(!local_snl::deliver(j,view.players[j],view.clients[j],source[j-1],wire)){
            note(8,j);return;
        }
        const auto key=object(view.clients[j]+8);
        if(key!=j||wire.token!=ctx.seats[j].token||!reports.item[j-1].make(key,wire,modeBit)){
            note(9,j);return;
        }
        ++reports.count;
    }
    if(!localOnly(m)||!inbox(1,summary)){note(10);return;}
    note(100,reports.count,summary.contacts);
    using Intake=void(*)(Ref,Ref);
    const auto accept=reinterpret_cast<Intake>(base+0x55a800);
    for(unsigned j=1;j<8;++j){
        if(!localOnly(m)||!inbox(j,summary)){note(11,j);return;}
        // This receiver uses its own copy constructor and list ownership.
        // The native collector is only read here; no result array is edited.
        const auto collector=reinterpret_cast<Ref(*)()>(base+0x3cc610)();
        if(collector!=base+0x3a4b5c0){note(12,j);return;}
        accept(collector,reports.item[j-1].address());
        if(!inbox(j+1,summary)){note(13,j);return;}
    }
    receivedAll=true;
    note(101,8,summary.downs);
}
// An accepted copy is not an aggregate. Only observe the stock processed
// flag after the game has run. The leave path can run in the very same Tick.
static void observeDebriefs(uintptr_t m){
    using namespace local_actor;
    using namespace bot_debrief;
    if(!receivedAll||processedAll||!trial.armed||trial.mode!=m||
       trial.thread!=GetCurrentThreadId()||!afterRound::owned(m))return;
    const auto state=settlement::snapshotInput();
    if(state.state==settlement::ReadStatus::ready&&state.members==8&&
       state.length==8&&state.processed==1){
        processedAll=true;
        note(102,state.length,state.processed);
    }
}
}
