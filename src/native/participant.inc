// Snapshot only. No session calls, identities, row contents, or status writes.
// The first subobject is the stock embedded player. It is not an engine PlayerState.
static void sampleParticipant(FILE* f,const char* label,unsigned point,uintptr_t m,uintptr_t a,uintptr_t b){
    using namespace offline_snapshot;
    if(!f || !available(a,0x870) || object(a)!=base+0x263fbc8 || object(a+0x68)!=b ||
       !bridge::primary(a,b) || !bridge::owns(a) || object(a+0x80)!=m || !available(m,0x3c8) ||
       object(a+0x110)!=base+0x263b240 || object(a+0x2e8)!=base+0x263a840 ||
       object(a+0x1b8)!=base+0x263b140){
        if(f)fprintf(f,"PARTICIPANT_SKIPPED\t%s\t%u\n",label,point);
        return;
    }
    seat_counts::edge(f,label,point,m,a);
    fprintf(f,"LOCAL_EQUIP\t%s\t%u\t%u\t%u\t%u\t%u\n",label,point,value(a+0x248),value(a+0x24c),value(a+0x254),byteAt(a+0x280));
    const auto gs=object(m+0x3c0);
    unsigned count=99,typed=0,unique=0,shared=0,matchGS=0;
    if(available(gs,0x390)){
        matchGS=object(gs)==base+0x2588b98?1u:0u;
        const auto list=object(gs+0x380);
        const unsigned n=value(gs+0x388);
        if(n<=8 && n<=value(gs+0x38c) && (!n || available(list,8*n))){
            count=n;
            for(unsigned i=0;i<n;i++){
                const auto state=object(list+8*i);
                if(!available(state,0x28))continue;
                if(object(state)==base+0x2590078)++typed;
                if(state==a+0x110)++shared;
                unsigned j=0;
                while(j<i && object(list+j*8)!=state)++j;
                if(j==i)++unique;
            }
        }
    }
    fprintf(f,"PARTICIPANT\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        label,point,byteAt(a+0x1e0),byteAt(a+0x310),value(a+0x388),value(a+0x38c),
        unsigned(object(a+0x80)==m),unsigned(object(a+0x1b0)==m),byteAt(a+0x390),
        matchGS,count,typed,unique,shared);
}
