// Steam 9855922 only. Passive scheduler reads on the game thread.
// The active operation and deferred delegate are distinct. Neither proves a successful save.
namespace save_queue {
enum class State: unsigned { idle, active, deferred, both, unavailable };
template<class Check> static State status(uintptr_t instance,Check accessible) {
    constexpr uintptr_t state=0x3a4b8f8, init=0x3a4b9e0;
    if(!accessible(instance,0x4d8) || !accessible(base+state,4) || !accessible(base+init,4))
        return State::unavailable;
    const auto& epoch=*reinterpret_cast<const volatile unsigned*>(base+init);
    const auto& code=*reinterpret_cast<const volatile unsigned*>(base+state);
    const unsigned start=epoch;
    if(!start||start==UINT32_MAX)return State::unavailable;
    const auto& manager=*reinterpret_cast<const volatile uintptr_t*>(instance+0x4d0);
    const auto seq=manager;
    if(!accessible(seq,0x104))return State::unavailable;
    const auto& callbackPending=*reinterpret_cast<const volatile unsigned char*>(seq+0xb0);
    const unsigned before=code,wait=callbackPending;
    if(before!=code||wait!=callbackPending||epoch!=start||manager!=seq||wait>1)return State::unavailable;
    return static_cast<State>((before?1u:0u)|(wait?2u:0u));
}
}
