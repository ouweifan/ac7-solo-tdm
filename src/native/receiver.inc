// AC7 9855922. The second local check in PlayerPlane's feedback routine
// (822919) dispatches BulletDamage, MissileDamage and their sounds. The
// earlier check (82288E) and the damage/health checks keep their stock result.
// Only the victim of one verified local TDM call is in scope. All storage
// outlives nested engine callbacks. No shared method or code page is written.
namespace receiver {
using Ref=uintptr_t;
using Local=unsigned char(*)(Ref);
static constexpr unsigned slots=361,localIndex=212;
static Ref methods[slots+1]{};
static const Ref originalPlane=base+0x2718f38;
static const auto originalQuery=reinterpret_cast<Local>(base+0x7f81b0);
static Ref target{};
static unsigned seat{},blocked{},calls{};
static bool ready{},failed{};
static Ref view(){return reinterpret_cast<Ref>(methods+1);}
__declspec(noinline) static unsigned char local(Ref p){
    const auto caller=reinterpret_cast<Ref>(_ReturnAddress());
    const auto normal=originalQuery(p);
    if(GetCurrentThreadId()!=trial.thread||!normal||!trial.armed||!nested||
       p!=target||!seat||seat>=8||sides::roster[seat]!=p||object(p)!=view()||
       object(trial.mode+0x478)==p||object(p+0x388)!=cache.states[seat])return normal;
    ++calls;
    if(caller==base+0x82291f){
        ++blocked;
        return 0;
    }
    return normal;
}
static bool prepare(){
    if(ready||failed)return ready;
    const unsigned char query[]={0xff,0x90,0xa0,0x06,0,0,0x84,0xc0,0x0f,0x84};
    MEMORY_BASIC_INFORMATION page{};
    // The source is .rdata in Ace7Game, never a writable UObject allocation.
    if(!VirtualQuery(reinterpret_cast<void*>(originalPlane-8),&page,sizeof(page))||
       page.AllocationBase!=reinterpret_cast<void*>(base)||page.Type!=MEM_IMAGE||
       (page.Protect&0xff)!=PAGE_READONLY||
       !offline_snapshot::available(originalPlane-8,sizeof methods)||
       object(originalPlane+0x6a0)!=base+0x7f81b0||
       object(originalPlane+0x8a0)!=base+0x81ffd0||object(originalPlane+0xb40)!=base+0x815670||
       std::memcmp(reinterpret_cast<void*>(base+0x822919),query,sizeof query)!=0||
       flag(base+0x823c50)!=0xe8||flag(base+0x8240e0)!=0xe8){failed=true;return false;}
    std::memcpy(methods,reinterpret_cast<const void*>(originalPlane-8),sizeof methods);
    for(unsigned i=1;i<=slots;++i)
        if(methods[i]<base+0x1000||methods[i]>=base+0x2510000){failed=true;return false;}
    methods[localIndex+1]=reinterpret_cast<Ref>(&local);
    ready=true;
    return true;
}
// Independent game-thread view used only on registered Bot actors while
// the local countdown is running. Keep radar, combat, damage, and all real
// pilot calls stock. Never allocate in the game's object or shared tables.
struct AudioSeat {Ref pawn{},state{};unsigned stamp{};};
static AudioSeat bindings[8]{};
static Ref audioMethods[slots+1]{};
static Ref audioView(){return reinterpret_cast<Ref>(audioMethods+1);}
static unsigned events{},seekers{},boundCount{},restored{};
static bool audioReady{};
static unsigned signalled[8]{};
static void resetCounters(){
    for(auto& i:signalled)i=0;
    events=seekers=boundCount=restored=0;
    calls=blocked=0;
}
static bool ownsAudio(Ref p){
    if(!audioReady||object(p)!=audioView())return false;
    const auto i=sides::seat(p);
    if(!i||i>=8)return false;
    const auto& s=bindings[i];
    return s.pawn==p && s.state && s.state==cache.states[i] && object(p+0x388)==s.state &&
        offline_snapshot::value(p+0x1c)==s.stamp;
}
static bool bot(Ref p){
    return GetCurrentThreadId()==trial.thread && trial.armed && countdown::timer.active &&
           trial.mode && p!=sides::roster[0] && object(trial.mode+0x478)==sides::roster[0] &&
           sides::roster[0] && ownsAudio(p);
}
static void note(const char* k,unsigned i,unsigned v){
    FILE* f=nullptr;
    if(!openEvidence(&f,logfile)){
        fprintf(f,"%s\t%.3f\t%u\t%u\n",k,countdown::timer.elapsed,i,v);
        fclose(f);
    }
}
__declspec(noinline) static unsigned char soundLocal(Ref p){
    const auto caller=reinterpret_cast<Ref>(_ReturnAddress());
    const auto result=originalQuery(p);
    // A direct call to the native damage handler (including a gun hit
    // outside apply) can reach the same victim-only feedback dispatch.
    if(result && caller==base+0x82291f && bot(p)){
        note("BOT_DIRECT_IMPACT",sides::seat(p),1);
        return 0;
    }
    // 3D28AD asks for the shooter. 3D2921 checks the target later:
    // leave that separate branch and all player-owned missiles alone.
    if(result && caller==base+0x3d28b3 && bot(p)){
        note("BOT_MISS_ONLY",sides::seat(p),20);
        return 0;
    }
    // The HUD notifier 82C460 is per plane but targets the single mission
    // HUD. Let only our human pilot enter this block. This preserves missile
    // simulation, per-aircraft warning state and human ECM/incoming warnings.
    if(result && caller==base+0x82c48d && bot(p)){

        const auto i=sides::seat(p),level=flag(p+0x5d8);
        if(!events||signalled[i]!=level){
            signalled[i]=level;
            if(events<180)note("BOT_WARNING_ONLY",i,level);
            ++events;
        }
        return 0;
    }
    // Seeker start and stop must agree on the firing seat. A Bot losing
    // its lock may otherwise interrupt the pilot's own lock tone.
    if(result && (caller==base+0x4bf226||caller==base+0x4c00e6) && bot(p)){
        if(++seekers<=12)note("BOT_SEEKER",sides::seat(p),unsigned(caller==base+0x4bf226));
        return 0;
    }
    return result;
}
static void syncAudio(bool on){
    if(GetCurrentThreadId()!=trial.thread)return;
    if(on&&!audioReady){
        if(!prepare() ||
           flag(base+0x3d28ad)!=0xff || flag(base+0x3d28ae)!=0x90 ||
           offline_snapshot::value(base+0x3d28af)!=0x6a0 ||
           flag(base+0x3d28b3)!=0xb2 || flag(base+0x3d28b4)!=20 ||
           flag(base+0x82c487)!=0xff || flag(base+0x82c488)!=0x90 ||
           offline_snapshot::value(base+0x82c489)!=0x6a0 || flag(base+0x82c96e)!=0xe8 ||
           flag(base+0x4c00e0)!=0xff || flag(base+0x4c00e1)!=0x90 ||
           offline_snapshot::value(base+0x4c00e2)!=0x6a0 ||
           flag(base+0x4bf220)!=0xff || flag(base+0x4bf221)!=0x90 ||
           offline_snapshot::value(base+0x4bf222)!=0x6a0)return;
        std::memcpy(audioMethods,methods,sizeof methods);
        audioMethods[localIndex+1]=reinterpret_cast<Ref>(&soundLocal);
        audioReady=true;
    }
    if(!audioReady)return;
    const bool active=on && trial.armed && countdown::timer.active && sides::enabled &&
        sides::roster[0] && object(trial.mode+0x478)==sides::roster[0];
    for(unsigned i=1;i<8;i++){
        auto& b=bindings[i];
        const auto p=active?sides::roster[i]:0;
        if(b.pawn && b.pawn==p && cache.states[i]==b.state && readable(p,0x390) && ownsAudio(p))continue;
        if(b.pawn){
            if(readable(b.pawn,0x390) && object(b.pawn)==audioView() &&
               offline_snapshot::value(b.pawn+0x1c)==b.stamp &&
               exchange(b.pawn,audioView(),originalPlane))++restored;
            b={};
        }
        if(!p || !cache.states[i] || p==sides::roster[0] || !readable(p,0x1258) ||
           object(p)!=originalPlane || object(p+0x388)!=cache.states[i] ||
           !bridge::pool.ownsPilot(i,bridge::pool.members[i]) || sides::seat(p)!=i)continue;
        b={p,cache.states[i],offline_snapshot::value(p+0x1c)};
        if(exchange(p,originalPlane,audioView())){
            ++boundCount;
            note("BOT_AUDIO_BIND",i,boundCount);
        }else b={};
    }
    if(!on){
        note("BOT_AUDIO_END",boundCount,restored);
        note("BOT_AUDIO_COUNTS",events,seekers);
        audioReady=false;
    }
}
static float apply(FILE* f,unsigned j,Ref m,Ref p,float amount,Ref e,Ref source,Ref w){
    if(!j||j>=8||target||failed||!trial.armed||GetCurrentThreadId()!=trial.thread||
       m!=trial.mode||!nested||sides::roster[j]!=p||object(m+0x478)!=sides::roster[0]||
       sides::roster[0]==p||object(p+0x388)!=cache.states[j]||!local_actor::currentPlane(p)||
       !countdown::timer.active||!bridge::pool.managed()||!prepare()){
        if(f)fprintf(f,"FX_SKIP\t%u\t%u\n",j,unsigned(failed));
        return tdm(m,p,amount,e,source,w);
    }
    calls=blocked=0;
    target=p;seat=j;
    const auto previous=object(p);
    const bool bound=exchange(p,previous,view());
    float result=0;
    __try{
        result=tdm(m,p,amount,e,source,w);
    }__finally{
        // Do not overwrite a replacement owner (e.g. an actor destructor).
        if(bound&&!(readable(p,8)&&exchange(p,view(),previous)))failed=true;
        if(f)fprintf(f,"FX_TARGET\t%u\t%u\t%.1f\t%u\t%u\t%u\t%u\n",
            sides::seat(source),j,amount,unsigned(bound),calls,blocked,unsigned(!failed));
        target=0;seat=0;
    }
    return result;
}
}
