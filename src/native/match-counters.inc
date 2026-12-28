// Per-registration native counters. Compare deltas only, without assuming an
// initial encoding. Captured before the first credit, cleared at hand-back.
struct Counters {
    struct Cell { unsigned points{}; unsigned short count{}; };
    Cell baseline[8][3]{},expected[8][3]{};
    bool initialized{};
    static Cell get(Addr p,unsigned j,unsigned type){
        const auto off=48*(6*j+type);
        Cell c{};
        std::memcpy(&c.points,reinterpret_cast<const void*>(p+0x688+off),4);
        std::memcpy(&c.count,reinterpret_cast<const void*>(p+0xf88+off),2);
        return c;
    }
    void begin(Addr p){
        for(unsigned i=0;i<8;i++)for(unsigned k=0;k<3;k++)baseline[i][k]=get(p,i,k);
        initialized=true;
    }
    void add(unsigned i,unsigned k,unsigned points){
        expected[i][k].points+=points;
        ++expected[i][k].count;
    }
    bool check(Addr p)const{
        if(!initialized)return false;
        for(unsigned i=0;i<8;i++)for(unsigned k=0;k<3;k++){
            const auto now=get(p,i,k);
            const auto old=baseline[i][k],want=expected[i][k];
            if(now.points-old.points!=want.points ||
                static_cast<unsigned short>(now.count-old.count)!=want.count)return false;
        }
        return true;
    }
};
