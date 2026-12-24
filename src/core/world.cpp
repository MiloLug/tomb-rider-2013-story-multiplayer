#include "core/world.h"

#include <limits.h>
#include <math.h>
#include <string.h>

namespace coop {
namespace {

constexpr float kFar = 10000000.f;

bool Finite(const float* values, size_t count, float limit) {
    for (size_t i = 0; i < count; ++i)
        if (!isfinite(values[i]) || fabsf(values[i]) > limit) return false;
    return true;
}
float Squared(const float a[3], const float b[3]) {
    float sum = 0;
    for (int i = 0; i < 3; ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
    return sum;
}
bool Within(const float a[3], const float b[3], float range) { return Squared(a, b) <= range * range; }

}  // namespace

uint32_t AreaHash(const char* area) {
    if (!area || !*area) return 0;
    uint32_t hash = 2166136261u;
    for (; *area; ++area) hash = (hash ^ static_cast<uint8_t>(*area)) * 16777619u;
    return hash ? hash : 1;
}

bool Linked(const Peers& peers, uint64_t from) {
    if (!from) return false;
    for (int i = 0; i < kMaxPeers; ++i) {
        const State state = peers.at(i).state();
        if (peers.at(i).peer() == from && (state == State::connected || state == State::calling || state == State::lost))
            return true;
    }
    return false;
}

size_t EncodeNpcs(NpcKind kind, uint32_t area, uint32_t sequence, int part, int parts, const NpcEntry* entries, size_t count,
                  NpcMessage& out) {
    if (!area || part < 0 || part >= parts || parts > int(kNpcParts) || count > kNpcPerPart) return 0;
    memset(&out, 0, sizeof out);
    out.magic = kNpcMagic;
    out.protocol = kProtocol;
    out.kind = kind;
    out.part = uint8_t(part);
    out.parts = uint8_t(parts);
    out.count = uint32_t(count);
    out.area = area;
    out.sequence = sequence;
    if (count) memcpy(out.entries, entries, count * sizeof *entries);
    return kNpcHeader + count * sizeof *entries;
}

bool DecodeNpcs(const void* data, size_t size, NpcMessage& out) {
    if (!data || size < kNpcHeader || size > sizeof out) return false;
    memset(&out, 0, sizeof out);
    memcpy(&out, data, size);
    if (out.magic != kNpcMagic || out.protocol != kProtocol || !out.area) return false;
    if (out.kind != NpcKind::list && out.kind != NpcKind::offer) return false;
    if (!out.parts || out.parts > kNpcParts || out.part >= out.parts) return false;
    if (out.count > kNpcPerPart || size != kNpcHeader + out.count * sizeof(NpcEntry)) return false;
    for (size_t i = 0; i < out.count; ++i) {
        const NpcEntry& e = out.entries[i];
        if (!e.id || e.id > INT_MAX || !e.object || e.object > 0xffff || e.flags > 0xffff) return false;
        if (!Finite(e.position, 3, kFar) || !Finite(&e.yaw, 1, 1000000.f)) return false;
        if (!e.originId != !e.originPeer) return false;
    }
    return true;
}

size_t EventSize(const EventMessage& m) {
    switch (m.type) {
    case EventType::damage: return kEventHeader + sizeof m.damage;
    case EventType::death: return kEventHeader + sizeof m.death;
    case EventType::item: return kEventHeader + sizeof m.item;
    case EventType::trait: return kEventHeader + sizeof m.trait;
    case EventType::scene: return kEventHeader + sizeof m.scene;
    case EventType::input: return m.input.count <= kInputMax ? kEventHeader + 4 + m.input.count * sizeof(InputEntry) : 0;
    case EventType::struggle: return kEventHeader + sizeof m.struggle;
    case EventType::reloaded: return kEventHeader + sizeof m.reloaded;
    case EventType::looks: return m.looks.count <= kLookMax ? kEventHeader + kLooksHeader + m.looks.count * sizeof(LookEntry) : 0;
    }
    return 0;
}

size_t EncodeEvent(EventMessage& message) {
    message.magic = kEventMagic;
    message.protocol = kProtocol;
    message.reserved = 0;
    return EventSize(message);
}

bool SharedItemType(uint32_t type) {
    switch (type) {
    case 0: case 1: case 2: case 3: case 5: case 6: case 7: case 12: case 13: case 14: case 16: return true;
    }
    return false;
}

bool DecodeEvent(const void* data, size_t size, EventMessage& out) {
    if (!data || size < kEventHeader + 4 || size > sizeof out) return false;
    memset(&out, 0, sizeof out);
    memcpy(&out, data, size);
    if (out.magic != kEventMagic || out.protocol != kProtocol || out.reserved || size != EventSize(out)) return false;
    switch (out.type) {
    case EventType::damage:
        return out.damage.id && out.damage.id <= INT_MAX && out.damage.amount >= 0 && out.damage.amount <= 10000000 &&
               out.damage.killed <= 1 && (out.damage.amount || out.damage.killed);
    case EventType::death:
        return out.death.id && out.death.id <= INT_MAX && out.death.object && out.death.object <= 0xffff && out.death.area &&
               out.death.again <= 1 && Finite(out.death.position, 3, kFar);
    case EventType::item: return out.item.object && out.item.object <= 0xffff && SharedItemType(out.item.type);
    case EventType::trait: return out.trait.id < kTraitCount;
    case EventType::scene:
        return out.scene.unit <= 0xffff && out.scene.cine <= 0xffff && out.scene.phase >= ScenePhase::request &&
               out.scene.phase <= ScenePhase::actorDied && Finite(out.scene.position, 3, kFar);
    case EventType::input:
        for (size_t i = 0; i < out.input.count; ++i) {
            const InputEntry& e = out.input.entries[i];
            if (e.action >= kActionCount || e.down > 3 || !Finite(&e.analog, 1, 1000.f) || !Finite(e.direction, 3, 1000.f))
                return false;
        }
        return true;
    case EventType::struggle: return Finite(&out.struggle.meter, 1, 1000000.f) && out.struggle.state < kStruggleStates;
    case EventType::reloaded: return out.reloaded.area != 0 && out.reloaded.age <= kTogetherMs;
    case EventType::looks:
        for (size_t i = 0; i < out.looks.count; ++i) if (out.looks.entries[i].id > INT_MAX || !out.looks.entries[i].object) return false;
        return out.looks.count && out.looks.unit <= 0xffff && out.looks.cine <= 0xffff && !out.looks.reserved;
    }
    return false;
}

bool NpcAssembler::Receive(const NpcMessage& m, uint32_t now) {
    // A restarted sender counts from 1 again; silence as long as a lost claim tells it from a late packet.
    if (any_ && now - heardAt_ > kClaimLostMs) { any_ = false; have_ = 0; }
    if (any_ && int32_t(m.sequence - doneSequence_) <= 0) return false;
    if (have_ && int32_t(m.sequence - sequence_) < 0) return false;
    if (!have_ || m.sequence != sequence_ || m.parts != expected_ || m.area != area_) {
        have_ = 0;
        sequence_ = m.sequence;
        expected_ = m.parts;
        area_ = m.area;
    }
    memcpy(parts_[m.part], m.entries, m.count * sizeof(NpcEntry));
    counts_[m.part] = uint8_t(m.count);
    have_ |= 1u << m.part;
    if (have_ != (1u << expected_) - 1) return false;
    doneCount_ = 0;
    for (int part = 0; part < expected_; ++part) {
        memcpy(done_ + doneCount_, parts_[part], counts_[part] * sizeof(NpcEntry));
        doneCount_ += counts_[part];
    }
    have_ = 0;
    any_ = true;
    doneSequence_ = m.sequence;
    heardAt_ = now;
    return true;
}

void AreaClaim::Heard(uint64_t peer, uint32_t area, uint32_t now) {
    Claim* free = nullptr;
    for (auto& claim : claims_) {
        if (claim.peer == peer) { claim.area = area; claim.at = now; return; }
        if (!claim.peer || now - claim.at > kClaimLostMs) free = &claim;
    }
    if (free) *free = {peer, area, now};
}

void AreaClaim::Forget(uint64_t peer) {
    for (auto& claim : claims_) if (claim.peer == peer) claim = {};
}

void AreaClaim::Reload(uint32_t now) {
    decider_ = 0;
    enteredAt_ = now;
}

void AreaClaim::Update(uint32_t now, uint32_t area, bool paused) {
    if (!area) { area_ = other_ = 0; decider_ = 0; return; }
    if (!area_) { area_ = area; other_ = 0; Reload(now); }
    else if (area == area_) other_ = 0;
    else if (area != other_) { other_ = area; otherSince_ = now; }
    else if (now - otherSince_ >= kClaimLostMs) { area_ = area; other_ = 0; Reload(now); }

    if (!paused) playedAt_ = now;
    uint64_t lowest = 0;
    for (const auto& claim : claims_)
        if (claim.peer && claim.area == area_ && now - claim.at <= kClaimLostMs && (!lowest || claim.peer < lowest)) lowest = claim.peer;
    if (deciding()) {
        if (lowest && lowest < self_) decider_ = lowest;
        for (const auto& claim : claims_)
            if (paused && claim.peer && claim.area == area_ && int32_t(claim.at - playedAt_) > 0) decider_ = claim.peer;
    } else if (lowest) decider_ = lowest;
    else if (decider_ || now - enteredAt_ >= kClaimWaitMs) decider_ = self_;
}

bool DeathLog::Knows(const Entry& e, const DeathEvent& death) {
    if (e.death.object != death.object || e.death.area != death.area) return false;
    if (e.death.id == death.id && !memcmp(e.death.position, death.position, sizeof death.position)) return true;
    for (size_t i = 0; i < e.otherCount; ++i)
        if (e.others[i].id == death.id && !memcmp(e.others[i].position, death.position, sizeof death.position)) return true;
    return false;
}

bool DeathLog::ToldBy(const Entry& e, uint64_t teller) {
    bool told = e.teller == teller;
    for (size_t i = 0; i < e.otherCount; ++i) told |= e.others[i].teller == teller;
    return told;
}

void DeathLog::Add(const DeathEvent& death, uint64_t teller, bool used, uint32_t now) {
    // Both sides send all their records at every connect; a second copy would kill one more enemy.
    for (size_t i = 0; i < count_; ++i) if (Knows(entries_[i], death)) return;
    // While the deciding game changes, both the old and the new one may tell the same death, each with its own id.
    Entry* same = nullptr;
    float least = kSameBodyRange * kSameBodyRange;
    for (size_t i = 0; i < count_; ++i) {
        Entry& e = entries_[i];
        if (e.death.area != death.area || e.death.object != death.object || e.otherCount == kMaxPeers || ToldBy(e, teller) ||
            now - death.age - e.at + kSameBodyMs >= 2 * kSameBodyMs) continue;
        const float distance = Squared(e.death.position, death.position);
        if (distance <= least) { least = distance; same = &e; }
    }
    if (same) {
        Told& told = same->others[same->otherCount++];
        told = {teller, death.id, {death.position[0], death.position[1], death.position[2]}};
        if (used && !same->used) { same->used = true; same->usedAt = now; }
        return;
    }
    if (count_ == kDeathMax) {
        memmove(entries_, entries_ + 1, (kDeathMax - 1) * sizeof *entries_);
        --count_;
    }
    entries_[count_++] = {death, teller, now - death.age, now, used, {}, 0};
}

bool DeathLog::Take(uint32_t area, uint32_t object, const float position[3], uint32_t now) {
    Entry* best = nullptr;
    float least = kPairRange * kPairRange;
    for (size_t i = 0; i < count_; ++i) {
        Entry& e = entries_[i];
        if (e.used || e.death.area != area || e.death.object != object) continue;
        const float distance = Squared(e.death.position, position);
        if (distance <= least) { least = distance; best = &e; }
    }
    if (best) { best->used = true; best->usedAt = now; }
    return best != nullptr;
}

void DeathLog::Reopen(uint32_t area, uint32_t since) {
    for (size_t i = 0; i < count_; ++i)
        if (entries_[i].death.area == area && int32_t(entries_[i].usedAt - since) >= 0) entries_[i].used = false;
}

void DeathLog::Drop(uint32_t area, uint32_t since, uint32_t until) {
    size_t kept = 0;
    for (size_t i = 0; i < count_; ++i)
        if (entries_[i].death.area != area || int32_t(entries_[i].at - since) < 0 || int32_t(entries_[i].at - until) > 0) entries_[kept++] = entries_[i];
    count_ = kept;
}

NpcBook::Local* NpcBook::FindLocal(uint32_t id) {
    for (size_t i = 0; id && i < localCount_; ++i) if (locals_[i].npc.id == id) return &locals_[i];
    return nullptr;
}

NpcBook::Shared* NpcBook::FindShared(uint32_t id) {
    for (size_t i = 0; id && i < sharedCount_; ++i) if (shared_[i].entry.id == id) return &shared_[i];
    return nullptr;
}

uint32_t NpcBook::SharedOf(uint32_t local) const {
    for (size_t i = 0; i < localCount_; ++i) if (locals_[i].npc.id == local) return locals_[i].shared;
    return 0;
}

size_t NpcBook::paired() const {
    size_t n = 0;
    for (size_t i = 0; i < localCount_; ++i) n += locals_[i].shared != 0;
    return n;
}

void NpcBook::Clear() {
    localCount_ = sharedCount_ = 0;
    for (auto& birth : births_) birth = {};
}

void NpcBook::Pair(Local& local, Shared& shared) {
    local.shared = shared.entry.id;
    shared.local = local.npc.id;
    local.pending = 0;
}

void NpcBook::Unpair(Local& local, uint32_t now) {
    if (Shared* shared = FindShared(local.shared)) {
        shared->local = 0;
        shared->since = now;
        shared->dead |= local.dead;
    }
    local.shared = 0;
    local.since = now;
    local.pending = 0;
}

void NpcBook::DropLocal(size_t i, uint32_t now) {
    Unpair(locals_[i], now);
    locals_[i] = locals_[--localCount_];
}

void NpcBook::Adopt(Local& local) {
    for (auto& birth : births_) {
        if (!birth.key || birth.local != local.npc.id) continue;
        local.birthed = birth.shared != 0;  // the deciding game's copies are its own NPCs
        local.originId = birth.originId;
        local.originPeer = birth.originPeer;
        Shared* shared = FindShared(birth.shared);
        if (shared && !shared->local) Pair(local, *shared);
        birth = {};
        return;
    }
}

size_t NpcBook::List(NpcEntry* out) const {
    for (size_t i = 0; i < localCount_; ++i) {
        const Local& l = locals_[i];
        out[i] = {l.npc.id, l.npc.object, {l.npc.position[0], l.npc.position[1], l.npc.position[2]}, l.npc.yaw,
                  l.dead ? -1 : l.npc.hp, l.npc.flags, l.originId, l.originPeer};
    }
    return localCount_;
}

void NpcBook::SetShared(const NpcEntry* entries, size_t count, uint32_t now) {
    listedAt_ = now;
    for (size_t i = 0; i < sharedCount_; ++i) shared_[i].listed = false;
    for (size_t i = 0; i < count; ++i) {
        Shared* shared = FindShared(entries[i].id);
        if (!shared) {
            if (sharedCount_ == kNpcMax) continue;
            shared = &shared_[sharedCount_++];
            *shared = {};
            shared->since = now;
        } else if (Local* local = FindLocal(shared->local)) {
            const int32_t drop = shared->entry.hp - entries[i].hp;
            if (drop > 0) local->pending = local->pending > drop ? local->pending - drop : 0;
        }
        shared->entry = entries[i];
        shared->listed = true;
        if (entries[i].hp <= 0) shared->dead = true;
    }
    for (size_t i = 0; i < sharedCount_; ++i)
        if (shared_[i].listed && !shared_[i].local) continue;
        else if (shared_[i].listed) shared_[i].since = now;  // for a paired one: when it was last listed
}

void NpcBook::Offer(uint64_t from, const NpcEntry& entry, uint32_t now) {
    if (!deciding_) return;
    const uint32_t peer = Account(from);
    for (size_t i = 0; i < localCount_; ++i)
        if (locals_[i].originId == entry.id && locals_[i].originPeer == peer && locals_[i].npc.object == entry.object) return;
    for (const auto& origin : failed_) if (origin.id == entry.id && origin.peer == peer && origin.object == entry.object) return;
    // Several games miss the same enemy at once. The others find the first copy in the next lists; who still has none offers again.
    for (const auto& birth : births_)
        if (birth.key && birth.originId && birth.originPeer != peer && birth.entry.object == entry.object && Within(birth.entry.position, entry.position, kPairRange)) return;
    for (size_t i = 0; i < localCount_; ++i) {
        const Local& local = locals_[i];
        if (local.originId && !local.dead && local.originPeer != peer && now - local.since < kSameOfferMs && local.npc.object == entry.object &&
            Within(local.npc.position, entry.position, kPairRange)) return;
    }
    OpenBirth(entry, 0, entry.id, peer, now);
}

void NpcBook::Damage(const DamageEvent& damage) {
    Local* local = deciding_ ? FindLocal(damage.id) : nullptr;
    if (!local || local->dead) return;
    if (damage.killed) local->kill = true;
    // Subtracted from the health of the next scan: this game may have hurt the NPC since the last one.
    else local->owed += damage.amount;
}

void NpcBook::Death(uint32_t sharedId) {
    if (deciding_) return;
    if (Shared* shared = FindShared(sharedId)) { shared->dead = true; shared->entry.hp = 0; }
}

bool NpcBook::SharedDies(uint32_t sharedId) const {
    for (size_t i = 0; i < sharedCount_; ++i) if (shared_[i].entry.id == sharedId) return shared_[i].local != 0 || shared_[i].told;
    return false;
}

void NpcBook::Forget(uint32_t now) {
    for (size_t i = 0; i < localCount_; ++i) {
        // The deciding game may have gone before it passed this kill on.
        const Shared* shared = locals_[i].dead && locals_[i].diedAt ? FindShared(locals_[i].shared) : nullptr;
        if (shared && !locals_[i].kill && shared->listed && shared->entry.hp > 0) locals_[i].untold = true;
    }
    sharedCount_ = 0;
    for (auto& birth : births_) birth = {};
    for (size_t i = 0; i < localCount_; ++i) {
        Local& local = locals_[i];
        local.shared = local.originId = local.originPeer = 0;
        local.since = now;
        local.pending = 0;
        local.birthed = false;
    }
}

void NpcBook::OpenBirth(const NpcEntry& entry, uint32_t shared, uint32_t originId, uint32_t originPeer, uint32_t now) {
    Birthing* free = nullptr;
    for (auto& birth : births_) {
        if (!birth.key) free = &birth;
        else if (shared ? birth.shared == shared : (birth.originId == originId && birth.originPeer == originPeer)) {
            birth.entry = entry;
            return;
        }
    }
    if (free) *free = {++nextKey_ ? nextKey_ : ++nextKey_, shared, originId, originPeer, now, 0, entry, 0, false};
}

bool NpcBook::Wanted(uint32_t key) const {
    for (const auto& birth : births_) if (key && birth.key == key) return true;
    return false;
}

void NpcBook::PeerReloaded(uint64_t peer) {
    const uint32_t account = Account(peer);
    for (size_t i = 0; i < localCount_; ++i)
        if (locals_[i].originPeer == account) locals_[i].originId = locals_[i].originPeer = 0;
    for (auto& origin : failed_) if (origin.peer == account) origin = {};
    for (auto& birth : births_) if (birth.originId && birth.originPeer == account) birth = {};
}

bool NpcBook::Born(uint32_t key, uint32_t local, uint32_t now) {
    for (auto& birth : births_) {
        if (!key || birth.key != key) continue;
        birth.at = now;
        if (local) { birth.local = local; return true; }
        if (++birth.tries < kBirthTries) return true;
        ++missing_;
        if (Shared* shared = FindShared(birth.shared)) shared->failed = true;
        else if (birth.originId) failed_[nextFailed_++ % 32] = {birth.originId, birth.originPeer, birth.entry.object};
        birth = {};
        return true;
    }
    return false;
}

void NpcBook::EmitBirths(uint32_t now, NpcOrders& out) {
    for (auto& birth : births_) {
        if (!birth.key) continue;
        if (birth.shared) {
            const Shared* shared = FindShared(birth.shared);
            if (!birth.local && (!shared || shared->dead || shared->local)) { birth = {}; continue; }
        }
        if (birth.sent && now - birth.at < kBirthRetryMs) continue;
        if (birth.local) { birth = {}; continue; }  // created but never seen in the pool
        birth.sent = true;
        birth.at = now;
        const NpcEntry& e = birth.entry;
        out.births[out.birthCount++] = {birth.key, e.object, {e.position[0], e.position[1], e.position[2]}, e.yaw, e.hp};
    }
}

void NpcBook::Died(Local& local, uint32_t area, DeathLog& deaths, NpcOrders& out, uint32_t now) {
    local.dead = true;
    local.diedAt = now ? now : 1;
    if (deciding_) {
        EventMessage& m = out.events[out.eventCount++];
        m.type = EventType::death;
        m.death = {local.npc.id, local.npc.object,
                   {local.npc.position[0], local.npc.position[1], local.npc.position[2]}, area, local.repeat, 0};
        if (!local.repeat) deaths.Add(m.death, self_, true, now);
        return;
    }
    Shared* shared = FindShared(local.shared);
    if (!shared) {
        local.untold = !local.kill;
        // An order from before this game stopped deciding: the same death may have come in as an event too.
        if (local.kill && !local.repeat) deaths.Take(area, local.npc.object, local.npc.position, now);
        return;
    }
    if (!local.kill && !shared->dead) {
        EventMessage& m = out.events[out.eventCount++];
        m.type = EventType::damage;
        m.damage = {shared->entry.id, local.hp > 0 ? local.hp : 0, 1};
    }
    shared->dead = true;
}

bool NpcBook::SameOrigin(const Local& local, const Shared& shared) const {
    return shared.entry.originId == local.npc.id && shared.entry.originPeer == Account(self_) &&
           shared.entry.object == local.npc.object && Within(shared.entry.position, local.npc.position, kPairRange);
}

// An NPC killed here before the deciding game's list held its counterpart, which would come back as a new copy.
void NpcBook::TellDeaths(uint32_t now, NpcOrders& out) {
    for (size_t i = 0; i < localCount_; ++i) {
        Local& local = locals_[i];
        if (!local.untold) continue;
        Shared* found = nullptr;
        for (size_t j = 0; j < sharedCount_; ++j) {
            Shared& shared = shared_[j];
            if (shared.local || shared.dead || !shared.listed) continue;
            if (SameOrigin(local, shared)) { found = &shared; break; }
            if (!shared.entry.originId && now - local.diedAt < kUnpairedMs && shared.entry.object == local.npc.object &&
                Within(shared.entry.position, local.npc.position, kPairRange) &&
                (!found || Squared(shared.entry.position, local.npc.position) < Squared(found->entry.position, local.npc.position)))
                found = &shared;
        }
        if (!found || out.eventCount == kNpcMax) continue;
        EventMessage& m = out.events[out.eventCount++];
        m.type = EventType::damage;
        m.damage = {found->entry.id, 0, 1};
        found->dead = found->told = true;
        local.untold = false;
    }
}

void NpcBook::PairNearest() {
    for (size_t i = 0; i < localCount_; ++i) {
        Local& local = locals_[i];
        if (local.shared || local.dead || local.kill) continue;
        for (size_t j = 0; j < sharedCount_; ++j) {
            Shared& shared = shared_[j];
            if (shared.local || shared.dead || !SameOrigin(local, shared)) continue;
            Pair(local, shared);
            break;
        }
    }
    for (;;) {
        Local* bestLocal = nullptr;
        Shared* bestShared = nullptr;
        float least = kPairRange * kPairRange;
        for (size_t i = 0; i < localCount_; ++i) {
            Local& local = locals_[i];
            if (local.shared || local.dead || local.kill || local.birthed) continue;
            for (size_t j = 0; j < sharedCount_; ++j) {
                Shared& shared = shared_[j];
                const Local* holder = FindLocal(shared.local);
                if (shared.dead || !shared.listed || shared.entry.object != local.npc.object || (holder && !holder->birthed)) continue;
                const float distance = Squared(local.npc.position, shared.entry.position);
                // A copy the mod made gives way only when no free NPC of the list is left for the game's own one.
                const bool taken = holder != nullptr, bestTaken = bestShared && bestShared->local;
                if (distance > kPairRange * kPairRange || (bestShared && (taken != bestTaken ? taken : distance >= least))) continue;
                least = distance;
                bestLocal = &local;
                bestShared = &shared;
            }
        }
        if (!bestLocal) return;
        if (Local* copy = FindLocal(bestShared->local)) copy->shared = 0;
        Pair(*bestLocal, *bestShared);
    }
}

void NpcBook::Follow(uint32_t now, uint32_t area, const float lara[3], DeathLog& deaths, NpcOrders& out) {
    // The list is unreliable and quick, the death event reliable and slower: an absent id waits for its event.
    for (size_t i = 0; i < sharedCount_;) {
        Shared& shared = shared_[i];
        Local* local = FindLocal(shared.local);
        if (local && shared.dead && !local->dead) local->kill = true;
        if (shared.listed || (local && shared.dead && !local->dead) || now - shared.since < kUnlistedMs) { ++i; continue; }
        if (local) { local->shared = 0; local->since = now; local->pending = 0; }
        shared_[i] = shared_[--sharedCount_];
    }
    PairNearest();
    TellDeaths(now, out);
    for (size_t i = 0; i < localCount_; ++i) {
        Local& local = locals_[i];
        Shared* shared = FindShared(local.shared);
        if (local.dead) {
            // The death was told once; a gap in the connection may have swallowed it. diedAt 0: it came as a body.
            if (!local.diedAt || !shared || !shared->listed || shared->entry.hp <= 0 || now - local.diedAt < kTellAgainMs || out.eventCount == kNpcMax) continue;
            local.diedAt = now ? now : 1;
            EventMessage& m = out.events[out.eventCount++];
            m.type = EventType::damage;
            m.damage = {shared->entry.id, 0, 1};
            continue;
        }
        if (!shared) {
            if (local.birthed) { out.removals[out.removalCount++] = local.npc.id; continue; }
            if (local.kill || now - local.since < kUnpairedMs) continue;
            if (deaths.Take(area, local.npc.object, local.npc.position, now)) { local.kill = local.repeat = true; continue; }
            if (out.offerCount < kOpenMax) {
                const LocalNpc& n = local.npc;
                out.offers[out.offerCount++] = {n.id, n.object, {n.position[0], n.position[1], n.position[2]}, n.yaw, n.hp, n.flags, 0, 0};
            }
            continue;
        }
        if (local.kill || !shared->listed) continue;
        NpcOrders::Drive& drive = out.drives[out.driveCount++];
        drive = {local.npc.id, {shared->entry.position[0], shared->entry.position[1], shared->entry.position[2]}};
        // Not by the time alone: a paused or lagging game's last list knows nothing of the damage.
        const bool settled = !local.hurtAt || int32_t(listedAt_ - local.hurtAt) >= int32_t(kHurtSettleMs);
        if (settled) local.pending = 0;
        const int32_t target = shared->entry.hp - local.pending;
        if (target > 0 && (target < local.hp || (target > local.hp && settled))) local.ordered = target;
    }
    for (size_t j = 0; j < sharedCount_; ++j) {
        const Shared& shared = shared_[j];
        if (shared.local || shared.dead || shared.failed || !shared.listed || now - shared.since < kUnpairedMs) continue;
        if (Within(shared.entry.position, lara, kBirthRange)) OpenBirth(shared.entry, shared.entry.id, 0, 0, now);
    }
}

void NpcBook::Step(uint32_t now, uint32_t area, bool deciding, const float lara[3], const LocalNpc* locals, size_t count,
                   DeathLog& deaths, NpcOrders& out) {
    if (deciding != deciding_) { deciding_ = deciding; Forget(now); }
    for (size_t i = 0; i < localCount_; ++i) locals_[i].seen = false;
    for (size_t i = 0; i < count; ++i) {
        const LocalNpc& npc = locals[i];
        Local* local = FindLocal(npc.id);
        if (!local) {
            if (localCount_ == kNpcMax) continue;
            local = &locals_[localCount_++];
            *local = {};
            local->since = now;
            local->hp = npc.hp;
            local->ordered = INT_MAX;
            local->dead = npc.hp <= 0;  // a body found on arrival is no news
        }
        local->npc = npc;
        local->seen = true;
        Adopt(*local);
        if (local->dead) continue;
        if (npc.hp <= 0) { Died(*local, area, deaths, out, now); continue; }
        // An order may not have been carried out yet, so only a value below both counts as damage done here.
        const int32_t reference = local->ordered < local->hp ? local->ordered : local->hp;
        if (npc.hp < reference && local->shared && !deciding_) {
            const int32_t amount = reference - npc.hp;
            local->pending += amount;
            local->hurtAt = now ? now : 1;
            EventMessage& m = out.events[out.eventCount++];
            m.type = EventType::damage;
            m.damage = {local->shared, amount, 0};
        }
        local->hp = npc.hp;
        local->ordered = INT_MAX;
        if (local->owed >= npc.hp) local->kill = true;
        else if (local->owed) local->ordered = npc.hp - local->owed;
        local->owed = 0;
    }
    for (size_t i = localCount_; i-- > 0;) if (!locals_[i].seen) DropLocal(i, now);

    if (deciding_) {
        for (size_t i = 0; i < localCount_; ++i) {
            Local& local = locals_[i];
            if (local.untold && out.eventCount < kNpcMax) { local.untold = false; Died(local, area, deaths, out, now); }
            if (local.dead || local.kill || now - local.since < kUnpairedMs) continue;
            if (deaths.Take(area, local.npc.object, local.npc.position, now)) local.kill = local.repeat = true;
        }
        for (auto& birth : births_)
            if (birth.key && !birth.sent && !Within(birth.entry.position, lara, kBirthRange)) birth = {};
    } else Follow(now, area, lara, deaths, out);

    for (size_t i = 0; i < localCount_; ++i) {
        const Local& local = locals_[i];
        if (local.dead) continue;
        if (local.kill) out.kills[out.killCount++] = local.npc.id;
        else if (local.ordered != INT_MAX) out.healths[out.healthCount++] = {local.npc.id, local.ordered};
    }
    EmitBirths(now, out);
}

bool ItemSet::AddItem(ItemEvent item, int peer) {
    if (!SharedItemType(item.type)) return false;
    const uint8_t from = uint8_t(1u << (peer + 1));
    for (size_t i = 0; i < itemCount_; ++i) if (items_[i].type == item.type) { itemFrom_[i] |= from; return false; }
    if (itemCount_ == kMax) return false;
    itemFrom_[itemCount_] = from;
    items_[itemCount_++] = item;
    return true;
}

bool ItemSet::AddTrait(uint32_t id, int peer) {
    if (id >= kTraitCount) return false;
    const uint8_t from = uint8_t(1u << (peer + 1));
    for (size_t i = 0; i < traitCount_; ++i) if (traits_[i] == id) { traitFrom_[i] |= from; return false; }
    traitFrom_[traitCount_] = from;
    traits_[traitCount_++] = id;
    return true;
}

void ItemSet::Clear(uint8_t bits) {
    size_t kept = 0;
    for (size_t i = 0; i < itemCount_; ++i) {
        const uint8_t from = itemFrom_[i] & ~bits;
        if (from) { items_[kept] = items_[i]; itemFrom_[kept++] = from; }
    }
    itemCount_ = kept;
    kept = 0;
    for (size_t i = 0; i < traitCount_; ++i) {
        const uint8_t from = traitFrom_[i] & ~bits;
        if (from) { traits_[kept] = traits_[i]; traitFrom_[kept++] = from; }
    }
    traitCount_ = kept;
}

void ItemSet::ForgetPeer(int peer) { Clear(uint8_t(1u << (peer + 1))); }

void ItemSet::DisownItem(uint32_t type) {
    for (size_t i = 0; i < itemCount_; ++i) if (items_[i].type == type) itemFrom_[i] &= ~1;
    Clear(0);
}

void ItemSet::DisownTrait(uint32_t id) {
    for (size_t i = 0; i < traitCount_; ++i) if (traits_[i] == id) traitFrom_[i] &= ~1;
    Clear(0);
}

size_t ItemWatch::Update(const ItemEvent* owned, size_t count, bool ready, uint32_t now, ItemEvent* gained, size_t max) {
    if (!waiting_) { waiting_ = true; since_ = now; }
    size_t n = 0;
    if (!baseline_ && !ready && now - since_ < kInventoryWaitMs) return 0;
    for (size_t i = 0; i < count; ++i) {
        if (owned[i].type >= 32 || had_[owned[i].type]) continue;
        if (baseline_ && SharedItemType(owned[i].type)) {
            if (n == max) continue;
            gained[n++] = owned[i];
        }
        had_[owned[i].type] = true;
    }
    baseline_ = true;
    return n;
}

void World::SetSelf(uint64_t self) {
    claim_.SetSelf(self);
    book_.SetSelf(self);
}

void World::Send(uint64_t to, EventMessage& message) {
    if (const size_t bytes = EncodeEvent(message)) send_(ctx_, to, true, &message, bytes);
}

void World::SendToAll(const Peers& peers, EventMessage& message) {
    for (int i = 0; i < kMaxPeers; ++i)
        if (peers.at(i).state() == State::connected) Send(peers.at(i).peer(), message);
}

void World::ShareItem(const Peers& peers, ItemEvent item) {
    if (!items_.AddItem(item)) return;
    EventMessage m{};
    m.type = EventType::item;
    m.item = item;
    SendToAll(peers, m);
}

void World::ShareTrait(const Peers& peers, uint32_t id) {
    if (!items_.AddTrait(id)) return;
    EventMessage m{};
    m.type = EventType::trait;
    m.trait = {id};
    SendToAll(peers, m);
}

// Players who died together reload one after the other. What died before the first of these reloads is undone for all of
// them; what died after it is dead in that game. Dropping twice does no harm, so every reload heard of may ask again.
void World::DropIfAllReloaded(uint32_t now, const Peers& peers) {
    if (!reload_.at || reload_.area != playedArea_ || now - reload_.at > kTogetherMs) return;
    uint32_t first = reload_.at;
    for (int i = 0; i < kMaxPeers; ++i) {
        // Only a friend who plays in this area still has these enemies dead.
        if (peers.at(i).state() != State::connected || peerArea_[i] != playedArea_) continue;
        const Reload& other = peerReload_[i];
        if (!other.at || other.area != playedArea_ || now - other.at > kTogetherMs) return;
        if (int32_t(other.at - first) < 0) first = other.at;
    }
    deaths_.Drop(playedArea_, reopenedFrom_, first);
    // A friend elsewhere would send these deaths back with its next connection.
    EventMessage m{};
    m.type = EventType::reloaded;
    m.reloaded = {playedArea_, now - reopenedFrom_ + 1, now - first};
    for (int i = 0; i < kMaxPeers; ++i)
        if (peers.at(i).state() == State::connected && peerArea_[i] != playedArea_) Send(peers.at(i).peer(), m);
}

void World::Reloaded(uint32_t now, const Peers& peers) {
    ++reloads_;
    book_.Clear();
    claim_.Reload(now);
    offerCount_ = 0;
    deaths_.Reopen(playedArea_, checkpointAt_);
    reopenedFrom_ = checkpointAt_;
    reload_ = {now ? now : 1, playedArea_};
    EventMessage m{};
    m.type = EventType::reloaded;
    m.reloaded = {playedArea_, 0, 0};
    SendToAll(peers, m);
    DropIfAllReloaded(now, peers);
}

void World::Tick(uint32_t now, const Peers& peers, const Snapshot& local) {
    const bool playing = (local.flags & Playing) != 0, dead = playing && (local.flags & Dead);
    const uint32_t area = playing ? AreaHash(local.area) : 0;
    paused_ = playing && (local.flags & Paused);
    for (int i = 0; i < kMaxPeers; ++i)
        if (const Snapshot* remote = peers.at(i).peerSnapshot(now)) if (remote->flags & Playing) peerArea_[i] = AreaHash(remote->area);
    if (gap_.Left(playing, now)) { left_ = true; ++leaves_; }
    if (playing) {
        if (area == playedArea_ && (left_ || (wasDead_ && !dead))) Reloaded(now, peers);
        else if (left_) book_.Clear();
        left_ = false;
        if (area != playedArea_ || local.checkpointUnit != checkpointUnit_ || local.checkpoint != checkpoint_) checkpointAt_ = now;
        playedArea_ = area;
        checkpointUnit_ = local.checkpointUnit;
        checkpoint_ = local.checkpoint;
    }
    wasDead_ = dead;

    for (int i = 0; i < kMaxPeers; ++i) {
        const Link& link = peers.at(i);
        const bool live = link.state() == State::connected || link.state() == State::lost;
        if (listPeer_[i] && (listPeer_[i] != link.peer() || !live)) {
            claim_.Forget(listPeer_[i]);
            listPeer_[i] = 0;
            lists_[i].Reset();
            peerReload_[i] = {};
            peerArea_[i] = 0;
            items_.ForgetPeer(i);
        }
        if (link.state() != State::connected) { greeted_[i] = 0; continue; }  // events of a gap are lost: tell all again after it
        listPeer_[i] = link.peer();
        if (greeted_[i] == link.peer()) continue;
        greeted_[i] = link.peer();
        EventMessage m{};
        if (reload_.at && now - reload_.at < kTogetherMs) {
            m.type = EventType::reloaded;
            m.reloaded = {reload_.area, 0, now - reload_.at + 1};
            Send(link.peer(), m);
        }
        for (size_t n = 0; n < deaths_.size(); ++n) { m.type = EventType::death; m.death = deaths_.at(n); m.death.age = now - deaths_.when(n); Send(link.peer(), m); }
        for (size_t n = 0; n < items_.items(); ++n) if (items_.ownItem(n)) { m.type = EventType::item; m.item = items_.item(n); Send(link.peer(), m); }
        for (size_t n = 0; n < items_.traits(); ++n) if (items_.ownTrait(n)) { m.type = EventType::trait; m.trait = {items_.trait(n)}; Send(link.peer(), m); }
    }
    claim_.Update(now, dead ? 0 : area, paused_);
    if (!claim_.deciding()) notDecidingAt_ = now;
    if (claim_.decider() && followed_ != claim_.decider()) {
        // Ids of the previous deciding game mean nothing in the next one.
        followed_ = claim_.decider();
        book_.Forget(now);
    }
    // A paused game's enemies stand still, so another one takes over when its lists stop.
    if (now - sentAt_ >= kListEveryMs && !paused_) { sentAt_ = now; SendNpcs(peers, now); }
}

void World::SendNpcs(const Peers& peers, uint32_t) {
    if (!claim_.decider()) return;
    NpcEntry entries[kNpcMax];
    size_t count = offerCount_;
    NpcKind kind = NpcKind::offer;
    if (claim_.deciding()) {
        kind = NpcKind::list;
        count = book_.List(entries);
    } else if (!count) return;
    else memcpy(entries, offers_, count * sizeof *entries);
    ++sequence_;
    const int parts = count ? int((count + kNpcPerPart - 1) / kNpcPerPart) : 1;
    for (int part = 0; part < parts; ++part) {
        const size_t from = size_t(part) * kNpcPerPart, left = count - from;
        NpcMessage m;
        const size_t bytes = EncodeNpcs(kind, claim_.area(), sequence_, part, parts, entries + from, left < kNpcPerPart ? left : kNpcPerPart, m);
        for (int i = 0; i < kMaxPeers; ++i) {
            const Link& link = peers.at(i);
            if (bytes && link.state() == State::connected && (kind == NpcKind::list || link.peer() == claim_.decider()))
                send_(ctx_, link.peer(), false, &m, bytes);
        }
    }
}

void World::ReceiveNpcs(const Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now) {
    NpcMessage m;
    if (!Linked(peers, from) || !DecodeNpcs(data, size, m)) return;
    if (m.kind == NpcKind::offer) {
        // Until everyone has seen this game's first list, offers answer to an older one.
        if (claim_.deciding() && now - notDecidingAt_ >= kFirstListMs && m.area == claim_.area())
            for (size_t i = 0; i < m.count; ++i) book_.Offer(from, m.entries[i], now);
        return;
    }
    for (int i = 0; i < kMaxPeers; ++i) {
        if (peers.at(i).peer() != from || !lists_[i].Receive(m, now)) continue;
        claim_.Heard(from, lists_[i].area(), now);
        if (claim_.decider() == from && lists_[i].area() == claim_.area()) book_.SetShared(lists_[i].entries(), lists_[i].count(), now);
    }
}

bool World::ReceiveEvent(const Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now, EventMessage& m) {
    if (!Linked(peers, from) || !DecodeEvent(data, size, m)) return false;
    switch (m.type) {
    case EventType::damage: if (claim_.deciding()) book_.Damage(m.damage); return false;
    case EventType::death: {
        const bool here = !claim_.deciding() && claim_.decider() == from && m.death.area == claim_.area();
        bool died = false;
        if (here) { died = book_.SharedDies(m.death.id); book_.Death(m.death.id); }
        if (!m.death.again) deaths_.Add(m.death, from, died, now);
        else if (died) deaths_.Take(m.death.area, m.death.object, m.death.position, now);
        return false;
    }
    case EventType::reloaded:
        for (int i = 0; i < kMaxPeers; ++i) {
            if (peers.at(i).peer() != from) continue;
            const uint32_t at = now - m.reloaded.age ? now - m.reloaded.age : 1;
            if (m.reloaded.dropAge) break;  // no reload of its own
            if (m.reloaded.age && peerReload_[i].at && at - peerReload_[i].at + 3000 < 6000) return false;  // told twice
            peerReload_[i] = {at, m.reloaded.area};
        }
        book_.PeerReloaded(from);
        if (m.reloaded.dropAge && m.reloaded.area != playedArea_) deaths_.Drop(m.reloaded.area, now - m.reloaded.dropAge, now - m.reloaded.age);
        DropIfAllReloaded(now, peers);
        return true;
    case EventType::item:
    case EventType::trait:
        for (int i = 0; i < kMaxPeers; ++i) {
            if (peers.at(i).peer() != from) continue;
            return m.type == EventType::item ? items_.AddItem(m.item, i) : items_.AddTrait(m.trait.id, i);
        }
        return false;
    default: return true;
    }
}

void World::Step(uint32_t now, const Peers& peers, const float lara[3], const LocalNpc* locals, size_t count, NpcOrders& out) {
    offerCount_ = 0;
    if (!claim_.decider()) return;
    book_.Step(now, claim_.area(), claim_.deciding(), lara, locals, count, deaths_, out);
    for (size_t i = 0; i < out.eventCount; ++i) {
        if (out.events[i].type == EventType::damage) Send(claim_.decider(), out.events[i]);
        else SendToAll(peers, out.events[i]);
    }
    offerCount_ = out.offerCount;
    memcpy(offers_, out.offers, offerCount_ * sizeof *offers_);
}

}  // namespace coop
