#pragma once
#include "transport/session.hpp"
#include <array>
#include <cstdint>
#include <string_view>
#include <algorithm>

// Local domain operations corresponding to the observed 25 slots.
// No native ABI or binary layout is assumed. IDs only live for a match.
namespace transport_session {
class Backend {
public:
    enum class State { empty, idle, pendingCreate, pendingJoin, active, closed };
    struct Key {
        Ref room{};
        unsigned epoch{};
        bool same(Key k)const{return room && epoch && room==k.room && epoch==k.epoch;}
    };
    struct Id { Key key{}; unsigned seat{}; };
    struct Peer { Owner owner{}; Id identity{}; };
    struct Attribute { std::string_view key,value; };
    struct Privacy { Key key; unsigned visibility; };
    using Notify=void(*)(void*,Privacy);
private:
    struct Property {
        std::array<char,64> key{},value{};
    };
    State state_{};
    Key key_{};
    Ref self_{};
    // Claims initially reference loadouts only. Before a client can be
    // published, resolve the claim to its manager-owned player object.
    std::array<Ref,8> registered_{},clients_{};
    unsigned accepted_{},allocated_{};
    bool pendingPlayer_{};
    std::array<Peer,8> peers_{};
    unsigned members_{},visibility_{},pending_{3},begin_{},end_{};
    std::array<Property,16> metadata_{};
    std::array<unsigned char,4096> work_{};
    bool locked_{},dispatch_{};
    Notify notify_{};
    void* arg_{};
    bool active()const{return state_==State::active;}
    bool accept(Key k)const{return k.same(key_)&&active();}
    static bool assign(std::array<char,64>& out,std::string_view v){
        if(v.size()>=out.size()||v.find('\0')!=std::string_view::npos)return false;
        out.fill(0);
        std::copy(v.begin(),v.end(),out.begin());
        return true;
    }
    void setVisibility(unsigned value){
        if(value==visibility_)return;
        visibility_=value;
        if(notify_){
            dispatch_=true;
            notify_(arg_,{key_,value});
            dispatch_=false;
        }
    }
public:
    Backend()=default;
    Backend(const Backend&)=delete;
    Backend& operator=(const Backend&)=delete;
    State state()const{return state_;}
    unsigned count()const{return members_;}
    bool ready()const{return active()&&locked_&&members_==8&&peers_[0].owner.client==self_;}
    // 0, 1. Only release owned storage. Borrowed owners never outlive the room.
    bool shutdown(){
        if(dispatch_)return false;
        if(state_!=State::empty&&state_!=State::closed&&!leave())return false;
        work_.fill(0);notify_=nullptr;arg_=nullptr;state_=State::closed;return true;
    }
    bool initialize(Notify fn=nullptr,void* arg=nullptr){
        if(state_!=State::empty)return false;
        work_.fill(0);notify_=fn;arg_=arg;state_=State::idle;return true;
    }
    // 2,13,18 are the same return-only body in this build.
    void noEvent()const noexcept{}
    // 3. Deliver a queued room transition on the owner's update, never reentrantly.
    bool update(){
        if(dispatch_)return false;
        if(state_==State::pendingCreate||state_==State::pendingJoin)state_=State::active;
        if(!active())return false;
        if(pending_<3){const auto v=pending_;pending_=3;setVisibility(v);}
        return true;
    }
    // 4-6. Only one local room is discoverable. A stale descriptor cannot create it.
    bool create(Key k){
        if(state_!=State::idle||!k.room||!k.epoch)return false;
        key_=k;state_=State::pendingCreate;return true;
    }
    bool join(Key k,Key published){
        if(state_!=State::idle||!k.same(published))return false;
        key_=k;state_=State::pendingJoin;return true;
    }
    bool join(const Id& record,Key published){
        return record.seat<8&&join(record.key,published);
    }
    // 7. Cancel pending work as well as active membership.
    bool leave(){
        if(dispatch_||state_==State::empty||state_==State::closed)return false;
        registered_={};clients_={};accepted_=allocated_=0;pendingPlayer_=false;
        peers_={};metadata_={};key_={};self_=0;members_=visibility_=begin_=end_=0;
        pending_=3;locked_=false;state_=State::idle;return true;
    }
    // 8-12,14. An identity consists of room, generation and local seat.
    bool contains(Id id)const{
        return accept(id.key)&&id.seat<members_&&peers_[id.seat].owner.client!=0;
    }
    unsigned clientSeat(Ref c)const noexcept {
        if(c && active())for(unsigned i=0;i<members_;++i)if(peers_[i].owner.client==c)return i;
        return 8;
    }
    Key room()const{return key_;}
    bool identify(Peer& p,Id id)const{
        if(!accept(id.key)||id.seat>=8||!p.owner.member||!p.owner.client)return false;
        p.identity=id;return true;
    }
    const Id& identity(const Peer& p)const{return p.identity;}
    Id& identity(Peer& p)const{return p.identity;}
    bool identifyLocal(Peer& p,unsigned seat)const{return identify(p,Id{key_,seat});}
    bool requestPlayer(unsigned i){
        if(dispatch_||!active()||!self_||pendingPlayer_||locked_||members_||
           i!=accepted_||i>=8||(i && !registered_[0]))return false;
        pendingPlayer_=true;
        return true;
    }
    bool registered(unsigned i,Ref p){
        if(!active()||!pendingPlayer_||i!=accepted_||i>=8||!p||p==self_||p==key_.room)return false;
        for(unsigned j=0;j<i;++j)if(registered_[j]==p)return false;
        registered_[accepted_++]=p;pendingPlayer_=false;
        return true;
    }
    bool canAllocate(unsigned i,Ref p)const{
        return i>0&&i<8&&i==allocated_&&active()&&!locked_&&!dispatch_&&
            accepted_==8&&!pendingPlayer_&&!members_&&p&&registered_[i]==p;
    }
    bool resolve(unsigned i,Ref claim,Ref nativePlayer){
        if(!canAllocate(i,claim)||!nativePlayer||nativePlayer==key_.room||
           nativePlayer==self_)return false;
        for(unsigned n=0;n<8;++n)
            if(nativePlayer==registered_[n]||nativePlayer==clients_[n])return false;
        registered_[i]=nativePlayer;
        return true;
    }
    bool allocated(unsigned i,Ref p,Ref client){
        if(!canAllocate(i,p)||!client||client==key_.room)return false;
        for(unsigned j=0;j<8;++j)if(clients_[j]==client||registered_[j]==client)return false;
        clients_[allocated_++]=client;return true;
    }
    bool add(unsigned i,Owner o){
        if(dispatch_||!active()||locked_||i>=8||i!=members_||o.client==o.member||
           accepted_!=8||allocated_!=8||clients_[i]!=o.client||registered_[i]!=o.registered()||
           !self_||((i==0)!=(o.client==self_))||o.member==self_)return false;
        for(unsigned n=0;n<i;n++){
            const auto p=peers_[n].owner;
            if(o.client==p.client||o.member==p.member||o.client==p.member||o.member==p.client)return false;
        }
        Peer p{o,{}};
        if(!identifyLocal(p,i))return false;
        peers_[members_++]=p;return true;
    }
    bool remove(unsigned i,Owner o){
        if(dispatch_||!members_||i!=members_-1)return false;
        const auto& p=peers_[i].owner;
        if(!p.same(o))return false;
        peers_[--members_]={};return true;
    }
    // 15. Start host maintenance. Never publishes a platform host.
    bool host(Ref client,std::uint32_t now){
        if(dispatch_||!active()||!client||client==key_.room||self_)return false;
        self_=client;clients_[0]=client;allocated_=1;begin_=end_=now;return true;
    }
    // 16,17. The native getter returns a pointer to a zero-valued constant.
    static constexpr std::string_view defaultValue(){return {};}
    Privacy privacy()const{return {key_,visibility_};}
    // 19. Copy all attributes or roll back the entire batch.
    bool merge(const Attribute* batch,unsigned size){
        if(dispatch_||!active()||!batch||!size||size>metadata_.size())return false;
        auto next=metadata_;
        for(unsigned i=0;i<size;i++){
            const auto a=batch[i];
            if(a.key.empty())return false;
            auto found=std::find_if(next.begin(),next.end(),[&](const Property& p){
                return !p.key[0]||std::string_view(p.key.data())==a.key;
            });
            if(found==next.end()||!assign(found->key,a.key)||!assign(found->value,a.value))return false;
        }
        metadata_=next;return true;
    }
    std::string_view get(std::string_view name)const{
        for(auto& e:metadata_)if(e.key[0]&&name==e.key.data())return e.value.data();
        return defaultValue();
    }
    // 20. No network or invitation overlay in the local implementation.
    bool invite()const{return false;}
    // 21,22,23,24. No synthetic network messages. Check room and generation.
    bool queueVisibility(unsigned v){
        if(dispatch_||!active()||v>2)return false;
        pending_=v;return true;
    }
    bool window(unsigned kind,std::uint32_t now)const{
        return !kind||(now>=end_+3000u&&now<begin_+3000u);
    }
    bool touch(std::uint32_t now){
        if(!self_||!active()||dispatch_)return false;
        begin_=now;return true;
    }
    bool receive(Privacy p){
        if(dispatch_||!accept(p.key)||p.visibility>2)return false;
        pending_=3;setVisibility(p.visibility);return true;
    }
    bool sameRoom(Key other)const{return accept(other);}
    bool lockRoster(){
        if(dispatch_||locked_||members_!=8||!active())return false;
        locked_=true;return ready();
    }
};
}
