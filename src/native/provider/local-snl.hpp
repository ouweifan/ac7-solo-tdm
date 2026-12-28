#pragma once
#include "local-room.h"
#include <array>
#include <cstdint>
#include <cstddef>

namespace bot_tdm {
using Ref=LR_Ref;
struct Pilot { Ref descriptor{}; };
struct Primary {
    Ref session{},embedded{},client{};
    bool same(Primary b)const noexcept {
        return session==b.session && embedded==b.embedded && client==b.client;
    }
};
struct Creation {
    LR_Ticket ticket{};
    Primary primary{};
    std::uint32_t sessionKind{};
    unsigned capacity{};
    LR_Filters filters{};
    bool filtered{};
    unsigned roomOption{}; // original boolean setting preserved, no platform mapping
};
struct Admission {
    LR_Ticket ticket{};
    Ref session{};
    unsigned seat{};
    Pilot pilot{};
};
// poll returns one value-owned event, valid after poll returns. Never a Steam event.
struct Notice {
    Creation created{};
    Admission join{};
    LR_EventKind terminal{LR_NONE};
};
struct Channel {
    LR_Ticket room{};
    LR_Pair owner{};
};
struct Datagram { Channel source{}; unsigned bytes{},sequence{}; };
struct Reader {
    bool (*available)(Ref,std::size_t){};
    Ref (*object)(Ref){};
    unsigned (*number)(Ref){};
    // Must check the current game thread and the active standalone Bot mode.
    // This must not be inferred from there being no pending platform request.
    bool (*standaloneBots)() noexcept{};
    // After attach, the owner may require one exact per-session Bot table.
    bool (*primaryMethods)(Ref session,Ref table) noexcept{};
};
struct PrimaryView {
    Primary primary{};
    Ref host{},match{},matchSession{},matchClient{};
    unsigned state{};
    bool platformPending{},localIdCached{},menuBusy{};
    unsigned clients{},members{};
    std::array<Ref,8> clientList{};
    std::array<LR_Pair,8> memberList{};
};
enum class Update { invalid, waiting, created, join, hostReady, ready, ended, failed };

// Own and update only on the game thread, outside native listener dispatch.
// The mod owns the service only. All native references are borrowed.
class LocalSnl final {
public:
    LocalSnl()=default;
    LocalSnl(const LocalSnl&)=delete;
    LocalSnl& operator=(const LocalSnl&)=delete;
    ~LocalSnl();
    // Engine notification, post-registration notification, then the first map.
    bool arm(Reader,Ref image,Ref manager) noexcept;
    // Only at the real first GameInstance notification if the earlier
    // engine notification was missed. Requires an untouched idle session.
    bool attachIdle(Reader,Ref image,Ref manager) noexcept;
    bool attach() noexcept;
    bool ownsPrimary() noexcept;
    // Called synchronously at the stock submit point, before list destruction.
    // This call never consumes or clears AC7's copy and never submits to Steam.
    LR_Ticket submitTdm(Ref session,Ref settings,
               const std::array<Pilot,7>&,unsigned timeoutMs) noexcept;
    Update poll(LR_Ticket,Notice&) noexcept;
    bool refuse(const Admission&) noexcept;
    bool send(Channel from,Channel to,const void*,unsigned bytes) noexcept;
    bool receive(Channel to,Datagram&,void*,unsigned capacity) noexcept;
    // Correlate the client's admission with a single native roster entry.
    // The caller never supplies a synthetic player object.
    bool accepted(const Admission&,Ref client) noexcept;
    bool roster(std::array<LR_Pair,8>&) noexcept;
    bool transition(LR_Phase) noexcept;
    // Request local retirement before native teardown. One final poll then
    // completes it without reading any native object, including the manager.
    bool leave(LR_Ticket) noexcept;
    bool close() noexcept;
    LR_EventKind lastEvent()const noexcept{return last_;}
private:
    LR_Service* service_{};
    LR_Ticket ticket_{};
    Primary primary_{};
    bool channel(Channel,unsigned&) const noexcept;
    Reader reader_{};
    Ref image_{},manager_{},sentinel_{};
    std::array<Pilot,7> pilots_{};
    std::array<LR_Pair,8> actual_{};
    bool pendingHost(LR_Filters&,unsigned& kind,unsigned& setting) noexcept;
    LR_Filters submitted_{};
    bool consumedRequest(const PrimaryView&,LR_Filters&) noexcept;
    std::uint32_t version_{};
    unsigned setting_{};
    unsigned thread_{},count_{};
    Ref match_{};
    Admission pending_{};
    LR_EventKind last_{LR_NONE};
    bool filters_{},sent_{},offered_{},published_{},leaving_{};
    bool onOwner()const noexcept;
    bool here()const noexcept;
    bool snapshot(PrimaryView&) noexcept;
    bool confirmed(const PrimaryView&,std::array<LR_Pair,8>&) const noexcept;
    bool bound(const PrimaryView&)const noexcept;
    bool validatePair(LR_Pair,const PrimaryView&)const noexcept;
    Update fail()noexcept;
};
}
