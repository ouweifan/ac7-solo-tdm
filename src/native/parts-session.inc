namespace part_trial {
static bool parse(unsigned i,unsigned model,const uintptr_t* ids){
    const auto budget=local_catalog::limits(model);
    unsigned used[3]{},taken=0;
    for(unsigned j=0;j<8;++j){
        if(!ids[j])continue;
        if(ids[j]>65535 || j!=taken)return false;
        const auto v=local_catalog::part(unsigned(ids[j]));
        if(!v.group || v.category>2 || !v.slots)return false;
        for(unsigned k=0;k<j;++k)if(local_catalog::part(unsigned(ids[k])).group==v.group)return false;
        used[v.category]+=v.slots;
        if(used[v.category]>budget.limits[v.category])return false;
        cache.parts[i][taken++]=unsigned(ids[j]);
    }
    cache.partCount[i]=taken;
    return true;
}
static bool same(uintptr_t q,unsigned i){
    if(i>=8 || flag(q+0x3d4)!=cache.partCount[i])return false;
    for(unsigned j=0;j<cache.partCount[i];++j){
        unsigned short a{};
        std::memcpy(&a,reinterpret_cast<const void*>(q+0x3c4+2*j),2);
        if(a!=cache.parts[i][j])return false;
    }
    return true;
}
static int fitted(uintptr_t p){
    if(!readable(p,0xe48))return -1;
    const auto c=object(p+0xe40);
    if(!readable(c,0x88) || small(c+0x80)>8)return -1;
    return int(small(c+0x80));
}
static void effects(FILE* f,unsigned token,uintptr_t p){
    const int count=fitted(p);
    if(count<=0)return;
    const auto c=object(p+0xe40);
    fprintf(f,"FITTED\t%u\t%d",token,count);
    for(int j=0;j<count;++j)fprintf(f,"\t%u",small(c+0x4c+4*j));
    fputc('\n',f);
}
static void begin(FILE*,uintptr_t,uintptr_t){}
static bool end(uintptr_t,uintptr_t){return true;}
}
