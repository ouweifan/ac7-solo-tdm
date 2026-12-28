namespace local_snl {bool transfer(unsigned)noexcept;}
namespace bridge {

#include "list.inc"
using namespace offline_snapshot;

#include <cstddef>

static uintptr_t address(uintptr_t p){return object(p);}
static unsigned number(uintptr_t p){return value(p);}
#include "private-members.inc"
using private_members::Stock;
using Ptr=uintptr_t;
using Change=void(*)(Ptr,Ptr,Ptr,Ptr);
struct LocalRoom {
    Ptr manager{},session{},match{},client{},member{};
    DWORD owner{};
    bool entered{},released{};
} static room;
static Ptr startingInstance{};
static unsigned baseline=UINT32_MAX;
#include "borrowed.inc"
static unsigned history(Ptr gi){
    if(!available(gi,0x600))return UINT32_MAX;
    Ptr profile=object(gi+0x5f8);
    if(!available(profile,0x628))return UINT32_MAX;
    Ptr t=profile+1384+0xb0, data=object(t);
    unsigned n=value(t+8),cap=value(t+12),sum=0;
    if(n>12 || n>cap || cap>64 || (n && !available(data,n*56u)))return UINT32_MAX;
    for(unsigned i=0;i<n;i++){
        auto row=data+56*i;
        if(value(row)>12 || value(row+16)>100000)return UINT32_MAX;
        sum+=value(row+16);
    }
    return sum;
}
static unsigned sample(FILE* f,unsigned op){
    const Ptr a=object(base+0x3a5f378);
    if(!available(a,0x870) || object(a)!=base+0x263fbc8)return 1;
    const Ptr b=object(a+0x68),m=object(a+0x80),o=a+0x110;
    if(!available(b,0x16d0)||!available(m,0xb00))return 2;
    const unsigned kind=object(m)==base+0x266fae0?1:(object(m)==base+0x2645ea0 || m==pool.liveMode)?2:0;
    FILE* input=nullptr;
    Ptr gi=0;
    if(!_wfopen_s(&input,AC7_FILE(L"local-gi.tmp"),L"rb")){
        if(fscanf_s(input,"%llx",&gi)!=1)gi=0;
        fclose(input);
    }
    unsigned total=history(gi?gi:object(a+0x78));
    if(op==1){
        if(!gi || total==UINT32_MAX || startingInstance || !start(f,a,b,m))return 3;
        startingInstance=gi;baseline=total;
    }
    if(op==1){
        // MultiLobbyWidget queries the aircraft table via this same collector at focus.
        if(object(a+0x78)!=gi || !available(gi,0x600) || !available(object(gi+0x4c0),0xa0) ||
           !available(object(gi+0x5f8),0x5f8) || byteAt(base+0x55c500)!=0xc3 ||
           byteAt(base+0x55bee5)!=0x48 || byteAt(base+0x54e1f6)!=0xe8)return 8;
        const auto data=object(gi+0x4c0);
        const auto collector=reinterpret_cast<Ptr(*)()>(base+0x3cc610)();
        if(collector!=base+0x3a4b5c0 || !available(collector,0x328) ||
           !available(object(data+0x80),0x30)||!available(object(data+0x88),0x30)||
           !available(object(data+0x98),0x30)||value(collector+0x138)||byteAt(collector+0x20))return 9;
        if(!object(collector+0x28))reinterpret_cast<void(*)(Ptr,Ptr)>(base+0x55bed0)(collector,gi);
        if(object(collector+0x28)!=gi || !pool.managed())return 10;
        for(unsigned i=1;i<8;++i){
            const auto u=pool.members[i];
            if(!pool.managed()||!pool.ownsPilot(i,u)||object(u+0xa0)!=m||byteAt(u+0xd0)>2)return 11;
            if(byteAt(u+0xd0)!=2)reinterpret_cast<void(*)(Ptr,unsigned char)>(base+0x58a600)(u,2);
            if(!pool.managed()||!pool.ownsPilot(i,u)||byteAt(u+0xd0)!=2)return 12;
        }
        fprintf(f,"LOBBY_COLLECTOR\t1\n");fflush(f);
    }
    const auto p=object(a+0x3a0),list=object(a+0x380),self=object(b+0x38);
    const unsigned n=value(a+0x388);
    const bool mine=p && p==room.match && available(p,6872) && object(p)==base+0x26395b8;
    if(op==3 && (!mine || kind!=2 || !pool.bind(f,m,a,b)))return 6;
    if(op==0 && kind==1 && mine && !pool.verify(f,a,p,m))return 7;
    if(kind==2 && mine)fprintf(f,"ROOM_FAULTS\t%u\t%u\t%u\n",
        pool.activationFaults(p),unsigned(byteAt(pool.session()+0x1a8)!=0),
        unsigned(value(pool.session()+0x1ac)==4));
    if(kind==2 && mine)fprintf(f,"MATCH_STABLE\t%u\t%u\t%u\n",
          unsigned(pool.matchActivated(p)),unsigned(pool.descriptor==object(p+0x3b0)),unsigned(pool.descriptorTail==object(p+0x3b8)));
    if(kind==2 && mine)fprintf(f,"GAME_GATE\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
          unsigned(object(p+0x18)==pool.session()),unsigned(object(p+0x20)==pool.at(0)),unsigned(object(p+0x3b0)!=0),
          unsigned(object(m+0xab0)!=0),unsigned(object(m+0xaa8)!=0),
          unsigned(object(p+0x400)!=UINTPTR_MAX),unsigned(object(p+0x408)!=UINTPTR_MAX),unsigned(value(p+0x14)));
    if(kind==2 && mine)fprintf(f,"TIMES\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        unsigned(object(p+0x400)!=UINTPTR_MAX),unsigned(object(p+0x408)!=UINTPTR_MAX),
        unsigned(object(m+0xab0)!=UINTPTR_MAX),unsigned(object(m+0xaa8)!=UINTPTR_MAX),value(p+0x14),
        unsigned(object(m+0xac0)!=UINTPTR_MAX),byteAt(p+0x41a));
    if(kind==2)fprintf(f,"WORLD\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        unsigned(pool.liveMode==m),unsigned(object(m+0xa98)==pool.session()),
        byteAt(m+0x17c4),value(m+0x408),value(m+0x40c),value(m+0x1708),value(m+0xf48),
        byteAt(m+0xac8),byteAt(a+0x1e0),byteAt(a+0x863),byteAt(a+0x6cb),value(m+0x460));
    if(mine && pool.seats.round){
        auto players=reinterpret_cast<unsigned char*>(p);
        // Seat values are immutable while bound to the local session.
        fprintf(f,"PLAYED_SEATS\t%u\t%u\n",byteAt(p+0x3f6),unsigned(players[0x418]));
        pool.verify(f,a,p,m);
    }
    fprintf(f,"STATE\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
      kind,unsigned(mine),n,unsigned(n && available(list,8) && object(list)==pool.members[0]),
      unsigned(mine && object(p+0x3a0)==m),unsigned(object(o+0xa0)==m),
      value(b+0x20),value(b+0x34),unsigned(object(b+0x40)!=0),byteAt(a+0x1e0),
      unsigned(object(a+0x868)!=UINTPTR_MAX),unsigned(available(self,16)&&object(self+8)!=UINTPTR_MAX),
      unsigned(mine && object(p+0x18)!=0),unsigned(value(b+0x1580)!=0),total,
      unsigned(kind==2 && object(m+0xa90)==a),unsigned(kind==2 && object(m+0xa98)==b));
    fflush(f);
    if(op==2 && !finish(f))return 4;
    fprintf(f,"SAMPLE\t%u\t%u\t%u\t%u\n",op,kind,unsigned(primary(a,b)),unsigned(room.released));
    return 0;
}
static int run(unsigned op){
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"room.tsv"),L"ab"))return 0;
    __try{unsigned code=sample(f,op);if(code)fprintf(f,"INVALID\t%u\n",code);}
    __except((fprintf(f,"FAULT\t%X\t%llX\n",GetExceptionCode(),reinterpret_cast<Ptr>(GetExceptionInformation()->ExceptionRecord->ExceptionAddress)-base),EXCEPTION_EXECUTE_HANDLER)){fprintf(f,"INVALID\t5\n");}
    if(op==1 && localSession.state()!=offline_session::Stage::ready)shutdown(f);
    fclose(f);
    return 0;
}
static inline bool connect(FILE* f,Ptr m,Ptr a,Ptr b){
    if(!owns(a) || !primary(a,b) || !pool.bind(f,m,a,b)){
        shutdown(f);return false;
    }
    MatchRoom view{};
    const bool valid=view.load(a,room.match) && view.localKey==1 && view.self==temporary.host &&
        view.session==temporary.room && view.session==object(m+0xa98);
    view.record(f,"travel",valid);
    if(!valid)pool.unbind(f,b);
    return valid;
}
}
extern "C" __declspec(dllexport) int afterMenu(lua_State*){return bridge::afterMenu();}
extern "C" __declspec(dllexport) int commitTravel(lua_State*){
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"room.tsv"),L"ab"))return 0;
    const bool ok=bridge::pool.preTravelOnly&&bridge::localSession.state()==offline_session::Stage::ready&&
        bridge::owns(bridge::room.manager)&&bridge::pool.matchActivated(bridge::room.match)&&
        local_snl::transfer(bridge::byteAt(bridge::room.match+0x418));
    if(ok)bridge::pool.preTravelOnly=false;
    fprintf(f,"TRAVEL_CONFIRMED\t%u\n",unsigned(ok));
    fclose(f);
    return 0;
}
extern "C" __declspec(dllexport) int prepareRoom(lua_State*){return bridge::run(1);}
extern "C" __declspec(dllexport) int releaseRoom(lua_State*){return bridge::run(2);}
extern "C" __declspec(dllexport) int observeRoom(lua_State*){return bridge::run(0);}

// Snapshot the menu phase on the game thread. No Steam or match calls.
extern "C" __declspec(dllexport) int lobbyRead(lua_State*){
    using namespace bridge;
    FILE *f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"lobby.tmp"),L"wb"))return 0;
    const auto a=room.manager,p=room.match;
    if(pool.managed()&&available(p,6872)&&object(p)==base+0x26395b8){
        const auto m=object(a+0x80);
        if(available(m,0x1000)&&object(m)==base+0x266fae0&&object(m+0xa90)==a){
            fprintf(f,"%u %u %u %u %u %u %u %u",byteAt(a+0x1e0),byteAt(a+0x310),byteAt(m+0xffc),
                byteAt(p+0x418),byteAt(p+0x3f6),byteAt(p+0x3f7),byteAt(p+0x3f8),byteAt(p+0x41a));
            const auto profile=object(startingInstance+0x5f8);
            fprintf(f," %d %d %u %u %d %u %u",int(value(a+0x248)),int(value(a+0x24c)),value(a+0x254),byteAt(a+0x280),
                available(profile,0x628)?int(byteAt(profile+0x5c8)):-1,byteAt(p+0x3f1),byteAt(p+0x3f2));
            fprintf(f," %u %u",byteAt(p+0x3f3),byteAt(p+0x3f4));
            fprintf(f," COST=%u",local_rules::budget(reinterpret_cast<const unsigned char*>(p)));
            for(unsigned i=0;i<8;i++){
                const auto u=pool.members[i];
                if(pool.ownsPilot(i,u))fprintf(f," %u:%u",byteAt(u+0xd0),byteAt(u+0x200));
            }
        }
    }
    fclose(f);return 0;
}

extern "C" __declspec(dllexport) int localSets(lua_State*){
    using namespace bridge;
    if(!pool.managed()||!available(startingInstance,0x600)||object(room.manager+0x78)!=startingInstance)return 0;
    const auto profile=object(startingInstance+0x5f8);
    if(!available(profile,0x628))return 0;
    const auto arr=profile+1448,rows=object(arr);
    const auto count=value(arr+8),cap=value(arr+12);
    if(!count||count>15||cap<count||cap>128||!available(rows,48*count))return 0;
    FILE *f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"sets.tmp"),L"wb"))return 0;
    for(unsigned i=0;i<count;i++){
        const auto r=rows+i*48,parts=object(r+24);
        const auto n=value(r+32);
        if(n>8||n>value(r+36)||value(r+36)>128||(n&&!available(parts,4*n)))continue;
        fprintf(f,"%u %d %d %d %d %d",i,int(value(r+4)),int(value(r+8)),int(value(r+12)),int(value(r+16)),int(value(r+20)));
        for(unsigned j=0;j<n;j++)fprintf(f," %u",value(parts+4*j));
        fputc('\n',f);
    }
    fclose(f);return 0;
}

extern "C" __declspec(dllexport) int readyBots(lua_State*){
    using namespace bridge;
    const auto a=room.manager;
    if(!pool.managed()||byteAt(a+0x310)!=3||byteAt(a+0x1e0)!=2)return 0;
    for(unsigned i=1;i<8;++i){
        const auto u=pool.members[i];
        if(!pool.managed()||!pool.ownsPilot(i,u)||object(u+0xa0)!=object(a+0x80))return 0;
        if(byteAt(u+0xd0)==2)reinterpret_cast<void(*)(Ptr,unsigned char)>(base+0x58a600)(u,3);
    }
    return 0;
}
extern "C" __declspec(dllexport) int botLoading(lua_State*){
    using namespace bridge;
    if(!pool.managed())return 0;
    const auto a=room.manager,m=object(a+0x80);
    if(!available(m,0xab0)||object(m)!=base+0x2645ea0||object(m+0xa90)!=a||
       object(m+0xa98)!=room.session||!(byteAt(a+0x1e0)>=4&&byteAt(a+0x1e0)<=6))return 0;
    for(unsigned phase=4;phase<=5;phase++){
        for(unsigned i=1;i<8;++i){
            const auto u=pool.members[i];
            if(!pool.managed()||!pool.ownsPilot(i,u)||object(u+0xa0)!=m)return 0;
            if(byteAt(u+0xd0)==phase-1)
                reinterpret_cast<void(*)(Ptr,unsigned char)>(base+0x58a600)(u,static_cast<unsigned char>(phase));
        }
    }
    FILE *f=nullptr;
    if(!_wfopen_s(&f,AC7_FILE(L"room.tsv"),L"ab")){
        fprintf(f,"LOAD_PHASE\t%u\t%u\t%u\n",byteAt(a+0x1e0),byteAt(pool.members[1]+0xd0),byteAt(pool.members[7]+0xd0));fclose(f);
    }
    return 0;
}
extern "C" __declspec(dllexport) int readKit(lua_State*){
    using namespace bridge;
    if(GetCurrentThreadId()!=room.owner||!startingInstance||!available(startingInstance,0x600)
       ||!available(room.manager,0x870)||object(base+0x3a5f378)!=room.manager||
       object(room.manager+0x78)!=startingInstance||room.released)return 0;
    const auto gi=startingInstance;
    FILE *f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"kit.tmp"),L"wb"))return 0;
    for(unsigned off=0x4dc;off<0x4f4;off+=4)fprintf(f,"%d ",int(value(gi+off)));
    const auto n=value(gi+0x514);
    fprintf(f,"%u",n);
    if(n<=8)for(unsigned i=0;i<n;i++)fprintf(f," %u",value(gi+0x4f4+4*i));
    fprintf(f," | %u %u %u",byteAt(room.manager+0x1e0),byteAt(room.manager+0x310),value(room.manager+0x388));
    fclose(f);return 0;
}
