#pragma once
#include "round.hpp"
#include <cstdio>

// No network or persistent identities. All game handles below are borrowed.
// The game thread is the only consumer. Termination invalidates every handle.
namespace transport_session {
using Ref=transport_match::Ref;
using Owner=transport_match::Owner;
enum class Stage { empty,reservedHost,creating,sourced,host,activated,ready,travelled,playing,finished,closed };
enum class Kind { begin,host,roster,join,ready,travel,playing,end,leave,close,abort };
struct Source {
    Ref manager{},primary{},embedded{},originalClient{},room{};
    unsigned epoch{},thread{};
};
struct Event {
    Kind kind;
    unsigned serial,seat;
    Ref match;
    Owner owner;
    std::FILE* file; // for synchronous use only
};
using Hook=bool(*)(void*,const Event&);
struct Listener {void* arg{};Hook fn{};};

class Session {
    Source src{};
    Listener sink{};
    Stage stage{Stage::empty};
    Ref match{},leader{},pendingHost{};
    Owner seats[8]{};
    Owner borrowedHost{}; // borrowed from source at observation, no ownership transfer
    unsigned joined{},serial{},activatedCount{};
    bool sending{},bad{};
    bool send(Kind k,std::FILE* f,unsigned i=8){
        if(sending||!sink.fn)return false;
        sending=true;
        const auto who=i<8?seats[i]:Owner{};
        const bool ok=sink.fn(sink.arg,Event{k,++serial,i,match,who,f});
        sending=false;
        return ok;
    }
    bool reject(){bad=true;return false;}
    bool reserved(Ref p) const {
        return !p||p==src.manager||p==src.primary||p==src.embedded||
               p==src.originalClient||p==src.room||p==match;
    }
    static bool equal(Owner a,Owner b){return a.same(b);}
public:
    transport_match::Round round{};
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    Stage state()const{return stage;}
    bool ownsLifetime(unsigned thread,unsigned epoch)const{
        return !sending && thread && thread==src.thread && epoch && epoch==src.epoch &&
               stage!=Stage::empty && stage!=Stage::closed;
    }
    bool current(unsigned thread,unsigned epoch)const{
        return !sending && !bad && thread && thread==src.thread && epoch && epoch==src.epoch;
    }
    // Only the embedded player and private storage are reserved. The
    // primary and its client remain borrowed, validated by observeRegistration.
    bool reserveHost(Ref manager,Ref embedded,Ref room,unsigned epoch,unsigned thread){
        if(stage!=Stage::empty||sending||!manager||!embedded||!room||!epoch||!thread||
           manager==embedded||manager==room||embedded==room)return false;
        src={manager,0,embedded,0,room,epoch,thread};
        stage=Stage::reservedHost;
        return true;
    }
    Ref hostPlayer(unsigned thread,unsigned epoch)const{
        return current(thread,epoch)&&stage>=Stage::reservedHost&&stage<Stage::closed?
            src.embedded:0;
    }
    bool isSource(const Source& s)const{
        return current(s.thread,s.epoch) && s.manager==src.manager && s.embedded==src.embedded &&
               s.room==src.room && s.primary==src.primary && s.originalClient==src.originalClient;
    }
    bool observeRegistration(const Source& s,Ref playerSession,Ref playerClient,Ref clientRoom){
        if(!current(s.thread,s.epoch)||stage!=Stage::sourced||!pendingHost||src.primary||src.originalClient)return false;
        if(s.manager!=src.manager || s.embedded!=src.embedded || s.room!=src.room ||
           s.primary==pendingHost||s.originalClient==pendingHost||reserved(s.primary)||reserved(s.originalClient)||s.primary==s.originalClient||
           playerSession!=s.primary||playerClient!=s.originalClient||clientRoom!=s.primary)
            return reject();
        src.primary=s.primary;src.originalClient=s.originalClient;
        borrowedHost={pendingHost,src.embedded,0};
        return true;
    }
    // Start a private session without forwarding any request to the platform.
    bool createLocal(unsigned thread,unsigned epoch,Listener l,std::FILE* f){
        if(stage!=Stage::reservedHost||!current(thread,epoch)||!l.fn)return false;
        sink=l;stage=Stage::creating;
        return send(Kind::begin,f)||reject();
    }
    bool setLocalHost(unsigned thread,unsigned epoch,Ref room,Ref client,Ref host,Ref clientRoom){
        if(!current(thread,epoch)||stage!=Stage::creating||pendingHost)return false;
        if(src.room!=room||room!=clientRoom||client!=host||reserved(client))return reject();
        pendingHost=client;
        stage=Stage::sourced;
        return true;
    }
    Ref localClient(unsigned thread,unsigned epoch)const{
        return current(thread,epoch)?pendingHost:0;
    }
    bool matchReady(const Source& s)const{
        return isSource(s)&&stage==Stage::sourced&&pendingHost;
    }
    bool activate(unsigned thread,Ref game,Ref host,bool first,std::FILE* f){
        if(!current(thread,src.epoch)||stage!=(first?Stage::sourced:Stage::host))return false;
        if(first){
            if(host!=pendingHost||reserved(game)||reserved(host)||game==host)return reject();
            match=game;leader=host;
        }else if(game!=match||host!=leader)return reject();
        if(first ? activatedCount!=0 : (!activatedCount || activatedCount>=8))return reject();
        // Each private host pass consumes exactly one new player. Nothing is
        // published into the backend roster until allocation and transfer agree.
        if(!send(first?Kind::host:Kind::roster,f,activatedCount))return reject();
        ++activatedCount;
        stage=activatedCount==8 ? Stage::activated : Stage::host;
        return true;
    }
    // Resolve a private transport association only within the live generation.
    Owner participant(unsigned thread,unsigned epoch,unsigned i,Ref client,Ref record)const{
        if(i>=8 || !record || !client || !owns(thread,epoch,i,seats[i]))return {};
        const auto o=seats[i];
        if(o.client!=client || o.registered()!=record ||
            (!i && (!src.originalClient || !src.primary || !borrowedHost.same(o) ||
             o.member!=src.embedded || !o.transport)))return {};
        return o;
    }
    // Validate all transport records before publishing a borrowed player.
    bool publish(unsigned thread,Ref room,Ref game,Ref host,const Owner (&list)[8],std::FILE* f){
        if(!current(thread,src.epoch)||stage!=Stage::activated)return false;
        if(room!=src.room||game!=match||host!=leader||list[0].client!=host)return reject();
        if(!src.primary || !src.originalClient || borrowedHost.member!=src.embedded ||
           borrowedHost.client!=host || borrowedHost.transport)return reject();
        Owner actors[8]{};
        for(unsigned i=0;i<8;++i){
            const auto o=list[i];
            if(o.transport||reserved(o.client)||reserved(o.member))return reject();
            actors[i]=o;
        }
        borrowedHost.transport=list[0].member;
        actors[0]=borrowedHost;
        if(!round.prepare(room,game,host,actors))return reject();
        for(unsigned i=0;i<8;++i){
            seats[i]=actors[i];++joined;
            if(!send(Kind::join,f,i))return reject();
        }
        if(!send(Kind::ready,f))return reject();
        stage=Stage::ready;return true;
    }
    bool owns(unsigned thread,unsigned epoch,unsigned i,Owner who)const{
        return current(thread,epoch) && i<joined && joined==8 && stage>=Stage::ready &&
            stage<=Stage::finished && round.match==match && round.room==src.room &&
            round.host==leader && equal(who,seats[i]) && equal(who,round.seats[i].owner);
    }
    // A local role lookup only. Never substitute either object inside the platform manager.
    Owner local(unsigned thread,Ref manager,Ref embedded,Ref client)const{
        if(manager!=src.manager||!embedded||embedded!=hostPlayer(thread,src.epoch)||!client||client!=src.originalClient||
           !owns(thread,src.epoch,0,seats[0])||seats[0].client!=leader)return {};
        return seats[0];
    }
    bool travel(unsigned thread,Ref room,Ref game,Ref host,Ref mode,unsigned epoch,std::FILE* f){
        if(!current(thread,epoch)||stage!=Stage::ready)return false;
        if(reserved(mode)||!round.travel(room,game,host,mode,epoch)||!send(Kind::travel,f))return reject();
        stage=Stage::travelled;return true;
    }
    bool attach(unsigned thread,unsigned epoch,unsigned slot,unsigned i,Owner who,Ref state,
                Ref controller,Ref pawn,unsigned life,unsigned old,unsigned token,std::FILE* f){
        if(!current(thread,epoch)||(stage!=Stage::travelled&&stage!=Stage::playing))return false;
        if(!owns(thread,epoch,i,who)||!round.attach(slot,i,who,state,controller,pawn,life,old,token))return reject();
        if(stage==Stage::travelled&&round.assigned==255){
            if(!send(Kind::playing,f))return reject();
            stage=Stage::playing;
        }
        return true;
    }
    bool finish(unsigned thread,unsigned epoch,Ref game,Ref host,std::FILE* f){
        if(!current(thread,epoch)||stage!=Stage::playing)return false;
        if(match!=game||leader!=host||round.assigned!=255||round.facts.bad)return reject();
        for(unsigned i=0;i<8;++i)if(!owns(thread,epoch,i,seats[i]))return reject();
        if(!send(Kind::end,f))return reject();
        stage=Stage::finished;return true;
    }
    bool close(unsigned thread,std::FILE* f){
        if(stage==Stage::closed||stage==Stage::empty)return true;
        if(sending||thread!=src.thread)return false;
        bool ok=true;
        const bool normal=stage==Stage::finished&&!bad;
        while(joined){
            const unsigned i=--joined;
            if(!send(Kind::leave,f,i))ok=false;
            seats[i]={};
        }
        if(sink.fn&&!send(normal&&ok?Kind::close:Kind::abort,f))ok=false;
        activatedCount=0;sink={};round.discard();borrowedHost={};src={};match=leader=pendingHost=0;stage=Stage::closed;
        return ok;
    }
    bool cleared()const{
        if(borrowedHost.member||borrowedHost.client||borrowedHost.transport||stage!=Stage::closed||joined||activatedCount||src.manager||src.room||src.embedded||src.primary||src.originalClient||match||leader||pendingHost||sink.fn||
           sink.arg||round.mode||round.room||round.match||round.host||round.assigned)return false;
        for(auto& o:seats)if(o.member||o.client||o.transport)return false;
        return true;
    }
};
}
