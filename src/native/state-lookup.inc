namespace lookup {
struct Index {
    unsigned seq{},sample{};
    uintptr_t members[8]{};
};
static Index last;
static void reset(){last={};}
static unsigned pilot(unsigned j){
    if(j>=8 || last.seq!=roundNumber || !last.sample || !last.members[j])return 8;
    for(unsigned i=0;i<8;++i){
        const auto& a=team.people[i];
        if(a.record==last.members[j] && a.index==j && cache.states[i]==a.state)return i;
    }
    return 8;
}
static bool refresh(FILE* f,uintptr_t m,uintptr_t p,const board::Snapshot& b,unsigned sample,uintptr_t t){
    if(!verifiedReaders || !isolatedHere(m,p) || sample!=last.sample+1 ||
       (last.sample && last.seq!=roundNumber))return false;
    const auto gs=object(m+0x3c0);
    if(!readable(gs,0x390) || number(gs+0x388)!=8 || number(gs+0x38c)<8)return false;
    const auto data=object(gs+0x380);
    if(!readable(data,64))return false;
    Index next{roundNumber,sample,{}};
    unsigned members=0,states=0,active=0,seen=0;
    for(unsigned j=0;j<8;j++){
        const auto i=b.order[j];
        if(i>=8 || (seen&(1u<<i)) || !current(i))return false;
        seen|=1u<<i;
        const auto& a=team.people[i];
        const auto state=object(data+8*j);
        if(a.index!=j || !readable(a.controller,0x390) || object(a.controller+0x388)!=state ||
            a.state!=state || !readable(state,0x36c) || object(state)!=base+0x2590078)return false;
        for(unsigned k=0;k<j;k++)if(object(data+8*k)==state)return false;
        states|=1u<<j;
        next.members[j]=seatMember(j);
        if(!next.members[j] || next.members[j]!=a.record ||
           (last.sample && next.members[j]!=last.members[j]))return false;
        members|=1u<<j;
        if(number(a.record+0x14)==3 && object(a.record+0x18)==bridge::pool.session())active|=1u<<j;
    }
    fprintf(f,"ROOM_ROSTER\t%u\t%llu\t%u\t%u\t%u\t%u\n",roundNumber,t,sample,members,states,active);
    if(active!=255 || members!=255 || states!=255 || seen!=255 || !isolatedHere(m,p))return false;
    last=next;
    return true;
}
}
