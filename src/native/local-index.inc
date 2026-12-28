// Look up the real room seat for each local PlayerArray entry on the game thread.
namespace local_index {
using Find=unsigned char(*)(const void*,uint64_t);
static bool build(FILE* f,uintptr_t m,uintptr_t stamp){
    using namespace local_actor;
    if(cache.alphaMask!=0x55 || !trial.armed || m!=trial.mode || !isolated(m,table()) ||
        cache.seatMode!=m || cache.activeRound!=roundNumber || object(trial.b+0x40)!=bridge::room.client ||
        object(trial.world+0xf0)!=m || flag(base+0x564ef5)!=0xc3 || flag(base+0x564efa)!=0xc3 ||
        flag(base+0x564ee0)!=0x48 || flag(base+0x564ef3)!=0xb0 || flag(base+0x564ef4)!=0xff)return false;
    const auto gs=object(m+0x3c0);
    if(!readable(gs,0x390) || small(gs+0x388)!=8 || small(gs+0x38c)<8)return false;
    const auto list=object(gs+0x380);
    if(!readable(list,64))return false;
    unsigned index[8]{},seen=0,used=0;
    const auto match=bridge::room.match;
    if(!bridge::same(match)||!bridge::pool.matchActivated(match))return false;
    const auto data=reinterpret_cast<const void*>(match);
    for(unsigned i=0;i<8;++i){
        const auto p=sides::roster[i];
        if(!readable(p,0x3a8) || !cache.states[i] || object(p+0x388)!=cache.states[i])return false;
        const auto owner=object(p+0x3a0);
        if(!readable(owner,0x390) || object(owner+0x370)!=p || object(owner+0x388)!=cache.states[i] ||
            (i && owner!=cache.registered[i-1]))return false;
        unsigned j=0;
        while(j<8 && object(list+j*8)!=cache.states[i])++j;
        const unsigned tag=cache.tags[i];
        if(j==8 || tag>=8 || (seen&(1u<<j)) || (used&(1u<<tag)))return false;
        seen|=1u<<j; used|=1u<<tag;
        index[i]=j;
        if(bridge::pool.seats.index[i]!=j||bridge::pool.seats.tag[i]!=tag||
           object(match+offline_seats::offset(tag))!=j)return false;
    }
    if(seen!=255 || used!=255)return false;
    const auto find=reinterpret_cast<Find>(base+0x564ed0);
    if(find(data,8)!=255)return false;
    char digits[9]{},teams[9]{};
    unsigned left=0;
    for(unsigned i=0;i<8;++i){
        const auto side=find(data,index[i]);
        if(side>1 || side!=flag(match+offline_seats::offset(cache.tags[i])+8)||side!=(i&1u))return false;
        left+=side==0?1u:0u;
        cache.mapped[i]=side;
        teams[i]=static_cast<char>('0'+side);
        digits[i]=static_cast<char>('0'+index[i]);
    }
    if(!bridge::pool.matchActivated(match) || left!=4 || cache.mapped[0])return false;
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<8;++j)
        if(i!=j && ((cache.mapped[i]==cache.mapped[j])!=sameLocalSide(i,j)))return false;
    fprintf(f,"INDEX_SIDES\t%u\t%llu\t%u\t%s\t%s\t%u\t%u\n",roundNumber,stamp,++cache.refreshes,
        digits,teams,cache.alphaMask,left);
    return true;
}
static void refresh(FILE* f,uintptr_t m,uintptr_t stamp){
    cache.sideRound=0;
    if(build(f,m,stamp))cache.sideRound=roundNumber;
    else {++cache.unresolved;fprintf(f,"INDEX_UNAVAILABLE\t%u\t%llu\n",roundNumber,stamp);}
}
static void report(FILE* f){
    fprintf(f,"INDEX_AUDIT\t%u\t%u\t%u\t%u\n",roundNumber,cache.refreshes,cache.unresolved,cache.fallback);
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<8;++j)
        if(cache.nativePairs[i][j])fprintf(f,"INDEX_PAIR\t%u\t%u\t%u\t%u\t%u\n",roundNumber,i,j,
            cache.nativePairs[i][j],local_actor::sides::supplied[i][j]);
}
}
namespace local_actor { namespace sides {
static bool paired(unsigned i,unsigned j){
    if(i>=8 || j>=8 || i==j)return false;
    if(cache.sideRound==roundNumber && cache.activeRound==roundNumber &&
        cache.seatMode==trial.mode && object(roster[i]+0x388)==cache.states[i] &&
        object(roster[j]+0x388)==cache.states[j]){
        ++cache.nativePairs[i][j];
        return cache.mapped[i]==cache.mapped[j];
    }
    ++cache.fallback;
    return sameLocalSide(i,j);
}
}}
