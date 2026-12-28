// Read AC7's five existing per-pilot scalar counters. Never initialize or reset them.
// On 9855922 the test HUD reads non-gun shots separately from its accuracy divisor.
static bool statsWidgetLayout(){
    const auto slot=base+0x283cf18+90*8;
    MEMORY_BASIC_INFORMATION info{};
    if(!VirtualQuery(reinterpret_cast<const void*>(slot),&info,sizeof info) ||
       info.State!=MEM_COMMIT || info.Type!=MEM_IMAGE || info.AllocationBase!=reinterpret_cast<void*>(base) ||
       (info.Protect&0xff)!=PAGE_READONLY || (info.Protect&PAGE_GUARD) ||
       slot+8>reinterpret_cast<uintptr_t>(info.BaseAddress)+info.RegionSize)return false;
    return object(slot)==base+0x7553b0;
}
static void accuracy(FILE* file,const char* label,unsigned point,const Inputs& a){
    if(!file || !trial.armed || trial.thread!=GetCurrentThreadId() || !isolated(trial.mode,table()) ||
       object(trial.b+0x40)!=bridge::room.client || !bridge::owns(trial.a))return;
    const auto emit=[&](const char* state){
        fprintf(file,"WEAPON_STATS\t%u\t%s\t%u\t%u\t%s\n",roundNumber,label,point,trial.ticks,state);
    };
    if(!bridge::owns(trial.a) || a.members!=8 || a.capacity<8 || a.capacity>256 || a.length || a.processed){emit("invalid");return;}
    if(a.state==ReadStatus::guardZero){emit("dormant");return;}
    const auto p=base+0x3a4b5c0;
    if(a.state!=ReadStatus::ready){emit("collector");return;}
    if(!tallyLayout()){emit("layout");return;}
    if(!offline_snapshot::available(p,0x2b0)){emit("range");return;}
    if(!statsWidgetLayout()){emit("widget");return;}
    const auto epoch=reinterpret_cast<const volatile unsigned*>(base+0x3a4b8e8);
    const auto start=*epoch;
    // Sample only the native collector binding, initialization flag and header counts.
    // No object addresses or member records leave this process.
    const auto bound=object(p+0x28);
    const unsigned attached=!bound?0:bound==trial.gi?1:2;
    const unsigned ready=offline_snapshot::byteAt(p+0x240);
    const unsigned ranks=offline_snapshot::value(p+0x38);
    const unsigned slots=offline_snapshot::value(p+0x88),holes=offline_snapshot::value(p+0xb4);
    const unsigned used=offline_snapshot::value(p+0x148),freeSlots=offline_snapshot::value(p+0x174);
    constexpr unsigned offsets[]={0x270,0x274,0x278,0x2a8,0x2ac};
    unsigned v[5]{};
    for(unsigned i=0;i<5;++i){
        v[i]=offline_snapshot::value(p+offsets[i]);
        if(v[i]>1000000u){emit("bounds");return;}
    }
    const auto b=snapshotInput();
    if(!start || start==UINT32_MAX || *epoch!=start || b.state!=ReadStatus::ready ||
       b.members!=a.members || b.capacity!=a.capacity || b.length!=a.length || b.reserved!=a.reserved || b.processed!=a.processed){emit("changed");return;}
    if(!trial.gi || object(trial.mode+0x450)!=trial.gi || object(p+0x28)!=bound ||
        offline_snapshot::byteAt(p+0x240)!=ready || ready>1 ||
        ranks>4096 || slots>4096 || holes>slots || used>4096 || freeSlots>used || *epoch!=start){
        fprintf(file,"RULE_GAP\t%u\t%s\t%u\t%u\n",roundNumber,label,point,trial.ticks);
    }else{
        fprintf(file,"RULE_STATE\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            roundNumber,label,point,trial.ticks,attached,ready,ranks,slots,holes,used,freeSlots);
    }
    fprintf(file,"WEAPON_STATS\t%u\t%s\t%u\t%u\tactive\t%u\t%u\t%u\t%u\t%u\n",
        roundNumber,label,point,trial.ticks,v[0],v[1],v[2],v[3],v[4]);
}
