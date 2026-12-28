// The input to the offline ranking is the live UE roster. Keep only scalar
// scores for the second read. No engine references are carried into a new world.
namespace board {
struct Snapshot {
    unsigned scores[8]{},totals[2]{},order[8]{};
};
struct Link {
    uintptr_t state,controller,pawn;
    unsigned team;
};
template<class Read>
static unsigned collect(Read& read,uintptr_t m,const Link (&links)[8],Snapshot& out) {
    Snapshot current{};
    if(!read.ok(m,0x420) || read.word(m+0x408)!=1 || read.word(m+0x40c)!=7 || read.word(m+0x404))return 1;
    const auto gs=read.ptr(m+0x3c0);
    if(!read.ok(gs,0x390) || !read.kind(gs,0x2588b98) || read.word(gs+0x388)!=8 ||
       read.word(gs+0x38c)<8 || read.word(gs+0x38c)>256)return 2;
    const auto list=read.ptr(gs+0x380);
    if(!read.ok(list,64))return 3;
    unsigned mask=0;
    for(unsigned j=0;j<8;j++){
        const auto state=read.ptr(list+j*8);
        if(!read.ok(state,0x36c) || !read.kind(state,0x2590078))return 4;
        unsigned i=0;
        while(i<8 && links[i].state!=state)++i;
        if(i==8 || (mask&(1u<<i)))return 5;
        const auto& row=links[i];
        if(row.team!=(i%2))return 6;
        if(!read.ok(row.controller,0x390) || !read.ok(row.pawn,0x3a8) ||
           read.ptr(row.controller+0x370)!=row.pawn || read.ptr(row.controller+0x388)!=state ||
           read.ptr(row.pawn+0x3a0)!=row.controller || read.ptr(row.pawn+0x388)!=state)return 7;
        const auto bits=read.word(state+0x368);
        float value{};
        static_assert(sizeof(bits)==sizeof(value));
        std::memcpy(&value,&bits,sizeof(value));
        if(!(value>=0 && value<=999999) || float(unsigned(value))!=value)return 8;
        current.scores[i]=unsigned(value);
        current.totals[row.team]+=current.scores[i];
        current.order[j]=i;
        mask|=1u<<i;
    }
    if(mask!=255 || read.ptr(m+0x3c0)!=gs || read.ptr(gs+0x380)!=list ||
       read.word(gs+0x388)!=8)return 9;
    for(unsigned j=0;j<8;j++){
        const auto i=current.order[j];
        const auto state=links[i].state;
        if(read.ptr(list+j*8)!=state)return 10;
        const auto bits=read.word(state+0x368);
        float value{};std::memcpy(&value,&bits,sizeof(value));
        if(value!=float(current.scores[i]))return 11;
    }
    out=current;return 0;
}
// Cross-check each sample from the actual game roster. Do not accept a nonzero
// first sample, a score moving backwards or a changed roster from another round.
struct Series {
    unsigned round{},samples{},last[8]{};
    unsigned accept(unsigned current,const Snapshot& s,unsigned left,unsigned right) {
        if(!current || (samples && round!=current) || (!samples && round))return 15;
        if(s.totals[0]!=left || s.totals[1]!=right)return 16;
        unsigned totals[2]{};
        for(unsigned i=0;i<8;i++){
            if(!samples && (s.scores[i] || last[i]))return 17;
            if(s.scores[i]<last[i] || s.scores[i]>999999)return 18;
            totals[i%2]+=s.scores[i];
        }
        if(totals[0]!=left || totals[1]!=right)return 19;
        round=current;
        ++samples;
        std::memcpy(last,s.scores,sizeof last);
        return 0;
    }
};
static bool same(const Snapshot& s,const unsigned (&prior)[8]){
    for(unsigned i=0;i<8;i++)if(s.scores[i]!=prior[i])return false;
    return true;
}
}
