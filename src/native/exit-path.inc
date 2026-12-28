// Read-only values either side of native Tick. Record transitions and one
// periodic sample, never receiver addresses, user IDs or row payloads.
namespace exitPath {
struct Frame {
    unsigned spare{},inUse{},isolated{},pending{},nonempty{};
    unsigned faults{},errorFlag{},errorFour{},broadcastChanged{};
    unsigned phase{},ended{},slot{},seat{},keyMatch{},modeHost{},managerHost{};
    unsigned deadline{},suppress{},modeBit{},read{},reports{},processed{},tdm{},aRows{},bRows{};
};
static bool read(uintptr_t m, Frame& s){
    const auto a=trial.a,b=trial.b,q=bridge::pool.session();
    if(!trial.armed || trial.mode!=m || GetCurrentThreadId()!=trial.thread ||
       !readable(m,0x1800) || !readable(a,0x870) || !readable(b,0x48) ||
       object(m)!=table() || object(a+0x68)!=b || object(m+0xa90)!=a ||
       !bridge::owns(a) || !bridge::pool.matchActivated(bridge::room.match) || object(m+0xa98)!=q)return false;
    auto client=object(a+0x130),host=bridge::pool.members[0];
    if(!readable(client,16) || !readable(host,624) || !readable(object(m),0x948))return false;
    s.spare=bridge::value(q+0x610);
    s.inUse=bridge::value(q+0x630);
    s.isolated=bridge::pool.managed();
    if(s.isolated){
        for(unsigned i=1;i<8;++i){
            unsigned n=bridge::value(bridge::pool.at(i)+0x140);
            s.pending+=n;
            if(n)++s.nonempty;
        }
    }
    s.faults=bridge::pool.activationFaults(bridge::room.match);
    s.errorFlag=unsigned(flag(q+0x1a8)!=0);
    s.errorFour=unsigned(small(q+0x1ac)==4);
    s.phase=flag(a+0x1e0);s.ended=flag(m+0xac8);
    s.slot=object(object(m)+0x940)==base+0x59d080;
    s.seat=flag(host+0xd0);
    s.keyMatch=object(a+0x868)!=UINTPTR_MAX && object(client+8)==object(a+0x868);
    s.modeHost=object(q+0x38)!=0 && object(q+0x38)==object(q+0x40);
    s.managerHost=object(b+0x40)?(object(b+0x38)==object(b+0x40)?2:1):0;
    s.deadline=object(m+0xaa0)==UINTPTR_MAX?0:(object(m+0xaa0)?2:1);
    s.suppress=flag(a+0x6cd);s.modeBit=(small(m+0x460)>>3)&1;
    const auto input=settlement::snapshotInput();
    s.read=unsigned(input.state);s.reports=input.length;s.processed=input.processed;
    s.tdm=bridge::history(trial.gi);
    s.aRows=small(m+0x1708);s.bRows=small(m+0xf48);
    return true;
}
static void log(FILE* f,const char* tag,const Frame& s){
    fprintf(f,"LOCAL_QUEUES\t%u\t%s\t%u\t%u\n",trial.ticks,tag,s.nonempty,s.pending);
    fprintf(f,"LOCAL_POOL\t%u\t%s\t%u\t%u\t%u\n",trial.ticks,tag,s.spare,s.inUse,s.isolated);
    fprintf(f,"SESSION_PATH\t%u\t%s\t%u\t%u\t%u\t%u\n",trial.ticks,tag,s.faults,s.errorFlag,s.errorFour,s.broadcastChanged);
    fprintf(f,"EXIT_PATH\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
        trial.ticks,tag,s.phase,s.ended,s.slot,s.seat,s.keyMatch,s.modeHost,s.managerHost,s.deadline,
        s.suppress,s.modeBit,s.read,s.reports,s.processed,s.tdm,s.aRows,s.bRows);
}
static void observeTick(uintptr_t m,float dt){
    Frame before{},after{};
    const bool watch=(trial.ticks%240==0 || countdown::timer.done ||
        (countdown::timer.active && countdown::timer.elapsed+3.0>=countdown::timer.span));
    const bool valid=watch && read(m,before);
    const auto serial=valid?object(bridge::pool.session()+0x780):0;
    nativeTick(m,dt);
    if(!valid || !read(m,after))return;
    after.broadcastChanged=unsigned(serial!=object(bridge::pool.session()+0x780));
    if(trial.ticks%240 && !std::memcmp(&before,&after,sizeof before))return;
    FILE* f=nullptr;
    if(openEvidence(&f,logfile))return;
    log(f,"before",before);log(f,"after",after);
    fclose(f);
}
}
