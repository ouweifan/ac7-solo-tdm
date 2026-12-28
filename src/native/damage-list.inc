static bool scoreIsLocal(){
    using namespace local_actor;
    const auto m=trial.mode;
    if(!isolated(m,table()))return false;
    const auto session=object(m+0x3b8);
    if(!readable(session,0x380) || object(session)!=base+0x2d62280 ||
       object(object(session)+222*8)!=base+0x179a750 || object(object(session)+39*8)!=base+0x15632f0)return false;
    using World=uintptr_t(*)(uintptr_t);
    const auto w=reinterpret_cast<World>(base+0x15632f0)(session);
    if(w!=trial.world)return false;
    using GetInterface=uintptr_t(*)();
    const auto iface=reinterpret_cast<GetInterface>(base+0x189d010)();
    if(!readable(iface,0x28) || object(iface)!=base+0x3187a08 ||
       object(object(iface)+84*8)!=base+0x2151770)return false;
    using Exists=unsigned char(*)(uintptr_t,uintptr_t,uintptr_t);
    const auto present=reinterpret_cast<Exists>(base+0x2151770)(iface,w,object(session+0x378));
    return !present && isolated(m,table());
}
// Copy only confirmed local damage. Log sharing or missing trace lines cannot stall a round.
extern "C" __declspec(dllexport) int syncHits(lua_State*){
    using namespace local_actor;
    if(!trial.armed || trial.ticking || path::nested || !sides::enabled ||
       !isolated(trial.mode,table()) || path::used>maxHits)return 0;
    if(path::used && !scoreIsLocal())return 0;
    if(path::used)local_players::dispatchScore();
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"hits.tmp"),L"wb"))return 0;
    fprintf(f,"LEDGER\t%u\n",path::used);
    for(unsigned k=0;k<path::used;++k){
        const auto& h=path::applied[k];
        if(h.source>=8 || h.target>=8 || h.source%2==h.target%2 ||
           !(h.credited()>0 && h.credited()<=h.amount && path::weaponDose(h.amount) && h.credited()<=200) ||
           h.life>path::life[h.target])break;
        fprintf(f,"DAMAGE\t%u\t%u\t%u\t%.3f\t%u\t%d\t%.9f\t%.9f",k+1,h.source,h.target,h.credited(),h.life,
                h.factors.basePoints,h.factors.cost,h.factors.placing);
        if(h.credit.valid){
            fputs("\tS10",f);
            for(auto value:h.credit.sums)fprintf(f,",%u",value);
        }
        fputc('\n',f);
    }
    fclose(f);
    return 0;
}

// The UI gets aggregate numbers only and independently checks all eight local rows.
extern "C" __declspec(dllexport) int syncPilot(lua_State*){
    using namespace local_actor;
    using namespace settlement;
    if(!trial.armed || trial.ticking || path::nested || !sides::enabled ||
       !countdown::timer.done || history.round!=roundNumber ||
       path::used>maxHits || !view().valid || !scoreIsLocal())return 0;
    const auto last=pilotPoint(snapshotInput());
    unsigned value{};
    if(!playerHits.finish(roundNumber,path::used,last,value))return 0;
    unsigned confirmed=0;
    for(unsigned k=0;k<path::used;++k){
        const auto& h=path::applied[k];
        if(h.source>=8 || h.target>=8 || h.source%2==h.target%2 ||
           !(h.credited()>0 && h.credited()<=h.amount && path::weaponDose(h.amount) && h.credited()<=200))return 0;
        if(!h.source)++confirmed;
    }
    if(confirmed!=value)return 0;
    char line[128]{};
    const int len=sprintf_s(line,"PILOT %u %u %u %u %u %u\n",roundNumber,path::used,
        static_cast<unsigned>(playerHits.first.state),playerHits.first.total,last.total,value);
    if(len<=0)return 0;
    const auto handle=CreateFileW(AC7_FILE(L"pilot-count.tmp"),
        GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(handle==INVALID_HANDLE_VALUE)return 0;
    DWORD n=0;
    WriteFile(handle,line,static_cast<DWORD>(len),&n,nullptr);
    CloseHandle(handle);
    return 0;
}
