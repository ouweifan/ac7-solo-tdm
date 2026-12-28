// Included inside namespace starts. Stock selector receives a temporary copy
// so its reservation fields do not touch the level or persist across requests.
struct Vec { float x,y,z; };
struct Entry { uintptr_t actor; unsigned reserved,age; uintptr_t owner; };
template<class T> struct View { T* data; unsigned size,capacity; };
static_assert(sizeof(Entry)==24 && sizeof(Vec)==12 && sizeof(View<Entry>)==16);
struct Choice { Vec location{},rotation{};unsigned state{},refs{}; };
static void choose(const Pool& p,FILE* input,Choice& pick){
    auto& t=local_actor::trial;
    if(!p.count || p.count>2048 || !t.armed || t.ticking ||
       !local_actor::isolated(t.mode,local_actor::table()) || !local_actor::sides::enabled ||
       GetTickCount64()-t.started>=limitMs || object(t.world+0xf0)!=t.mode ||
       object(t.mode+0x478)!=local_actor::sides::roster[0])return;
    Vec refs[7]{};
    unsigned n=0;
    if(fscanf_s(input,"%u",&n)!=1 || n<1 || n>7)return;
    for(unsigned k=0;k<n;++k){
        auto& v=refs[k];
        if(fscanf_s(input,"%f%f%f",&v.x,&v.y,&v.z)!=3 ||
           !(v.x<1e7f && v.x>-1e7f && v.y<1e7f && v.y>-1e7f && v.z<1e7f && v.z>-1e7f))return;
    }
    const auto list=object(t.mode+0xeb0);
    if(!readable(list,p.count*sizeof(Entry)))return;
    Entry copy[2048];
    std::memcpy(copy,reinterpret_cast<const void*>(list),p.count*sizeof(Entry));
    for(unsigned i=0;i<p.count;++i){
        const auto obj=copy[i].actor;
        if(p.order[i]==0 || p.order[i]>2048 || obj!=p.actors[p.order[i]-1] ||
           !readable(obj,0x398) || !readable(object(obj+0x160),0x240))return;
    }
    View<Entry> candidates{copy,p.count,p.count};
    View<Vec> live{refs,n,n};
    using Select=unsigned char(*)(uintptr_t,Vec*,Vec*,View<Entry>*,const View<Vec>*,uintptr_t,unsigned char);
    pick.refs=n;
    // No participant identifier. False disables the player-specific fallback.
    const auto success=reinterpret_cast<Select>(base+0x5a0940)(t.mode,&pick.location,&pick.rotation,
                                                              &candidates,&live,0,0);
    if(!local_actor::isolated(t.mode,local_actor::table()) || object(t.mode+0xeb0)!=list ||
       candidates.size!=p.count || candidates.data!=copy)return;
    for(unsigned i=0;i<p.count;++i){
        const auto a=list+i*sizeof(Entry);
        if(object(a)!=p.actors[p.order[i]-1] || flag(a+8))return;
    }
    pick.state=success==1?1u:2u;
}
