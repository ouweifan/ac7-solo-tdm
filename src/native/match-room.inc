// Read through the manager's actual match, then resolve members on that
// match's own session. No change to the singleton or the platform session.
struct MatchRoom {
    Ptr manager{},match{},session{},self{},host{},clients[8]{},players[8]{};
    unsigned step{},found{},joined{},own{},localKey{},endKey{},primaryHost{},sameRoom{};
    bool load(Ptr a,Ptr p){
        *this={};
        if(room.owner!=GetCurrentThreadId() || !room.entered || room.released ||
           !a || room.manager!=a || object(base+0x3a5f378)!=a || !available(a,0x870) ||
           object(a)!=base+0x263fbc8 || object(a+0x3a0)!=p || p!=room.match ||
           !available(p,6872) || object(p)!=base+0x26395b8 ||
           value(a+0x388)!=8 || !available(object(a+0x380),64))return false;
        step=1;manager=a;match=p;
        const auto primary=object(a+0x68);
        session=object(p+0x18);
        if(!primary || primary!=room.session || !available(primary,0x16d0) ||
           session!=pool.session() || !pool.managed() || !pool.matchActivated(p) ||
           value(session+0x34)!=8 || !available(object(session+0x28),64) ||
           !available(room.client,608) || primary!=session || !pool.managed() ||
           object(primary+0x38)!=room.client || object(primary+0x40)!=room.client)return false;
        step=2;self=object(session+0x38);host=object(session+0x40);
        sameRoom=primary==session;primaryHost=object(primary+0x40)!=0;
        if(!host || self!=host || host!=object(p+0x20) || host!=pool.localClients[0] ||
           flag(base+0x1d6b173)!=0xc3 || flag(base+0x1d6b177)!=0xc3 ||
           flag(base+0x552707)!=0xc3 || flag(base+0x55270f)!=0xc3)return false;
        step=3;
        for(unsigned k=0;k<8;k++){
            const auto c=pool.at(k);
            if(!available(c,608) || c!=pool.localClients[k] || object(c+0x40)!=session ||
               (c==room.client)!=(k==0) || object(c+8)!=k)return false;
        }
        step=4;
        using Find=Ptr(*)(Ptr,Ptr);
        const auto findClient=reinterpret_cast<Find>(base+0x1d6b150);
        const auto findPlayer=reinterpret_cast<Find>(base+0x58dec0);
        for(unsigned k=0;k<8;k++){
            const auto client=findClient(session,k);
            if(client!=pool.localClients[k])return false;
            clients[k]=client;found|=1u<<k;
            const auto player=pool.members[k];
            if(!available(player,624) || object(object(a+0x380)+8*k)!=player ||
               object(player+0x18)!=session || object(player+0x20)!=client ||
               !pool.ownsPilot(k,player) || findPlayer(a,k)!=player)return false;
            players[k]=player;joined|=1u<<k;
            if(client==host)own|=1u<<k;
        }
        if(own!=1 || findClient(session,8) || findClient(session,UINTPTR_MAX))return false;
        // Stock predicate 5526E0 reads just the existing singleton and a number.
        // The manager is already present on this thread. Never change its number.
        const auto mode=object(a+0x80);
        const auto inner=object(a+0x110+0x20);
        if(!mode || !available(mode,0xa98) || inner!=room.client || object(a+0x110+0x18)!=primary)return false;
        step=5;
        using Local=unsigned char(*)(Ptr,Ptr);
        const auto isLocal=reinterpret_cast<Local>(base+0x5526e0);
        localKey=unsigned(isLocal(mode,object(self+8))!=0);
        endKey=unsigned(isLocal(mode,object(inner+8))!=0);
        return found==255 && joined==255 && object(a+0x3a0)==p && object(a+0x68)==primary;
    }
    void record(FILE* f,const char* where,bool valid)const{
        if(f && !valid)fprintf(f,"ROOM_REJECT\t%u\n",step);
        if(f)fprintf(f,"MATCH_ROOM\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",where,
            unsigned(valid),found,joined,own,localKey,endKey,sameRoom,primaryHost);
    }
};
