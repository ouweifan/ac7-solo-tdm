// Within local_actor. Read-only with respect to the game. Never follow result
// rows or log identifiers. Keep only aggregate counters between checkpoints.
namespace settlement {
#include "result-input.inc"
struct Record {
    seat_counts::Runs counts{};
    Intake stream{};
    unsigned total{},gap{},last{},unavailable{},tables{},pending{},ended{},notDefault{},invalid{};
};
struct Observation {
    unsigned first{},firstMax{},second{},secondMax{},endBit{},allOnes{},valid{};
};
struct Session { unsigned round{}; Record events[3]{}; } static history;
static Observation view(){
    const auto& t=trial;
    const auto m=t.mode;
    if(!t.armed || !isolated(m,table()) || object(t.world+0xf0)!=m ||
       object(t.b+0x40)!=bridge::room.client || !offline_snapshot::available(m,0x17c8))return {};
    return {offline_snapshot::value(m+0x1708),offline_snapshot::value(m+0x170c),
        offline_snapshot::value(m+0xf48),offline_snapshot::value(m+0xf4c),
        flag(m+0xac8),object(m+0x16b8)==UINTPTR_MAX?1u:0u,1u};
}
static void sample(unsigned which){
    if(!which && trial.ticks==1){history={};history.round=roundNumber;}
    auto& r=history.events[which];
    ++r.total;
    if(trial.ticks!=r.last+1)++r.gap;
    r.last=trial.ticks;
    const auto v=view();
    seat_counts::Point point{};
    const bool measured=v.valid && seat_counts::capture(trial.mode,trial.a,point);
    r.counts.push(trial.ticks,point,measured);
    if(!v.valid){++r.unavailable;return;}
    if(!which && trial.ticks==1)playerHits.begin(roundNumber,pilotPoint(snapshotInput()));
    r.stream.observe();
    if(v.first>v.firstMax || v.second>v.secondMax || v.firstMax>4096 || v.secondMax>4096)++r.invalid;
    if(v.first || v.second)++r.tables;
    if(v.firstMax || v.secondMax)++r.pending;
    if(v.endBit)++r.ended;
    if(!v.allOnes)++r.notDefault;
}
static void report(const char* kind){
    if(trial.thread!=GetCurrentThreadId() || !trial.armed || history.round!=roundNumber)return;
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return;
    traceInput(f,kind,0);
    const auto v=view();
    fprintf(f,"RESULT_EDGE\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        roundNumber,kind,trial.ticks,v.valid,v.first,v.firstMax,v.second,v.secondMax,v.endBit,v.allOnes);
    for(unsigned j=0;j<3;++j){
        const auto& r=history.events[j];
        r.stream.report(f,kind,j);
        if(!std::strcmp(kind,"release"))r.counts.report(f,j);
        fprintf(f,"RESULT_SPAN\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            roundNumber,kind,j,r.total,r.last,r.gap,r.unavailable,r.invalid,r.tables,r.pending,r.ended,r.notDefault);
    }
    fclose(f);
}
}
