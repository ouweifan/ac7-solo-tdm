#include <cstddef>
// Read-only price query for this level's shared model and selected weapon slot.
// A temporary, verified input. No save object, account, match or session is used.
namespace local_price {
struct alignas(8) Choice {
    unsigned reserved{};
    unsigned model{};
    unsigned slot{};
    unsigned unused[3]{};
    const int* parts{};
    int count{},capacity{};
    unsigned tail[2]{};
};
static_assert(sizeof(Choice)==48 && offsetof(Choice,model)==4 && offsetof(Choice,slot)==8 &&
    offsetof(Choice,parts)==24 && offsetof(Choice,count)==32);
static bool clean(uintptr_t mode){
    using namespace local_actor;
    if(!trial.armed || trial.ticking || path::nested || path::used || !sides::enabled ||
       !isolated(mode,table()) || !countdown::timer.active ||
       !local_catalog::allowed(cache.selectedModel,cache.issuedCount))return false;
    for(unsigned i=0;i<8;++i){
        auto p=sides::roster[i];
        if(!path::live(p) || sides::seat(p)!=i || !cache.choices[i].hull || small(p+0xb48)!=cache.choices[i].model || small(p+0xb4c)!=cache.choices[i].slot)return false;
    }
    return true;
}
static void query(unsigned slot){
    if(slot!=cache.slot || slot>2)return;
    auto mode=local_actor::trial.mode;
    if(!clean(mode))return;
    const auto catalog=object(base+0x3a59b20);
    if(!readable(catalog,0x6b0) || !readable(object(catalog+0x30),0x40) ||
       !readable(object(catalog+0x38),0x40))return;
    Choice input{};
    input.model=cache.selectedModel;
    input.slot=slot;
    using Cost=int(*)(const Choice*);
    int quotes[8]{};
    for(unsigned i=0;i<8;++i){
        auto p=local_actor::sides::roster[i];
        int fitted=part_trial::fitted(p);
        if(fitted!=int(cache.partCount[i]))return;
        input.model=cache.choices[i].model;
        input.slot=cache.choices[i].slot;
        int items[8]{};
        for(int j=0;j<fitted;++j)items[j]=int(cache.parts[i][j]);
        input.parts=fitted?items:nullptr;
        input.count=input.capacity=fitted;
        const auto before=input;
        quotes[i]=reinterpret_cast<Cost>(base+0x5fc150)(&input);
        if(memcmp(&before,&input,sizeof input)!=0 || quotes[i]<=0 || quotes[i]>10000 ||
           !clean(mode) || object(base+0x3a59b20)!=catalog || part_trial::fitted(p)!=fitted)return;

    }
    FILE* f=nullptr;
    if(_wfopen_s(&f,AC7_FILE(L"cost.tmp"),L"wb"))return;
    fprintf(f,"COST %u %u %u %d %d\n",roundNumber,cache.selectedModel,slot,quotes[0],int(cache.partCount[0]));
    for(auto cost:quotes)fprintf(f,"%d\n",cost);
    fclose(f);
}
}
extern "C" __declspec(dllexport) int quoteLoadout(lua_State*){
    local_price::query(0);
    return 0;
}

extern "C" __declspec(dllexport) int quoteSasm(lua_State*){
    local_price::query(2);
    return 0;
}

extern "C" __declspec(dllexport) int quoteQaam(lua_State*){ local_price::query(1); return 0; }
