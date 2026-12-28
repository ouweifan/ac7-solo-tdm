// The in-game formation uses the seats already owned by the primary match.
namespace local_result {
static bool methods(){
    return flag(base+0x5637b0)==0x48 && flag(base+0x563945)==0xc3 &&
           flag(base+0x5645fc)==0xc3 && flag(base+0x5625d0)==0x48 && flag(base+0x562651)==0xc3;
}
static bool tableOK(FILE* f,uintptr_t m,uintptr_t pc,bool post,bool again=false){
    if(!methods() || !readable(m,0x480) || small(m+0x408)!=1 || small(m+0x40c)!=7 ||
       small(m+0x404) || small(m+0x414))return false;
    const auto gs=object(m+0x3c0);
    if(!readable(gs,0x390) || small(gs+0x388)!=8 || small(gs+0x38c)<8)return false;
    const auto list=object(gs+0x380);
    if(!readable(list,64))return false;
    unsigned seen=0;
    for(unsigned i=0;i<8;++i){
        const auto owner=post?local_actor::sides::roster[i]:(i?cache.registered[i-1]:pc);
        if(!readable(owner,0x390))break;
        const auto state=object(owner+0x388);
        if(!readable(state,0x3a0) || ((post || again) && state!=cache.states[i]))break;
        unsigned j=0;
        while(j<8 && object(list+8*j)!=state)++j;
        if(j==8 || (seen&(1u<<j)))break;
        seen|=1u<<j;
        if(again)continue;
        if(!post)cache.states[i]=state;
        fprintf(f,"TEAM_STATE\t%u\t%u\t%u\n",post?1u:0u,i,j);
    }
    return seen==255;
}
static bool plan(FILE* f,uintptr_t m,uintptr_t pc){
    if(cache.seatMode || !tableOK(f,m,pc,false))return false;
    const auto manager=bridge::room.manager, room=bridge::room.session;
    const auto match=bridge::room.match;
    const auto& binding=bridge::pool.seats;
    if(!bridge::primary(manager,room)||!bridge::stagingHost(manager)||!bridge::same(match)||
       !bridge::pool.matchActivated(match)||binding.round!=roundNumber||
       !local_rules::matches(reinterpret_cast<const unsigned char*>(match),local_snl::selectedMap()))return false;
    const auto rows=object(object(m+0x3c0)+0x380);
    const auto data=reinterpret_cast<const void*>(match);
    using Count=unsigned(*)(const void*,unsigned);
    const auto count=reinterpret_cast<Count>(base+0x564530);
    const auto alpha=count(data,0),bravo=count(data,1);
    fprintf(f,"TEAM_COUNT\t0\t%u\t%u\n",alpha,bravo);
    if(alpha!=4||bravo!=4)return false;
    unsigned seen=0;
    char digits[9]{};
    for(unsigned i=0;i<8;++i){
        const auto j=binding.index[i],tag=binding.tag[i];
        if(j>=8||tag>=8||(seen&(1u<<tag))||(!i&&tag)||
           object(rows+8*j)!=cache.states[i]||bridge::pool.at(j)!=bridge::temporary.seats[j].owner.client||
           bridge::pool.members[j]!=bridge::temporary.seats[j].owner.member)return false;
        const auto row=match+offline_seats::offset(tag);
        const unsigned side=flag(row+8),order=flag(row+9);
        if(object(row)!=j||side!=(i&1)||order<1||order>4||tag!=side+2*(order-1))return false;
        seen|=1u<<tag;
        cache.tags[i]=tag;
        digits[i]=static_cast<char>('0'+tag);
        fprintf(f,"TEAM_PICK\t%u\t%u\t%u\t%u\n",i,side,order,tag);
    }
    if(seen!=255||!tableOK(f,m,pc,false,true)||!bridge::pool.matchActivated(match))return false;
    FILE* transfer=nullptr;
    if(_wfopen_s(&transfer,datafile,L"ab"))return false;
    const auto written=fprintf(transfer,"\nTEAMS %s\n",digits);
    if(fclose(transfer)!=0 || written!=16)return false;
    cache.seatMode=m;
    return true;
}
}
