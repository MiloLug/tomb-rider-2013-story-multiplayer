#include "killlog.h"
#include <string.h>

namespace coop {

uint32_t AreaHash(const char* area) {
    if (!area || !*area) return 0;
    uint32_t hash = 2166136261u;
    for (; *area; ++area) hash = (hash ^ static_cast<uint8_t>(*area)) * 16777619u;
    return hash ? hash : 1;
}

size_t EncodeKills(const KillRecord* records, size_t count, KillMessage& out) {
    if (!count || count > kKillPerMessage) return 0;
    out = {};
    out.magic = kKillMagic;
    out.protocol = kProtocol;
    out.count = static_cast<uint8_t>(count);
    memcpy(out.records, records, count * sizeof(KillRecord));
    return 8 + count * sizeof(KillRecord);
}

bool DecodeKills(const void* data, size_t size, KillRecord* out, size_t* count) {
    if (!data || size < 8 + sizeof(KillRecord) || size > sizeof(KillMessage)) return false;
    KillMessage message{};
    memcpy(&message, data, size);
    if (message.magic != kKillMagic || message.protocol != kProtocol || message.reserved) return false;
    if (message.count < 1 || message.count > kKillPerMessage || size != 8 + message.count * sizeof(KillRecord))
        return false;
    for (size_t i = 0; i < message.count; ++i)
        if (!message.records[i].id || message.records[i].id >= kPlacedIdLimit || !message.records[i].area) return false;
    memcpy(out, message.records, message.count * sizeof(KillRecord));
    *count = message.count;
    return true;
}

KillLog::Entry* KillLog::Find(KillRecord record) {
    for (size_t i = 0; i < count_; ++i)
        if (entries_[i].record.id == record.id && entries_[i].record.area == record.area) return &entries_[i];
    return nullptr;
}

bool KillLog::Add(KillRecord record, bool local) {
    if (Find(record)) return false;
    if (count_ == kKillMax) {
        memmove(entries_, entries_ + 1, (kKillMax - 1) * sizeof(Entry));
        --count_;
    }
    entries_[count_++] = {record, local, local, false};
    return true;
}

size_t KillLog::Pending(uint32_t area, KillRecord* out, size_t max, size_t skip) const {
    size_t n = 0;
    for (size_t i = 0; i < count_ && n < max; ++i) {
        const Entry& e = entries_[i];
        if (e.applied || e.failed || e.record.area != area) continue;
        if (skip) { --skip; continue; }
        out[n++] = e.record;
    }
    return n;
}

void KillLog::MarkApplied(KillRecord record) {
    if (auto* entry = Find(record)) entry->applied = true;
}

void KillLog::MarkFailed(KillRecord record) {
    if (auto* entry = Find(record)) entry->failed = true;
}

void KillLog::Reopen() {
    for (size_t i = 0; i < count_; ++i)
        if (!entries_[i].local) entries_[i].applied = false;
}

void KillNet::Send(uint64_t to, const KillRecord* records, size_t count) {
    // Runtime-born ids exist only on this machine, and one of them would make a receiver drop its whole chunk.
    KillRecord sendable[kKillMax];
    size_t kept = 0;
    for (size_t i = 0; i < count && kept < kKillMax; ++i)
        if (records[i].id && records[i].id < kPlacedIdLimit) sendable[kept++] = records[i];
    records = sendable;
    count = kept;
    for (size_t at = 0; at < count; at += kKillPerMessage) {
        KillMessage message;
        const size_t chunk = count - at < kKillPerMessage ? count - at : kKillPerMessage;
        const size_t bytes = EncodeKills(records + at, chunk, message);
        if (bytes) send_(ctx_, to, &message, bytes);
    }
}

void KillNet::Local(const Peers& peers, KillRecord record) {
    if (!log_.Add(record, true)) return;
    for (int i = 0; i < kMaxPeers; ++i)
        if (peers.at(i).state() == State::connected) Send(peers.at(i).peer(), &record, 1);
}

size_t KillNet::Receive(const Peers& peers, uint64_t from, const void* data, size_t size) {
    bool known = false;
    for (int i = 0; i < kMaxPeers; ++i)
        known |= peers.at(i).peer() == from && (peers.at(i).state() == State::connected || peers.at(i).state() == State::calling || peers.at(i).state() == State::lost);
    KillRecord records[kKillPerMessage];
    size_t count = 0, added = 0;
    if (!known || !DecodeKills(data, size, records, &count)) return 0;
    for (size_t i = 0; i < count; ++i) added += log_.Add(records[i], false);
    return added;
}

void KillNet::Tick(const Peers& peers) {
    for (int i = 0; i < kMaxPeers; ++i) {
        const auto& link = peers.at(i);
        if (link.state() != State::connected) { sentTo_[i] = 0; continue; }
        if (sentTo_[i] == link.peer()) continue;
        sentTo_[i] = link.peer();
        KillRecord all[kKillMax];
        for (size_t n = 0; n < log_.size(); ++n) all[n] = log_.at(n);
        if (log_.size()) Send(link.peer(), all, log_.size());
    }
}

}  // namespace coop
