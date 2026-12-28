// In 530467 the TDM movie looks up the participants by their real client
// keys. On a missing key, 58DAED can produce an invalid reference (0+8).
// Supply the same aircraft presentation records as 59AD50. These entries
// are not statistical reports, game clients, points or platform identities.
namespace presentation {
using Ref=uintptr_t;
struct Snapshot {
    Ref world{},mode{},member{},client{},handle{};
    unsigned loadout{},generation{},token{};
    unsigned char kit[56]{};
};
static Snapshot shots[8]{};
static bool submitted{};
static unsigned short titles[8]{};
// The movie's inline presentation data is not a saved aircraft set.
// Only use IDs taken from this game's own nickname table by wing-ai.lua.
static void catalog(FILE* f,const Ref* list){
    if(submitted||trial.thread!=GetCurrentThreadId())return;
    for(unsigned i=1;i<=7;++i){
        const auto id=list[i-1];
        titles[i]=id && id<65535 ? static_cast<unsigned short>(id) : 0;
        fprintf(f,"MOVIE_TITLE_ID\t%u\t%u\n",i,unsigned(titles[i]));
    }
}
static bool remember(unsigned i,const Frame& r){
    if(!i||i>=8||submitted||!r.q||!r.token||r.borrowed||
       r.mode!=trial.mode||r.world!=trial.world||r.generation!=life[i]||
       !r.equipment.same(r.q)||readEquip(r.q)!=r.setup||
       !bridge::pool.ownsPilot(i,bridge::pool.members[i])||
       weak(r.q+0x80)!=r.pawn||r.pawn!=sides::roster[i])return false;
    auto& s=shots[i];
    s={r.world,r.mode,bridge::pool.members[i],bridge::pool.at(i),
       object(r.q+0x80),r.setup,r.generation,r.token};
    std::memcpy(s.kit,reinterpret_cast<const void*>(r.q+0x3b8),sizeof s.kit);
    return true;
}
// Read only a dense, unique set from the current actor. The normal game
// inserts and owns its rows. Never retain a row pointer across an insertion.
static unsigned keys(Ref m){
    const auto n=small(m+0x1768);
    const auto data=object(m+0x1760);
    if(n>8||small(m+0x1794)||small(m+0x176c)<n||(n&&!readable(data,n*120)))return ~0u;
    unsigned mask{};
    for(unsigned k=0;k<n;++k){
        const auto id=object(data+120*k);
        if(id>=8||(mask&(1u<<id)))return ~0u;
        mask|=1u<<id;
    }
    return mask;
}
// The only fields read from the second argument of 55E110 are the weak
// pawn handle and the equipment bytes. No retired frame is ever referenced.
struct Projection {
    unsigned char prefix[0x80]{};
    Ref handle{};
    unsigned char gap[0x3b8-0x88]{},kit[56]{};
};
static_assert(offsetof(Projection,handle)==0x80&&offsetof(Projection,kit)==0x3b8);
static bool append(FILE* log,Ref m,Ref match,unsigned i,unsigned before){
    const auto& s=shots[i];
    if(!s.token||s.mode!=m||s.world!=trial.world||s.member!=bridge::pool.members[i]||
       !bridge::pool.ownsPilot(i,s.member)||s.client!=bridge::pool.at(i)||
       object(s.client+8)!=i||!s.loadout||s.generation>life[i])return false;
    // A replacement can race the final tick (including a win by points).
    // The selected kit is immutable within this lobby. Reuse its value only,
    // never the previous actor's weak handle, for an unbound replacement.
    const bool retired=s.generation!=life[i];
    if(retired)fprintf(log,"MOVIE_RETIRED_LIFE\t%u\t%u\t%u\n",i,s.generation,life[i]);
    const Ref id=object(s.client+8);
    using Find=Ref(*)(Ref,Ref);
    const auto seat=reinterpret_cast<Find>(base+0x564620)(match,id);
    if(seat!=match+0x420+72*i||object(seat+0x38)!=id||flag(seat+0x40)!=(i&1))return false;
    Projection source{};
    source.handle=retired?0:s.handle;
    std::memcpy(source.kit,s.kit,sizeof s.kit);
    const auto input=reinterpret_cast<Ref>(&source);
    const auto plane=weak(input+0x80);
    // The stock movie checks null pawn (5304E5) before displaying a model.
    // Retain the seat for a retired life but never resolve to a different actor.
    if(plane&&(plane!=sides::roster[i]||!readable(plane,0x1a58)||
       !local_actor::currentPlane(plane)||object(plane+0x388)!=cache.states[i]))source.handle=0;
    // 55E181 copies the packed title into row +1A. The three native
    // presentation widgets read it at +22 of the 120-byte keyed entry.
    if(titles[i] && !source.kit[10] && !source.kit[11])
        std::memcpy(source.kit+10,titles+i,2);
    alignas(16) unsigned char value[112]{};
    const auto row=reinterpret_cast<Ref>(value);
    using Make=Ref(*)(Ref,Ref,Ref);
    const auto result=reinterpret_cast<Make>(base+0x55e110)(row,input,seat);
    const bool ready=result==row&&object(row+8)==base+0x2637e10&&
        object(row+0x58)==id&&flag(row+0x60)==(i&1)&&object(row)==weak(input+0x80)&&
        (!object(row)||object(row)==sides::roster[i])&&
        !std::memcmp(value+0x10,s.kit,8)&&keys(m)==before;
    fprintf(log,"MOVIE_TITLE_ROW\t%u\t%u\t%u\n",i,unsigned(titles[i]),
        unsigned(!std::memcmp(value+0x1a,source.kit+10,2)));
    int index=-1;
    if(ready){
        const Ref pair[]={reinterpret_cast<Ref>(&id),row};
        using Insert=int*(*)(Ref,int*,const Ref*,void*);
        reinterpret_cast<Insert>(base+0x597880)(m+0x1760,&index,pair,nullptr);
    }
    // Match the two releases at 59AE81 and 59AE8B. The map has its own copy.
    using Free=void(*)(Ref);
    if(object(row+0x48))reinterpret_cast<Free>(base+0x99af20)(object(row+0x48));
    reinterpret_cast<Free>(base+0x1d66890)(row+8);
    const auto after=keys(m);
    fprintf(log,"MOVIE_SEAT\t%u\t%u\t%u\t%u\t%d\t%u\n",i,s.token,
       unsigned(source.handle!=0&&plane!=0),unsigned(ready),index,after);fflush(log);
    return ready&&index>=0&&index<8&&after==(before|(1u<<i));
}
static bool publish(FILE* f,Ref m){
    if(!trial.armed||!trial.ticking||trial.thread!=GetCurrentThreadId()||
       trial.mode!=m||!afterRound::owned(m)||flag(trial.a+0x1e0)!=10||
       flag(trial.a+0x370)||!flag(m+0xac8)||!bridge::pool.managed()||
       !bridge::pool.matchActivated(bridge::room.match)||
       flag(base+0x59ae55)!=0xe8||flag(base+0x59ae6f)!=0xe8||flag(base+0x55e294)!=0xc3||
       flag(base+0x597a64)!=0xc3||flag(base+0x56465f)!=0xc3)return false;
    auto mask=keys(m);
    fprintf(f,"MOVIE_BEGIN\t%u\t%u\n",mask,small(m+0x1768));fflush(f);
    if(mask>255)return false;
    if(!(mask&1)){
        // The host's real aircraft is still indexed by the game.
        reinterpret_cast<void(*)(Ref,Ref)>(base+0x59ad50)(m,0);
        mask=keys(m);
        if(mask>255||!(mask&1))return false;
    }
    for(unsigned i=1;i<8;++i){
        if(mask&(1u<<i))continue;
        if(!afterRound::owned(m))return false;
        if(!append(f,m,bridge::room.match,i,mask))
            fprintf(f,"MOVIE_MISSING\t%u\n",i);
        mask=keys(m);
        if(mask>255)return false;
    }
    return mask==255;
}
static void complete(Ref m){
    if(submitted)return;
    submitted=true;
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return;
    const bool ok=publish(f,m);
    fprintf(f,"MOVIE_ROSTER\t%u\n",unsigned(ok));fclose(f);
}
}
