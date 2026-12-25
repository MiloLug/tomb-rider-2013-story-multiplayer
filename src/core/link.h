#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/snapshot.h"

namespace coop {

constexpr uint32_t kMagic = 0x50435254;
constexpr uint8_t kProtocol = 13;
constexpr uint32_t kSnapshotFreshMs = 500;
constexpr uint32_t kSendEveryMs = 100;
constexpr uint32_t kLostAfterMs = 3000;
constexpr uint32_t kGiveUpAfterMs = 60000;

enum class State : uint8_t { idle, calling, ringing, connected, lost, noAnswer };
enum class Msg : uint8_t { call = 1, state = 2, hangup = 3 };

struct Packet {
    uint32_t magic;
    uint8_t protocol;
    Msg type;
    uint8_t firing;
    uint8_t reserved;
    uint32_t seq;
    uint32_t stamp;
    uint32_t echo;  // peer's last stamp, 0 if none
    uint32_t held;  // ms the echoed stamp waited here
    Snapshot snapshot;
};
static_assert(sizeof(Packet) == 184 && offsetof(Packet, snapshot) == 24, "wire size; bump kProtocol on change");

bool WellFormed(const Packet& packet);  // its fields; magic and protocol are the caller's

using SendFn = void (*)(void* ctx, uint64_t to, const Packet& packet);

// Feed Receive only with packets from Steam friends: any of them can make it ring.
class Link {
public:
    Link(SendFn send, void* ctx) : send_(send), ctx_(ctx) {}

    void Call(uint64_t peer, uint32_t now);
    void Incoming(uint64_t from, uint32_t now);
    void Accept(uint32_t now);
    void HangUp(uint32_t now);
    void Receive(uint64_t from, const void* data, size_t size, uint32_t now);
    void Tick(uint32_t now, bool firing, const Snapshot& snapshot = {});
    const Snapshot* peerSnapshot(uint32_t now, uint32_t maxAge = kSnapshotFreshMs) const {
        return state_ == State::connected && !peerProtocol_ && now - heard_ <= maxAge &&
               (remote_.flags & Playing) ? &remote_ : nullptr;
    }

    State state() const { return state_; }
    uint64_t peer() const { return peer_; }
    bool peerFiring() const { return state_ == State::connected && peerFiring_; }
    int pingMs() const { return ping_; }                       // -1 until measured
    uint8_t peerProtocol() const { return peerProtocol_; }     // 0 unless it differs

private:
    void Reset(uint64_t peer, State state, uint32_t now);
    void Send(Msg type, uint32_t now, bool firing);

    SendFn send_;
    void* ctx_;
    State state_ = State::idle;
    uint64_t peer_ = 0;
    uint64_t dismissed_ = 0;
    uint32_t dismissedAt_ = 0;
    bool caller_ = false;
    bool peerFiring_ = false;
    bool sentFiring_ = false;
    uint8_t peerProtocol_ = 0;
    int ping_ = -1;
    uint32_t since_ = 0;
    uint32_t heard_ = 0;
    uint32_t sent_ = 0;
    uint32_t seq_ = 0;
    uint32_t peerSeq_ = 0;
    uint32_t peerStamp_ = 0;
    uint32_t peerStampAt_ = 0;
    Snapshot local_{}, remote_{};
};

}  // namespace coop
