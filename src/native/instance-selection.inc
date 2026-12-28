// Build 9855922. Support an optional verified part with both stock loadout
// readers. Do not enter the initialization routine that registers a member.
struct alignas(8) Selection {
    unsigned plane{},weapon{},skin{},emblem{},option{},extra{};
    uintptr_t parts{};
    int count{},capacity{};
    bool plain() const { return !parts && !count && !capacity; }
};
static_assert(sizeof(Selection)==40 && offsetof(Selection,parts)==24);
static unsigned fullWord(uintptr_t address){
    unsigned result;
    std::memcpy(&result,reinterpret_cast<const void*>(address),sizeof(result));
    return result;
}
struct LocalEquipment {
    unsigned char original[56]{};
    unsigned char bound[29]{};
    bool configured{};
    bool same(uintptr_t q)const{
        return !configured || !std::memcmp(bound,reinterpret_cast<const void*>(q+0x3b8),sizeof(bound));
    }
    bool restore(uintptr_t q)const{
        auto dest=reinterpret_cast<void*>(q+0x3b8);
        std::memcpy(dest,original,sizeof(original));
        return !std::memcmp(dest,original,sizeof(original));
    }
    bool initialize(FILE* log,unsigned token,uintptr_t q,uintptr_t p,unsigned model,unsigned slot){
        const auto i=sides::seat(p);
        if(i>=8 || trial.thread!=GetCurrentThreadId() || !single() || !isolated(trial.mode,table()) ||
           !readable(p,0x18d0) || !readable(q,2088) ||
           object(p+0xa50)!=q || configured || !linkedHere(q,p) ||
           object(q+0x3b0)!=base+0x2637e10 || flag(base+0x590bdf)!=0xc3 ||
           !readable(forSeat(cache,i),0x390) || object(forSeat(cache,i)+0x370)!=p ||
           object(p+0x3a0)!=forSeat(cache,i) || !cache.states[i] || object(p+0x388)!=cache.states[i] ||
           object(forSeat(cache,i)+0x388)!=cache.states[i] || fullWord(p+0xb48)!=model || fullWord(p+0xb4c)!=slot ||
           !cache.choices[i].hull || health(p)!=cache.choices[i].hull || slot>2 || flag(q+0x3d4) ||
           !local_catalog::allowed(model,cache.choices[i].count))return false;
        const auto n=cache.partCount[i];
        fprintf(log,"KIT_START\t%u\t%u\t%u\n",i,token,n);
        if(n>8 || part_trial::fitted(p)!=0)return false;
        auto dst=reinterpret_cast<void*>(q+0x3b8);
        std::memcpy(original,dst,sizeof(original));
        alignas(8) unsigned char cfg[64];
        std::memcpy(cfg,reinterpret_cast<const void*>(q+0x3b0),sizeof(cfg));
        const unsigned short pair[]={static_cast<unsigned short>(model),static_cast<unsigned short>(slot)};
        std::memcpy(cfg+8,pair,sizeof(pair));
        if(n){
            const auto c=object(p+0xe40);
            if(!readable(c,0x12b0) || !object(c) || !object(c+0x10) || small(c+0x78)!=0 ||
                flag(c+0x48)>1 || flag(base+0x84ee40)!=0x48 || flag(base+0x84f175)!=0xe9)return false;
            fprintf(log,"KIT_INPUT\t%u\t%u\t%u\n",i,token,flag(c+0x48));
            Selection build{};
            build.plane=model;build.weapon=slot;
            unsigned tmp[8]{};
            // Native multiplayer mode (component +48 == 1) accepts row
            // classes 0 and 1 directly. Leave the shared catalog untouched.
            for(unsigned j=0;j<n;++j){
                const auto part=cache.parts[i][j];
                const auto row=reinterpret_cast<uintptr_t(*)(int)>(base+0x4f7770)(int(part));
                if(!readable(row,0x48) || small(row+8)!=part || flag(row+0x30)>1 ||
                    fullWord(row+0x44)!=local_catalog::part(part).cost)return false;
                tmp[j]=part;
                const auto packed=static_cast<unsigned short>(part);
                std::memcpy(cfg+20+2*j,&packed,2);
            }
            cfg[36]=static_cast<unsigned char>(n);
            build.parts=reinterpret_cast<uintptr_t>(tmp);
            build.count=build.capacity=int(n);
            fprintf(log,"PART_APPLY\t%u\t%u\t%u\n",i,token,n);fflush(log);
            const auto manager=trial.a;
            if(!single() || !isolated(trial.mode,table()) || !readable(manager,0x868) ||
               !flightPhase(trial) || !bridge::owns(manager) || flag(c+0x48)!=1 ||
               !countdown::timer.active || trial.thread!=GetCurrentThreadId())return false;
            using Fit=void(*)(uintptr_t,const Selection*);
            frameStage(log,i,"before-fit");
            reinterpret_cast<Fit>(base+0x84ee40)(c,&build);
            frameStage(log,i,"fitted");
            fprintf(log,"KIT_OUTPUT\t%u\t%u\t%d\t%u\n",i,token,part_trial::fitted(p),small(c+0x78));fflush(log);
            if(!single() || !isolated(trial.mode,table()) || object(p+0xe40)!=c || object(p+0xa50)!=q ||
               part_trial::fitted(p)!=int(n) || small(c+0x78)!=n)return false;
            for(unsigned j=0;j<n;++j)if(small(c+0x4c+4*j)!=cache.parts[i][j])return false;
        }
        reinterpret_cast<void(*)(uintptr_t,const unsigned char*)>(base+0x590b10)(q,cfg);
        if(!part_trial::same(q,i) || !single() || !isolated(trial.mode,table()) ||
           std::memcmp(cfg+8,dst,sizeof(bound)) || object(p+0xa50)!=q){restore(q);return false;}
        std::memcpy(bound,dst,sizeof(bound));
        configured=true;
        fprintf(log,"KIT_BOUND\t%u\t%u\t%u\t%u\t%u\n",i,token,model,slot,n);
        return true;
    }
};
