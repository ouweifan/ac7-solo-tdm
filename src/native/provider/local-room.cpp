#include "local-room.h"
#include "../local-transport.hpp"
#include <atomic>
#include <charconv>
#include <new>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

using namespace transport_session;
namespace {
enum class Step { queued, collecting, waiting, admitting, ready, travelling, playing, finished };
std::atomic<LR_Ticket> sequence{0};
LR_Ticket issue() noexcept {
    auto t=sequence.load(std::memory_order_relaxed);
    while(t<UINT32_MAX) {
        if(sequence.compare_exchange_weak(t,t+1,std::memory_order_relaxed))return t+1;
    }
    return 0; // the 433 epoch is 32 bits, never reuse one after overflow
}
bool token(Ref r) noexcept {return r!=0 && r!=UINTPTR_MAX;}
bool valid(const LR_Request& q) noexcept {
    if(q.filters){
        const auto& f=*q.filters;
        if(!f.gamemap[0]||!f.gamemode[0]||
           !std::memchr(f.gamemap,0,sizeof(f.gamemap))||
           !std::memchr(f.gamemode,0,sizeof(f.gamemode)))return false;
    }
    return token(q.session)&&token(q.player)&&token(q.client)&&q.session!=q.player&&
        q.session!=q.client&&q.player!=q.client&&q.capacity==8&&
        q.admission_timeout_ms>0&&q.admission_timeout_ms<=3600000;
}

class Room {
public:
    const LR_Ref hostPlayer, hostClient;
    const unsigned sessionKind;
    const bool hasFilters;
    LR_Filters filters{};
    const LR_Ticket ticket;
    const Backend::Key key;
    Backend backend{};
    LocalConnections wire{};
    LocalDatagrams payload{};
    bool openChannels()noexcept {
        if(!payload.start(key))return false;
        for(unsigned i=1;i<8;++i){
            if(!payload.open({key,i}))return false;
            for(unsigned j=0;j<i;++j)
                if(!payload.link({key,i},{key,j}))return false;
        }
        return payload.connected(255);
    }
    bool usable()const noexcept{
        return consistent(); // keep control messages alive in the retained lobby
    }
    Step step{Step::queued};
    LR_EventKind terminal{LR_NONE};
    uint64_t deadline{},lastService{};
    unsigned serial{},offered{},next{1};
    Owner owner[8]{};
    LR_Ref claims[8]{};
    Room(const LR_Request& req,LR_Ticket t) noexcept :
        hostPlayer(req.player),hostClient(req.client),sessionKind(req.session_kind),
        hasFilters(req.filters!=nullptr),ticket(t),key{req.session,static_cast<unsigned>(t)},
        deadline(GetTickCount64()+req.admission_timeout_ms) {
        if(hasFilters){
            const auto& src=*req.filters;
            std::memcpy(filters.gamemap,src.gamemap,std::strlen(src.gamemap));
            std::memcpy(filters.gamemode,src.gamemode,std::strlen(src.gamemode));
            for(unsigned i=0;i<5;++i)filters.user[i]=src.user[i];
        }
        owner[0]={req.client,req.player,0};
    }
    bool conflict(Ref r)const noexcept {
        if(!token(r)||r==key.room)return true;
        for(const auto& o:owner)if(r==o.client||r==o.member)return true;
        for(auto claim:claims)if(r==claim)return true;
        return false;
    }
    bool active()const noexcept {return step>=Step::ready&&terminal==LR_NONE;}
    bool timedOut()const noexcept {return step<Step::ready&&GetTickCount64()>=deadline;}
    bool fail()noexcept {terminal=LR_FAULT;return false;}
    bool attach(unsigned i)noexcept {
        const Ref p=owner[i].member;
        return wire.request(i,++serial)&&backend.requestPlayer(i)&&
               backend.registered(i,p)&&wire.registered(i,p);
    }
    bool start(uint64_t now)noexcept {
        char value[16]{};
        auto converted=std::to_chars(value,value+sizeof(value)-1,sessionKind);
        if(converted.ec!=std::errc{})return false;
        Backend::Attribute attrs[9]={{"sessionkind",value},{"capacity","8"}};
        char fields[5][16]{};
        if(hasFilters){
            attrs[2]={"gamemap",filters.gamemap};
            attrs[3]={"gamemode",filters.gamemode};
            constexpr const char* keys[]={"user1","user2","user3","user4","user5"};
            for(unsigned i=0;i<5;++i){
                auto buf=fields[i];
                if(std::to_chars(buf,buf+15,filters.user[i]).ec!=std::errc{})return false;
                attrs[4+i]={keys[i],buf};
            }
        }
        if(!backend.initialize()||!backend.create(key)||!backend.update()||
           !backend.merge(attrs,hasFilters?9:2)||!backend.host(hostClient,static_cast<uint32_t>(now))||
           !wire.start(key,hostClient)||!attach(0))return false;
        for(unsigned i=0;i<(hasFilters?9u:2u);++i)
            if(backend.get(attrs[i].key)!=attrs[i].value)return false;
        step=Step::collecting;
        offered=1;
        return true;
    }
    bool offer(unsigned i,Ref p)noexcept {
        if(terminal||step!=Step::collecting||timedOut()||i==0||i>=8||
           owner[i].member||conflict(p))return false;
        claims[i]=p;owner[i].member=p;
        offered|=1u<<i;
        return true;
    }
    bool answer(unsigned i,Ref p,LR_Pair pair)noexcept {
        const auto c=pair.client,member=pair.player;
        if(terminal||step!=Step::waiting||timedOut()||i!=next||i>=8||
           owner[i].member!=p)return false;
        if(!c){terminal=LR_REJECTED;return true;}
        if(!i||claims[i]!=p||conflict(c)||conflict(member)||c==member)return false;
        if(!backend.resolve(i,p,member)||!wire.resolve(i,p,member)||
           !backend.allocated(i,member,c)||!wire.bind(i,c))return fail();
        owner[i]={c,member,0};
        ++next;
        step=Step::admitting;
        return true;
    }
    bool consistent()const noexcept {
        if(!active()||!wire.ready()||!backend.ready()||!backend.sameRoom(key))return false;
        for(unsigned i=0;i<8;++i)
            if(!wire.matches(i,owner[i])||backend.clientSeat(owner[i].client)!=i||
               !backend.contains({key,i}))return false;
        return true;
    }
    bool publish(uint64_t now)noexcept {
        for(unsigned i=0;i<8;++i){
            if(!wire.publish(i,owner[i])||!backend.add(i,owner[i]))return false;
        }
        if(!wire.transition(Kind::ready,++serial)||!backend.lockRoster()||!openChannels())return fail();
        step=Step::ready;
        lastService=now;
        return consistent();
    }
    LR_EventKind tick(uint64_t now)noexcept {
        if(terminal)return terminal;
        if(step<Step::ready&&now>=deadline)return LR_TIMED_OUT;
        if(step==Step::queued)return start(now)?LR_CREATED:LR_FAULT;
        if(step==Step::waiting)return LR_NONE;
        if(step==Step::collecting){
            if(offered!=255)return LR_NONE;
            // 433 queues claims after the final player record, in seat order.
            for(unsigned i=1;i<8;++i)if(!attach(i))return LR_FAULT;
            step=Step::admitting;
        }
        if(step==Step::admitting){
            if(next==8)return publish(now)?LR_ROSTER_READY:LR_FAULT;
            const auto p=owner[next].member;
            if(!backend.canAllocate(next,p)||!wire.claim(next,p))return LR_FAULT;
            step=Step::waiting;
            return LR_CLAIM;
        }
        if(now-lastService>=1000){
            const auto stamp=static_cast<uint32_t>(now);
            if(!consistent()||!wire.service(key,stamp)||!backend.update()||
               !backend.touch(stamp))return LR_FAULT;
            lastService=now;
        }
        return LR_NONE;
    }
    bool transition(LR_Phase phase)noexcept {
        if(!consistent())return false;
        Step after;Kind event;
        if(step==Step::ready&&phase==LR_TRAVEL){after=Step::travelling;event=Kind::travel;}
        else if(step==Step::travelling&&phase==LR_PLAY){after=Step::playing;event=Kind::playing;}
        else if(step==Step::playing&&phase==LR_FINISH){after=Step::finished;event=Kind::end;}
        else if(step==Step::finished&&phase==LR_REARM&&payload.empty()){
            after=Step::ready;event=Kind::ready;
        }
        else return false;
        if(!wire.transition(event,++serial))return fail();
        step=after;
        return true;
    }
    bool release()noexcept {
        bool ok=true;
        const bool abort=step<Step::ready || terminal==LR_FAULT;
        if(!abort){
            for(unsigned i=8;i>0;--i){
                auto seat=i-1;
                if(!wire.depart(seat,owner[seat])||!backend.remove(seat,owner[seat])){
                    ok=false;break;
                }
            }
        }
        payload.stop();
        const bool stopped=wire.stop(abort||!ok);
        const bool closed=backend.shutdown();
        return ok&&stopped&&closed;
    }
};
}

struct LR_Service {
    const DWORD thread{GetCurrentThreadId()};
    LR_Ref embedded{},session{},self{};
    Room* room{};
    bool here()const noexcept {return thread==GetCurrentThreadId();}
    bool drop()noexcept {
        if(!room)return true;
        const bool clean=room->release();
        delete room;
        room=nullptr;
        return clean;
    }
};
static Room* owned(LR_Service* s, LR_Ticket t)noexcept {
    return s&&s->here()&&s->room&&s->room->ticket==t?s->room:nullptr;
}
extern "C" {
LR_Service* lr_open(LR_Ref embedded){
    if(!token(embedded))return nullptr;
    auto s=new(std::nothrow) LR_Service{};
    if(s)s->embedded=embedded;
    return s;
}
int lr_bind_primary(LR_Service* s,LR_Ref session,LR_Ref embedded,LR_Ref self){
    if(!s||!s->here()||s->room||s->session||s->self||s->embedded!=embedded||
       !token(session)||!token(self)||self==session||session==embedded||self==embedded)return 0;
    s->session=session;s->self=self;
    return 1;
}
int lr_owns_primary(LR_Service* s,LR_Ref session,LR_Ref embedded,LR_Ref self){
    return s&&s->here()&&s->session&&s->self&&s->session==session&&
        s->self==self&&s->embedded==embedded;
}
int lr_dispose(LR_Service* s){
    if(!s||!s->here())return 0;
    const bool ok=s->drop();
    delete s;
    return ok;
}
LR_Ticket lr_create(LR_Service* s,const LR_Request* q){
    if(!q||!valid(*q)||!lr_owns_primary(s,q->session,q->player,q->client)||s->room)return 0;
    const auto t=issue();
    if(t)s->room=new(std::nothrow) Room(*q,t);
    return s->room?t:0;
}
int lr_pump(LR_Service* s,LR_Ticket t,LR_Event* out){
    if(!out)return -1;
    *out={};
    auto r=owned(s,t);
    if(!r)return -1;
    const auto e=r->tick(GetTickCount64());
    if(e==LR_NONE)return 0;
    *out={t,e,8,0};
    if(e==LR_CREATED){out->seat=0;out->player=r->hostPlayer;}
    else if(e==LR_CLAIM){out->seat=r->next;out->player=r->owner[r->next].member;}
    else if(e!=LR_ROSTER_READY&&!s->drop())out->kind=LR_FAULT;
    return 1;
}
int lr_filters(LR_Service* s,LR_Ticket t,LR_Filters* out){
    if(!out)return 0;
    *out={};
    auto r=owned(s,t);
    if(!r||r->terminal||!r->hasFilters||r->step==Step::queued||r->timedOut())return 0;
    *out=r->filters;
    return 1;
}
int lr_offer(LR_Service* s,LR_Ticket t,unsigned seat,LR_Ref p){
    auto r=owned(s,t);return r&&r->offer(seat,p);
}
int lr_answer(LR_Service* s,LR_Ticket t,unsigned seat,LR_Ref p,LR_Pair pair){
    auto r=owned(s,t);return r&&r->answer(seat,p,pair);
}
int lr_roster(LR_Service* s,LR_Ticket t,LR_Pair* out){
    auto r=owned(s,t);
    if(!out)return 0;
    for(unsigned i=0;i<8;++i)out[i]={};
    if(!r||!r->consistent())return 0;
    for(unsigned i=0;i<8;++i)out[i]={r->owner[i].member,r->owner[i].client};
    return 1;
}
int lr_transition(LR_Service* s,LR_Ticket t,LR_Phase phase){
    auto r=owned(s,t);return r&&r->transition(phase);
}
int lr_send(LR_Service* s,LR_Ticket t,unsigned from,unsigned to,const void* buf,unsigned size){
    auto r=owned(s,t);
    return r&&r->usable()&&(r->step!=Step::finished || size==2*sizeof(unsigned))&&from!=to&&r->payload.send({r->key,from},{r->key,to},buf,size);
}
int lr_receive(LR_Service* s,LR_Ticket t,unsigned to,LR_Header* out,void* buf,unsigned cap){
    if(!out)return 0;
    *out={};
    auto r=owned(s,t);
    LocalDatagrams::Header h{};
    if(!r||!r->usable()||!r->payload.receive({r->key,to},h,buf,cap))return 0;
    *out={h.from,h.bytes,h.sequence};
    return 1;
}
int lr_close(LR_Service* s,LR_Ticket t){
    auto r=owned(s,t);
    if(!r||r->terminal)return 0;
    r->terminal=r->timedOut()?LR_TIMED_OUT:(r->step<Step::ready?LR_CANCELLED:LR_CLOSED);
    return 1;
}
}
