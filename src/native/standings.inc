// Stock team and combined sorts on detached, local points only.
// No registration, names, IDs, network state, or persistent game records.
#include "bound-board.inc"
namespace standings {
struct Row { unsigned char before[16]; int points; unsigned char after[60]; };
static_assert(sizeof(Row)==80);
static const auto output=AC7_FILE(L"sorted.tmp");
static bool ready(){
    using namespace local_actor;
    return trial.armed && !trial.ticking && countdown::timer.done && !countdown::timer.active &&
           sides::enabled && isolated(trial.mode,table()) && GetTickCount64()-trial.started<limitMs &&
           object(trial.world+0xf0)==trial.mode;
}
struct LiveRead {
    bool ok(uintptr_t at,unsigned n){return at && readable(at,n);}
    bool kind(uintptr_t at,unsigned v){return object(at)==base+v;}
    uintptr_t ptr(uintptr_t at){return object(at);}
    unsigned word(uintptr_t at){unsigned n;std::memcpy(&n,reinterpret_cast<const void*>(at),sizeof n);return n;}
};
static unsigned readSeats(uintptr_t m, board::Snapshot& s){
    using namespace local_actor;
    if(trial.thread!=GetCurrentThreadId() || !m || m!=trial.mode ||
       cache.seatMode!=m || cache.sideRound!=roundNumber || cache.activeRound!=roundNumber)return 20;
    board::Link links[8]{};
    for(unsigned i=0;i<8;i++)
        links[i]={cache.states[i],i?cache.registered[i-1]:cache.pilot,sides::roster[i],cache.mapped[i]};
    LiveRead read;
    return board::collect(read,m,links,s);
}
static bool capture(FILE* f,bool first,unsigned left,unsigned right,board::Snapshot& s){
    using namespace local_actor;
    if(!ready() || trial.thread!=GetCurrentThreadId() || !roundNumber ||
       cache.seatMode!=trial.mode || cache.sideRound!=roundNumber || cache.activeRound!=roundNumber ||
       !bridge::owns(trial.a) || !flightPhase(trial) || object(trial.b+0x40)!=bridge::room.client)return false;
    auto code=readSeats(trial.mode,s);
    if(!code && (s.totals[0]!=left || s.totals[1]!=right))code=12;
    if(!code && !first && (cache.boardRound!=roundNumber || !board::same(s,cache.boardScore)))code=13;
    if(!code && first && cache.boardRound)code=14;
    if(!code && first){
        std::memcpy(cache.boardScore,s.scores,sizeof(s.scores));
        cache.boardRound=roundNumber;
    }
    if(f){
        fprintf(f,"BOUND_BOARD\t%u\t%s\t%u\t%u\t%u\t",roundNumber,first?"decision":"display",code,s.totals[0],s.totals[1]);
        for(unsigned i=0;i<8;i++)fprintf(f,"%u",s.order[i]);
        for(unsigned i=0;i<8;i++)fprintf(f,"\t%u",s.scores[i]);
        fputc('\n',f);
    }
    return code==0;
}
}
extern "C" __declspec(dllexport) int rankLocal(lua_State*){
    using namespace standings;
    if(!ready() || !cache.shown || !cache.activeRound || cache.activeRound!=roundNumber ||
       cache.decisionRound!=roundNumber || cache.event<11 || cache.event>13)return 0;
    board::Snapshot actual{};
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return 0;
    const bool bound=capture(f,false,cache.alpha,cache.bravo,actual);
    if(!bound)fprintf(f,"BOARD_UNAVAILABLE\tdisplay\n");
    fclose(f);f=nullptr;
    if(!bound || !ready())return 0;
    Row rows[2][4]{};
    for(unsigned i=0;i<8;++i)rows[cache.mapped[i]][i/2].points=int(actual.scores[i]);
    using Sort=void(*)(Row*,long long,unsigned char,void*);
    unsigned char scratch[16]{};
    // Same two passes as the observed TDM ranking path (5A8827 and 5A886F).
    // Keep the team order for display. The combined list contains no IDs.
    const auto order=reinterpret_cast<Sort>(base+0x542eb0);
    Row merged[8]{};
    unsigned n=0;
    for(auto& group:rows){
        order(group,4,0,scratch);
        for(const auto& row:group)merged[n++].points=row.points;
    }
    if(n!=8 || !ready())return 0;
    order(merged,8,0,scratch);
    for(unsigned i=1;i<8;++i)if(merged[i].points>merged[i-1].points)return 0;
    if(!ready() || _wfopen_s(&f,output,L"wb"))return 0;
    fprintf(f,"RESULT %u %u %u %u\n",cache.decisionRound,cache.alpha,cache.bravo,cache.event);
    fprintf(f,"SEATS");
    for(auto points:actual.scores)fprintf(f," %u",points);
    fputc('\n',f);
    for(auto& group:rows)for(auto& row:group)fprintf(f,"%d\n",row.points);
    fprintf(f,"ALL\n");
    for(const auto& row:merged)fprintf(f,"%d\n",row.points);
    fclose(f);
    return 0;
}
