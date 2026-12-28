// Public within the mod only. Do not expose participant or platform pointers to Lua.
#include "report-link.hpp"
namespace local_snl {
unsigned selectedMap()noexcept{return run.mapId;}
bool deliver(unsigned seat,uintptr_t participant,uintptr_t client,
             const Debrief& facts,Debrief& received)noexcept{
    received={};
    if(seat==0||seat>7||!run.travelling||run.finalized||run.inside||
       !enabled()||!run.selected||!run.ticket||!sameMenu()||!run.hostReady||
       admitted!=7||!beats||!participant||!client||client==run.self||
       seats[seat].player!=participant||seats[seat].client!=client)return false;
    Scope guard;
    std::array<LR_Pair,8> rows{};
    if(!run.snl.roster(rows)||rows[seat].client!=client||rows[seat].player!=participant||
       rows[0].client!=run.self||rows[0].player!=run.manager+0x110||
       object(run.session+0x40)!=run.self||object(client+0x40)!=run.session||
       object(participant+0x20)!=client||(number(client+0x110)&255))return false;
    const Channel source{run.ticket,rows[seat]},host{run.ticket,rows[0]};
    Datagram event{};
    return run.snl.send(source,host,&facts,sizeof facts)&&
           run.snl.receive(host,event,&received,sizeof received)&&
           event.bytes==sizeof facts&&event.source.room==run.ticket&&
           event.source.owner.client==client&&event.source.owner.player==participant&&
           !std::memcmp(&received,&facts,sizeof facts);
}
bool bound(uintptr_t a,uintptr_t s)noexcept{
    return run.manager==a&&run.session==s&&run.selected&&enabled()&&run.ticket&&
           admitted==7&&beats&&sameMenu()&&number(s+0x20)==9&&object(s+0x40)==run.self&&
           number(s+0x34)==8&&number(a+0x388)==8&&!(number(s+0x1a8)&255);
}
bool members(uintptr_t* players,uintptr_t* clients)noexcept{
    std::array<LR_Pair,8> rows{};
    if(!bound(run.manager,run.session)||!run.snl.roster(rows))return false;
    for(unsigned i=0;i<8;i++){
        players[i]=rows[i].player;clients[i]=rows[i].client;
        if(object(clients[i]+8)!=i||object(players[i]+0x20)!=clients[i])return false;
    }
    return players[0]==run.manager+0x110&&clients[0]==run.self;
}
bool travel()noexcept{
    const bool ok=run.travelling&&run.snl.transition(LR_TRAVEL);
    log("SNL_TRAVEL",unsigned(ok));return ok;
}
bool play()noexcept{
    const bool ok=run.snl.transition(LR_PLAY);
    log("SNL_PLAY",unsigned(ok));return ok;
}
bool end()noexcept{
    if(run.finalized)return true;
    const bool ok=run.snl.transition(LR_FINISH);
    if(ok)run.finalized=true;
    log("SNL_END",unsigned(ok));return ok;
}
bool retire()noexcept{
    if(run.closed)return !run.selected;
    if(!run.travelling||!sameMenu()||run.inside||GetCurrentThreadId()!=run.thread)return false;
    return finish()&&!run.selected;
}
bool rearm(Ref manager,Ref session,Ref match,Ref menu,unsigned next)noexcept{
    if(!next||run.flightId+1!=next||!run.finalized||!run.travelling||run.inside||
       !bound(manager,session)||!cleanHost(8)||object(manager+0x3a0)!=match||
       object(manager+0x80)!=menu||!available(menu,0x1050)||object(menu)!=image+0x266fae0||
       object(menu+0xa90)!=manager||object(menu+0xa98)!=session||object(manager+0x1b0)!=menu||
       object(run.self+0x170)!=2||(number(manager+0x1e0)&255)!=2)return false;
    nextBeat=0;
    if(!maintain()||!run.snl.transition(LR_REARM))return false;
    run.flightId=next;
    run.mode=menu;
    run.finalized=false;
    run.travelling=false;
    log("REARM",next,admitted,beats,unsigned(sameMenu()));
    return sameMenu();
}
bool transfer(unsigned stage)noexcept{
    if(stage<1||stage>6)return false;
    if(run.travelling||run.finalized||!bound(run.manager,run.session)||run.mode!=object(run.manager+0x80))return false;
    nextBeat=0;
    if(!maintain())return false;
    run.mapId=stage;
    run.travelling=true;
    log("SNL_TRANSFER",1);
    return true;
}
}
extern "C" __declspec(dllexport) int onMapOwner(lua_State*){
    if(run.travelling&&!run.finalized&&local_snl::bound(run.manager,run.session)){
        nextBeat=0;
        log("TRAVEL_CHANNEL",unsigned(maintain()),number(run.session+0x20));
    }
    return 0;
}
