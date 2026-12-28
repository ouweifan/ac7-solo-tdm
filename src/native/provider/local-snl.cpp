#include "primary-view.hpp"
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <algorithm>
#include <cstring>

namespace bot_tdm {
namespace {
bool valid(Ref r)noexcept {return r&&r!=UINTPTR_MAX;}
bool canCreate(const PrimaryView& v)noexcept {
    if(v.platformPending||v.menuBusy||v.match||v.members)return false;
    if(v.state==1)return !v.host&&!v.clients;
    return v.state==3&&v.host==v.primary.client&&v.clients==1&&
        v.clientList[0]==v.host;
}
}
LocalSnl::~LocalSnl(){close();}
bool LocalSnl::onOwner()const noexcept{
    return service_&&GetCurrentThreadId()==thread_;
}
bool LocalSnl::here()const noexcept{return onOwner()&&ticket_;}
bool LocalSnl::arm(Reader r,Ref image,Ref m)noexcept{
    const auto can=r.available;
    const auto ptr=r.object;
    const auto word=r.number;
    if(service_||!r.standaloneBots||!r.standaloneBots()||!can||!ptr||!word||!image||!m||
       !can(image+0x3a5f378,sizeof(Ref))||ptr(image+0x3a5f378)!=m||
       !can(m,0x870)||ptr(m)!=image+0x263fbc8)return false;
    const auto embedded=m+0x110;
    if(ptr(embedded)!=image+0x263b240||word(embedded+0x14)||ptr(embedded+0x18)||
       ptr(embedded+0x20)||ptr(m+0x60)||ptr(m+0x68)||ptr(m+0x70)||ptr(m+0x80)||
       ptr(m+0x3a0)||word(m+0x388)||(word(m+0x1e0)&255u)||(word(m+0x58)>>24))return false;
    service_=lr_open(embedded);
    if(!service_)return false;
    thread_=GetCurrentThreadId();reader_=r;image_=image;manager_=m;
    primary_={0,embedded,0};
    last_=LR_NONE;
    return true;
}
bool LocalSnl::attachIdle(Reader r,Ref image,Ref m)noexcept{
    PrimaryView v{};
    if(service_||ticket_||primary_.embedded||!readPrimary(r,image,m,v))return false;
    const auto menu=r.object(m+0x80);
    if(!r.available(menu,0x1050)||r.object(menu)!=image+0x266fae0||
       r.object(menu+0xa90)!=m||r.object(menu+0xa98)!=v.primary.session||
       r.object(m+0x1b0)!=menu||r.object(m+0x90)||
       v.state!=1||!canCreate(v)||v.localIdCached||v.primary.embedded!=m+0x110||
       !v.primary.session||!v.primary.client||r.object(v.primary.session)!=image+0x3051e78||
       r.object(v.primary.client+8)!=UINTPTR_MAX||r.object(v.primary.session+0x28)||
       r.object(m+0x380)||
       r.number(v.primary.embedded+0x14)!=1||!(r.number(m+0x58)>>24))return false;
    service_=lr_open(v.primary.embedded);
    if(!service_)return false;
    reader_=r;thread_=GetCurrentThreadId();image_=image;manager_=m;
    primary_={0,v.primary.embedded,0};
    last_=LR_NONE;
    // Re-read the same identity before accepting it. No writes to the game.
    return attach()&&primary_.same(v.primary);
}
bool LocalSnl::attach()noexcept{
    if(!onOwner()||primary_.session||ticket_)return false;
    PrimaryView v{};
    if(!readPrimary(reader_,image_,manager_,v)||v.state!=1||!canCreate(v)||
       v.primary.embedded!=primary_.embedded||reader_.number(primary_.embedded+0x14)!=1||
       !(reader_.number(manager_+0x58)>>24)||
       !lr_bind_primary(service_,v.primary.session,v.primary.embedded,v.primary.client)){
        fail();return false;
    }
    primary_=v.primary;
    return true;
}
bool LocalSnl::ownsPrimary()noexcept{
    if(!onOwner()||!primary_.session||leaving_)return false;
    PrimaryView v{};
    if(!readPrimary(reader_,image_,manager_,v)||!v.primary.same(primary_)||
       !lr_owns_primary(service_,v.primary.session,v.primary.embedded,v.primary.client)){
        fail();return false;
    }
    return true;
}
bool LocalSnl::snapshot(PrimaryView& v)noexcept{
    if(!here()||leaving_)return false;
    if(!readPrimary(reader_,image_,manager_,v)||!primary_.same(v.primary)||v.platformPending){
        fail();
        return false;
    }
    return true;
}
LR_Ticket LocalSnl::submitTdm(Ref session,Ref settings,
    const std::array<Pilot,7>& pilots,unsigned timeout)noexcept{
    LR_Filters values{};
    unsigned version{},option{};
    if(!onOwner()||!session||session!=primary_.session||settings!=session+0xc8)return 0;
    if(ticket_||!pendingHost(values,version,option))return 0;
    const Primary p=primary_;
    if(!valid(p.session)||!valid(p.embedded)||!valid(p.client))return false;
    for(unsigned i=0;i<7;++i){
        const auto id=pilots[i].descriptor;
        if(!valid(id)||id==p.session||id==p.embedded||id==p.client)return false;
        for(unsigned j=0;j<i;++j)if(id==pilots[j].descriptor)return false;
    }
    LR_Request req{p.session,p.embedded,p.client,version,8,timeout,&values};
    ticket_=lr_create(service_,&req);
    if(!ticket_)return false;
    submitted_=values;version_=version;setting_=option;
    pilots_=pilots;last_=LR_NONE;filters_=true;
    return ticket_;
}
bool LocalSnl::leave(LR_Ticket ticket)noexcept{
    if(!here()||ticket_!=ticket||leaving_)return false;
    if(!lr_close(service_,ticket_))return false;
    leaving_=true;
    return true;
}
bool LocalSnl::close()noexcept{
    if(!service_)return true;
    if(!onOwner())return false;
    // The ticket can already have been consumed by a terminal event.
    // lr_dispose owns only local queue storage, never an engine object.
    const bool clean=lr_dispose(service_)!=0;
    service_=nullptr;ticket_=0;primary_={};pilots_={};actual_={};
    match_=0;thread_=count_=version_=setting_=0;pending_={};
    reader_={};image_=manager_=sentinel_=0;submitted_={};
    filters_=sent_=offered_=published_=leaving_=false;
    return clean;
}
Update LocalSnl::fail()noexcept{
    if(onOwner()){last_=LR_FAULT;close();}
    return Update::failed;
}
bool LocalSnl::validatePair(LR_Pair p,const PrimaryView& v)const noexcept{
    if(!valid(p.client)||!valid(p.player)||p.client==p.player||p.client==primary_.session||
       p.player==primary_.session||v.clients>8||v.members>8)return false;
    if(std::count(v.clientList.begin(),v.clientList.begin()+v.clients,p.client)!=1)return false;
    unsigned found=0;
    for(unsigned i=0;i<v.members;++i){
        const auto& m=v.memberList[i];
        if(m.client==p.client||m.player==p.player){
            if(m.client!=p.client||m.player!=p.player)return false;
            ++found;
        }
    }
    return found==1;
}
bool LocalSnl::bound(const PrimaryView& v)const noexcept{
    if(!primary_.same(v.primary)||v.state!=9||v.platformPending||!v.localIdCached||
       v.host!=primary_.client||!valid(v.match)||(match_&&match_!=v.match)||
       v.matchSession!=primary_.session||v.matchClient!=primary_.client)return false;
    for(unsigned i=0;i<count_;++i)if(!validatePair(actual_[i],v))return false;
    return true;
}
__declspec(noinline) bool LocalSnl::consumedRequest(const PrimaryView& v,LR_Filters& filters)noexcept{
    if(!sentinel_||sent_||!filters_||v.state!=3||!canCreate(v)||!v.primary.same(primary_))return false;
    const auto ptr=reader_.object;
    const auto word=reader_.number;
    const auto s=primary_.session;
    const auto empty=[&]()noexcept{
        return ptr(s+0xc8)==image_+0x304f4d0 && ptr(s+0xd0)==sentinel_ &&
            ptr(s+0xd8)==0 && reader_.available(sentinel_,16) &&
            ptr(sentinel_)==sentinel_ && ptr(sentinel_+8)==sentinel_ &&
            word(s+0x1a0)==1 && word(s+0x1a4)==setting_ &&
            word(s+0x30)==8 && word(s+0x10)==version_ && word(manager_+0x54)==version_;
    };
    PrimaryView after{};
    return empty()&&lr_owns_primary(service_,s,primary_.embedded,primary_.client)&&
           lr_filters(service_,ticket_,&filters)&&!std::memcmp(&filters,&submitted_,sizeof(filters))&&
           readPrimary(reader_,image_,manager_,after)&&after.primary.same(primary_)&&
           after.state==3&&canCreate(after)&&empty();
}
Update LocalSnl::poll(LR_Ticket t,Notice& event)noexcept{
    event={};
    if(!here()||t!=ticket_)return Update::invalid;
    PrimaryView v{};
    // The manager may already have released the match and its native roster.
    // lr_close guarantees the next pump returns only a terminal event.
    if(!leaving_){
        if(!snapshot(v))return Update::failed;
        if(!sent_&&(v.state!=3||!canCreate(v)))return fail();
    }
    LR_Event e{};
    const int rc=lr_pump(service_,ticket_,&e);
    if(rc<0||(rc&&e.ticket!=ticket_))return fail();
    if(leaving_&&(!rc||(e.kind!=LR_CLOSED&&e.kind!=LR_CANCELLED&&
       e.kind!=LR_TIMED_OUT&&e.kind!=LR_FAULT)))return fail();
    if(rc){
        last_=e.kind;
        switch(e.kind){
        case LR_CREATED:{
            // The primary can already own its local client as host before
            // creation completes. An outstanding platform operation is never ours.
            if(sent_||e.seat||e.player!=primary_.embedded)return fail();
            LR_Filters filters{};
            if(!consumedRequest(v,filters))return fail();
            sentinel_=0;
            event.created={ticket_,primary_,version_,8,filters,filters_,setting_};
            sent_=true;
            return Update::created;
        }
        case LR_CLAIM:{
            if(!offered_||pending_.ticket||e.seat!=count_||!e.seat||e.seat>7||
               e.player!=pilots_[e.seat-1].descriptor||!bound(v)||
               v.members!=count_||v.clients!=count_)return fail();
            pending_={ticket_,primary_.session,e.seat,pilots_[e.seat-1]};
            event.join=pending_;
            return Update::join;
        }
        case LR_ROSTER_READY:{
            if(published_||count_!=8||pending_.ticket)return fail();
            published_=true;
            std::array<LR_Pair,8> rows{};
            return confirmed(v,rows)?Update::ready:fail();
        }
        case LR_CLOSED:case LR_CANCELLED:case LR_REJECTED:case LR_TIMED_OUT:case LR_FAULT:{
            event.terminal=e.kind;
            const bool normal=(e.kind==LR_CLOSED||e.kind==LR_CANCELLED);
            const bool clean=close();
            return normal&&clean?Update::ended:Update::failed;
        }
        default:return fail();
        }
    }
    if(!sent_)return Update::waiting;
    if(!offered_){
        // One-shot completion must be consumed by this very session.
        if((v.state!=3&&v.state!=9)||v.host!=primary_.client||
           v.clients!=1||v.clientList[0]!=primary_.client)return fail();
        // Do not submit any bot until the actual manager has created a match
        // and the host is present in both native collections.
        LR_Pair host{primary_.embedded,primary_.client};
        if(!bound(v)||!validatePair(host,v))return Update::waiting;
        if(v.clients!=1||v.members!=1)return fail();
        actual_[0]=host;match_=v.match;count_=1;
        for(unsigned i=1;i<=7;++i){
            if(!lr_offer(service_,ticket_,i,pilots_[i-1].descriptor))return fail();
        }
        offered_=true;
        return Update::hostReady;
    }
    if(published_){
        std::array<LR_Pair,8> rows{};
        return confirmed(v,rows)?Update::ready:fail();
    }
    if(!bound(v))return fail();
    return Update::waiting;
}
bool LocalSnl::accepted(const Admission& a,Ref client)noexcept{
    PrimaryView v{};
    if(!snapshot(v)||!offered_||published_||!a.ticket||a.ticket!=ticket_||a.ticket!=pending_.ticket||
       a.seat!=pending_.seat||a.seat!=count_||!count_||count_>=8||a.session!=primary_.session||
       a.pilot.descriptor!=pending_.pilot.descriptor||!bound(v)||
       v.clients!=count_+1||v.members!=count_+1)return false;
    LR_Pair actual{};
    for(unsigned i=0;i<v.members;++i)if(client==v.memberList[i].client)actual=v.memberList[i];
    if(!validatePair(actual,v))return false;
    for(unsigned i=0;i<count_;++i){
        auto p=actual_[i];
        if(p.player==actual.player||p.client==actual.client||p.client==actual.player||
           p.player==actual.client)return false;
    }
    if(!lr_answer(service_,ticket_,count_,a.pilot.descriptor,actual))return false;
    actual_[count_++]=actual;pending_={};
    return true;
}
bool LocalSnl::refuse(const Admission& a)noexcept{
    PrimaryView v{};
    if(!snapshot(v)||!a.ticket||a.ticket!=ticket_||a.ticket!=pending_.ticket||
       a.seat!=pending_.seat||a.session!=primary_.session||
       a.pilot.descriptor!=pending_.pilot.descriptor||!bound(v))return false;
    if(!lr_answer(service_,ticket_,a.seat,a.pilot.descriptor,{}))return false;
    pending_={};
    return true;
}
bool LocalSnl::channel(Channel key,unsigned& seat)const noexcept{
    if(key.room!=ticket_||!key.room||!published_||count_!=8)return false;
    for(unsigned i=0;i<8;++i){
        if(key.owner.client==actual_[i].client&&key.owner.player==actual_[i].player){
            seat=i;return true;
        }
    }
    return false;
}
bool LocalSnl::send(Channel from,Channel to,const void* data,unsigned bytes)noexcept{
    unsigned a=8,b=8;
    std::array<LR_Pair,8> current{};
    return here()&&channel(from,a)&&channel(to,b)&&a!=b&&roster(current)&&
           lr_send(service_,ticket_,a,b,data,bytes);
}
bool LocalSnl::receive(Channel to,Datagram& info,void* data,unsigned bytes)noexcept{
    info={};
    unsigned seat=8;
    LR_Header h{};
    std::array<LR_Pair,8> current{};
    if(!here()||!channel(to,seat)||!roster(current)||
       !lr_receive(service_,ticket_,seat,&h,data,bytes)||h.from>=8||h.from==seat)return false;
    info={{ticket_,current[h.from]},h.bytes,h.sequence};
    return true;
}
bool LocalSnl::transition(LR_Phase phase)noexcept{
    std::array<LR_Pair,8> seats{};
    return roster(seats)&&lr_transition(service_,ticket_,phase)!=0;
}
bool LocalSnl::roster(std::array<LR_Pair,8>& result)noexcept{
    result={};
    PrimaryView v{};
    return snapshot(v)&&confirmed(v,result);
}
bool LocalSnl::confirmed(const PrimaryView& v,std::array<LR_Pair,8>& result)const noexcept{
    result={};
    if(!here()||!published_||pending_.ticket||!bound(v)||v.clients!=8||v.members!=8||count_!=8)
        return false;
    LR_Pair local[8]{};
    if(!lr_roster(service_,ticket_,local))return false;
    for(unsigned i=0;i<8;++i){
        if(local[i].client!=actual_[i].client||
           local[i].player!=actual_[i].player)return false;
    }
    result=actual_;
    return true;
}
}
