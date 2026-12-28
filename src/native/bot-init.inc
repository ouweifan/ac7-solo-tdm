// Standalone only. GameMode's stock non-player initialization finds a start
// for this real controller and accounts for it. Never assign NumBots or IDs.
namespace bots {
static unsigned init(FILE* f,const uintptr_t* row){
    const auto m=row[0],w=row[1],gi=row[2],pc=row[3],ai=row[4],state=row[5],cls=row[6],defaults=row[7],i=row[8];
    if(i<1 || i>7 || !cache.calls || local_actor::trial.armed || cache.registered[i-1])return 1;
    for(unsigned k=0;k<7;++k)if(cache.registered[k]==ai || ((k<i-1)!=(cache.registered[k]!=0)))return 2;
    if(!readable(m,0x17c8) || object(m)!=base+0x2645ea0 ||
       object(object(m)+252*8)!=base+0x179dff0 || object(object(m)+254*8)!=base+0x17a4b40 ||
       !readable(w,0x148) || object(w+0xf0)!=m || object(w+0x140)!=gi ||
       !readable(gi,0x38) || !readable(object(gi+0x30),8) || flag(object(gi+0x30))!=1 ||
       (object(m+0x450) && object(m+0x450)!=gi) || object(m+0x478) ||
       !readable(pc,0x390) || !object(pc+0x388) || object(pc+0x370))return 3;
    // Native loading can attach these references before RestartPlayer.
    // Each field must be empty or already refer to this exact match.
    const auto a=object(base+0x3a5f378);
    if(i==1&&readable(a,0x870)){
        auto r=object(a+0x68);
        fprintf(f,"PRIMARY_INIT\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
                flag(a+0x1e0),unsigned(object(a+0x80)==m),unsigned(object(a+0x78)==gi),
                unsigned(bridge::primary(a,r)),unsigned(bridge::owns(a)),
                flag(a+0x860),flag(a+0x861),flag(a+0x863),flag(a+0x6cb));
        fflush(f);
    }
    if(!readable(a,0x870) || object(a)!=base+0x263fbc8 || object(a+0x78)!=gi ||
       (object(a+0x80)&&object(a+0x80)!=m) || (object(m+0xa90)&&object(m+0xa90)!=a))return 4;
    const auto b=object(a+0x68);
    if(object(m+0xa98)&&object(m+0xa98)!=b)return 4;
    if(!readable(b,0x48) || !bridge::primary(a,b) ||
       !object(b+0x28) || !bridge::stagingHost(a) || flag(a+0x860) ||
       flag(a+0x861) || flag(a+0x863) || flag(a+0x6cb))return 4;
    if(!readable(ai,0x410) || !readable(defaults,0x410) || !readable(cls,0x98) || ai==defaults ||
       object(ai)!=object(defaults) || object(ai+0x10)!=cls || object(defaults+0x10)!=cls ||
       object(ai+0x370) || (flag(ai+0x3a4)&2) || object(ai+0x388)!=state || !readable(state,0x3a0) ||
       pc==ai || object(pc+0x388)==state)return 5;
    if(small(m+0x408)!=1 || small(m+0x40c)!=i-1 || small(m+0x404) || small(m+0x414))return 6;
    fprintf(f,"EARLY_SAFE\t%llu\t%u\t%u\t%u\t%u\n",i,object(m+0x450)!=0,
        object(m+0xa90)!=0,object(m+0x478)!=0,object(pc+0x370)!=0);
    fprintf(f,"INIT_BEGIN\t%llu\t%u\n",i,small(m+0x40c));
    fflush(f);
    if(i==7)level_observer::remember(w,m,gi,a,b);
    level_observer::sample(f,"bot",i,w,m,gi);
    using Initialize=void(*)(uintptr_t,uintptr_t);
    sampleParticipant(f,"initPre",static_cast<unsigned>(i),m,a,b);
    reinterpret_cast<Initialize>(base+0x179dff0)(m,ai);
    sampleParticipant(f,"initPost",static_cast<unsigned>(i),m,a,b);
    fprintf(f,"AFTER_EARLY\t%llu\t%u\t%u\t%u\t%u\t%u\n",i,object(m+0x450)==gi,
        object(m+0xa90)!=0,object(m+0xa98)!=0,object(m+0x478)!=0,object(pc+0x370)!=0);
    fprintf(f,"INIT_END\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\n",i,small(m+0x40c),small(m+0x408),
        small(m+0x414),object(ai+0x388)==state,object(ai+0x370)!=0,object(a+0x3a0)!=0);
    if(small(m+0x40c)!=i || object(ai+0x388)!=state || object(ai+0x370) || !bridge::owns(a))return 7;
    if(i==7 && !object(pc+0x370) && (!object(a+0x80)||object(a+0x80)==m) && bridge::stagingHost(a) &&
       object(w+0xf0)==m && object(w+0x140)==gi && object(a+0x78)==gi && object(b+0x28) &&
       small(b+0x34)==8 && bridge::owns(a))part_trial::begin(f,m,gi);
    cache.registered[i-1]=ai;
    return 0;
}
}
extern "C" __declspec(dllexport) int initBot(lua_State*){
    FILE* f=nullptr;
    if(_wfopen_s(&f,datafile,L"rb"))return 0;
    uintptr_t row[9]{};
    unsigned n=0;
    while(n<9 && fscanf_s(f,"%llx",&row[n])==1)++n;
    fclose(f);
    if(n!=9 || openEvidence(&f,logfile))return 0;
    const auto reason=bots::init(f,row);
    if(!reason && row[8]==7)fprintf(f,"TEAM_PLAN\t%u\n",local_result::plan(f,row[0],row[3])?1u:0u);
    if(reason)fprintf(f,"INIT_REFUSED\t%u\n",reason);
    fclose(f);
    return 0;
}
