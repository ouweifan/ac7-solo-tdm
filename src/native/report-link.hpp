#pragma once
#include <cstdint>
#include <type_traits>

// A local telemetry payload. No pointer, person identifier, account, team outcome,
// global record or achievement field crosses the datagram boundary.
namespace local_snl {
unsigned selectedMap()noexcept;
struct Debrief {
    std::uint64_t firstDown{},lastDown{};
    unsigned round{},token{},life{},points{},contacts{},damage10{},downs{},losses{},assists{};
    unsigned flightValid{};
    float flight[7]{};
};
static_assert(std::is_trivially_copyable_v<Debrief> && sizeof(Debrief)<=1200);
bool deliver(unsigned seat,uintptr_t participant,uintptr_t client,const Debrief& facts,Debrief& received)noexcept;
}
