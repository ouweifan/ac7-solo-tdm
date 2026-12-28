// Within local_players. Only consume actual AC7-applied damage at a game-thread poll.
// Never accept points, actors or an outcome from files or Lua. Do not emit result packets.
namespace scoring {
using Addr=uintptr_t;
#include "match-counters.inc"
struct Pump {
    Counters native{};
    unsigned next{},scores[8]{};
    local_contact::Ledger ledger{};
    mutable unsigned fault{};
    bool busy{},stopped{};
    bool failed(unsigned line)const{if(!fault)fault=line;return false;}
    static bool calculatorTable(Addr vt){
        // The calculator is a UObject. Its class method table resides in read-only image data.
        if((vt&7u) || vt<base+0x2510000 || vt+0x200<vt || vt+0x200>base+0x3559000 ||
           !offline_snapshot::available(vt,0x200))return false;
        const auto invoke=object(vt+0x1f8);
        return invoke>=base+0x1000 && invoke<base+0x250fa50;
    }
    bool same(Addr p)const{
        for(unsigned i=0;i<8;++i)if(totalFor(p,i)!=scores[i])return false;
        return true;
    }
    bool ready(Addr m,Addr p)const{
        using namespace local_actor;
        const auto& ctx=bridge::temporary;
        if(!m || !p || !isolatedHere(m,p) || !sides::enabled || !countdown::timer.active ||
           !roundNumber || ctx.number!=roundNumber || ctx.assigned!=255 || ctx.facts.bad ||
           ctx.mode!=m || ctx.match!=p || ctx.room!=bridge::pool.session() || ctx.host!=bridge::pool.at(0) ||
           object(m+0xa98)!=ctx.room || object(p+0x18)!=ctx.room || object(p+0x20)!=ctx.host ||
           object(ctx.room+0x38)!=ctx.host || object(ctx.room+0x40)!=ctx.host || flag(m+0xac8) ||
           !bridge::pool.managed() || !path::impact::single() || !verifiedReaders ||
           !readable(object(m+0xea8),0x30) || !calculatorTable(object(object(m+0xea8))))return failed(33);
        for(unsigned j=0;j<8;++j){
            const auto& v=ctx.seats[j];
            if(v.slot>=8 || !current(v.slot) || team.people[v.slot].tag!=j || ctx.facts.slot[v.slot]!=j || !bridge::localSession.participant(
                GetCurrentThreadId(),roundNumber,j,bridge::pool.at(j),bridge::pool.members[j]).same(v.owner) ||
               v.owner.client!=bridge::pool.at(j) || object(v.owner.registered()+0x20)!=v.owner.client ||
               object(v.owner.client+8)!=j || flag(v.owner.registered()+0xd0)!=9 ||
               object(p+0x458+72*j)!=j || flag(p+0x460+72*j)!=(v.slot&1u))return failed(39);
        }
        return true;
    }
    bool run(FILE* f,Addr m,Addr p){
        using namespace local_actor;
        const auto& ctx=bridge::temporary;
        if(!ready(m,p) || ctx.facts.seq!=path::used || path::used>maxHits || !same(p))return failed(46);
        bridge::MatchRoom view{};
        const bool valid=view.load(bridge::room.manager,p) && view.session==ctx.room &&
            view.host==ctx.host && view.localKey==1;
        if(!native.initialized || !valid)view.record(f,"combat",valid);
        if(!valid)return failed(51);
        if(!native.initialized)native.begin(p);
        if(!native.check(p))return failed(53);
        while(next<path::used){
            const unsigned n=next+1;
            const auto& h=path::applied[next];
            const auto a=h.source,b=h.target;
            if(a>=8 || b>=8 || !((a^b)&1u) || h.life!=path::life[b] || !h.credit.valid ||
               h.parentResult!=0 || !(h.tdmResult>0 && h.tdmResult<=h.amount) ||
               !ctx.find(a,h.shooter,team.people[a].token) || !ctx.find(b,h.victim,team.people[b].token))return failed(60);
            auto hull10=cache.choices[b].hull;
            const int unit=h.credit.linked;
            const float cost=h.credit.difference,rank=h.factors.placing;
            if(h.credit.sourceToken!=team.people[a].token || h.credit.targetToken!=team.people[b].token ||
               !hull10 || hull10>2000 || unit<=0 || unit>100000 || !(cost>0 && cost<=10 && rank>0 && rank<=10) ||
               h.factors.basePoints!=unit || h.factors.cost!=cost)return failed(65);
            local_contact::Event e{n,a,b,h.life,hull10,h.before10,h.after10};
            for(unsigned k=0;k<8;++k)e.sums[k]=h.credit.sums[k];
            if(!ledger.accept(e) || h.tdmResult!=float(e.before-e.after)/10.0f)return failed(68);
            const auto calc=object(m+0xea8);
            local_contact::Points pts{};
            using Shot=int(*)(Addr,float,int,float,float);
            using Kill=int(*)(Addr,int,float,float);
            using Assist=int(*)(Addr,float,int);
            const int shot=pts.shot=reinterpret_cast<Shot>(base+0x9073b0)(calc,e.fraction(),unit,cost,rank);
            const int kill=pts.kill=e.lethal()?reinterpret_cast<Kill>(base+0x907220)(calc,unit,cost,rank):0;
            if(e.lethal())for(unsigned k=0;k<8;++k)if(k!=a && e.sums[k]){
                pts.bonus[k]=reinterpret_cast<Assist>(base+0x907170)(calc,e.share(k),unit);
                if(pts.bonus[k]<0 || pts.bonus[k]>unit)return failed(78);
            }
            if(!ready(m,p) || !same(p) || object(m+0xea8)!=calc)return failed(80);
            // Commit each real contact once. Never retry after the first invocation.
            next=n;
            using Credit=unsigned char(*)(Addr,Addr,unsigned char,int,unsigned,int);
            const auto credit=reinterpret_cast<Credit>(base+0x59b260);
            if(!pts.emit(e,[&](unsigned seat,unsigned char kind,int value,int extra){
                const auto idx=ctx.facts.slot[seat];
                if(idx>=8 || view.clients[idx]!=ctx.seats[idx].owner.client ||
                    view.players[idx]!=ctx.seats[idx].owner.registered() ||
                    !credit(m,view.clients[idx],kind,value,1,extra))return failed(89);
                scores[idx]+=value+extra;
                if(idx&&kind==2&&value>0)++bot_debrief::pilot[idx].assists;
                native.add(idx,kind,value);
                if(!kind)native.add(idx,1,extra);
                return ready(m,p) && same(p) && native.check(p);
            }))return failed(94);
            const auto j=ctx.facts.slot[a];
            const bool agreed=ready(m,p) && same(p) && native.check(p);
            fprintf(f,"MATCH_CREDIT\t%u\t%u\t%u\t%u\t%d\t%d\t%u\n",n,a,b,j,shot,kill,unsigned(agreed));
            fflush(f);
            if(!agreed)return failed(99);
        }
        return true;
    }
};
static Pump pump;
}
static void dispatchScore(){
    using namespace local_actor;
    auto& state=scoring::pump;
    if(state.stopped || state.busy || path::used<=state.next || !countdown::timer.active)return;
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return;
    state.busy=true;
    if(!state.run(f,team.mode,team.match)){
        state.stopped=true;
        fprintf(f,"MATCH_CREDIT_GUARD\t%u\n",state.fault);
        fprintf(f,"MATCH_CREDIT_STOP\t%u\t%u\t%u\t%u\n",state.next,path::used,
                bridge::temporary.facts.seq,bridge::temporary.assigned);
    }
    state.busy=false;
    fclose(f);
}
