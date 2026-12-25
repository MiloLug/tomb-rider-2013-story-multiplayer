#pragma once
#include "core/link.h"

namespace coop {

// Transport connections only: no implicit party membership or forwarding.
constexpr int kMaxPeers = 3;

class Peers {
public:
    Peers(SendFn send, void* ctx) : links_{{send, ctx}, {send, ctx}, {send, ctx}} {}
    Link* Find(uint64_t id);
    Link* Call(uint64_t id, uint32_t now);
    Link* Incoming(uint64_t id, uint32_t now);
    void Receive(uint64_t from, const void* data, size_t size, uint32_t now);
    void Tick(uint32_t now, bool firing, const Snapshot& snapshot = {});
    void HangUp(uint32_t now);
    Link* Ringing();
    const Link& at(int i) const { return links_[i]; }
    int connected() const;
    bool firing() const;

private:
    Link* Allocate(uint64_t id);
    bool ProlongMute(uint64_t id, uint32_t now);  // false when there is none
    Link links_[kMaxPeers];
    // Keep rejection history outside reusable connection slots.
    struct Mute { uint64_t id = 0; uint32_t last = 0; } muted_[16];
    unsigned nextMute_ = 0;
};

// Callback bursts must not overwrite earlier requests. Bounded and deduplicated.
class RequestQueue {
public:
    bool Push(uint64_t id) {
        if (!id) return false;
        for (unsigned i = 0; i < count_; ++i)
            if (ids_[(head_ + i) % 16] == id) return true;
        if (count_ == 16) return false;
        ids_[(head_ + count_++) % 16] = id;
        return true;
    }
    uint64_t Pop() {
        if (!count_) return 0;
        const uint64_t id = ids_[head_];
        head_ = (head_ + 1) % 16;
        --count_;
        return id;
    }
private:
    uint64_t ids_[16]{};
    unsigned head_ = 0, count_ = 0;
};
}  // namespace coop
