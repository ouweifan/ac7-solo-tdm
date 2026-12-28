// Read-only AC7 score inputs. Never replay a hit or submit a score.
// Query after both temporary plane links have been released, in this same frame.
struct Factors {
    int basePoints{};
    float cost{},placing{};
};
static Factors measureFactors(uintptr_t m,uintptr_t src,uintptr_t target){
    if(!trial.armed || !isolated(m,table()) || !sides::enabled ||
       !readable(src,0x1258) || !readable(target,0x1258) || src==target ||
       !local_actor::currentPlane(src) || !local_actor::currentPlane(target) ||
       !sides::flightOwner(src,sides::seat(src)) || object(target+0xa50) ||
       small(m+0xd98)!=21 || small(m+0xda8)!=15 ||
       !readable(object(m+0xd90),21*8) || !readable(object(m+0xda0),15*8))return {};
    // With no managed match, the placing query returns before looking up any member.
    // This call after unlinking provides a baseline only. The linked game
    // calculation in impact.inc is the one that can see both loadouts.
    using Base=int(*)(uintptr_t,uintptr_t,bool);
    using Difference=float(*)(uintptr_t,uintptr_t,uintptr_t,bool);
    using Placement=float(*)(uintptr_t,uintptr_t,bool);
    const auto points=reinterpret_cast<Base>(base+0x59e930)(m,target,false);
    const auto price=reinterpret_cast<Difference>(base+0x59ee80)(m,src,target,false);
    const auto placing=reinterpret_cast<Placement>(base+0x59f5f0)(m,target,false);
    if(!(points>0 && points<=100000 && price>0 && price<=10 && placing>0 && placing<=10)
       || !isolated(m,table()) || !sides::flightOwner(src,sides::seat(src)) || object(target+0xa50))return {};
    return {points,price,placing};
}
