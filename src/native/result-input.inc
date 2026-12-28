// In settlement. Validate three independent RIP-relative references to
// the existing collector. Read only its scalar flag and the list header.
// Never dereference the row pointer, call the accessor or request a result.
static bool targetIs(uintptr_t rva,unsigned char reg,uintptr_t expected){
    if(!offline_snapshot::available(base+rva,7))return false;
    const auto pc=reinterpret_cast<const unsigned char*>(base+rva);
    if(pc[0]!=0x48 || pc[1]!=0x8d || pc[2]!=reg)return false;
    int32_t disp{};
    std::memcpy(&disp,pc+3,4);
    return static_cast<int64_t>(rva)+7+disp==static_cast<int64_t>(expected);
}
enum class ReadStatus:unsigned {
    ready, guardZero, guardBusy, referenceMismatch, inaccessible,
    badFlag, badLength, badCapacity, unstable, badRoster, limit
};
struct Inputs {
    ReadStatus state{ReadStatus::inaccessible};
    unsigned members{},capacity{},length{},reserved{},processed{};
};
static Inputs snapshotInput(){
    using namespace offline_snapshot;
    Inputs v{};
    constexpr uintptr_t point=0x3a4b5c0;
    const auto p=base+point,guard=base+0x3a4b8e8;
    if(!available(trial.a,0x390))return v;
    v.members=value(trial.a+0x388);
    v.capacity=value(trial.a+0x38c);
    if(v.members>v.capacity || v.capacity>256){v.state=ReadStatus::badRoster;return v;}
    if(!targetIs(0x3cc639,0x05,point) || !targetIs(0x3cc65b,0x1d,point) ||
       !targetIs(0x5a6d46,0x0d,point) || !targetIs(0x7f8da5,0x0d,point)){
        v.state=ReadStatus::referenceMismatch;return v;
    }
    if(!available(guard,4))return v;
    const auto epoch=reinterpret_cast<const volatile uint32_t*>(guard);
    const auto start=*epoch;
    if(!start){v.state=ReadStatus::guardZero;return v;}
    if(start==UINT32_MAX){v.state=ReadStatus::guardBusy;return v;}
    if(!available(p,0x140))return v;
    const unsigned ready=byteAt(p+0x20),n=value(p+0x138),cap=value(p+0x13c);
    if(*epoch!=start){v.state=ReadStatus::unstable;return v;}
    if(ready>1){v.state=ReadStatus::badFlag;return v;}
    if(n>cap){v.state=ReadStatus::badLength;return v;}
    if(cap>4096){v.state=ReadStatus::badCapacity;return v;}
    v.state=ReadStatus::ready;
    v.processed=ready;v.length=n;v.reserved=cap;
    return v;
}
// Called only at validated local gameplay boundaries. Withhold collector
// fields for every non-ready sample. No account, name or member data.
static bool tallyLayout(){
    // Confirm both INC dword [rdi+disp32] instructions in this release.
    constexpr unsigned char fields[]={0xff,0x87,0xa8,2,0,0,0xff,0x87,0xac,2,0,0};
    const auto a=base+0x5a1e4b;
    return offline_snapshot::available(a,sizeof fields) &&
        !std::memcmp(reinterpret_cast<const void*>(a),fields,sizeof fields);
}
#include "pilot-delta.inc"
static PilotDelta playerHits;
static PilotPoint pilotPoint(const Inputs& a){
    if(!bridge::owns(trial.a) || a.members!=8 || a.capacity<8 || a.capacity>256 || a.length || a.processed)return {};
    if(a.state==ReadStatus::guardZero)return {PilotPoint::dormant,0,0};
    constexpr uintptr_t point=0x3a4b5c0;
    const auto p=base+point;
    if(a.state!=ReadStatus::ready || !tallyLayout() || !offline_snapshot::available(p,0x2b0))return {};
    const unsigned part=offline_snapshot::value(p+0x2a8),all=offline_snapshot::value(p+0x2ac);
    if(part>all || all>100000 || snapshotInput().state!=ReadStatus::ready)return {};
    return {PilotPoint::active,part,all};
}
#include "native-accuracy.inc"
static void traceInput(FILE* f,const char* label,unsigned serial,unsigned source=8){
    if(!f || !trial.armed || !isolated(trial.mode,table()) || object(trial.b+0x40)!=bridge::room.client)return;
    const auto a=snapshotInput();
    // Bucket count only. Do not read a key or an entry in this map.
    if(a.state==ReadStatus::ready){
        const auto p=base+0x3a4b5c0+0x140;
        if(offline_snapshot::available(p,0x50)){
            const auto used=offline_snapshot::value(p+8),unused=offline_snapshot::value(p+0x34);
            if(used<=4096 && unused<=used && snapshotInput().state==ReadStatus::ready)
                fprintf(f,"EVALUATION_MAP\t%s\t%u\t%u\t%u\t%u\n",label,serial,used,unused,used-unused);
            else fprintf(f,"EVALUATION_INVALID\n");
        }
    }
    ::sampleParticipant(f,label,serial,trial.mode,trial.a,trial.b);
    accuracy(f,label,serial,a);
    if(source<8)playerHits.read(roundNumber,serial,source,std::strcmp(label,"after")==0,pilotPoint(a));
    fprintf(f,"INPUT_AT\t%u\t%s\t%u\t%u\t%llu\t%u\t%u\t%u",
            roundNumber,label,serial,trial.ticks,GetTickCount64()-trial.started,
            static_cast<unsigned>(a.state),a.members,a.capacity);
    if(a.state==ReadStatus::ready)fprintf(f,"\t%u\t%u\t%u",a.length,a.reserved,a.processed);
    fputc('\n',f);
    fprintf(f,"PILOT_TALLY\t%u\t%s\t%u\t%u\t%u",roundNumber,label,serial,trial.ticks,static_cast<unsigned>(a.state));
    if(a.state==ReadStatus::ready){
        constexpr uintptr_t point=0x3a4b5c0;
        const auto p=base+point;
        if(tallyLayout() && offline_snapshot::available(p,0x2b0)){
            const unsigned part=offline_snapshot::value(p+0x2a8),all=offline_snapshot::value(p+0x2ac);
            if(part<=all && all<=100000)fprintf(f,"\t%u\t%u",part,all);
            else fprintf(f,"\toutside");
        }else fprintf(f,"\tunavailable");
    }
    fputc('\n',f);
}
struct Intake {
    unsigned total{},bad{},nonempty{},allocated{},processed{},host{},peak{},maxCap{},changed{},last{},first{};
    unsigned bin[static_cast<unsigned>(ReadStatus::limit)]{};
    unsigned firstValid{},lastInvalid{},switches{},previous{},members{},reserved{},emptyBoth{};
    void observe(){
        ++total;
        const auto a=snapshotInput();
        const unsigned reason=static_cast<unsigned>(a.state);
        ++bin[reason];
        if(total>1 && reason!=previous)++switches;
        previous=reason;
        if(a.members)++members;
        if(a.capacity)++reserved;
        if(a.state!=ReadStatus::ready){++bad;lastInvalid=total;return;}
        const auto n=a.length,cap=a.reserved,ready=a.processed;
        if(!a.members && !n)++emptyBoth;
        if(n)++nonempty;
        if(cap)++allocated;
        if(ready)++processed;
        if(object(trial.b+0x40))++host;
        if(n>peak)peak=n;
        if(cap>maxCap)maxCap=cap;
        const auto code=(cap<<16)|(n<<1)|ready;
        if(!firstValid){firstValid=total;first=code;}
        else if(code!=last)++changed;
        last=code;
    }
    void report(FILE* f,const char* phase,unsigned j) const {
        fprintf(f,"INPUT_CHECK\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u",roundNumber,phase,j,
                total,firstValid,lastInvalid,switches,members,reserved,emptyBoth);
        for(auto v:bin)fprintf(f,"\t%u",v);
        fputc('\n',f);
        fprintf(f,"INTAKE_SPAN\t%u\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
          roundNumber,phase,j,total,bad,nonempty,allocated,processed,host,peak,maxCap,changed,first,last);
    }
};
