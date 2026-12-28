// Only the two stock mode data-table readers, once on an otherwise empty
// standalone mode. No match-state, session, player data, or results operations.
static void hydrate(FILE* f, uintptr_t m){
    using namespace local_actor;
    auto& tried=cache.tried;
    if(tried || !isolated(m,table()) || !trial.armed || path::used || !sides::enabled)return;
    tried=true;
    unsigned mask=0;
    for(unsigned i=0;i<9;++i){
        const auto x=object(m+0xe40+i*8);
        if(readable(x,0x40) && object(x)>base+0x2510000 && object(x)<base+0x3559000)mask|=1u<<i;
    }
    const auto counts=[&](int step){
        fprintf(f,"TABLE_INIT\t%d\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",step,mask,small(m+0xd20),
          small(m+0xd88),small(m+0xd98),small(m+0xda8),small(m+0xdb8),small(m+0xdc8),small(m+0xdd8));
        fflush(f);
    };
    counts(0);
    if(mask!=511 || small(m+0xd20) || small(m+0x1668))return;
    for(unsigned ofs=0xd88;ofs<=0xdd8;ofs+=16)if(small(m+ofs))return;
    using ReadTables=void(*)(uintptr_t);
    reinterpret_cast<ReadTables>(base+0x5a2020)(m);
    counts(1);
    if(isolated(m,table()) && !small(m+0xd98) && !small(m+0xda8)){
        reinterpret_cast<ReadTables>(base+0x5a27c0)(m);
        counts(2);
    }
}
