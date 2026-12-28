// Called only after a successful private registration / verified frame assignment.
namespace local_players {
namespace bot_debrief {
struct Observation {
    unsigned token{},life{},downs{},assists{},sampleTick{},lossTick{};
    unsigned long long first{},last{};
    float flight[7]{};
    bool current{},badTime{};
};
static Observation pilot[8]{};
static bool sample(unsigned,const per_match::View&);
static void recordDown(unsigned j) {
    if(!j||j>=8)return;
    auto& v=pilot[j];++v.downs;
    const auto hub=reinterpret_cast<uintptr_t(*)()>(base+0x1d66580)();
    if(!offline_snapshot::available(hub,0x28)){v.badTime=true;return;}
    const auto clock=object(hub+0x20);
    if(!offline_snapshot::available(clock,8)||!offline_snapshot::available(object(clock),0x20)){
        v.badTime=true;return;
    }
    const auto now=reinterpret_cast<uintptr_t(*)(uintptr_t)>(object(object(clock)+0x18))(clock);
    if(!now||now==UINTPTR_MAX||now<v.last){v.badTime=true;return;}
    if(!v.first)v.first=now;
    v.last=now;
}
}
static void confirmed(uintptr_t m,unsigned n,unsigned i,unsigned j,uintptr_t src,uintptr_t dst,
                      unsigned before,unsigned after,uintptr_t weapon){
    using namespace local_actor;
    auto& ctx=bridge::temporary;
    if(!ctx.mode)return;
    if(i>=8 || j>=8 || m!=team.mode || m!=ctx.mode || ctx.number!=roundNumber ||
       !trial.armed || !isolated(m,table()) || !bridge::same(ctx.match) || ctx.match!=team.match ||
       object(m+0xa98)!=ctx.room || object(ctx.room+0x40)!=ctx.host ||
       !current(i) || !current(j) || sides::roster[i]!=src || sides::roster[j]!=dst ||
       !readable(weapon,0x3c0) || object(weapon+0x3b8)!=src || !n || n>maxHits || before<=after ||
       path::applied[n-1].credited()!=float(before-after)/10.0f){ctx.discard();return;}
    const auto& hit=path::applied[n-1];
    if(!hit.credit.valid || hit.shooter!=src || hit.victim!=dst ||
       hit.before10!=before || hit.after10!=after){ctx.discard();return;}
    for(unsigned seat:{i,j}){
        const auto& a=team.people[seat];
        const auto token=seat==i?hit.credit.sourceToken:hit.credit.targetToken;
        const auto view=ctx.find(seat,seat==i?src:dst,token);
        if(!view || a.index!=ctx.facts.slot[seat] || !bridge::localSession.participant(
               GetCurrentThreadId(),roundNumber,a.index,object(a.record+0x20),a.record).same(view->owner) ||
           object(a.record+0x20)!=view->owner.client || object(a.record+0x18)!=ctx.room ||
           view->state!=a.state || view->controller!=a.controller || a.token!=token ||
           a.generation!=view->life || path::life[seat]!=view->life){
            ctx.discard();return;
        }
    }
    if(ctx.contact(roundNumber,n,i,j,src,dst,team.people[i].token,team.people[j].token,before,after,
        flag(weapon+0x3b0))&&!after){
        bot_debrief::recordDown(ctx.facts.slot[i]);
        const unsigned lost=ctx.facts.slot[j];
        if(lost&&lost<8){
            bot_debrief::pilot[lost].lossTick=trial.ticks;
            bot_debrief::sample(lost,ctx.seats[lost]);
        }
    }
}
#include "match-route.inc"
// 54519E enumerates only phase-9 pilots whereas 55BB78 accepts phase
// 9 and later. The owner can have sent its result and reached phase 10
// before the native display list is built. Never add a row to the game.
static bool debriefOrder(uintptr_t m,const bridge::MatchRoom& view,unsigned (&order)[8]){
    const auto n=bridge::value(m+0x1708),cap=bridge::value(m+0x170c);
    if((n!=7&&n!=8)||cap<n||cap>256||view.own!=1||view.found!=255||view.joined!=255||
       view.players[0]!=view.manager+0x110||view.clients[0]!=view.host||view.host!=view.self||
       object(view.host+8)!=0||!view.endKey||!view.localKey)return false;
    const auto rows=object(m+0x1700);
    if(!readable(rows,152*n))return false;
    unsigned used=0,index=0;
    if(n==7){
        const auto self=view.players[0];
        if(flag(self+0xd0)<10||flag(self+0x260)||!bridge::pool.ownsPilot(0,self))return false;
        used=1;order[index++]=0;
    }
    for(unsigned k=0;k<n;++k){
        const auto key=object(rows+152*k+0x28);
        if(key>=8||(used&(1u<<key)))return false;
        const auto member=view.players[key],client=view.clients[key];
        if(!readable(member,624)||!readable(client,608)||object(client+8)!=key||
           object(member+0x20)!=client||flag(member+0xd0)<9||flag(member+0x260)||
           (key&&(client==view.host||flag(client+0x110))))return false;
        used|=1u<<key;order[index++]=static_cast<unsigned>(key);
    }
    return used==255&&index==8;
}
static void closeTemporary(FILE* f){
    auto& ctx=bridge::temporary;
    const auto a=bridge::room.manager;
    const auto b=bridge::room.session;
    // Do not call the live-only guard on the native postgame state.
    // This branch only observes. It cannot issue scores or enqueue any event.
    const bool post=team.mode && local_actor::afterRound::owned(team.mode);
    bridge::MatchRoom view{};
    const bool valid=post && ctx.mode==team.mode && ctx.match==team.match &&
        view.load(a,team.match) && view.host==ctx.host && view.session==ctx.room &&
        view.localKey && object(team.mode+0xa98)==view.session &&
        object(a+0x68)==b && object(team.match+0x3a0)==team.mode;
    view.record(f,"close",valid);
    unsigned aligned=0;
    if(valid)aligned=ctx.coverage(object(b+0x38),object(b+0x40),object(team.mode+0x478));
    const bool complete=valid && ctx.assigned==255 && !ctx.facts.bad &&
        ctx.facts.seq==local_actor::path::used;
    const auto& pump=scoring::pump;
    const bool consistent=complete && !pump.stopped && pump.next==ctx.facts.seq &&
        pump.same(team.match) && (!pump.next || pump.native.check(team.match));
    if(f)fprintf(f,"MATCH_RECEIPT\t%u\t%u\n",pump.next,unsigned(consistent));
    offline_session::LocalResult summary{};
    unsigned byRow[8]{};
    const bool mapped=consistent&&debriefOrder(team.mode,view,byRow);
    const bool collected=mapped && summary.collect(bridge::localSession,byRow,pump.scores,
                                     GetCurrentThreadId(),roundNumber,pump.next);
    scoring::pump={};
    const bool end=complete && bridge::localSession.finish(GetCurrentThreadId(),roundNumber,team.match,view.host,f);
    if(f)fprintf(f,"SESSION_OBSERVED_END\t%u\t%u\t%u\n",unsigned(end),view.endKey,view.primaryHost);
    const bool closed=bridge::shutdown(f);
    if(f){
        const bool accepted=collected&&end&&closed&&bridge::localSession.cleared();
        fprintf(f,"OFFLINE_RESULT\t%u\t%u\t%u\t%u\t%u\t%u\n",unsigned(accepted),unsigned(mapped),
                summary.contacts,summary.downs,summary.totals[0],summary.totals[1]);
        if(accepted){
            const auto& me=summary.lines[0];
            fprintf(f,"OFFLINE_PILOT\t%u\t%u\t%u\t%u\t%u\t%u\n",
                    me.points,me.contacts,me.damage10,me.downs,me.losses,me.contributions);
        }
    }
    if(f)fprintf(f,"LOCAL_CONTEXT_CLOSED\t%u\t%u\n",unsigned(complete),aligned);
}
}
