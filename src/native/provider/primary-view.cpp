#include "primary-view.hpp"

namespace bot_tdm {
bool readPrimary(const Reader& r,Ref image,Ref m,PrimaryView& out)noexcept{
    out={};
    const auto can=r.available;
    const auto ptr=r.object;
    const auto word=r.number;
    if(!r.standaloneBots||!r.standaloneBots()||!can||!ptr||!word||!image||!m||
       !can(image+0x3a5f378,sizeof(Ref))||ptr(image+0x3a5f378)!=m||
       !can(m,0x870)||ptr(m)!=image+0x263fbc8)return false;
    const Ref s=ptr(m+0x68), embedded=m+0x110;
    const auto expected=[&](Ref t)noexcept {
        return r.primaryMethods?r.primaryMethods(s,t):t==image+0x3051e78;
    };
    if(!s||!can(s,0x16c8)||!expected(ptr(s))||ptr(s+0x9b0)!=image+0x30507e0||
       (word(s+0x9b8)&255u)||ptr(s+0xa08)||ptr(s+0xa48))return false;
    // The stock update checks teardown before reading the session state.
    // A cancelled create can still have state 2, a host and unchanged filters.
    // These are two byte flags. Adjacent fields must not affect the test.
    const auto retiring=[&]() noexcept {
        return ((word(s+0x1a8)|word(s+0x1578))&0xffu)!=0;
    };
    if(retiring())return false;
    const auto self=ptr(s+0x38);
    if(!self||!can(self,0x48)||ptr(self)!=image+0x30506f0||ptr(self+0x40)!=s||
       ptr(embedded)!=image+0x263b240||ptr(embedded+0x18)!=s||ptr(embedded+0x20)!=self)return false;
    PrimaryView v{};
    v.primary={s,embedded,self};
    v.state=word(s+0x20);
    v.menuBusy=(word(m+0x1e0)&255u)!=0;
    // A consumed call can leave the platform lobby field populated. Reject
    // even an unrecognised nonzero value, never export it or use it as a key.
    const auto platformWork=[&]() noexcept {
        return word(s+0x1580)!=0||ptr(s+0x16c0)!=0||ptr(s+0x15b8)!=0;
    };
    v.platformPending=platformWork();
    if(v.platformPending)return false;
    const auto selfId=ptr(self+8),cached=ptr(m+0x868);
    v.localIdCached=selfId!=UINTPTR_MAX&&cached==selfId;
    v.host=ptr(s+0x40);
    v.match=ptr(m+0x3a0);
    if(v.match){
        if(!can(v.match,0x28)||ptr(v.match)!=image+0x26395b8)return false;
        v.matchSession=ptr(v.match+0x18);
        v.matchClient=ptr(v.match+0x20);
    }
    v.clients=word(s+0x34);
    const Ref clients=ptr(s+0x28);
    const auto n=word(m+0x388);
    const Ref members=ptr(m+0x380);
    if(v.clients>8||n>8||(v.clients&&(!clients||!can(clients,8*v.clients)))||
       (n&&(!members||!can(members,8*n))))return false;
    std::array<Ref,8> ids{};
    for(unsigned i=0;i<v.clients;++i){
        const Ref c=ptr(clients+8*i);
        if(!c||!can(c,0x48)||ptr(c)!=image+0x30506f0||ptr(c+0x40)!=s)return false;
        ids[i]=ptr(c+8);
        if(ids[i]==UINTPTR_MAX)return false;
        for(unsigned k=0;k<i;++k)
            if(v.clientList[k]==c||ids[k]==ids[i])return false;
        v.clientList[i]=c;
    }
    // Only count objects in the manager's actual roster. A pointer from the
    // embedded player to the session is not evidence of roster registration.
    for(unsigned i=0;i<n;++i){
        const Ref member=ptr(members+8*i);
        if(!member||!can(member,0x28)||ptr(member)!=image+0x263b240||ptr(member+0x18)!=s)return false;
        const Ref c=ptr(member+0x20);
        bool found=false;
        for(unsigned k=0;k<v.clients;++k)if(v.clientList[k]==c)found=true;
        if(!found)return false;
        for(unsigned k=0;k<i;++k)if(v.memberList[k].client==c||v.memberList[k].player==member)return false;
        v.memberList[v.members++]={member,c};
    }
    if(word(s+0x20)!=v.state||ptr(m+0x68)!=s||ptr(m+0x3a0)!=v.match||word(s+0x34)!=v.clients||
       word(m+0x388)!=n||ptr(m+0x380)!=members||ptr(s+0x28)!=clients)return false;
    // Recheck ownership and pending work across the scan. A list can change
    // in place without either its count or its backing pointer changing.
    if(!r.standaloneBots()||ptr(image+0x3a5f378)!=m||ptr(s+0x38)!=self||ptr(s+0x40)!=v.host||
       ptr(embedded+0x18)!=s||ptr(embedded+0x20)!=self||ptr(self+0x40)!=s||
       ptr(self+8)!=selfId||ptr(m+0x868)!=cached||((word(m+0x1e0)&255u)!=0)!=v.menuBusy||
       !expected(ptr(s))||retiring()||platformWork()||
       (word(s+0x9b8)&255u)||ptr(s+0xa08)||ptr(s+0xa48))return false;
    if(v.match&&(ptr(v.match+0x18)!=v.matchSession||ptr(v.match+0x20)!=v.matchClient))return false;
    for(unsigned i=0;i<v.clients;++i)
        if(ptr(clients+8*i)!=v.clientList[i]||ptr(v.clientList[i]+0x40)!=s||
           ptr(v.clientList[i]+8)!=ids[i])return false;
    for(unsigned i=0;i<n;++i){
        const auto p=v.memberList[i];
        if(ptr(members+8*i)!=p.player||ptr(p.player+0x18)!=s||ptr(p.player+0x20)!=p.client)return false;
    }
    out=v;
    return true;
}
}
