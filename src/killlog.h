#pragma once
#include <stddef.h>
#include <stdint.h>
#include "peers.h"

namespace coop {

constexpr uint32_t kKillMagic = 0x4b435254;
constexpr size_t kKillPerMessage = 64;
constexpr size_t kKillMax = 1024;
// introUniqueID at or above this is a runtime birth from a local counter, not shared between machines.
constexpr uint32_t kPlacedIdLimit = 0x40000000;

struct KillRecord {
    uint32_t id;    // introUniqueID of the killed NPC
    uint32_t area;  // AreaHash of the sender's base-area name
};
struct KillMessage {
    uint32_t magic;
    uint8_t protocol;
    uint8_t count;
    uint16_t reserved;
    KillRecord records[kKillPerMessage];
};
static_assert(sizeof(KillRecord) == 8 && sizeof(KillMessage) == 8 + 8 * kKillPerMessage, "wire size; bump kProtocol on change");

// FNV-1a 32; 0 means unknown and is never returned for a non-empty name.
uint32_t AreaHash(const char* area);
// Bytes written to out, 0 when count is 0 or above kKillPerMessage.
size_t EncodeKills(const KillRecord* records, size_t count, KillMessage& out);
bool DecodeKills(const void* data, size_t size, KillRecord* out, size_t* count);

// Session set of kills, bounded; the oldest record goes first.
class KillLog {
public:
    // false when the record is known. A local record is already applied on this machine.
    bool Add(KillRecord record, bool local);
    // Skips the first `skip` matches so a caller can page past records that cannot be applied yet.
    size_t Pending(uint32_t area, KillRecord* out, size_t max, size_t skip = 0) const;
    void MarkApplied(KillRecord record);
    void MarkFailed(KillRecord record);
    // After a checkpoint reload: remote records are retried; local and failed ones stay.
    void Reopen();
    size_t size() const { return count_; }
    const KillRecord& at(size_t i) const { return entries_[i].record; }
    void Clear() { count_ = 0; }

private:
    struct Entry { KillRecord record; bool local, applied, failed; };
    Entry* Find(KillRecord record);
    Entry entries_[kKillMax];
    size_t count_ = 0;
};

using KillSendFn = void (*)(void* ctx, uint64_t to, const void* data, size_t size);

class KillNet {
public:
    KillNet(KillSendFn send, void* ctx) : send_(send), ctx_(ctx) {}
    // Record a kill made on this machine and send it to every connected link.
    void Local(const Peers& peers, KillRecord record);
    // Only a peer with a live link (calling, connected or lost) may send: the reliable channel can beat the state packet. Returns the number of new records.
    size_t Receive(const Peers& peers, uint64_t from, const void* data, size_t size);
    // Resends the whole set to a link that just connected. The set lives for the whole session.
    void Tick(const Peers& peers);
    KillLog& log() { return log_; }

private:
    void Send(uint64_t to, const KillRecord* records, size_t count);
    KillSendFn send_;
    void* ctx_;
    KillLog log_;
    uint64_t sentTo_[kMaxPeers]{};
};

}  // namespace coop
