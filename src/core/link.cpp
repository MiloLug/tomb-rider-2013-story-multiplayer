#include "core/link.h"

#include <string.h>

namespace coop {

bool WellFormed(const Packet& p) {
    return (p.type == Msg::call || p.type == Msg::state || p.type == Msg::hangup) && p.firing <= 1 && !p.reserved &&
           Valid(p.snapshot) && (p.type == Msg::state || !p.snapshot.flags);
}

void Link::Reset(uint64_t peer, State state, uint32_t now) {
    peer_ = peer;
    state_ = state;
    caller_ = false;
    peerFiring_ = false;
    peerProtocol_ = 0;
    ping_ = -1;
    since_ = heard_ = now;
    sent_ = now - kSendEveryMs;
    peerSeq_ = 0;
    peerStamp_ = 0;
    remote_ = {};
    local_ = {};
}

void Link::Call(uint64_t peer, uint32_t now) {
    Reset(peer, State::calling, now);
    caller_ = true;
    dismissed_ = 0;
}

void Link::Incoming(uint64_t from, uint32_t now) {
    // A dismissed caller keeps sending until it gives up; stay quiet as long as it does.
    if (from == dismissed_ && now - dismissedAt_ <= kGiveUpAfterMs) {
        dismissedAt_ = now;
        return;
    }
    if (state_ == State::idle || state_ == State::noAnswer) Reset(from, State::ringing, now);
    else if (state_ == State::ringing && from == peer_) heard_ = now;
}

void Link::Accept(uint32_t now) {
    if (state_ == State::ringing) Reset(peer_, State::calling, now);
}

void Link::HangUp(uint32_t now) {
    // Sending to a caller would accept the session, so a rejected call gets no reply.
    if (state_ == State::calling || state_ == State::connected || state_ == State::lost)
        Send(Msg::hangup, now, false);
    if (state_ == State::ringing) {
        dismissed_ = peer_;
        dismissedAt_ = now;
    }
    Reset(0, State::idle, now);
}

void Link::Receive(uint64_t from, const void* data, size_t size, uint32_t now) {
    Packet p{};
    if (!from || !data || size < offsetof(Packet, type)) return;
    memcpy(&p, data, size < sizeof p ? size : sizeof p);
    if (p.magic != kMagic) return;
    if (p.protocol != kProtocol) {
        if (from == peer_ && state_ != State::idle) peerProtocol_ = p.protocol;
        return;
    }
    if (size != sizeof p || !WellFormed(p)) return;

    if (state_ == State::idle || state_ == State::noAnswer) {
        if (p.type == Msg::call) Incoming(from, now);
        return;
    }
    if (from != peer_) return;
    if (p.type == Msg::hangup) {
        Reset(0, State::idle, now);
        return;
    }
    if (state_ == State::ringing) {
        heard_ = now;
        return;
    }
    // Calls skip the order check: a restarted peer counts from 1 again.
    if ((state_ == State::connected || state_ == State::lost) &&
        p.type == Msg::state && int32_t(p.seq - peerSeq_) <= 0) return;

    state_ = State::connected;
    heard_ = now;
    peerSeq_ = p.seq;
    peerProtocol_ = 0;
    peerFiring_ = p.firing != 0;
    peerStamp_ = p.stamp;
    peerStampAt_ = now;
    remote_ = p.snapshot;
    if (p.echo) {
        const int32_t ping = int32_t(now - p.echo - p.held);
        ping_ = ping > 0 ? ping : 0;
    }
}

void Link::Send(Msg type, uint32_t now, bool firing) {
    Packet p{};
    p.magic = kMagic;
    p.protocol = kProtocol;
    p.type = type;
    p.firing = firing;
    p.seq = ++seq_;
    p.stamp = now;
    p.echo = peerStamp_;
    p.held = peerStamp_ ? now - peerStampAt_ : 0;
    if (type == Msg::state && state_ == State::connected) p.snapshot = local_;
    sent_ = now;
    sentFiring_ = firing;
    send_(ctx_, peer_, p);
}

void Link::Tick(uint32_t now, bool firing, const Snapshot& snapshot) {
    const Snapshot safe = Valid(snapshot) ? snapshot : Snapshot{};
    const bool changed = safe.flags != local_.flags || safe.instance != local_.instance ||
                         strcmp(safe.area, local_.area) != 0;
    local_ = safe;
    if (state_ == State::connected && now - heard_ > kLostAfterMs) state_ = State::lost;
    if (state_ == State::calling && now - since_ > kGiveUpAfterMs) state_ = State::noAnswer;
    if (state_ == State::ringing && now - heard_ > kGiveUpAfterMs) Reset(0, State::idle, now);

    if (state_ != State::calling && state_ != State::connected && state_ != State::lost) return;
    if (now - sent_ >= kSendEveryMs || firing != sentFiring_ || changed)
        Send(state_ == State::calling && caller_ ? Msg::call : Msg::state, now, firing);
}

}  // namespace coop
