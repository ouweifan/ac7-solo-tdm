// Read the stock manager's pending offline host request. No calls into the
// game's factory, dispatcher or platform and no mutation of the source list.
// The owner must choose this backend before any platform request can run.
#include "primary-view.hpp"
#include <cstring>
#include <string_view>
#include <limits>
#include <charconv>

namespace bot_tdm {
namespace {
constexpr Ref strings=0x3054520,integers=0x304f4a0,filtersType=0x304f4d0;
bool span(const Reader& r,Ref a,std::size_t n)noexcept{
    return a>=65536&&n&&a<=std::numeric_limits<Ref>::max()-n&&r.available(a,n);
}
// Both the key and string value use the build's 16-byte inline string storage.
// The bytes in the snapshot are never used as game-owned pointers.
bool readText(const Reader& r,Ref a,char(&out)[64])noexcept{
    if(!span(r,a,32))return false;
    const Ref n=r.object(a+16),limit=r.object(a+24);
    if(!n||n>=sizeof(out)||limit<n||limit<15)return false;
    const Ref buf=limit<16?a:r.object(a);
    if(!span(r,buf,n+1))return false;
    std::memcpy(out,reinterpret_cast<const void*>(buf),n+1);
    return !out[n]&&!std::memchr(out,0,n);
}
bool readFields(const Reader& r,Ref image,Ref s,LR_Filters& out)noexcept{
    const auto ptr=r.object;
    if(ptr(s+0xc8)!=image+filtersType||ptr(s+0xd8)!=8)return false;
    const Ref head=ptr(s+0xd0);
    if(!span(r,head,16))return false;
    Ref prev=head,cur=ptr(head);
    unsigned mask=0;
    for(unsigned i=0;i<8;++i){
        if(cur==head||!span(r,cur,24)||ptr(cur+8)!=prev)return false;
        const Ref item=ptr(cur+16);
        if(!span(r,item,64))return false;
        char key[64]{};
        if(!readText(r,item+16,key))return false;
        const std::string_view k(key);
        unsigned bit{};
        if(k=="gamemap"||k=="gamemode"){
            if(ptr(item)!=image+strings||!span(r,item,88))return false;
            const bool map=k=="gamemap";
            bit=map?1u:2u;
            if(!readText(r,item+56,map?out.gamemap:out.gamemode))return false;
        }else if(k=="sessionkind"){
            if(ptr(item)!=image+integers||r.number(item+56)!=r.number(s+0x10))return false;
            bit=128;
        }else if(k.size()==5&&k.substr(0,4)=="user"&&k[4]>='1'&&k[4]<='5'){
            if(ptr(item)!=image+integers)return false;
            const unsigned idx=static_cast<unsigned>(k[4]-'1');
            bit=4u<<idx;
            const auto raw=r.number(item+56);
            static_assert(sizeof(raw)==sizeof(out.user[0]));
            std::memcpy(&out.user[idx],&raw,sizeof raw);
        }else return false;
        if(mask&bit)return false;
        mask|=bit;
        prev=cur;cur=ptr(cur);
    }
    if(mask!=255||cur!=head||ptr(head+8)!=prev||ptr(s+0xd0)!=head||ptr(s+0xd8)!=8)return false;
    // Only the fixed 8-player selection, never a flexible or search lobby.
    if(out.user[2]!=8)return false;
    const std::string_view mode(out.gamemode);
    if(mode!="TeamDeathMatch"&&mode!="EMissionRule::TeamDeathMatch")return false;
    const std::string_view map(out.gamemap);
    unsigned value{};
    const auto end=map.data()+map.size();
    auto result=std::from_chars(map.data(),end,value);
    return result.ec==std::errc()&&result.ptr==end&&value<=6;
}
}

bool LocalSnl::pendingHost(LR_Filters& out,unsigned& kind,unsigned& setting)noexcept{
    out={};kind=setting=0;
    if(!onOwner()||leaving_||!primary_.session||!reader_.standaloneBots())return false;
    const Ref s=primary_.session;
    const auto word=reader_.number;
    auto stable=[&]()noexcept{
        PrimaryView v{};
        return readPrimary(reader_,image_,manager_,v)&&v.primary.same(primary_)&&
            lr_owns_primary(service_,s,primary_.embedded,primary_.client)&&
            v.state==3&&!v.platformPending&&!v.menuBusy&&!v.match&&!v.members&&
            v.clients==1&&v.host==primary_.client&&v.clientList[0]==v.host&&
            word(s+0x1a0)==1&&word(s+0x30)==8&&word(s+0x10)==word(manager_+0x54);
    };
    if(!stable())return false;
    const auto version=word(s+0x10),option=word(s+0x1a4);
    const auto head=reader_.object(s+0xd0);
    if(!span(reader_,head,16))return false;
    const auto firstNode=reader_.object(head);
    if(!firstNode||ticket_)return false;
    if(option>1)return false;
    LR_Filters first{},second{};
    if(!readFields(reader_,image_,s,first)||!stable()||
       !readFields(reader_,image_,s,second)||!stable()||
       version!=word(s+0x10)||option!=word(s+0x1a4)||
       std::memcmp(&first,&second,sizeof(first)))return false;
    if(reader_.object(s+0xd0)!=head||reader_.object(head)!=firstNode)return false;
    // Retain only the container sentinel, which the caller reuses. The
    // element pointers are invalid as soon as this submit returns.
    sentinel_=head;
    out=first;kind=version;setting=option;
    return true;
}
}
