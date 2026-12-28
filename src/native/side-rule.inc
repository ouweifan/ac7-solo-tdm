constexpr bool sameLocalSide(unsigned a,unsigned b){
    return a<8 && b<8 && a!=b && ((a^b)&1u)==0;
}
constexpr bool testSides(){
    for(unsigned a=0;a<=8;++a){
        unsigned friends=0;
        for(unsigned b=0;b<=8;++b){
            if(sameLocalSide(a,b)!=sameLocalSide(b,a))return false;
            if(sameLocalSide(a,b))++friends;
        }
        if(friends!=(a<8?3u:0u))return false;
    }
    return !sameLocalSide(0,1) && sameLocalSide(0,6) && sameLocalSide(1,7) && !sameLocalSide(8,0);
}
static_assert(testSides());
