// Eligibility for the observed projectile families. The original callback supplies the actual amount.
constexpr bool specialAmount(unsigned slot,float amount){
    return slot==2 ? (amount==50 || amount==30) : slot==0 && amount==80;
}
constexpr bool observedSpecial(unsigned model,unsigned slot,float amount){
    const auto w=local_catalog::family(model,slot);
    return (w==50 && (amount==50 || amount==30)) || (w==80 && amount==80);
}
constexpr bool extraHull(unsigned hp){
    // 89 minus one or two of the observed 30, 40 and 50 components, in tenths.
    return hp==590 || hp==390 || hp==290 || hp==190;
}
// Native health is in tenths. Legacy capacity for a 40-damage missile.
// Higher damage can complete a life with fewer hits (see LifeHealth below).
constexpr unsigned hitCapacity(unsigned hull){
    return hull>=500 && hull<=2000 && hull%10==0 ? (hull+399u)/400u : 0u;
}
static_assert(hitCapacity(1250)==4 && hitCapacity(1200)==3 && hitCapacity(890)==3 && hitCapacity(1249)==0);
constexpr unsigned damageLimit(unsigned hp){
    return hitCapacity(hp)?(hp+49)/50:0;
}
static_assert(damageLimit(890)==18 && damageLimit(1200)==24 && damageLimit(1250)==25 && !damageLimit(1261));
constexpr bool completeLife(unsigned maxHp,unsigned hits,unsigned actual,bool special=false,bool bullets=false){
    if(bullets)return damageLimit(maxHp) && maxHp==actual && hits>=2 && hits<=damageLimit(maxHp) &&
        50u+(hits-1)*(special?800u:400u)>=actual;
        const auto cap=hitCapacity(maxHp);
    return cap && maxHp==actual && (hits==cap || (maxHp==890 && hits==2) || (special && hits>=2 && hits<cap && hits*800u>=actual));
}
static_assert(completeLife(1250,25,1250,false,true) && !completeLife(1250,26,1250,false,true) &&
   completeLife(890,18,890,false,true) && completeLife(890,4,890,false,true) &&
   completeLife(1200,24,1200,false,true) && completeLife(1200,12,1200,false,true) &&
   !completeLife(1200,3,1200,false,true) && !completeLife(1200,8,1150,false,true));
// Minimum supported event is 1 HP, not one 5 HP machine-gun round.
constexpr unsigned tenths(float amount){
    return amount>=0.f&&amount<=1000.01f?static_cast<unsigned>(amount*10.f+0.5f):~0u;
}
constexpr bool sameDose(float amount,unsigned units){
    if(units>10000||!(amount>=0 && amount<=1000.01f))return false;
    const float error=amount-float(units)/10.f;
    return error>=-0.001f && error<=0.001f;
}
// The stock TLS with laser parts emits 22.75, while health uses 0.1 units.
// Pass the untouched amount to AC7. Accept only plausible truncation/rounding
// in a single native callback, with an independently verified HP delta.
constexpr bool weaponDose(float a){return a>=1 && a<=1000;}
constexpr bool paidDose(float offered,float returned,unsigned before,unsigned after){
    if(!weaponDose(offered)||before<=after||before>2000||!(returned>0))return false;
    const unsigned lost=before-after, top=tenths(offered);
    const unsigned floor10=static_cast<unsigned>(offered*10.f+0.001f);
    if(lost>top || (lost<floor10 && after))return false;
    return sameDose(returned,lost) || (returned-offered<=0.001f && offered-returned<=0.001f);
}
static_assert(paidDose(22.75f,22.75f,650,423)&&paidDose(22.75f,22.8f,650,422)&&
              paidDose(22.75f,19.6f,196,0)&&!paidDose(22.75f,22.75f,650,421)&&
              !paidDose(22.75f,22.75f,650,650)&&!paidDose(22.75f,0,650,423));
static_assert(weaponDose(36.4f)&&weaponDose(28.f)&&!weaponDose(0.f)&&
              tenths(36.4f)==364&&sameDose(36.40001f,364)&&!sameDose(36.4f,360));
// Read exactly the original, ordered HP deltas for one seat and one life.
// This handles mixed 40 / 60 missiles and clips overkill to actual remaining HP.
struct LifeHealth {
    unsigned left{},count{};
    bool consistent{true};
    constexpr void observe(unsigned before,unsigned after,float nominal,float credited){
        if(!consistent || left!=before || after>=before || !weaponDose(nominal) ||
           !(credited>0 && credited<=nominal) || credited!=float(before-after)/10.f){
            consistent=false;return;
        }
        left=after;++count;
    }
    constexpr bool depleted(unsigned hull,unsigned hits)const{
        return consistent && left==0 && count==hits && hits && hitCapacity(hull) && hits<=hull/10;
    }
};
constexpr bool mixedPulseLives(){
    LifeHealth a{1070},b{1250},c{890},d{890};
    LifeHealth laser{530};
    laser.observe(530,166,36.4f,36.4f);laser.observe(166,0,36.4f,16.6f);
    if(!laser.depleted(530,2))return false;
    a.observe(1070,670,40,40);a.observe(670,390,28,28);
    a.observe(390,110,28,28);a.observe(110,0,28,11);
    b.observe(1250,0,180,125);
    for(unsigned i=890;i>0;i-=10)c.observe(i,i-10,1,1);
    d.observe(890,890,28,28);
    return a.depleted(1070,4)&&b.depleted(1250,1)&&c.depleted(890,89)&&!d.consistent;
}
static_assert(mixedPulseLives());
constexpr bool mixedMissileLives(){
    LifeHealth a{1340},b{1250},bad{1340};
    a.observe(1340,740,60,60);a.observe(740,140,60,60);a.observe(140,0,40,14);
    b.observe(1250,850,40,40);b.observe(850,450,40,40);b.observe(450,0,60,45);
    bad.observe(1340,740,60,60);bad.observe(600,0,60,60);
    return a.depleted(1340,3)&&b.depleted(1250,3)&&!a.depleted(1340,4)&&!bad.depleted(1340,2);
}
static_assert(mixedMissileLives());
constexpr bool companion(float previous,float amount,double at,double now){
    return previous==50 && amount==30 && at==now;
}
struct Projectile {
    uintptr_t w{};
    DWORD part{};
    uintptr_t source{},target{};
    unsigned life{},family{};
    double at{};
    uintptr_t admmClass{},admmType{};
    constexpr bool classMatch(unsigned model,uintptr_t klass,uintptr_t type) const {
        if(model==140)return family==80 && admmClass && admmType && admmClass==klass && admmType==type;
        return !admmClass && !admmType;
    }
    constexpr bool matches(uintptr_t missile,DWORD serial,uintptr_t p,uintptr_t q,unsigned generation,
                           unsigned slot,float amount,double now,unsigned model=109) const {
        return w && w==missile && part==serial && source==p && target==q && life==generation &&
            at<=now && now-at<1.0 && observedSpecial(model,slot,amount) &&
            family==local_catalog::family(model,slot);
    }
};
static Projectile flights[32]{};
// Do not let ordinary missiles evict a special weapon observation.
static Projectile boosted[64]{};
static constexpr bool sameBoosted(const Projectile& x,uintptr_t w,DWORD part,
    uintptr_t src,uintptr_t dst,unsigned generation,double now){
    return w&&src&&dst&&src!=dst&&x.family==60&&x.w==w&&x.part==part&&
        x.source==src&&x.target==dst&&x.life==generation&&x.at<=now&&now-x.at<1.0;
}
constexpr Projectile exampleBoost{11,7,1,2,3,60,5.0};
static_assert(sameBoosted(exampleBoost,11,7,1,2,3,5.9) &&
    !sameBoosted(exampleBoost,11,7,1,2,4,5.9) && !sameBoosted(exampleBoost,11,8,1,2,3,5.9) &&
    !sameBoosted(exampleBoost,11,7,1,4,3,5.9) && !sameBoosted(exampleBoost,11,7,1,2,3,6.0));
constexpr bool weaponChecks(){
    constexpr Projectile admm{1,2,3,4,1,80,5.0,8,9};
    if(!admm.matches(1,2,3,4,1,0,80,5.5,140) || !admm.classMatch(140,8,9) ||
       admm.classMatch(140,8,10) || admm.classMatch(140,10,9) || admm.classMatch(109,8,9) ||
       admm.matches(1,2,3,4,2,0,80,5.5,140) || admm.matches(1,2,3,4,1,1,80,5.5,140) ||
       admm.matches(1,2,3,4,1,0,40,5.5,140) || admm.matches(1,2,3,5,1,0,80,5.5,140))return false;
    constexpr Projectile qaam{1,2,3,4,0,80,2.0};
    if(!qaam.matches(1,2,3,4,0,1,80,2.5,128) ||
       qaam.matches(1,2,3,4,0,1,80,2.5,140) || qaam.matches(1,2,3,4,0,1,80,2.5,109) ||
       qaam.matches(1,2,3,4,1,1,80,2.5,128) || qaam.matches(1,2,3,4,0,0,80,2.5,128) ||
       qaam.matches(1,2,3,4,0,1,40,2.5,128) || qaam.matches(1,2,3,4,0,1,80,3.0,128))return false;
    constexpr Projectile sample{1,2,3,4,0,50,2.0};
    for(unsigned v=0;v<=100;++v){
        if(specialAmount(2,float(v))!=(v==50 || v==30))return false;
        if(specialAmount(0,float(v))!=(v==80))return false;
        if(specialAmount(1,float(v)))return false;
        if(companion(50,float(v),2.5,2.5)!=(v==30))return false;
    }
    return sample.matches(1,2,3,4,0,2,50,2.5) && sample.matches(1,2,3,4,0,2,30,2.5) &&
        !sample.matches(1,2,3,4,0,2,50,3.0) && !sample.matches(1,2,3,4,0,2,50,1.5) &&
        !sample.matches(1,2,3,4,1,2,50,2.5) && !sample.matches(1,9,3,4,0,2,50,2.5) &&
        !sample.matches(1,2,3,5,0,2,50,2.5) && !sample.matches(1,2,3,4,0,0,80,2.5) &&
        !companion(30,30,2.5,2.5) && !companion(50,30,2.5,2.6) &&
        completeLife(890,2,890) && completeLife(890,3,890) && !completeLife(890,1,890) &&
        !completeLife(890,2,800) && !completeLife(1200,2,1200) && completeLife(1200,3,1200) && completeLife(1250,4,1250) && !completeLife(1250,3,1250) && !completeLife(1250,4,1200) && completeLife(1250,3,1250,true) && completeLife(1200,2,1200,true);
}
static_assert(weaponChecks());
