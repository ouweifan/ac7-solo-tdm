// RCX = current session. Submission also receives &session.filters in RDX.
// Only this instance uses the table, never the executable's shared table.
constexpr Ref original=0x3051e78;
constexpr Ref methods[]={0x1d7bc00,0x1d91410,0x3b1b0,0x1d91720,0x1d91020,
    0x1d91470,0x1d914c0,0x1d91510,0x1d90cf0,0x1d90be0,0x1d91000,0x1d90b60,
    0x1d90b60,0x3b1b0,0x1d90fe0,0x1d91350,0x1d740c0,0x1d90f70,0x3b1b0,
    0x1d91ba0,0x1d91640,0x1d90f30,0x1d90800,0x1d91690,0x1d90c40};
static_assert(sizeof(methods)==25*8&&sizeof(Ref)==8);
struct Flight {unsigned airframe,weapon,parts[8];};
struct Run {
    LocalSnl snl;
    std::array<Flight,8> flights{};
    std::array<Pilot,7> pilots{};
    std::array<Ref,26> local{};
    Ref manager{},session{},mode{},self{};
    LR_Ticket ticket{};
    DWORD thread{};
    long long issued{};
    unsigned flightId{1},mapId{},stage{},submits{},polls{},created{};
    bool travelling{},finalized{},selected{},inside{},closed{},failed{},hostReady{};
    Admission claim{};
    Ref table()const noexcept {return reinterpret_cast<Ref>(local.data()+1);}
} run;
void log(const char* field,unsigned a=0,unsigned b=0,unsigned c=0,unsigned d=0)noexcept{
    FILE* f=nullptr;
    if(!_wfopen_s(&f,logPath,L"ab")){
        fprintf(f,"%s\t%u\t%u\t%u\t%u\n",field,a,b,c,d);
        fclose(f);
    }
}
long long token()noexcept{
    FILE* f=nullptr;
    if(_wfopen_s(&f,tokenPath,L"rt"))return 0;
    long long value=0;
    int n=fscanf_s(f,"TDM445 %lld",&value);
    fclose(f);
    const auto now=std::time(nullptr);
    return n==1&&value>0&&now>=value&&now-value<165?value:0;
}
bool enabled()noexcept{
    return run.thread==GetCurrentThreadId()&&run.issued&&!run.closed&&
        !run.failed&&(run.ticket||std::time(nullptr)-run.issued<720);
}
bool tableIsOurs(Ref s,Ref t)noexcept{
    return run.session==s && t==(run.selected?run.table():image+original);
}
bool sameMenu()noexcept{
    const auto m=run.manager,s=run.session,u=run.mode;
    return available(image+0x3a5f378,8)&&object(image+0x3a5f378)==m&&
           available(m,0x870)&&object(m)==image+0x263fbc8&&object(m+0x68)==s&&
           available(s,0x16c8)&&tableIsOurs(s,object(s))&&object(s+0x38)==run.self&&
           object(m+0x128)==s&&object(m+0x130)==run.self&&
           (run.travelling||(object(m+0x80)==u&&available(u,0x1050)&&object(u)==image+0x266fae0&&
           object(u+0xa90)==m&&object(u+0xa98)==s&&object(m+0x1b0)==u))&&
           !number(s+0x1580)&&!object(s+0x16c0)&&!object(s+0x15b8);
}
bool enter(Ref s)noexcept{
    return enabled()&&!run.inside&&run.selected&&run.session==s&&sameMenu();
}
struct Scope {
    Scope()noexcept{run.inside=true;}
    ~Scope(){run.inside=false;}
};
void report(const char* field)noexcept{
    if(!sameMenu()){log("SOURCE_LOST");return;}
    const auto s=run.session,m=run.manager;
    log(field,number(s+0x20),number(s+0x34),number(m+0x388),unsigned(object(m+0x3a0)!=0));
    log("OWNER",unsigned(object(s+0x40)==run.self),unsigned(object(m+0x868)==object(run.self+8)),
        unsigned(object(m+0x128)==s&&object(m+0x130)==run.self),number(s+0x1a8)&255);
}
#include "trace.inc"
#include "admit.inc"
unsigned char createLocal(Ref s,Ref filters)noexcept{
    log("CREATE_ENTRY",unsigned(GetCurrentThreadId()==run.thread),unsigned(s==run.session),unsigned(enabled()));
    if(!enter(s)||run.ticket||run.submits||filters!=s+0xc8)return 0;
    Scope guard;
    ++run.submits;
    log("CREATE_INPUT",number(s+0x20),number(s+0xd8),number(s+0x30),number(s+0x1a0));
    diagnostics(s);
    run.ticket=run.snl.submitTdm(s,filters,run.pilots,25000);
    log("SUBMITTED",unsigned(run.ticket!=0));
    return run.ticket?1:0;
}
void pollLocal(Ref s)noexcept{
    static volatile LONG entered=0;
    if(InterlockedCompareExchange(&entered,1,0)==0)
        log("POLL_ENTRY",unsigned(GetCurrentThreadId()==run.thread),unsigned(s==run.session),unsigned(enabled()));
    if(!enter(s))return;
    Scope guard;
    ++run.polls;
    if(run.polls==1)report("POLL");
    // Finishing a flight only closes debrief delivery. The room and
    // its confirmed clients keep servicing heartbeats between matches.
    if(!run.ticket||run.claim.ticket)return;
    Notice n{};
    const Update u=run.snl.poll(run.ticket,n);
    if(u==Update::waiting)return;
    if(u==Update::ready){
        if(!maintain()){log("CHANNEL_STOP",admitted,beats);run.failed=true;}
        return;
    }
    log("LOCAL_EVENT",unsigned(u),run.polls,number(s+0x20),number(s+0xd8));
    if(u==Update::created){
        const auto& r=n.created;
        if(run.created||r.ticket!=run.ticket||r.primary.session!=s||
           r.primary.embedded!=run.manager+0x110||r.primary.client!=run.self||
           r.capacity!=8||!r.filtered||r.filters.user[2]!=8||number(s+0x20)!=3||
           object(s+0x40)!=run.self||object(run.manager+0x3a0)||
           object(s+0x15b8)||object(s+0x16c0)||number(s+0x1580)||
           (number(s+0x1a8)&255)||(number(s+0x1578)&255)){
            run.failed=true;return;
        }
        ++run.created;
        // The local room actually exists. Notify SNL through its own common
        // completion path. No platform handle, lobby value or Steam callback.
        using Complete=void(*)(Ref);
        reinterpret_cast<Complete>(image+0x1d6cf00)(s);
        report("AFTER_CREATE");
        if(!sameMenu()||number(s+0x20)!=9)run.failed=true;
    }else if(u==Update::hostReady){
        run.hostReady=true;
        report("NATIVE_HOST");
    }else if(u==Update::join){
        run.claim=n.join;
        if(!admit(run.claim)){
            log("ADMISSION_STOP",n.join.seat,admitted);
            report("AFTER_STOP");
            run.failed=true;
            return;
        }
        run.claim={};
    }else if(u!=Update::ready){
        run.failed=true;
    }
}
bool selectLocal()noexcept{
    const Ref s=run.session,t=image+original;
    MEMORY_BASIC_INFORMATION page{};
    if(!enabled()||!sameMenu()||run.selected||run.stage!=3||run.issued!=token()||
       number(s+0x20)!=1||object(s+0x40)||number(s+0x34)||object(run.manager+0x3a0)||
       number(run.manager+0x388)||object(run.self+8)!=UINTPTR_MAX||
       !run.snl.ownsPrimary()||!available(t-8,26*8)||object(t-8)!=image+0x335c2a0||
       (s&7)||!VirtualQuery(reinterpret_cast<const void*>(s),&page,sizeof(page))||
       page.Type!=MEM_PRIVATE||page.Protect!=PAGE_READWRITE)return false;
    run.local[0]=object(t-8);
    for(unsigned i=0;i<25;++i){
        const auto proposed=object(t+i*8);
        if(proposed!=image+methods[i])return false;
        run.local[1+i]=proposed;
    }
    run.local[1+3]=reinterpret_cast<Ref>(&pollLocal);
    run.local[1+4]=reinterpret_cast<Ref>(&createLocal);
    // No code patching or page permission changes. Refuse any intervening
    // owner instead of chaining other modifications to this session.
    const auto before=InterlockedCompareExchangePointer(reinterpret_cast<PVOID volatile*>(s),
        reinterpret_cast<PVOID>(run.table()),reinterpret_cast<PVOID>(t));
    run.selected=reinterpret_cast<Ref>(before)==t;
    return run.selected;
}
bool finish()noexcept{
    if(run.thread!=GetCurrentThreadId()||run.inside||run.closed)return false;
    const auto s=run.session;
    const bool idle=run.selected&&sameMenu()&&number(s+0x20)==1&&
        !object(s+0x40)&&!number(s+0x34)&&!object(run.manager+0x3a0)&&!number(run.manager+0x388);
    if(run.ticket&&run.snl.leave(run.ticket)){
        Notice n{};
        const auto u=run.snl.poll(run.ticket,n);
        log("TERMINAL",unsigned(u),unsigned(n.terminal));
    }
    const bool clean=run.snl.close();
    run.closed=true;
    trace::stop();
    // Never hand an unfinished local request back to platform dispatch.
    // An active owner keeps all stock teardown functions during normal exit.
    if(idle){
        auto old=InterlockedCompareExchangePointer(reinterpret_cast<PVOID volatile*>(s),
            reinterpret_cast<PVOID>(image+original),reinterpret_cast<PVOID>(run.table()));
        if(reinterpret_cast<Ref>(old)==run.table())run.selected=false;
    }
    log("RELEASE",unsigned(clean),unsigned(run.selected),run.submits,run.polls);
    return clean;
}
