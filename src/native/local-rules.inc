namespace local_rules {
using Configure=void(*)(void*,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
constexpr unsigned team=1;
constexpr unsigned presets[]={2000,2250,2500,10000};
static unsigned options[4]{};
static unsigned setting(const unsigned char* d){
    return unsigned(d[0x416]) + 256u*unsigned(d[0x417]);
}
static unsigned budget(const unsigned char* d){
    const auto v=setting(d);
    for(unsigned i=0;i<4;++i)if(options[i]==v)return presets[i];
    return 0;
}
static bool matches(const unsigned char* d,unsigned stage){
    return d && stage>=1 && stage<=6 && d[0x3f0]==1 && d[0x3f6]==team &&
        d[0x418]==stage && !d[0x419] && d[0x3f7]==8 && d[0x3f3]<=4 && !d[0x3f4];
}
static bool configure(void* mem,unsigned stage,Configure fn,uintptr_t session,uintptr_t host,unsigned openBudget){
    const auto d=static_cast<const unsigned char*>(mem);
    if(!d||!fn||!session||!host||stage<1||stage>6)return false;
    auto held=[&](){uintptr_t s,h;std::memcpy(&s,d+0x18,8);std::memcpy(&h,d+0x20,8);return s==session&&h==host;};
    if(!held())return false;
    const auto previous=d[0x41a];
    // Native aircraft-set filtering compares the actual preset cost with
    // the numeric room budget (the fifth argument). Zero floors at 2000.
    // A stock CostLimit field is an opaque menu setting, not a numeric
    // price. Learn the four choices with the stock setter before any Bot
    // has joined the match rows. Leave the original unlimited preset last.
    if(openBudget!=presets[3])return false;
    for(unsigned i=0;i<4;++i){
        fn(mem,team!=0,stage,team,presets[i],8,1,1,0,0,0);
        if(!held()||!matches(d,stage)||d[0x41a]!=previous)return false;
        options[i]=setting(d);
        for(unsigned j=0;j<i;++j)if(options[j]==options[i])return false;
    }
    return budget(d)==openBudget;
}
}
