#pragma once
#include <cstdint>
#include "pilot-input.hpp"
// Values are borrowed for this match only. Never substitute a client, host,
// manager, local player or collector inside the game. No transport or save API.
namespace transport_match {
using Ref=std::uintptr_t;
struct Owner {
    Ref client{}, member{}; // local backend client and participant
    Ref transport{};        // separate private registration only for the human
    Ref registered() const { return transport ? transport : member; }
    bool same(Owner b) const {
        return client==b.client && member==b.member && transport==b.transport;
    }
};
struct View {
    Owner owner{};
    Ref state{},controller{},pawn{};
    unsigned life{},token{},slot{};
};
struct Round {
    Ref room{},match{},host{},mode{};
    unsigned number{},assigned{};
    View seats[8]{};
    transport_input::Collect facts{};
    void discard(){*this=Round{};}
    bool fail(){discard();return false;}
    bool prepare(Ref session,Ref game,Ref leader,const Owner (&list)[8]){
        if(room || !session || !game || !leader || leader!=list[0].client)return fail();
        for(unsigned j=0;j<8;++j){
            if(!list[j].client || !list[j].member || list[j].client==list[j].member)return fail();
            for(unsigned k=0;k<j;++k)if(list[j].client==list[k].client || list[j].member==list[k].member ||
                list[j].client==list[k].member || list[j].member==list[k].client)return fail();
            if(j && list[j].transport)return fail();
            if(list[0].transport && (list[0].transport==list[j].member ||
               list[0].transport==list[j].client))return fail();
            seats[j].owner=list[j];
        }
        room=session;match=game;host=leader;
        return true;
    }
    bool travel(Ref session,Ref game,Ref leader,Ref worldMode,unsigned round){
        if(!room || mode || !worldMode || !round || room!=session || match!=game || leader!=host)return fail();
        mode=worldMode;number=round;return true;
    }
    bool attach(unsigned i,unsigned j,Owner owner,Ref state,Ref controller,Ref pawn,
                unsigned generation,unsigned previous,unsigned token){
        if(!mode || i>=8 || j>=8 || (i==0)!=(j==0) || !state || !controller || !pawn)return fail();
        auto& v=seats[j];
        if(!v.owner.same(owner) ||
           (v.token && (v.slot!=i || v.state!=state || v.controller!=controller)))return fail();
        for(unsigned k=0;k<8;++k)if(k!=j && seats[k].token &&
           (seats[k].state==state || seats[k].controller==controller || seats[k].pawn==pawn))return fail();
        if(!facts.bind(number,i,j,generation,previous,token))return fail();
        v={owner,state,controller,pawn,generation,token,i};assigned|=1u<<j;
        return true;
    }
    const View* find(unsigned slot,Ref plane,unsigned token) const{
        if(assigned!=255 || facts.bad || slot>=8 || !mode || !token || !plane)return nullptr;
        const auto& v=seats[facts.slot[slot]];
        return v.slot==slot && v.pawn==plane && v.token==token?&v:nullptr;
    }
    bool contact(unsigned round,unsigned n,unsigned a,unsigned b,Ref src,Ref dst,unsigned t,unsigned u,
                 unsigned before,unsigned after,unsigned kind){
        if(!find(a,src,t) || !find(b,dst,u) || !facts.hit(round,n,a,b,t,u,before,after,kind))return fail();
        return true;
    }
    // Independent predicates for a read-only comparison. A private host can
    // never make the native manager own a match by itself.
    unsigned coverage(Ref nativeSelf,Ref nativeHost,Ref nativePlane)const{
        if(assigned!=255 || facts.bad || !nativeSelf || !nativeHost || !nativePlane)return 0;
        unsigned mask=0;
        for(unsigned j=0;j<8;++j)if(seats[j].owner.client==nativeSelf && host==nativeHost &&
            seats[j].pawn==nativePlane)mask|=1u<<j;
        return mask;
    }
};
}
