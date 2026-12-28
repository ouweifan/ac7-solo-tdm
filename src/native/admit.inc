// The host creates one normal SNL object, then passes it to an independently
// allocated local client. The stock manager is already a session listener.
struct BotSeat { Ref client{},player{}; };
std::array<BotSeat,8> seats{};
unsigned admitted{},beats{};
ULONGLONG nextBeat{};
bool cleanHost(unsigned n)noexcept{
    const auto s=run.session,m=run.manager,h=run.self;
    if(!sameMenu()||!run.hostReady||number(s+0x20)!=9||number(s+0x30)!=8||
       number(s+0x34)!=n||number(m+0x388)!=n||object(s+0x40)!=h||
       object(s+0xac0)||(number(s+0x1a8)&255)||(number(s+0x9b8)&255)||
       object(s+0xa08)||object(s+0xa48)||!available(object(s+0x28),64)||
       !available(object(m+0x380),n*8)||object(object(s+0x28))!=h||
       object(object(m+0x380))!=m+0x110||object(m+0x868)!=object(h+8))return false;
    const auto game=object(m+0x3a0);
    return available(game,6872)&&object(game)==image+0x26395b8&&object(game+0x18)==s&&
        object(game+0x20)==h&&(run.travelling||object(h+0x170)==2)&&number(game+0x14)==3&&
        number(m+0x124)==3&&object(object(m)+0x90)==image+0x58cea0;
}
bool admit(const Admission& claim)noexcept{
    const auto i=claim.seat;
    const auto s=run.session,m=run.manager,h=run.self;
    if(i<1||i>7||i!=admitted+1||claim.ticket!=run.ticket||claim.session!=s||
        claim.pilot.descriptor!=reinterpret_cast<Ref>(&run.flights[i])||!cleanHost(i)){
        log("INVALID_HOST",i,number(s+0xAC0),number(h+0x170),number(m+0x124));return false;
    }
    log("HOST_CAPACITY",i,number(s+0x610),number(s+0x630),number(h+0x18));
    // The primary's own buffer pool must be initialized by the game.
    if(!number(s+0x610))return false;
    const auto playerType=number(image+0x3a5f274);
    if(playerType==number(image+0x3a5e52c)||playerType==number(image+0x3a5f148))return false;
    using Make=Ref(*)(Ref,unsigned,Ref);
    const Ref p=reinterpret_cast<Make>(image+0x58cea0)(m,playerType,0);
    if(!available(p,624)||p==m+0x110||object(p)!=image+0x263b240||
       object(p+0xa0)!=run.mode||object(p+8)!=UINTPTR_MAX||number(p+0x14)||
       object(p+0x18)||object(p+0x20))return false;
    using Register=unsigned char(*)(Ref,Ref,unsigned,Ref);
    const auto reg=reinterpret_cast<Register>(image+0x1d69f30)(s,p,1,0);
    log("STAGED",i,reg,number(p+0x14),number(s+0xac0));
    if(!reg||object(p+0x18)!=s||object(p+0x20)!=h||number(p+0x14)!=1||
       object(s+0xac0)!=1||(number(s+0x1a8)&255))return false;
    // Use the original allocator for the object ID and the original
    // notification loop. Never update the member array by hand.
    reinterpret_cast<void(*)(Ref)>(image+0x1d723c0)(s);
    log("ACTIVATED",i,number(m+0x388),number(h+0x170),number(p+0x14));
    if(!sameMenu()||number(m+0x388)!=i+1||number(p+0x14)!=3||object(p+0x20)!=h||
       object(s+0xac0)||object(h+0x170)!=3||!available(object(m+0x380),(i+1)*8)||
       object(object(m+0x380)+8*i)!=p||number(s+0x34)!=i||(number(s+0x1a8)&255))return false;
    using Allocate=Ref(*)(Ref,Ref,Ref);
    const Ref c=reinterpret_cast<Allocate>(image+0x1d69a90)(s,UINTPTR_MAX,0);
    if(!available(c,608)||c==h||object(c)!=image+0x30506f0||object(c+0x40)!=s||
       number(s+0x34)!=i+1||object(object(s+0x28)+8*i)!=c||object(c+0x170)||object(c+0x140))
        return false;
    // Name only the unowned, newly allocated local Bot. AC7's display
    // converter at 58D1B0 reads the SSO string at +20/+30/+38. No ID,
    // Steam profile, large-string allocation or identity object is needed.
    if(object(c+8)==i && !object(c+0x30) && object(c+0x38)==15 &&
       !*reinterpret_cast<const unsigned char*>(c+0x20) && (number(c+0x110)&255)==1 &&
       *reinterpret_cast<const unsigned char*>(image+0x58d1d1)==0x49 &&
       *reinterpret_cast<const unsigned char*>(image+0x58d1d9)==0x49){
        const char label[6]={'B','O','T',' ',static_cast<char>('0'+i),0};
        std::memcpy(reinterpret_cast<void*>(c+0x20),label,sizeof label);
        *reinterpret_cast<Ref*>(c+0x30)=5;
    }
    log("BOT_LABEL",i,unsigned(object(c+0x30)==5),unsigned(object(c+8)==i),
        unsigned(!*reinterpret_cast<const unsigned char*>(c+0x20)));
    // No network peer or platform identity is installed. Only new, local
    // clients can receive the owner transfer. Do not schedule wire traffic.
    log("CLIENT",i,number(c+0x14),number(c+0x110)&255,number(s+0x610));
    *reinterpret_cast<unsigned*>(c+0x14)=2;
    const auto key=object(p+8);
    Ref returned{};
    using Transfer=unsigned char(*)(Ref,Ref,Ref,Ref,Ref,Ref*);
    const auto moved=reinterpret_cast<Transfer>(image+0x1d6c350)(s,key,h,c,0,&returned);
    *reinterpret_cast<unsigned char*>(c+0x110)=0;
    log("TRANSFER",i,moved,unsigned(returned==p),number(c+0x140));
    if(!moved||returned!=p||object(p+8)!=key||object(p+0x18)!=s||object(p+0x20)!=c||
        object(c+0x170)!=1||number(p+0x2c)!=2||number(p+0x30)!=1||!cleanHost(i+1))return false;
    // A factory-created remote player is disposed by SNL, unlike the
    // pre-registered embedded player which always stays with the manager.
    *reinterpret_cast<unsigned char*>(p+0x28)=0;
    using Lookup=Ref(*)(Ref,Ref);
    const bool found=reinterpret_cast<Lookup>(image+0x58dec0)(m,object(c+8))==p;
    if(!found||!run.snl.accepted(claim,c))return false;
    seats[i]={c,p};
    ++admitted;
    log("ADMITTED",i,number(m+0x388),number(s+0x34),unsigned(found));
    return true;
}
bool maintain()noexcept{
    const auto now=GetTickCount64();
    if(now<nextBeat)return true;
    if(admitted!=7||!cleanHost(8))return false;
    std::array<LR_Pair,8> members{};
    if(!run.snl.roster(members)||members[0].client!=run.self||members[0].player!=run.manager+0x110)
        return false;
    // Use the same clock as the native client allocator, not wall time.
    const auto hub=reinterpret_cast<Ref(*)()>(image+0x1d66580)();
    if(!available(hub,0x28))return false;
    const auto clock=object(hub+0x20);
    if(!available(clock,8)||!available(object(clock),16))return false;
    const auto stamp=reinterpret_cast<unsigned(*)(Ref)>(object(object(clock)+8))(clock);
    const Channel home{run.ticket,members[0]};
    unsigned mask=1;
    for(unsigned i=1;i<8;++i){
        const Ref c=seats[i].client;
        if(members[i].player!=seats[i].player||members[i].client!=c||c==run.self||
           object(c+0x40)!=run.session||(number(c+0x110)&255))return false;
        // Deliver a live message over the local datagram channel. Only the
        // confirmed sender's native inactivity timer receives a new timestamp.
        const Channel remote{run.ticket,members[i]};
        unsigned sent[]={i,beats+1},got[2]{};
        Datagram msg{};
        if(!run.snl.send(remote,home,sent,sizeof sent)||!run.snl.receive(home,msg,got,sizeof got)||
           msg.bytes!=sizeof(sent)||msg.source.room!=run.ticket||msg.source.owner.client!=c||
           msg.source.owner.player!=members[i].player||got[0]!=i||got[1]!=beats+1)return false;
        *reinterpret_cast<unsigned*>(c+0x15c)=stamp;
        mask|=1u<<i;
    }
    ++beats;
    if(beats==1||beats%5==0)log("READY",beats,mask,number(run.manager+0x388),number(run.session+0x34));
    nextBeat=now+1000;
    return mask==255;
}
