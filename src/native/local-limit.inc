// The menu proof only compares pointers, never dereferences file input.
extern "C" __declspec(dllexport) int verifyRules(lua_State*){
    FILE* f=nullptr;
    if(_wfopen_s(&f,datafile,L"rb"))return 0;
    uintptr_t time{},goal{};
    const int got=fscanf_s(f,"%llx %llx",&time,&goal);
    fclose(f);
    if(got!=2 || !time || !goal || time==goal || local_actor::trial.armed)return 0;
    bool verified=false;
    __try{
        const auto catalog=object(base+0x3a59b20);
        verified=readable(catalog,0x6b0) && object(catalog+0xd0)==time && object(catalog+0xd8)==goal;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
    if(!_wfopen_s(&f,datafile,L"wb")){
        fputs(verified?"verified\n":"unconfirmed\n",f);
        fclose(f);
    }
    return 0;
}
static void pointLimit(FILE* f,const uintptr_t* data){
    using namespace local_actor;
    auto& timer=countdown::timer;
    const auto m=data[0],t=data[1],a=data[31],b=data[32];
    if(!timer.active || timer.done || trial.thread!=GetCurrentThreadId() || trial.ticking ||
       path::nested || m!=trial.mode || cache.seatMode!=m || cache.activeRound!=roundNumber ||
       !sides::enabled || t<8000 || t>=zeroMs || t%500 || (a<250000 && b<250000) ||
       a>999999 || b>999999 || !countdown::eligible(m))return;
    for(unsigned i=0;i<8;++i)if(data[2+3*i]!=sides::roster[i])return;
    countdown::finish(m,true);
    if(timer.last!=0)return;
    timer.byScore=true;
    zeroMs=t;
    limitMs=t+27100;
    fprintf(f,"POINT_LIMIT\t%llu\t%llu\t%llu\n",t,a,b);
}
