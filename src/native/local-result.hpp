#pragma once
#include "primary-round.hpp"
namespace offline_session {
// Local result receipt. Contains no pointers and is never a native report.
struct LocalResult {
    struct Line {unsigned points,contacts,damage10,downs,losses,contributions;};
    Line lines[8]{};
    unsigned totals[2]{},contacts{},downs{},number{};
    bool collect(const FlightBindings& s,const unsigned (&byRow)[8],const unsigned (&points)[8],
                 unsigned thread,unsigned epoch,unsigned expected){
        const auto& r=s.round;
        const auto& facts=r.facts;
        if(!r.seats[0].owner.member ||
           r.seats[0].owner.member!=s.manager+0x110)return false;
        if(number||s.state()!=Stage::playing||!s.current(thread,epoch)||
           !r.mode||epoch!=r.number||r.assigned!=255||
           facts.bad||facts.round!=epoch||facts.owned!=255||facts.seen!=255||facts.seq!=expected||
           r.host!=r.seats[0].owner.client)return false;
        LocalResult out{};
        unsigned mask=0,losses=0;
        for(auto j:byRow){
            if(j>=8||(mask&(1u<<j)))return false;
            mask|=1u<<j;
            auto& seat=r.seats[j];
            auto& p=facts.members[j];
            if(!s.owns(thread,epoch,j,seat.owner)||seat.owner.client!=s.round.seats[j].owner.client||
               seat.slot>=8||facts.slot[seat.slot]!=j||seat.token!=p.token||seat.life!=p.life||
               !seat.pawn||!seat.controller||!seat.state)return false;
            auto& total=out.totals[seat.slot%2];
            if(points[j]>~0u-total)return false;
            out.lines[j]={points[j],p.contacts,p.damage10,p.downs,p.losses,p.contributions};
            total+=points[j]; out.contacts+=p.contacts;out.downs+=p.downs; losses+=p.losses;
        }
        if(out.contacts!=expected||out.downs!=losses||mask!=255)return false;
        out.number=epoch;*this=out;return true;
    }
};
}
