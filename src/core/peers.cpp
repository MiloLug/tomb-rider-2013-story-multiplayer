#include "core/peers.h"
#include <string.h>

namespace coop {
Link* Peers::Find(uint64_t id) {
    if (!id) return nullptr;
    for (auto& link : links_) if (link.peer() == id) return &link;
    return nullptr;
}

Link* Peers::Allocate(uint64_t id) {
    if (!id) return nullptr;
    if (auto* existing = Find(id)) return existing;
    for (auto& link : links_)
        if (link.state() == State::idle || link.state() == State::noAnswer) return &link;
    return nullptr;
}

bool Peers::Muted(uint64_t id, uint32_t now) {
    for (auto& entry : muted_) {
        if (entry.id != id) continue;
        if (now - entry.last > kGiveUpAfterMs) { entry.id = 0; return false; }
        entry.last = now;
        return true;
    }
    return false;
}

Link* Peers::Call(uint64_t id, uint32_t now) {
    auto* link = Allocate(id);
    if (!link) return nullptr;
    if (link->state() == State::idle || link->state() == State::noAnswer) {
        for (auto& entry : muted_) if (entry.id == id) entry.id = 0;
        link->Call(id, now);
    }
    return link;
}

Link* Peers::Incoming(uint64_t id, uint32_t now) {
    if (!id || Muted(id, now)) return nullptr;
    auto* link = Allocate(id);
    if (!link) return nullptr;
    link->Incoming(id, now);
    return link->peer() == id ? link : nullptr;
}

void Peers::Receive(uint64_t from, const void* data, size_t size, uint32_t now) {
    if (auto* link = Find(from)) { link->Receive(from, data, size, now); return; }
    Packet p{};
    if (!data || size != sizeof p) return;
    memcpy(&p, data, sizeof p);
    // Unknown senders may allocate a slot only with a valid call.
    if (p.magic != kMagic || p.protocol != kProtocol || p.type != Msg::call ||
        p.firing > 1 || p.reserved || !Valid(p.snapshot) || p.snapshot.flags) return;
    Incoming(from, now);
}

void Peers::Tick(uint32_t now, bool firing, const Snapshot& snapshot) {
    for (auto& link : links_) link.Tick(now, firing, snapshot);
}

Link* Peers::Ringing() {
    for (auto& link : links_) if (link.state() == State::ringing) return &link;
    return nullptr;
}

void Peers::HangUp(uint32_t now) {
    // Dismiss one invitation without disconnecting the other players.
    if (auto* link = Ringing()) {
        muted_[nextMute_++ % 16] = {link->peer(), now};
        link->HangUp(now);
        return;
    }
    for (auto& link : links_) link.HangUp(now);
}

int Peers::connected() const {
    int count = 0;
    for (const auto& link : links_) count += link.state() == State::connected;
    return count;
}

bool Peers::firing() const {
    for (const auto& link : links_) if (link.peerFiring()) return true;
    return false;
}
}  // namespace coop
