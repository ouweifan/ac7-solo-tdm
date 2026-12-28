// The only session is the one retained by the game manager. No destructor,
// registration removal or client ownership transfer occurs in this view.
static bool primary(Ptr a,Ptr b){
    return local_snl::bound(a,b)&&available(a,0x870)&&object(base+0x3a5f378)==a&&
       object(a)==base+0x263fbc8&&object(a+0x68)==b&&available(b,0x16c8)&&
       object(b+0x40)==object(b+0x38)&&object(b+0x38)==object(a+0x130)&&
       object(a+0x128)==b&&object(a+0x868)==object(object(b+0x38)+8)&&
       !value(b+0x1580)&&!object(b+0x15b8)&&!object(b+0x16c0)&&!byteAt(b+0x1a8);
}
struct Pool {
    Ptr members[8]{},localClients[8]{},liveMode{},descriptor{},descriptorTail{};
    unsigned made{};
    bool preTravelOnly{};
    offline_seats::Binding seats{};
    Ptr session()const{return room.session;}
    Ptr at(unsigned i)const{return i<made?localClients[i]:0;}
    bool managed()const{
        return made==8&&primary(room.manager,session())&&room.owner==GetCurrentThreadId()&&
            object(room.manager+0x3a0)==room.match&&object(session()+0x40)==at(0);
    }
    bool ownsPilot(unsigned i,Ptr p)const{
        return i<made&&p==members[i]&&available(p,624)&&object(p)==base+0x263b240&&
           object(p+0x18)==session()&&object(p+0x20)==at(i)&&available(at(i),608)&&
           object(at(i)+0x40)==session()&&object(at(i)+8)==i&&value(p+0x14)==3;
    }
    static bool indexed(Ptr c,Ptr p){
        if(!available(c,608)||!available(p,0x80)||object(p+0x20)!=c||object(p+8)==UINTPTR_MAX)return false;
        const auto head=object(c+0x168),count=object(c+0x170);
        if(!available(head,32)||!count||count>1024)return false;
        auto node=object(head+8);
        for(Ptr visit=0;node!=head&&visit<count;visit++){
            if(!available(node,48)||byteAt(node+0x19))return false;
            auto id=object(node+0x20);
            if(id==object(p+8))return object(node+0x28)==p;
            node=object(node+(id<object(p+8)?16:0));
        }
        return false;
    }
    unsigned activationFaults(Ptr p)const{
        if(!managed()||room.match!=p||!available(p,6872))return 1;
        if(object(p+0x18)!=session()||object(p+0x20)!=at(0)||value(p+0x14)!=3)return 2;
        if(!indexed(at(0),p))return 4;
        if(!seats.valid(reinterpret_cast<const unsigned char*>(p),seats.round,session(),at(0)))return 8;
        for(unsigned i=0;i<8;i++)if(!ownsPilot(i,members[i])||!indexed(at(i),members[i]))return 16u<<i;
        return 0;
    }
    bool matchActivated(Ptr p)const{return !activationFaults(p);}
    bool verify(FILE* f,Ptr a,Ptr p,Ptr m)const{
        if(!matchActivated(p)||a!=room.manager||!available(m,0xb00))return false;
        unsigned ok=0,bound=0,side=0;
        for(unsigned i=0;i<8;i++){
            if(reinterpret_cast<Ptr(*)(Ptr,Ptr)>(base+0x58dec0)(a,i)==members[i])++ok;
            if(object(members[i]+0xa0)==m)++bound;
            if(reinterpret_cast<unsigned char(*)(Ptr,Ptr)>(base+0x564ed0)(p,i)==(i&1))++side;
        }
        fprintf(f,"LOOKUP\t%u\t%u\t%u\t1\n",ok,bound,side);
        return ok==8&&bound==8&&side==8;
    }
    bool bind(FILE* f,Ptr m,Ptr a,Ptr b){
        if(liveMode||b!=session()||object(m+0xa98)!=b||object(m+0xa90)!=a||
           object(m)!=base+0x2645ea0||!verify(f,a,room.match,m))return false;
        if(!localSession.travel(GetCurrentThreadId(),b,room.match,at(0),m,roundNumber,f))return false;
        liveMode=m;
        fprintf(f,"ENTER_PRIMARY\t1\t8\n");return true;
    }
    bool unbind(FILE*,Ptr b){
        if(b!=session())return false;
        liveMode=0;return true;
    }
};
static Pool pool;
#include "match-room.inc"
static bool owns(Ptr a){
    return room.entered&&!room.released&&a==room.manager&&pool.managed()&&
        available(object(a+0x380),64)&&object(object(a+0x380))==a+0x110&&room.member==a+0x110;
}
// Primary host starts in the real lobby (2). A local Bot may still be
// uninitialised (0). A native readiness notification can reach 6 first.
static bool staging(unsigned state){return state==0||(state>=2&&state<=6);}
static bool stagingHost(Ptr a){
    return owns(a)&&room.member==a+0x110&&object(a+0x130)==room.client&&
        staging(byteAt(a+0x1e0));
}
static bool same(Ptr p){
    return p==room.match&&owns(room.manager)&&available(p,6872)&&
        object(p+0x18)==room.session&&object(p+0x20)==room.client;
}
static bool correct(Ptr m,Ptr b){
    return b==room.session&&(!pool.liveMode||pool.liveMode==m)&&object(m+0xa98)==b;
}
// Use the lobby's explicit-side registration path (54DCF9..54DD0D).
// Each synthetic callsign is an input FString. AC7 copies it using 60A210.
// Only the native routine allocates team positions and ranking entries.
static bool registerSeats(FILE* f,Ptr a,Ptr b,Ptr p,Ptr h){
    struct Label {const wchar_t* text;int length,capacity;};
    static_assert(sizeof(Label)==16);
    using Join=void(*)(Ptr,Ptr,const Label*,unsigned,unsigned);
    const auto join=reinterpret_cast<Join>(base+0x562070);
    if(!pool.managed()||value(b+0x30)!=8||value(b+0x34)!=8||byteAt(a+0x1e0)!=2||
       !available(a,0x870)||byteAt(a+0x370)||object(h+8)||pool.at(0)!=h||
       byteAt(base+0x54dd0d)!=0xe8||byteAt(base+0x5623a7)!=0xc3||
       byteAt(base+0x5621be)!=0xe8||byteAt(base+0x55283c)!=0xc7||
       byteAt(base+0x552851)!=0xe8||byteAt(base+0x566515)!=0xe9||
       byteAt(base+0x56d9e1)!=0xc3)return false;
    // Same initial lobby value as a newly accepted client in 5527B0.
    const unsigned initial=value(base+0x552840);
    for(unsigned i=0;i<8;++i){
        const auto seat=p+offline_seats::offset(i),ranking=p+offline_seats::ranking(i);
        if(!pool.ownsPilot(i,pool.members[i])||!pool.indexed(pool.at(i),pool.members[i])||
           object(pool.at(i)+8)!=i||object(seat)!=(i?UINTPTR_MAX:0)||
           object(ranking)!=(i?UINTPTR_MAX:0))return false;
    }
    if(byteAt(p+0x460)!=0||byteAt(p+0x461)!=1)return false;
    static const wchar_t callsigns[][6]={L"BOT 1",L"BOT 2",L"BOT 3",L"BOT 4",L"BOT 5",L"BOT 6",L"BOT 7"};
    for(unsigned i=1;i<8;++i){
        const auto seat=p+offline_seats::offset(i),ranking=p+offline_seats::ranking(i);
        if(!pool.managed()||object(seat)!=UINTPTR_MAX||object(ranking)!=UINTPTR_MAX||
           byteAt(a+0x370)||!pool.ownsPilot(i,pool.members[i]))return false;
        // Both 55281C and 59BD5D display the SNL client's own short name
        // through 58D1B0, not just the match seat label. Newly created local
        // bot clients have an empty 15-character inline string. Keep its
        // storage and capacity, and use the stock display-name conversion.
        const auto client=pool.at(i);
        const bool added=object(client+0x30)==5 && object(client+0x38)==15 &&
            !std::memcmp(reinterpret_cast<const void*>(client+0x20),"BOT ",4) &&
            byteAt(client+0x24)=='0'+i && !byteAt(client+0x25);
        fprintf(f,"BOT_SHORT_NAME\t%u\t%u\n",i,unsigned(added));
        const Label name{callsigns[i-1],6,6};
        if(added && byteAt(base+0x58d2d9)==0xc3 && byteAt(base+0x55281c)==0xe8){
            using Display=Label*(*)(Ptr,Label*,Ptr);
            Label result{};
            const auto output=reinterpret_cast<Display>(base+0x58d1b0)(a,&result,client);
            const auto data=reinterpret_cast<Ptr>(result.text);
            const bool ok=output==&result && result.length==6 && result.capacity>=6 &&
                available(data,12) && !std::memcmp(result.text,name.text,12);
            fprintf(f,"BOT_DISPLAY\t%u\t%u\n",i,unsigned(ok));
            if(data)reinterpret_cast<void(*)(Ptr)>(base+0x99af20)(data);
        }
        join(p,object(pool.at(i)+8),&name,i&1,initial);
        const auto saved=object(seat-16);
        const bool sameName=value(seat-8)==6 && value(seat-4)>=6 && available(saved,12) &&
            !std::memcmp(reinterpret_cast<const void*>(saved),name.text,12);
        fprintf(f,"CALLSIGN_JOIN\t%u\t%u\n",i,unsigned(sameName));
        const bool present=pool.managed()&&object(seat)==i&&object(ranking)==i&&
            !byteAt(a+0x370)&&byteAt(seat+8)==(i&1)&&byteAt(seat+9)==1+i/2;
        fprintf(f,"HOST_SEAT\t%u\t%u\t%u\t%u\t%u\t%u\n",i,unsigned(object(seat)==i),
            unsigned(object(ranking)==i),byteAt(seat+8),byteAt(seat+9),unsigned(present));fflush(f);
        if(!present)return false;
    }
    // Original host preparation, before game travel (54E297 and 54E2BC).
    // Let AC7 initialize its own empty per-match counters.
    if(!pool.managed()||byteAt(a+0x370)||!local_rules::matches(reinterpret_cast<const unsigned char*>(p),local_snl::selectedMap()))return false;
    reinterpret_cast<void(*)(Ptr,unsigned char)>(base+0x56d980)(p,1);
    if(!pool.managed()||byteAt(a+0x370)||byteAt(p+0x3f8)!=1)return false;
    reinterpret_cast<void(*)(Ptr)>(base+0x566410)(p);
    return pool.managed()&&!byteAt(a+0x370)&&!byteAt(b+0x1a8);
}
static bool start(FILE* f,Ptr a,Ptr b,Ptr m){
    const bool owner=primary(a,b);
    const int queued=owner?offline_snapshot::count(b,0xab8,a+0x110):-1;
    const bool mode=available(m,0x1000)&&object(m)==base+0x266fae0&&object(m+0xa98)==b;
    const bool stock=Stock::version();
    const bool roster=owner&&!queued&&mode&&stock&&!room.manager&&local_snl::members(pool.members,pool.localClients);
    fprintf(f,"PRIMARY_GATE\t%u\t%d\t%u\t%u\t%u\t%u\n",
        unsigned(owner),queued,unsigned(mode),unsigned(stock),unsigned(roster),byteAt(a+0x1e0));
    if(!roster)return false;
    const auto p=object(a+0x3a0),h=object(b+0x38);
    if(!available(p,6872)||object(p)!=base+0x26395b8||object(p+0x18)!=b||
       object(p+0x20)!=h||value(p+0x14)!=3||pool.members[0]!=a+0x110)return false;
    room={a,b,p,h,a+0x110,GetCurrentThreadId(),false,false};
    pool.made=8;
    // Start from a real lobby match, before travel and before any pilot has spawned.
    auto d=reinterpret_cast<unsigned char*>(p);
    fprintf(f,"LIVE_RULES\t%u\t%u\t%u\t%u\t%u\t%u\n",d[0x3f0],d[0x3f6],d[0x3f7],d[0x418],d[0x41a],d[0x3f3]);fflush(f);
    // Use an entry from the exact cost list consumed by MultiLobbyWidget.
    // A custom number that is not a menu option can produce an invalid label index.
    const auto costs=object(base+0x3a5ddd0);
    const auto count=value(base+0x3a5ddd8);
    if(!count||count>32||count>value(base+0x3a5dddc)||!available(costs,4*count)){
        fprintf(f,"COST_LIST_MISSING\t%u\n",count);return false;
    }
    unsigned openBudget=0;
    for(unsigned k=0;k<count;k++){
        const auto cost=value(costs+4*k);
        fprintf(f,"ROOM_OPTION\t%u\t%u\n",k,cost);
        if(cost>=2000&&cost<=32767&&cost>openBudget)openBudget=cost;
    }
    fprintf(f,"ROOM_BUDGET\t%u\n",openBudget);fflush(f);
    if(!local_rules::configure(d,local_snl::selectedMap(),reinterpret_cast<local_rules::Configure>(base+0x56d9f0),b,h,openBudget))return false;
    for(unsigned j=0;j<4;++j)fprintf(f,"COST_PRESET\t%u\t%u\n",local_rules::presets[j],local_rules::options[j]);
    if(!registerSeats(f,a,b,p,h)||!pool.seats.bind(d,1,b,h)){
        fprintf(f,"SEATS_REJECT\n");fflush(f);return false;
    }
    fprintf(f,"SEAT_INDEX\t255\t255\n");
    pool.descriptor=object(p+0x3b0);pool.descriptorTail=object(p+0x3b8);
    room.entered=pool.verify(f,a,p,m);
    MatchRoom view{};
    const bool valid=room.entered&&view.load(a,p)&&view.self==h&&view.primaryHost&&
        view.sameRoom&&view.endKey&&view.localKey;
    view.record(f,"prepare",valid);
    if(!valid)return false;
    per_match::Owner list[8]{};
    for(unsigned i=0;i<8;++i)list[i]={view.clients[i],view.players[i]};
    pool.preTravelOnly=localSession.prepare(GetCurrentThreadId(),a,b,p,h,list);
    return pool.preTravelOnly;
}
static bool finish(FILE* f){
    fprintf(f,"RELEASE_REQUEST\t%u\n",unsigned(pool.preTravelOnly));
    return shutdown(f);
}
// A queue read from history-read.dll intentionally requires the stock table.
// Here we can check the queue before restoring it, on the original game thread.
// Never dereference match/row pointers after the engine has retired the match.
static unsigned stableReturns{};
static int afterMenu(){
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"room.tsv"),L"ab"))return 0;
    const auto a=object(base+0x3a5f378),b=room.session;
    const bool source=room.entered&&room.manager==a&&room.owner==GetCurrentThreadId()&&
        available(a,0x870)&&object(a)==base+0x263fbc8&&object(a+0x68)==b&&available(b,0x16d0);
    const Ptr mode=source?object(a+0x80):0;
    const bool menu=source&&object(a+0x78)==startingInstance&&available(mode,0xaa0)&&object(mode)==base+0x266fae0&&
        object(mode+0xa90)==a&&object(mode+0xa98)==b;
    const auto q=menu?save_queue::status(startingInstance,available):save_queue::State::unavailable;
    const bool idle=menu&&q==save_queue::State::idle&&value(b+0x20)==1&&!value(b+0x34)&&
        !object(b+0x28)&&!object(b+0x40)&&!object(a+0x3a0)&&!value(a+0x388)&&
        !byteAt(b+0x1a8)&&!byteAt(b+0x1578)&&!value(b+0x1580)&&!object(b+0x15b8)&&!object(b+0x16c0);
    if(source)fprintf(f,"RETURN_STATE\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        unsigned(menu),unsigned(q),value(b+0x20),value(b+0x34),value(a+0x388),
        unsigned(object(a+0x3a0)!=0),unsigned(object(b+0x40)!=0),byteAt(a+0x1e0));
    // Native TDM normally returns to the same eight-seat lobby (state 2).
    // End the local flight only. Never free a live room or restore
    // its session table while the game still owns clients.
    if(menu&&q==save_queue::State::idle&&byteAt(a+0x1e0)==2&&
       value(b+0x20)==9&&value(b+0x34)==8&&value(a+0x388)==8&&
       object(a+0x3a0)==room.match&&object(b+0x40)==room.client&&
       localSession.cleared()&&local_snl::bound(a,b)){
        const bool channelsDone=local_snl::end();
        if(channelsDone && stableReturns<2)++stableReturns;
        fprintf(f,"LOBBY_RETURN\t%u\t8\t0\n",unsigned(channelsDone));
    }
    else stableReturns=0;
    if(idle&&!room.released&&shutdown(f)&&local_snl::retire())
        room.released=object(b)==base+0x3051e78;
    fprintf(f,"MENU_RELEASE\t%u\n",unsigned(room.released));fclose(f);return 0;
}
