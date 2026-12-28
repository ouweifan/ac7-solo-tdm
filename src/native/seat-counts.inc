// Scalars only. All function callers validate a local TDM instance first.
namespace seat_counts {
struct Point {
    unsigned human,bots,players,local,results,filtered,lookup,tableReady;
    bool operator==(const Point& b)const{
        return human==b.human && bots==b.bots && players==b.players && local==b.local &&
            results==b.results && filtered==b.filtered && lookup==b.lookup && tableReady==b.tableReady;
    }
};
static bool capture(uintptr_t m,uintptr_t a,Point& out){
    using namespace offline_snapshot;
    if(!available(m,0x17c8) || !available(a,0x390))return false;
    const auto gs=object(m+0x3c0);
    if(!available(gs,0x390) || object(gs)!=base+0x2588b98)return false;
    out={value(m+0x408),value(m+0x40c),value(gs+0x388),value(a+0x388),
        value(m+0x1708),value(m+0xf48),value(m+0xb48),unsigned(object(m+0xad0)!=0)};
    return out.players<=value(gs+0x38c) && out.players<=8 && object(m+0x3c0)==gs;
}
static void edge(FILE* f,const char* label,unsigned id,uintptr_t m,uintptr_t a){
    Point p{};
    if(!capture(m,a,p)){fprintf(f,"COUNT_GAP\t%s\t%u\n",label,id);return;}
    fprintf(f,"COUNT_POINT\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        label,id,p.human,p.bots,p.players,p.local,p.results,p.filtered,p.lookup,p.tableReady);
}
// No heap allocations, log I/O or object references retained in tick callbacks.
struct Runs {
    struct Run {Point p; unsigned begin,end;};
    Run item[64]{};
    unsigned n{},lost{},calls{};
    void push(unsigned tick,const Point& p,bool ok){
        ++calls;
        if(!ok || tick!=calls){++lost;return;}
        if(n && item[n-1].p==p && item[n-1].end+1==tick){item[n-1].end=tick;return;}
        if(n==64){++lost;return;}
        item[n++]={p,tick,tick};
    }
    void report(FILE* f,unsigned where) const{
        fprintf(f,"COUNT_COVER\t%u\t%u\t%u\t%u\n",where,calls,lost,n);
        for(unsigned j=0;j<n;j++){
            const auto& r=item[j];
            const auto& p=r.p;
            fprintf(f,"COUNT_RUN\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                    where,r.begin,r.end,p.human,p.bots,p.players,p.local,p.results,p.filtered,p.lookup,p.tableReady);
        }
    }
};
}
