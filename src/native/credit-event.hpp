#pragma once
// Same logic for live and offline validation. Values are in tenths of a hit point
// including accumulated per-aircraft shares. Convert once at the engine boundary.
namespace local_contact {
struct Event {
    unsigned n,a,b,life,hull,before,after;
    unsigned sums[8]{};
    bool lethal()const{return after==0;}
    float fraction()const{return float(before-after)/float(hull);}
    float share(unsigned k)const{return float(sums[k])/float(hull);}
};
struct Ledger {
    struct Frame {unsigned hp{},life{},hull{},paid[8]{};};
    Frame victims[8]{};
    unsigned count{};
    bool accept(const Event& e){
        if(e.n!=count+1 || e.n>512 || e.a>=8 || e.b>=8 || !((e.a^e.b)&1u) ||
           !e.hull || e.hull>2000 || e.before>e.hull || e.before<=e.after)return false;
        Frame v=victims[e.b];
        if(!v.hull || v.life!=e.life){
            if((v.hull && (v.hp || v.life+1!=e.life)) || (!v.hull && e.life))return false;
            v={e.hull,e.life,e.hull,{}};
        }
        if(v.hp!=e.before || v.hull!=e.hull)return false;
        v.paid[e.a]+=e.before-e.after;
        for(unsigned k=0;k<8;++k)if(e.sums[k]>2000 || v.paid[k]!=e.sums[k])return false;
        v.hp=e.after;
        victims[e.b]=v;
        ++count;
        return true;
    }
};
struct Points {
    int shot{},kill{},bonus[8]{};
    template<class Sink> bool emit(const Event& e,Sink sink)const{
        if(shot<=0 || shot>100000 || kill<0 || kill>100000 || (kill>0)!=e.lethal())return false;
        for(unsigned k=0;k<8;++k){
            if(bonus[k]<0 || bonus[k]>100000)return false;
            if(bonus[k] && (!e.lethal() || k==e.a || !e.sums[k]))return false;
        }
        for(unsigned k=0;k<8;++k)if(bonus[k] && !sink(k,2,bonus[k],0))return false;
        return sink(e.a,e.lethal()?0:1,e.lethal()?kill:shot,e.lethal()?shot:0);
    }
};
}
