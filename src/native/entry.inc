bool loadPlan(){
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"plan.tsv"),L"rt"))return false;
    long long seed=0;
    bool ok=fscanf_s(f,"%lld%u",&seed,&run.mapId)==2&&seed==run.issued&&run.mapId>=1&&run.mapId<=6;
    for(unsigned i=0;i<8&&ok;++i){
        auto& p=run.flights[i];
        unsigned slot=8;
        ok=fscanf_s(f,"%u%u%u",&slot,&p.airframe,&p.weapon)==3&&slot==i&&
           p.airframe>=100&&p.airframe<=147&&p.airframe!=144&&p.weapon<=2;
        for(auto& part:p.parts)ok=ok&&fscanf_s(f,"%u",&part)==1&&part<=140;
        if(i)run.pilots[i-1].descriptor=reinterpret_cast<Ref>(&p);
    }
    fclose(f);
    return ok;
}
bool step(unsigned n){
    if(n==1&&!run.stage&&!run.closed&&!run.failed&&!run.manager&&!run.thread){
        run.thread=GetCurrentThreadId();
        run.issued=token();
        if(!enabled()||!available(image+0x3a5f378,8))return false;
        run.manager=object(image+0x3a5f378);
        if(!available(run.manager,0x870)||object(run.manager)!=image+0x263fbc8)return false;
        run.session=object(run.manager+0x68);
        if(!available(run.session,0x16d0))return false;
        run.self=object(run.session+0x38);
        log("IDLE_OWNER",unsigned(object(run.self+8)==UINTPTR_MAX),unsigned(object(run.manager+0x90)!=0),unsigned(object(run.manager+0x380)!=0),unsigned(object(run.manager+0x1b0)==object(run.manager+0x80)));
        const bool ok=run.snl.attachIdle({available,object,number,enabled,tableIsOurs},image,run.manager);
        log("IDLE_ATTACH",unsigned(ok),number(run.session+0x20),number(run.session+0x34),number(run.manager+0x388));
        if(ok)run.stage=1;
        return ok;
    }
    if(n!=run.stage||run.closed)return false;
    if(!n){run.thread=GetCurrentThreadId();run.issued=token();}
    if(!enabled()||token()!=run.issued||!available(image+0x3a5f378,8))return false;
    const Ref m=object(image+0x3a5f378);
    if(!available(m,0x870)||object(m)!=image+0x263fbc8)return false;
    if(!n){
        run.manager=m;
        return run.snl.arm({available,object,number,enabled,tableIsOurs},image,m);
    }
    if(run.manager!=m)return false;
    const Ref s=object(m+0x68);
    if(!available(s,0x16c8))return false;
    if(n==1){
        run.session=s;run.self=object(s+0x38);
        return run.snl.attach();
    }
    if(run.session!=s||!run.snl.ownsPrimary())return false;
    if(n==2)return true;
    if(n!=3)return false;
    run.mode=object(m+0x80);
    if(!loadPlan()||!available(run.self,608)||!sameMenu()){
        log("NOT_IDLE",unsigned(loadPlan()),unsigned(available(run.self,608)),unsigned(sameMenu()));
        return false;
    }
    report("PREPARE");
    trace::start();
    if(!selectLocal())return false;
    log("SELECTED",unsigned(sameMenu()),unsigned(object(s)==run.table()));
    if(!sameMenu()||!run.snl.ownsPrimary())return false;
    // Same menu operation used by the game for a fixed-size TDM on the selected stage.
    // Only the primary has the local methods. No invitation, matchmaking
    // search, joined session, socket creation or platform call in this mod.
    using Submit=unsigned char(*)(Ref,unsigned,unsigned,unsigned,unsigned,unsigned,
        unsigned,unsigned,unsigned,unsigned,unsigned,unsigned*);
    unsigned detail=0;
    const auto ok=reinterpret_cast<Submit>(image+0x549880)(run.mode,1,run.mapId,0,0,8,
        1,1,0,0,0,&detail);
    log("MENU_RESULT",unsigned(ok),detail);
    report("AFTER_SUBMIT");
    diagnostics(s);
    return ok!=0;
}
int execute(unsigned n){
    __try{
        if(n<4){
            const bool ok=step(n);
            log("STEP",n,unsigned(ok));
            if(ok)++run.stage;
            else {run.failed=true;finish();}
        }else if(n==4){
            log("FRAME",run.stage,run.polls,run.submits,unsigned(run.failed));
            if(run.stage==4&&!run.closed)report("OBSERVE");
        }else if(n==5&&!run.closed){
            report("BEFORE_EXIT");
            finish();
        }
    }__except(EXCEPTION_EXECUTE_HANDLER){
        run.failed=true;
        log("FAULT",n,GetExceptionCode());
    }
    return 0;
}
}
extern "C" __declspec(dllexport) int onEngine(lua_State*){return execute(0);}
extern "C" __declspec(dllexport) int onInstance(lua_State*){return execute(1);}
extern "C" __declspec(dllexport) int onFirstMap(lua_State*){return execute(2);}
extern "C" __declspec(dllexport) int onStandalone(lua_State*){return execute(3);}
extern "C" __declspec(dllexport) int onObservation(lua_State*){return execute(4);}
extern "C" __declspec(dllexport) int onFinish(lua_State*){return execute(5);}
