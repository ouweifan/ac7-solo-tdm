// Compare game-owned TDM respawn entries with already enumerated level actors.
// Game thread only. Do not follow or publish pointers from this table.
namespace starts {
static const auto request=AC7_FILE(L"starts.tmp");
static const auto answer=AC7_FILE(L"order.tmp");
// TDM's own level actor collection. Only called after the original BeginPlay
// returned without its TDM-specific setup on this verified standalone mode.
static void collect(FILE* log, uintptr_t m){
    using namespace local_actor;
    auto& t=trial;
    if(!t.armed || t.ticking || !isolated(m,table()) || !t.ticks ||
        t.ticks!=t.singleTail || !sides::enabled || !cache.tried || !readable(m,0x17c8) ||
        object(m+0xeb0) || object(m+0xeb8) || !object(m+0x478) ||
        object(m+0x478)!=sides::roster[0] || !readable(t.a,0x870) ||
        object(m+0xa90)!=t.a || !bridge::correct(m,t.b))return;
    for(unsigned k=0;k<8;++k){
        const auto a=sides::roster[k];
        if(!readable(a,0xa58) || !local_actor::currentPlane(a) || object(a+0xa50) || !flag(a+0x4e8))return;
    }
    fprintf(log,"LEVEL_STARTS_BEGIN\t%u\t%u\n",t.ticks,t.singleTail);
    fflush(log);
    using Collect=void(*)(uintptr_t);
    reinterpret_cast<Collect>(base+0x5a25d0)(m);
    unsigned n=0,cap=0;
    std::memcpy(&n,reinterpret_cast<const void*>(m+0xeb8),4);
    std::memcpy(&cap,reinterpret_cast<const void*>(m+0xebc),4);
    fprintf(log,"LEVEL_STARTS_END\t%u\t%u\t%u\t%u\n",n,cap,
            object(m+0xeb0)?1u:0u,isolated(m,table())?1u:0u);
    fflush(log);
}
struct Pool {
    unsigned count{},distance{},order[2048]{};
    uintptr_t actors[2048]{};
};
#include "pick.inc"
static bool observe(Pool& p,FILE* f) {
    auto& t=local_actor::trial;
    if(!t.armed || !local_actor::isolated(t.mode,local_actor::table()) || t.ticking)return false;
    unsigned n=0;
    if(fscanf_s(f,"%u",&n)!=1 || n==0 || n>2048)return false;
    for(unsigned i=0;i<n;++i){
        if(fscanf_s(f,"%llx",p.actors+i)!=1 || !p.actors[i])return false;
    }
    float meters=0,scale=0;
    std::memcpy(&meters,reinterpret_cast<const void*>(t.mode+0xcbc),4);
    std::memcpy(&scale,reinterpret_cast<const void*>(base+0x25994dc),4);
    if(scale!=10.f || meters!=5000.f)return false;
    p.distance=static_cast<unsigned>(scale*meters);
    const auto list=object(t.mode+0xeb0);
    unsigned size=0,cap=0;
    std::memcpy(&size,reinterpret_cast<const void*>(t.mode+0xeb8),4);
    std::memcpy(&cap,reinterpret_cast<const void*>(t.mode+0xebc),4);
    if(size==0)return true;
    if(size>n || cap<size || cap>65536 || !readable(list,24ull*size))return false;
    for(unsigned i=0;i<size;++i){
        const auto actor=object(list+24ull*i);
        unsigned rank=0;
        for(unsigned j=0;j<n;++j)if(p.actors[j]==actor){rank=j+1;break;}
        if(!rank)return false;
        for(unsigned j=0;j<i;++j)if(p.order[j]==rank)return false;
        p.order[i]=rank;
    }
    p.count=size;
    return true;
}
}
extern "C" __declspec(dllexport) int startOrder(lua_State*){
    starts::Pool result{};
    FILE* f=nullptr;
    if(_wfopen_s(&f,starts::request,L"rb"))return 0;
    bool ok=false;
    starts::Choice pick{};
    __try{
        ok=starts::observe(result,f);
        if(ok)starts::choose(result,f,pick);
    }__except(EXCEPTION_EXECUTE_HANDLER){ok=false;}
    fclose(f);
    if(!ok || _wfopen_s(&f,starts::answer,L"wb"))return 0;
    fprintf(f,"%u %u\n",result.count,result.distance);
    for(unsigned i=0;i<result.count;++i)fprintf(f,"%u\n",result.order[i]);
    const auto& a=pick.location;
    const auto& b=pick.rotation;
    fprintf(f,"PICK %u %u %.9g %.9g %.9g %.9g %.9g %.9g\n",pick.state,pick.refs,a.x,a.y,a.z,b.x,b.y,b.z);
    fclose(f);
    return 0;
}
