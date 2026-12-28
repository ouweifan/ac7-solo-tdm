#pragma once
#include "round.hpp"
#include <cstdio>
namespace local_snl {
using Ref=uintptr_t;
bool bound(Ref manager,Ref session)noexcept;
bool members(Ref* players,Ref* clients)noexcept;
bool travel()noexcept;
bool play()noexcept;
bool end()noexcept;
bool retire()noexcept;
bool rearm(Ref,Ref,Ref,Ref,unsigned)noexcept;
}
namespace offline_session {
using Owner=per_match::Owner;
using Ref=per_match::Ref;
enum class Stage { empty,ready,travelled,playing,finished,closed };
// Flight bindings own neither the manager's session nor the game objects.
struct FlightBindings {
    per_match::Round round{};
    Stage stage{Stage::empty};
    unsigned owner{},generation{1};
    Ref manager{};
    bool current(unsigned thread,unsigned epoch)const{
        return owner==thread && epoch==generation && stage>=Stage::ready&&stage<Stage::closed&&
            local_snl::bound(manager,round.room);
    }
    Stage state()const{return stage;}
    bool prepare(unsigned thread,Ref m,Ref s,Ref game,Ref host,const Owner(&rows)[8]){
        if(stage!=Stage::empty||rows[0].member!=m+0x110||rows[0].client!=host||
           !local_snl::bound(m,s)||!round.prepare(s,game,host,rows))return false;
        owner=thread;manager=m;stage=Stage::ready;return true;
    }
    bool owns(unsigned thread,unsigned epoch,unsigned i,Owner who)const{
        return i<8&&current(thread,epoch)&&round.seats[i].owner.same(who);
    }
    Owner participant(unsigned thread,unsigned epoch,unsigned i,Ref client,Ref record)const{
        const Owner o{client,record};
        return owns(thread,epoch,i,o)?o:Owner{};
    }
    Owner local(unsigned thread,Ref m,Ref embedded,Ref self)const{
        return manager==m&&embedded==m+0x110?participant(thread,generation,0,self,embedded):Owner{};
    }
    bool travel(unsigned thread,Ref s,Ref game,Ref host,Ref mode,unsigned epoch,FILE*){
        if(!current(thread,epoch)||stage!=Stage::ready||!round.travel(s,game,host,mode,epoch)||
           !local_snl::travel())return false;
        stage=Stage::travelled;return true;
    }
    bool attach(unsigned thread,unsigned epoch,unsigned slot,unsigned i,Owner o,Ref statePtr,
        Ref controller,Ref pawn,unsigned life,unsigned old,unsigned token,FILE*){
        if(!owns(thread,epoch,i,o)||(stage!=Stage::travelled&&stage!=Stage::playing)||
           !round.attach(slot,i,o,statePtr,controller,pawn,life,old,token))return false;
        if(stage==Stage::travelled&&round.assigned==255){
            if(!local_snl::play())return false;
            stage=Stage::playing;
        }
        return true;
    }
    bool finish(unsigned thread,unsigned epoch,Ref game,Ref host,FILE*){
        if(!current(thread,epoch)||stage!=Stage::playing||round.match!=game||round.host!=host||
           round.assigned!=255||round.facts.bad||!local_snl::end())return false;
        stage=Stage::finished;return true;
    }
    bool close(unsigned thread,FILE*){
        if(stage==Stage::closed||stage==Stage::empty)return true;
        if(owner!=thread)return false;
        // The SNL ticket remains owned by the native session until it leaves.
        round.discard();manager=0;owner=0;stage=Stage::closed;return true;
    }
    bool cleared()const{return stage==Stage::closed&&!round.room;}
};
}
