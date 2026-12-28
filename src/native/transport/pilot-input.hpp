#pragma once
// Local observations only. A pilot is indexed by its registered room member.
// A gun hit is a confirmed contact, not necessarily one weapon fired.
namespace transport_input {
struct Pilot {
    unsigned token{},life{},contacts{},damage10{},downs{},losses{},contributions{};
    unsigned from[8]{},remaining{},kinds[256]{},unknown{};
    bool damaged{},lost{};
};
struct Collect {
    Pilot members[8]{};
    unsigned slot[8]{},seen{},owned{},lastToken{},seq{},round{};
    bool bad{};
    bool reject(){bad=true;return false;}
    bool bind(unsigned r,unsigned i,unsigned owner,unsigned life,unsigned old,unsigned token){
        if(bad || !r || (round && r!=round) || i>=8 || owner>=8 || token<=lastToken)return reject();
        auto& p=members[owner];
        if(seen&(1u<<i)){
            if(slot[i]!=owner || old!=p.token || life!=p.life+1 || !p.lost)return reject();
        } else if((owned&(1u<<owner)) || old || life)return reject();
        owned|=1u<<owner;seen|=1u<<i;slot[i]=owner;round=r;lastToken=token;
        p.token=token;p.life=life;p.damaged=false;p.lost=false;p.remaining=0;
        for(auto& v:p.from)v=0;
        return true;
    }
    bool hit(unsigned r,unsigned n,unsigned a,unsigned b,unsigned srcToken,unsigned dstToken,
             unsigned before,unsigned after,unsigned kind){
        if(bad || r!=round || seen!=255 || a>=8 || b>=8 || !((a^b)&1) || n!=seq+1 ||
           n>512 || before>2000 || before<=after || kind>256)return reject();
        auto& s=members[slot[a]];
        auto& d=members[slot[b]];
        if(s.token!=srcToken || d.token!=dstToken || d.lost ||
           (d.damaged && before!=d.remaining))return reject();
        ++seq;++s.contacts;s.damage10+=before-after;
        if(kind<256)++s.kinds[kind];else ++s.unknown;
        d.remaining=after;d.damaged=true;d.from[slot[a]]+=before-after;
        if(!after){
            ++s.downs;++d.losses;d.lost=true;
            // Other confirmed sources on that life. No inference about bonus points.
            for(unsigned j=0;j<8;++j)if(d.from[j] && j!=slot[a])++members[j].contributions;
        }
        return true;
    }
};
}
