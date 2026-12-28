// Local TDM only. Absence of a network participant is required at both ends.
constexpr bool opponent(unsigned source,unsigned target){
    return source<8 && target<8 && source!=target && !sameLocalSide(source,target);
}
constexpr bool checkPairs(){
    for(unsigned i=0;i<=8;++i){
        unsigned enemies=0;
        for(unsigned j=0;j<=8;++j){
            if(opponent(i,j)!=opponent(j,i))return false;
            if(opponent(i,j)){
                if(i>=8||j>=8||i%2==j%2)return false;
                ++enemies;
            }
        }
        if(enemies!=(i<8?4u:0u))return false;
    }
    return true;
}
static_assert(checkPairs());
