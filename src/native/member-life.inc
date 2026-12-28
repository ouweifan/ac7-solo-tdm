// Read-only association with the menu roster. Never allocate an in-game duplicate,
// rebind a client's owner, or publish scoreboard totals into the native match.
struct Person {
    uintptr_t record{},state{},controller{}; // private synchronization record only
    unsigned index{},tag{},side{},score{},generation{},token{};
};
struct Roster {
    unsigned round{},samples{},lives{};
    uintptr_t mode{},match{};
    Person people[8]{};
};
static Roster team;
static unsigned totalFor(uintptr_t p,unsigned j){
    return reinterpret_cast<unsigned(*)(uintptr_t,uintptr_t)>(base+0x5649d0)(p,j);
}
static bool empty(){return !team.round && !team.mode && !team.match;}
static bool isolatedHere(uintptr_t m,uintptr_t p){
    using namespace local_actor;
    return trial.armed && !trial.ticking && trial.thread==GetCurrentThreadId() &&
        isolated(m,table()) && trial.mode==m && (object(trial.b+0x40)==bridge::room.client) &&
        bridge::owns(trial.a) && object(base+0x3a5f378)==trial.a &&
        readable(p,6872) && object(p)==base+0x26395b8 && object(p+0x3a0)==m &&
        bridge::same(p) && bridge::pool.matchActivated(p) && bridge::Stock::version() &&
        flag(base+0x564a0f)==0xc3;
}
static uintptr_t seatMember(unsigned j){
    if(j>=8 || bridge::pool.made!=8 || !verifiedReaders)return 0;
    const auto manager=bridge::room.manager;
    if(!readable(manager,0x870) || !bridge::owns(manager))return 0;
    auto entries=object(manager+0x380);
    if(!readable(entries,64))return 0;
    for(unsigned k=0;k<8;k++){
        auto candidate=object(entries+k*8);
        if(!readable(candidate,624) || candidate!=bridge::pool.members[k] ||
           object(candidate)!=base+0x263b240 || !bridge::pool.ownsPilot(k,candidate))return 0;
        auto c=object(candidate+0x20);
        if(!readable(c,608) || object(c+8)!=k || object(c+0x40)!=bridge::pool.session())return 0;
    }
    using Lookup=uintptr_t(*)(uintptr_t,uintptr_t);
    const auto hit=reinterpret_cast<Lookup>(base+0x58dec0)(manager,j);
    if(hit!=bridge::pool.members[j])return 0;
    const auto actor=bridge::localSession.participant(GetCurrentThreadId(),
        roundNumber,j,bridge::pool.localClients[j],hit);
    if(!actor.member || actor.registered()!=hit)return 0;
    if(!j && (actor.member!=manager+0x110 || actor.member!=bridge::room.member ||
              object(manager+0x128)!=bridge::room.session || object(manager+0x130)!=bridge::room.client))return 0;
    return hit;
}
static unsigned points(unsigned i){return team.people[i].score;}
static bool current(unsigned i){
    if(i>=8 || !team.round || team.round!=roundNumber)return false;
    const auto& a=team.people[i];
    return a.index<8 && a.tag<8 && a.state && cache.states[i]==a.state &&
           a.controller && (i?cache.registered[i-1]:cache.pilot)==a.controller &&
           a.tag==cache.tags[i] && a.side==cache.mapped[i] &&
           a.record && a.record==bridge::pool.members[a.index] && readable(a.record,624) &&
           object(a.record+0xa0)==team.mode && bridge::pool.ownsPilot(a.index,a.record);
}
#include "state-lookup.inc"
static bool open(FILE* f,uintptr_t m,uintptr_t p,const board::Snapshot& b,const offline_seats::Binding& seats){
    if(!empty() || !isolatedHere(m,p) || !roundNumber || seats.round!=roundNumber)return false;
    Roster next{};
    next.round=roundNumber;next.mode=m;next.match=p;
    for(unsigned j=0;j<8;j++){
        const auto i=b.order[j];
        if(i>=8 || b.scores[i] || !cache.states[i] || seats.index[i]!=j || seats.tag[i]>=8 ||
           !isolatedHere(m,p) || next.people[i].record)return false;
        const auto member=seatMember(j);
        if(!member || object(member+0xa0)!=m)return false;
        next.people[i]={member,cache.states[i],i?cache.registered[i-1]:cache.pilot,
                        j,seats.tag[i],cache.mapped[i],0,0,0};
    }
    team=next;
    fprintf(f,"ROOM_BORROW\t%u\t8\n",roundNumber);
    return true;
}
static bool sync(FILE* f,uintptr_t m,uintptr_t p,const board::Snapshot& b,
                 const offline_seats::Binding& seats,unsigned prior,uintptr_t t){
    if(team.mode!=m || team.match!=p || team.samples!=prior || team.round!=seats.round ||
       !isolatedHere(m,p) || !lookup::refresh(f,m,p,b,prior+1,t))return false;
    unsigned changed=0,matchScores[8]{},same=0;
    for(unsigned j=0;j<8;j++){
        const auto i=lookup::pilot(j);
        if(i!=b.order[j] || !current(i))return false;
        const auto& a=team.people[i];
        if(a.tag!=seats.tag[i] || a.index!=seats.index[i] || a.score>b.scores[i])return false;
        matchScores[i]=totalFor(p,j);
        if(matchScores[i]==b.scores[i])same|=1u<<i;
        if(b.scores[i]!=a.score)changed|=1u<<i;
    }
    for(unsigned i=0;i<8;i++)team.people[i].score=b.scores[i];
    fprintf(f,"MEMBER_POINTS\t%u\t%llu\t%u\t%u",roundNumber,t,++team.samples,changed);
    for(auto& a:team.people)fprintf(f,"\t%u",a.score);
    fprintf(f,"\nNATIVE_POINTS\t%u\t%llu\t%u\t%u",roundNumber,t,team.samples,same);
    for(auto value:matchScores)fprintf(f,"\t%u",value);
    fputc('\n',f);
    return isolatedHere(m,p);
}
static bool airframe(FILE* f,uintptr_t m,unsigned i){
    using namespace local_actor;
    if(!isolatedHere(m,team.match) || !current(i) || lookup::pilot(team.people[i].index)!=i)return false;
    auto& a=team.people[i];
    const auto& frame=path::impact::pool[i];
    if(!frame.q || frame.state!=a.state || frame.controller!=a.controller || frame.mode!=m ||
       frame.round!=roundNumber || frame.pawn!=sides::roster[i] || !frame.token ||
       frame.generation!=path::life[i] || (a.token && (frame.token<=a.token || frame.generation<=a.generation)))return false;
    fprintf(f,"MEMBER_FRAME\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",roundNumber,i,a.index,
            frame.generation,a.token,frame.token,a.score);
    auto& ctx=bridge::temporary;
    if(ctx.mode!=m || ctx.match!=team.match || ctx.number!=team.round ||
       !bridge::localSession.attach(GetCurrentThreadId(),team.round,i,a.index,
            bridge::localSession.participant(GetCurrentThreadId(),team.round,a.index,
                object(a.record+0x20),a.record),a.state,a.controller,frame.pawn,
            frame.generation,a.token,frame.token,f)){
        bridge::shutdown(f);return false;
    }
    a.token=frame.token;a.generation=frame.generation;++team.lives;
    return true;
}
static bool close(FILE* f,uintptr_t m,unsigned seq,uintptr_t p){
    if(empty())return true;
    if(team.mode!=m || team.match!=p || team.round!=seq)return false;
    if(f)fprintf(f,"ROOM_RETURN\t%u\t%u\t%u\n",seq,team.samples,team.lives);
    closeTemporary(f);
    lookup::reset();
    team={};
    return empty();
}
