#include "core/world.h"

#include <limits.h>
#include <math.h>
#include <string.h>
#include <time.h>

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
                  const HitMark* marks, NpcMessage& out) {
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
    if (marks) memcpy(out.marks, marks, sizeof out.marks);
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

static uint32_t PartsId(uint32_t thing) { return thing & ((1u << kPartsIdBits) - 1); }
void Hides(PartsEvent& parts, uint32_t id, uint64_t hidden) {
    const uint32_t low = uint32_t(hidden), high = uint32_t(hidden >> 32);
    uint32_t mask = 0;
    while (mask < kPartsMasks && (parts.masks[mask][0] | parts.masks[mask][1]) && !(parts.masks[mask][0] == low && parts.masks[mask][1] == high)) ++mask;
    for (size_t i = 0; i < parts.count; ++i) if (PartsId(parts.things[i]) == id) return;
    if (!id || !hidden) return;
    if (mask == kPartsMasks || parts.count == kPartsMax || id >> kPartsIdBits) { parts.more = 1; return; }
    parts.masks[mask][0] = low;
    parts.masks[mask][1] = high;
    parts.things[parts.count++] = mask << kPartsIdBits | id;
}
bool HiddenOf(const PartsEvent& parts, uint32_t id, uint64_t& hidden) {
    hidden = 0;
    for (size_t i = 0; i < parts.count; ++i) if (PartsId(parts.things[i]) == id) {
        const uint32_t* mask = parts.masks[parts.things[i] >> kPartsIdBits];
        hidden = mask[0] | uint64_t(mask[1]) << 32;
        return true;
    }
    return parts.unit && !parts.more;
}
uint32_t WordsOf(const ThingsEvent& things) {
    uint32_t words = 0;
    for (const UnitThings& u : things.units) words += ThingWords(u);
    return words;
}

size_t EventSize(const EventMessage& m) {
    switch (m.type) {
    case EventType::damage: return kEventHeader + sizeof m.damage;
    case EventType::death: return kEventHeader + sizeof m.death;
    case EventType::item: return kEventHeader + sizeof m.item;
    case EventType::trait: return kEventHeader + sizeof m.trait;
    case EventType::scene: return kEventHeader + sizeof m.scene;
    case EventType::ask: return kEventHeader + sizeof m.ask;
    case EventType::input: return m.input.count <= kInputMax ? kEventHeader + 4 + m.input.count * sizeof(InputEntry) : 0;
    case EventType::struggle: return kEventHeader + sizeof m.struggle;
    case EventType::reloaded: return kEventHeader + sizeof m.reloaded;
    case EventType::looks: return m.looks.count <= kLookMax ? kEventHeader + kLooksHeader + m.looks.count * sizeof(LookEntry) : 0;
    case EventType::alive: return kEventHeader + sizeof m.alive;
    case EventType::costume: return kEventHeader + sizeof m.costume;
    case EventType::gear: return m.gear.count <= kGearMax ? kEventHeader + kGearHeader + m.gear.count * sizeof(GearEntry) : 0;
    case EventType::swaps: return m.swaps.count <= kSwapMax ? kEventHeader + kSwapsHeader + m.swaps.count * sizeof(SwapEntry) : 0;
    case EventType::pieces: return m.pieces.count <= kUnitMax ? kEventHeader + kPiecesHeader + m.pieces.count * sizeof(UnitPieces) : 0;
    case EventType::skin: return m.skin.bones <= kSkinBones ? kEventHeader + kSkinHeader + m.skin.bones * sizeof *m.skin.skin : 0;
    case EventType::nodes: return m.nodes.count <= kPlayMax ? kEventHeader + kNodesHeader + m.nodes.count * sizeof(NodePlay) : 0;
    case EventType::gift: return kEventHeader + sizeof m.gift;
    case EventType::places: return m.places.count <= kPlaceMax ? kEventHeader + kPlacesHeader + m.places.count * sizeof(ThingPlace) : 0;
    case EventType::parts: return m.parts.count <= kPartsMax ? kEventHeader + kPartsHeader + m.parts.count * sizeof *m.parts.things : 0;
    case EventType::pose: return m.pose.count <= kJointMax ? kEventHeader + kPoseHeader + m.pose.count * sizeof(JointPlace) : 0;
    case EventType::figure: return m.figure.bones <= kSkinBones ? kEventHeader + kFigureHeader + JointsIn(m.figure) * sizeof(JointPlace) : 0;
    case EventType::crowd: return m.crowd.count <= kCrowdMax ? kEventHeader + kCrowdHeader + m.crowd.count * sizeof(CrowdOne) : 0;
    case EventType::links: return m.links.count <= kLinkMax ? kEventHeader + kLinksHeader + m.links.count * sizeof(HungThing) : 0;
    case EventType::ropes: return m.ropes.count <= kRopeMax ? kEventHeader + kRopesHeader + m.ropes.count * sizeof(RopeEntry) : 0;
    case EventType::things: { const uint32_t words = WordsOf(m.things); return words <= kThingWords ? kEventHeader + kThingsHeader + words * 4 : 0; }
    case EventType::props: return m.props.count <= kPropMax ? kEventHeader + kPropsHeader + m.props.count * sizeof(PropEntry) : 0;
    case EventType::picture: return m.picture.count <= kPictureMax ? kEventHeader + kPictureHeader + m.picture.count * sizeof(PictureEntry) : 0;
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
    case EventType::alive: return out.alive.id && out.alive.id <= INT_MAX;
    case EventType::costume: return out.costume.object && out.costume.object <= 0xffff && out.costume.state < kCostumeStates && out.costume.frame <= INT_MAX;
    case EventType::gear:
        for (size_t i = 0; i < out.gear.count; ++i) {
            const GearEntry& e = out.gear.entries[i];
            if (!e.object || e.model > INT8_MAX || e.at > INT16_MAX || e.by > INT16_MAX || e.atKind > LinkKind::markerPlace ||
                e.byKind > LinkKind::markerPlace || e.on > i) return false;
            for (const uint8_t r : e.reserved) if (r) return false;
        }
        return out.gear.actor <= (out.gear.unit ? uint32_t(INT_MAX) : 0) && out.gear.frame <= INT_MAX;
    case EventType::death:
        return out.death.id && out.death.id <= INT_MAX && out.death.object && out.death.object <= 0xffff && out.death.area &&
               out.death.again <= 1 && out.death.open <= 1 && Finite(out.death.position, 3, kFar);
    case EventType::item: return out.item.object && out.item.object <= 0xffff && SharedItemType(out.item.type);
    case EventType::trait: return out.trait.id < kTraitCount;
    case EventType::scene:
        return out.scene.unit <= 0xffff && out.scene.cine <= 0xffff && out.scene.phase >= ScenePhase::request &&
               out.scene.phase <= ScenePhase::behind && out.scene.locked <= 1 && !out.scene.reserved && Finite(out.scene.position, 3, kFar);
    case EventType::ask: {
        const NodeKey& n = out.ask.play;
        const bool none = !n.owner && !n.flags && !n.nodes && !n.index && !n.print;
        return (none || (n.owner <= INT_MAX && n.index < n.nodes)) && out.ask.unit <= 0xffff && out.ask.cine <= 0xffff;
    }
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
        for (size_t i = 0; i < out.looks.count; ++i) {
            const LookEntry& e = out.looks.entries[i];
            if (e.id > INT_MAX || !e.object || e.evenSkin > 1 || e.coloured > 1) return false;
            for (const uint8_t r : e.reserved) if (r) return false;
        }
        return out.looks.count && out.looks.unit <= 0xffff && out.looks.cine <= 0xffff && out.looks.sceneVersion <= 1 && out.looks.frame <= INT_MAX;
    case EventType::swaps:
        for (size_t i = 0; i < out.swaps.count; ++i) {
            const SwapEntry& e = out.swaps.entries[i];
            if (e.id > INT_MAX || !e.from || !e.to || e.from == e.to) return false;
            for (size_t k = 0; k < i; ++k) if (out.swaps.entries[k].id == e.id && out.swaps.entries[k].from == e.from) return false;
        }
        return out.swaps.unit <= 0xffff && out.swaps.cine <= 0xffff && out.swaps.frame <= INT_MAX;
    case EventType::things:
        if (out.things.count > kUnitMax) return false;
        for (size_t i = 0; i < kUnitMax; ++i) {
            const UnitThings& u = out.things.units[i];
            if (u.reserved || (i >= out.things.count && (u.unit || u.placed || u.groups))) return false;
            for (size_t k = 0; k < i && i < out.things.count; ++k) if (out.things.units[k].unit == u.unit) return false;
        }
        return out.things.count && out.things.unit <= 0xffff && out.things.cine <= 0xffff && out.things.frame <= INT_MAX;
    case EventType::places:
        for (size_t i = 0; i < out.places.count; ++i) {
            const ThingPlace& p = out.places.places[i];
            if (!p.id || p.id > INT_MAX || p.roams > 2 || !Finite(p.at, 3, kPlayFar) || !Finite(p.turn, 3, kPlayFar)) return false;
            for (size_t k = 0; k < i; ++k) if (out.places.places[k].id == p.id) return false;
        }
        return out.places.unit <= 0xffff && out.places.cine <= 0xffff && out.places.frame <= INT_MAX;
    case EventType::parts:
        for (size_t i = 0; i < out.parts.count; ++i) {
            const uint32_t thing = out.parts.things[i], *mask = thing >> kPartsIdBits < kPartsMasks ? out.parts.masks[thing >> kPartsIdBits] : nullptr;
            if (!(thing << (32 - kPartsIdBits)) || !mask || !(mask[0] | mask[1])) return false;
            for (size_t k = 0; k < i; ++k) if (!((out.parts.things[k] ^ thing) << (32 - kPartsIdBits))) return false;
        }
        return out.parts.more <= 1 && out.parts.unit <= 0xffff && out.parts.cine <= 0xffff && out.parts.frame <= INT_MAX;
    case EventType::links:
        for (size_t i = 0; i < out.links.count; ++i) {
            const HungThing& t = out.links.things[i];
            if (!t.id || t.id > INT_MAX || !t.holder || t.holder > INT_MAX || t.at > INT16_MAX || (t.by > INT16_MAX && t.by != 0xffff) ||
                t.atKind > LinkKind::markerPlace || t.byKind > LinkKind::markerPlace || t.reserved[0] || t.reserved[1]) return false;
            for (size_t k = 0; k < i; ++k) if (out.links.things[k].id == t.id) return false;
        }
        return out.links.unit <= 0xffff && out.links.cine <= 0xffff && out.links.frame <= INT_MAX;
    case EventType::ropes:
        for (size_t i = 0; i < out.ropes.count; ++i) {
            const RopeEntry& r = out.ropes.ropes[i];
            if (!Finite(r.from, 3, kPlayFar) || !Finite(r.to, 3, kPlayFar) || !Finite(&r.thick, 2, kPlayFar) || r.thick <= 0 || r.length <= 0) return false;
        }
        return out.ropes.unit <= 0xffff && out.ropes.cine <= 0xffff && out.ropes.frame <= INT_MAX;
    case EventType::crowd:
        for (uint32_t i = 0; i < out.crowd.count; ++i) if (!out.crowd.people[i].object || out.crowd.people[i].dead > 1) return false;
        return out.crowd.tooMany <= 1 && !(out.crowd.tooMany && out.crowd.count) && out.crowd.unit <= 0xffff && out.crowd.cine <= 0xffff && out.crowd.frame <= INT_MAX;
    case EventType::figure: {
        const FigureEvent& f = out.figure;
        return f.unit <= 0xffff && f.cine <= 0xffff && f.frame <= INT_MAX && f.id && f.id <= INT_MAX && f.object && f.bones != 1 && f.part < FigureParts(f.bones) && f.dead <= 1 && f.coloured <= 1 && Finite(f.root, 3, kPlayFar);
    }
    case EventType::pose: return out.pose.unit <= 0xffff && out.pose.cine <= 0xffff && out.pose.id && out.pose.id <= INT_MAX && out.pose.frame <= INT_MAX && out.pose.count >= 2;
    case EventType::skin:
        return out.skin.unit <= 0xffff && out.skin.cine <= 0xffff && out.skin.id <= INT_MAX && out.skin.id != kLaraLook && out.skin.object && out.skin.bones;
    case EventType::nodes:
        for (size_t i = 0; i < out.nodes.count; ++i) {
            const NodePlay& p = out.nodes.plays[i];
            if (p.node.owner > INT_MAX || !p.node.nodes || p.node.index >= p.node.nodes || p.id > INT_MAX ||
                (p.kind != NodeKind::effect && p.kind != NodeKind::mesh) || p.uses > 15 || (p.kind == NodeKind::mesh && p.uses) ||
                !Finite(p.place, 3, kPlayFar) || !Finite(p.turn, 3, kPlayFar) || !Finite(p.target, 3, kPlayFar)) return false;
            for (size_t k = 0; k < i; ++k) {
                const NodePlay& other = out.nodes.plays[k];
                if (!memcmp(&other.node, &p.node, sizeof p.node) && other.nth == p.nth) return false;
                if (p.kind == NodeKind::mesh && other.kind == NodeKind::mesh && other.id == p.id) return false;  // an actor wears one
            }
        }
        return out.nodes.unit <= 0xffff && out.nodes.cine <= 0xffff && out.nodes.frame <= kFrameMax;
    case EventType::props:
        for (size_t i = 0; i < out.props.count; ++i) {
            const PropEntry& e = out.props.entries[i];
            if (!e.object || e.model > INT8_MAX || e.thing >= kPropMax) return false;
            for (const uint8_t r : e.reserved) if (r) return false;
            for (size_t k = 0; k < i; ++k) if (out.props.entries[k].thing == e.thing) return false;
        }
        return out.props.unit <= 0xffff && out.props.cine <= 0xffff && !out.props.reserved;
    case EventType::gift: {
        const NodeKey& n = out.gift.node;
        const bool known = n.flags == kObjectiveFlags ? n.owner && !n.nodes && !n.index && !n.print : n.owner <= INT_MAX && n.index < n.nodes;
        return known && out.gift.unit <= 0xffff && out.gift.cine <= 0xffff && out.gift.amount && out.gift.amount <= kGiftMost;
    }
    case EventType::picture: {
        bool there[kPictureKinds][kPicturePriorities]{};
        for (size_t i = 0; i < out.picture.count; ++i) {
            const PictureEntry& e = out.picture.entries[i];
            if (!e.block || e.kind >= kPictureKinds || e.priority >= kPicturePriorities || there[e.kind][e.priority] || e.ease > kEaseMax ||
                e.fadeMs > kPictureFadeMs || !(e.strength >= 0 && e.strength <= 1) || e.reserved[0] || e.reserved[1]) return false;
            there[e.kind][e.priority] = true;
        }
        for (size_t p = 0; p < kPicturePriorities; ++p) {
            const PictureTarget& f = out.picture.focus[p];
            if (f.id > INT_MAX || f.bone > INT16_MAX || (f.id && !there[kPictureFocus][p])) return false;
        }
        return out.picture.unit <= 0xffff && out.picture.cine <= 0xffff && out.picture.frame <= kFrameMax && out.picture.hair <= kHairMax;
    }
    case EventType::pieces:
        for (size_t i = 0; i < out.pieces.count; ++i) {
            const UnitPieces& u = out.pieces.units[i];
            if (u.unit > 0xffff) return false;
            for (size_t k = 0; k < i; ++k) if (out.pieces.units[k].unit == u.unit) return false;
        }
        return out.pieces.unit <= 0xffff && out.pieces.cine <= 0xffff && out.pieces.frame <= INT_MAX;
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
    memcpy(marks_, m.marks, sizeof marks_);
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
            if (paused && claim.peer && claim.area == area_ && now - claim.at <= kClaimLostMs && int32_t(claim.at - playedAt_) > 0) decider_ = claim.peer;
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

void DeathLog::SetDeadIn(Entry& e, uint64_t peer, bool dead) {
    size_t at = 0;
    while (at < kMaxPeers && e.deadIn[at] != peer) ++at;
    if (!dead && e.deadIn[at] != peer) return;
    memmove(e.deadIn + 1, e.deadIn, at * sizeof *e.deadIn);
    e.deadIn[0] = dead ? peer : 0;
}

bool DeathLog::DeadIn(const Entry& e, uint64_t peer) {
    for (uint64_t each : e.deadIn) if (peer && each == peer) return true;
    return false;
}

void DeathLog::PeerReloaded(uint64_t peer) {
    for (size_t i = 0; i < count_; ++i) SetDeadIn(entries_[i], peer, false);
}

void DeathLog::Add(const DeathEvent& death, uint64_t teller, bool used, uint32_t now) {
    // Both sides send all their records at every connect; a second copy would kill one more enemy.
    for (size_t i = 0; i < count_; ++i) if (Knows(entries_[i], death)) { SetDeadIn(entries_[i], teller, !death.open); return; }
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
        SetDeadIn(*same, teller, !death.open);
        return;
    }
    if (count_ == kDeathMax) {
        memmove(entries_, entries_ + 1, (kDeathMax - 1) * sizeof *entries_);
        --count_;
    }
    entries_[count_++] = {death, teller, now - death.age, now, now, used, {}, 0, {}};
    SetDeadIn(entries_[count_ - 1], teller, !death.open);
}

bool DeathLog::Fits(const Entry& e, uint32_t area, uint32_t object, const float position[3]) {
    return !e.used && e.death.area == area && e.death.object == object && Within(e.death.position, position, kPairRange);
}

// now: nullptr takes a record however short it is known.
DeathLog::Entry* DeathLog::Nearest(uint32_t area, uint32_t object, const float position[3], const uint32_t* aliveAt, const uint32_t* now) {
    Entry* best = nullptr;
    for (size_t i = 0; i < count_; ++i) {
        Entry& e = entries_[i];
        if (!Fits(e, area, object, position) || (now && *now - e.heardAt < kUnpairedMs) || (aliveAt && int32_t(e.at - *aliveAt) < 0)) continue;
        if (!best || Squared(e.death.position, position) <= Squared(best->death.position, position)) best = &e;
    }
    return best;
}

bool DeathLog::Take(uint32_t area, uint32_t object, const float position[3], uint32_t now) {
    Entry* found = Nearest(area, object, position, nullptr, nullptr);
    if (found) { found->used = true; found->usedAt = now; }
    return found != nullptr;
}

bool DeathLog::TakeFor(uint32_t area, uint32_t object, const float position[3], const uint32_t* aliveAt, uint32_t now) {
    Entry* found = Nearest(area, object, position, aliveAt, &now);
    if (found) { found->used = true; found->usedAt = now; }
    return found != nullptr;
}

bool DeathLog::Open(uint32_t area, uint32_t object, const float position[3], uint64_t except, uint32_t* heardAt) const {
    bool open = false;
    for (size_t i = 0; i < count_; ++i) {
        if (!Fits(entries_[i], area, object, position) || DeadIn(entries_[i], except)) continue;
        if (!open || int32_t(entries_[i].heardAt - *heardAt) > 0) *heardAt = entries_[i].heardAt;
        open = true;
    }
    return open;
}

bool DeathLog::DeadOnlyHere(uint32_t area, uint32_t object, const float position[3], float range, uint64_t peer) const {
    for (size_t i = 0; i < count_; ++i) {
        const Entry& e = entries_[i];
        if (e.used && e.death.area == area && e.death.object == object && Within(e.death.position, position, range) && !DeadIn(e, peer)) return true;
    }
    return false;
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
    localCount_ = sharedCount_ = hitCount_ = 0;
    memset(marks_, 0, sizeof marks_);  // the enemies of the save were never hit by anyone
    newList_ = false;
    for (auto& birth : births_) birth = {};
}

void NpcBook::Pair(Local& local, Shared& shared) {
    local.shared = shared.entry.id;
    shared.local = local.npc.id;
    local.toldAlive = local.judged = false;
}

void NpcBook::Unpair(Local& local, uint32_t now) {
    if (Shared* shared = FindShared(local.shared)) {
        shared->local = 0;
        shared->since = now;
        shared->dead |= local.dead;
    }
    local.shared = 0;
    local.since = now;
}

void NpcBook::DropLocal(size_t i, uint32_t now) {
    Unpair(locals_[i], now);
    DropHits(locals_[i].npc.id);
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

const HitMark* NpcBook::MarkOf(const HitMark* marks, uint32_t account) {
    for (size_t i = 0; i < kMarks; ++i) if (account && marks[i].account == account) return &marks[i];
    return nullptr;
}

// The latest change stands last. With all taken, the oldest goes that belongs to nobody connected.
void NpcBook::SetMark(HitMark (&marks)[kMarks], HitMark mark) const {
    size_t at = kMarks;
    for (size_t i = kMarks; i-- > 0;) if (marks[i].account == mark.account) at = i;
    if (at == kMarks) for (size_t i = 0; i < kMarks; ++i) if (!marks[i].account) at = i;
    if (at == kMarks) {
        at = 0;
        for (size_t i = kMarks; i-- > 0;) {
            bool needed = marks[i].account == Account(self_);
            for (uint32_t account : friends_) needed |= marks[i].account == account;
            if (!needed) at = i;
        }
    }
    memmove(marks + at, marks + at + 1, (kMarks - 1 - at) * sizeof *marks);
    marks[kMarks - 1] = mark;
}

void NpcBook::AddHit(const Local& local, int32_t amount, uint32_t now) {
    if (hitCount_ == kHitMax) {
        size_t old = 0;
        while (old < hitCount_ && !hits_[old].contained) ++old;
        if (old == hitCount_) old = 0;
        --hitCount_;
        memmove(hits_ + old, hits_ + old + 1, (hitCount_ - old) * sizeof *hits_);
    }
    hits_[hitCount_++] = {local.npc.id, deciding_ ? ++number_ : 0, now, amount, !deciding_, false};
}

void NpcBook::DropHits(uint32_t local) {
    size_t kept = 0;
    for (size_t i = 0; i < hitCount_; ++i) if (hits_[i].local != local) hits_[kept++] = hits_[i];
    hitCount_ = kept;
}

int32_t NpcBook::NotContained(uint32_t local) const {
    int32_t sum = 0;
    for (size_t i = 0; i < hitCount_; ++i) if (hits_[i].local == local && !hits_[i].contained) sum += hits_[i].amount;
    return sum;
}

// Which of this game's hits the latest list contains. With a new deciding game all others have to be told again.
void NpcBook::CompareHits(const HitMark* marks, uint32_t metAt) {
    const HitMark* own = MarkOf(marks, Account(self_));
    size_t kept = 0;
    for (size_t i = 0; i < hitCount_; ++i) {
        Hit hit = hits_[i];
        const bool contained = own && hit.number && int32_t(hit.number - own->number) <= 0;
        if (newDecider_) {
            // Without a mark it never followed a game that knew this one: its enemies have a history of their own.
            if (!own && int32_t(hit.at - metAt) < 0) continue;
            hit.contained = contained;
            hit.untold = !contained;
        } else if (!hit.untold) hit.contained |= contained;
        hits_[kept++] = hit;
    }
    hitCount_ = kept;
    newDecider_ = false;
}

void NpcBook::TellHit(size_t i, uint32_t shared, NpcOrders& out) {
    Hit hit = hits_[i];
    hit.untold = false;
    if (hit.number) hits_[i] = hit;
    else {
        hit.number = ++number_;
        memmove(hits_ + i, hits_ + i + 1, (hitCount_ - 1 - i) * sizeof *hits_);
        hits_[hitCount_ - 1] = hit;
    }
    EventMessage& m = out.events[out.eventCount++];
    m.type = EventType::damage;
    m.damage = {shared, hit.amount, 0, hit.number};
}

void NpcBook::TellHits(NpcOrders& out, uint32_t now) {
    // First those another deciding game was told already: after a higher number they would count as contained.
    for (int pass = 0; pass < 2; ++pass)
        for (size_t i = 0, left = hitCount_; left-- > 0 && out.eventCount < kNpcMax;) {
            const bool again = pass == 0;
            if (!hits_[i].untold || (hits_[i].number != 0) != again) { ++i; continue; }
            Local* local = FindLocal(hits_[i].local);
            const Shared* shared = local && !local->dead ? FindShared(local->shared) : nullptr;
            if (!shared || !shared->listed) {
                if (again) hits_[i].untold = false;  // the new deciding game has no such NPC
                ++i;
                continue;
            }
            local->hurtAt = now ? now : 1;
            TellHit(i, shared->entry.id, out);
            i += again;  // a new one went to the end
        }
}

void NpcBook::TellAlive(Local& local, const Shared& shared, uint32_t area, const DeathLog& deaths, NpcOrders& out) {
    // While a record may still kill this NPC, only a list that kept it alive for longer than that proves anything.
    // A death that already happened in the deciding game was that of another NPC.
    if (!local.judged) {
        // Judged before the first order moves this NPC. One killed here and nearer to the listed one is its true counterpart.
        local.judged = true;
        local.doubtful = deaths.DeadOnlyHere(area, local.npc.object, shared.entry.position,
                                             sqrtf(Squared(local.npc.position, shared.entry.position)), decider_);
    }
    uint32_t heardAt = shared.firstAt;
    const bool open = deaths.Open(area, local.npc.object, local.npc.position, decider_, &heardAt);
    if ((open || local.doubtful) &&
        (int32_t(listedAt_ - shared.firstAt) < int32_t(kSureAliveMs) || int32_t(listedAt_ - heardAt) < int32_t(kSureAliveMs))) return;
    local.aliveAt = listedAt_;
    local.aliveElsewhere = true;
    if (local.toldAlive || out.eventCount == kNpcMax) return;
    local.toldAlive = true;
    EventMessage& m = out.events[out.eventCount++];
    m.type = EventType::alive;
    m.alive = {shared.entry.id};
}

void NpcBook::Marks(HitMark (&out)[kMarks]) const {
    memcpy(out, marks_, sizeof out);
    if (number_) SetMark(out, {Account(self_), number_});
}

size_t NpcBook::List(NpcEntry* out) const {
    for (size_t i = 0; i < localCount_; ++i) {
        const Local& l = locals_[i];
        // The marks count reported damage at once, the engine shows it later. 0 would be a death.
        int32_t hp = (l.ordered < l.npc.hp ? l.ordered : l.npc.hp) - l.owed;
        if (l.npc.hp > 0 && (l.kill || hp <= 0)) hp = 1;
        out[i] = {l.npc.id, l.npc.object, {l.npc.position[0], l.npc.position[1], l.npc.position[2]}, l.npc.yaw,
                  l.dead ? -1 : hp, l.npc.flags, l.originId, l.originPeer};
    }
    return localCount_;
}

void NpcBook::SetShared(uint64_t decider, const NpcEntry* entries, size_t count, const HitMark* marks, uint32_t metAt, uint32_t now) {
    // The deciding game went back to a save and knows none of this game's hits any more.
    if (decider == decider_ && !newDecider_ && MarkOf(listed_, Account(self_)) && !MarkOf(marks, Account(self_))) {
        bool copies[kNpcMax];
        for (size_t i = 0; i < localCount_; ++i) copies[i] = locals_[i].birthed;
        Forget(now, false);
        for (size_t i = 0; i < localCount_; ++i) locals_[i].birthed = copies[i];
    }
    decider_ = decider;
    listedAt_ = now;
    memcpy(listed_, marks, sizeof listed_);
    // The first list after a load can be empty. It holds no health to compare with.
    if (count || !newDecider_) { newList_ = true; CompareHits(marks, metAt); }
    for (size_t i = 0; i < sharedCount_; ++i) shared_[i].listed = false;
    for (size_t i = 0; i < count; ++i) {
        Shared* shared = FindShared(entries[i].id);
        if (!shared) {
            if (sharedCount_ == kNpcMax) continue;
            shared = &shared_[sharedCount_++];
            *shared = {};
            shared->since = shared->firstAt = now;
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

void NpcBook::Damage(uint64_t from, const DamageEvent& damage) {
    if (!damage.killed) {
        // A hit told before a gap in the connection can arrive after it, next to its repetition.
        const HitMark* mark = MarkOf(marks_, Account(from));
        if (mark && int32_t(damage.number - mark->number) <= 0) return;
        SetMark(marks_, {Account(from), damage.number});
    }
    Local* local = FindLocal(damage.id);
    if (!local || local->dead) return;
    if (damage.killed) local->kill = true;
    // Subtracted from the health of the next scan: this game may have hurt the NPC since the last one.
    else local->owed += damage.amount;
}

void NpcBook::Alive(uint32_t id, uint32_t now) {
    Local* local = FindLocal(id);
    if (!local || local->dead) return;
    local->aliveAt = now;
    local->aliveElsewhere = true;
}

void NpcBook::Death(uint32_t sharedId) {
    if (deciding_) return;
    if (Shared* shared = FindShared(sharedId)) { shared->dead = true; shared->entry.hp = 0; }
}

bool NpcBook::SharedDies(uint32_t sharedId) const {
    for (size_t i = 0; i < sharedCount_; ++i) if (shared_[i].entry.id == sharedId) return shared_[i].local != 0 || shared_[i].told;
    return false;
}

void NpcBook::Forget(uint32_t now, bool deciding) {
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
        local.birthed = false;
    }
    newDecider_ = true;
    newList_ = false;
    if (deciding) for (size_t i = 0; i < hitCount_; ++i) if (!hits_[i].number) { hits_[i].number = ++number_; hits_[i].untold = false; }
}

void NpcBook::OpenBirth(const NpcEntry& entry, uint32_t shared, uint32_t originId, uint32_t originPeer, uint32_t now) {
    const bool actor = entry.flags & kNpcSceneActor;  // every game that shows the scene has its own
    Birthing* free = nullptr;
    for (auto& birth : births_) {
        if (!birth.key) free = &birth;
        else if (shared ? birth.shared == shared : (birth.originId == originId && birth.originPeer == originPeer)) {
            if (actor && !birth.local) birth = {};
            else birth.entry = entry;
            return;
        }
    }
    if (free && !actor) *free = {++nextKey_ ? nextKey_ : ++nextKey_, shared, originId, originPeer, now, 0, entry, 0, false};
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
                   {local.npc.position[0], local.npc.position[1], local.npc.position[2]}, area, local.repeat, 0, 0};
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
        m.damage = {shared->entry.id, local.hp > 0 ? local.hp : 0, 1, 0};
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
        m.damage = {found->entry.id, 0, 1, 0};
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

bool NpcBook::TakeDeathElsewhere(Local& local, uint32_t area, DeathLog& deaths, uint32_t now) {
    if (!deaths.TakeFor(area, local.npc.object, local.npc.position, local.aliveElsewhere ? &local.aliveAt : nullptr, now)) return false;
    local.kill = local.repeat = true;
    return true;
}

void NpcBook::Follow(uint32_t now, uint32_t area, const float lara[3], DeathLog& deaths, NpcOrders& out) {
    // The list is unreliable and quick, the death event reliable and slower: an absent id waits for its event.
    for (size_t i = 0; i < sharedCount_;) {
        Shared& shared = shared_[i];
        Local* local = FindLocal(shared.local);
        if (local && shared.dead && !local->dead) local->kill = true;
        if (shared.listed || (local && shared.dead && !local->dead) || now - shared.since < kUnlistedMs) { ++i; continue; }
        if (local) { local->shared = 0; local->since = now; }
        shared_[i] = shared_[--sharedCount_];
    }
    PairNearest();
    TellDeaths(now, out);
    if (newList_) { memcpy(marks_, listed_, sizeof marks_); newList_ = false; TellHits(out, now); }
    for (size_t i = 0; i < localCount_; ++i) {
        Local& local = locals_[i];
        Shared* shared = FindShared(local.shared);
        if (local.dead) {
            // The death was told once; a gap in the connection may have swallowed it. diedAt 0: it came as a body.
            if (!local.diedAt || !shared || !shared->listed || shared->entry.hp <= 0 || now - local.diedAt < kTellAgainMs || out.eventCount == kNpcMax) continue;
            local.diedAt = now ? now : 1;
            EventMessage& m = out.events[out.eventCount++];
            m.type = EventType::damage;
            m.damage = {shared->entry.id, 0, 1, 0};
            continue;
        }
        if (!shared) {
            if (local.birthed) { out.removals[out.removalCount++] = local.npc.id; continue; }
            if (local.kill || now - local.since < kUnpairedMs) continue;
            if (TakeDeathElsewhere(local, area, deaths, now)) continue;
            uint32_t heardAt = 0;  // a death told just now may still be this one's: an offer would bring it back
            if (deaths.Open(area, local.npc.object, local.npc.position, 0, &heardAt) && now - heardAt < kUnpairedMs) continue;
            if (out.offerCount < kOpenMax) {
                DropHits(local.npc.id);  // the offered health contains them
                const LocalNpc& n = local.npc;
                out.offers[out.offerCount++] = {n.id, n.object, {n.position[0], n.position[1], n.position[2]}, n.yaw, n.hp, n.flags, 0, 0};
            }
            continue;
        }
        if (local.kill || !shared->listed) continue;
        if (shared->entry.hp > 0) TellAlive(local, *shared, area, deaths, out);
        NpcOrders::Drive& drive = out.drives[out.driveCount++];
        drive = {local.npc.id, {shared->entry.position[0], shared->entry.position[1], shared->entry.position[2]}};
        // Not by the time alone: a paused or lagging game's last list knows nothing of the damage.
        const bool settled = !local.hurtAt || int32_t(listedAt_ - local.hurtAt) >= int32_t(kHurtSettleMs);
        if (settled) for (size_t h = 0; h < hitCount_; ++h) if (hits_[h].local == local.npc.id && !hits_[h].untold) hits_[h].contained = true;
        const int32_t target = shared->entry.hp - NotContained(local.npc.id);
        if (target > 0) local.ordered = target != local.hp ? target : INT_MAX;
    }
    for (size_t j = 0; j < sharedCount_; ++j) {
        const Shared& shared = shared_[j];
        if (shared.local || shared.dead || shared.failed || !shared.listed || now - shared.since < kUnpairedMs) continue;
        // Killed here: the deciding game may just be waiting to carry that death out.
        if (now - shared.since < 2 * kUnpairedMs && deaths.DeadOnlyHere(area, shared.entry.object, shared.entry.position, kPairRange, decider_)) continue;
        if (Within(shared.entry.position, lara, kBirthRange)) OpenBirth(shared.entry, shared.entry.id, 0, 0, now);
    }
}

void NpcBook::Step(uint32_t now, uint32_t area, bool deciding, const float lara[3], const LocalNpc* locals, size_t count,
                   DeathLog& deaths, NpcOrders& out) {
    // By the clock, higher than in an earlier run of this game, which others may remember; 64 hits a second stay below it.
    if (!number_) number_ = uint32_t(time(nullptr)) * 64 + 1;
    if (deciding != deciding_) { deciding_ = deciding; Forget(now, deciding); }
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
        if (npc.hp < reference) {
            AddHit(*local, reference - npc.hp, now);
            if (local->shared && !deciding_) {
                local->hurtAt = now ? now : 1;
                TellHit(hitCount_ - 1, local->shared, out);
            }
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
            TakeDeathElsewhere(local, area, deaths, now);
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
    if (const size_t bytes = EncodeEvent(message)) send_(ctx_, to, message.type == EventType::figure && message.figure.bones ? Lane::lossy : Lane::sure, &message, bytes);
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

bool SameList(const CostumeEvent& a, const CostumeEvent& b) {
    return a.object == b.object && a.state == b.state && a.hidden == b.hidden && a.unit == b.unit && a.cine == b.cine && !memcmp(a.skin, b.skin, sizeof a.skin);
}
void World::ShareCostume(const Peers& peers, const CostumeEvent& costume, uint32_t now) {
    if (SameList(costume, costume_) || (costume_.object && now - costumeAt_ < (costume.unit ? kCostumeSceneMs : kCostumeEveryMs))) return;
    costume_ = costume;
    costumeAt_ = now;
    EventMessage m{};
    m.type = EventType::costume;
    m.costume = costume;
    SendToAll(peers, m);
}

bool SameList(const GearEvent& a, const GearEvent& b) {
    return a.count == b.count && a.unit == b.unit && a.cine == b.cine && a.actor == b.actor && !memcmp(a.entries, b.entries, a.count * sizeof *a.entries);
}
void World::ShareGear(const Peers& peers, const GearEvent& gear, uint32_t now) {
    if (SameList(gear, gear_) || now - gearAt_ < kGearEveryMs) return;
    gear_ = gear;
    gearAt_ = now;
    EventMessage m{};
    m.type = EventType::gear;
    m.gear = gear;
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

// The own play: left, reloaded, a new area or checkpoint.
void World::NotePlay(uint32_t now, const Peers& peers, const Snapshot& local, uint64_t savedAt) {
    const bool playing = (local.flags & Playing) != 0, dead = playing && (local.flags & Dead);
    if (gap_.Left(playing, now)) { left_ = true; ++leaves_; }
    if (playing) {
        const uint32_t area = AreaHash(local.area);
        if (area == playedArea_ && (left_ || (wasDead_ && !dead))) Reloaded(now, peers);
        else if (left_) book_.Clear();
        left_ = false;
        // A second save at one camp keeps the checkpoint's number.
        const bool saved = savedAt && savedAt_ && savedAt != savedAt_;
        if (savedAt) savedAt_ = savedAt;
        if (saved || area != playedArea_ || local.checkpointUnit != checkpointUnit_ || local.checkpoint != checkpoint_) { checkpointAt_ = now; ++checkpoints_; }
        playedArea_ = area;
        checkpointUnit_ = local.checkpointUnit;
        checkpoint_ = local.checkpoint;
    }
    wasDead_ = dead;
}

void World::ForgetPeer(int i) {
    claim_.Forget(listPeer_[i]);
    deaths_.PeerReloaded(listPeer_[i]);
    listPeer_[i] = 0;
    lists_[i].Reset();
    peerReload_[i] = {};
    peerArea_[i] = 0;
    items_.ForgetPeer(i);
    costumes_[i] = {};
    gears_[i] = {};
}

// Everything a friend who has just connected missed.
void World::Greet(uint64_t peer, uint32_t now) {
    EventMessage m{};
    if (reload_.at && now - reload_.at < kTogetherMs) {
        m.type = EventType::reloaded;
        m.reloaded = {reload_.area, 0, now - reload_.at + 1};
        Send(peer, m);
    }
    for (size_t n = 0; n < deaths_.size(); ++n) { m.type = EventType::death; m.death = deaths_.at(n); m.death.age = now - deaths_.when(n); m.death.open = !deaths_.used(n); Send(peer, m); }
    for (size_t n = 0; n < items_.items(); ++n) if (items_.ownItem(n)) { m.type = EventType::item; m.item = items_.item(n); Send(peer, m); }
    for (size_t n = 0; n < items_.traits(); ++n) if (items_.ownTrait(n)) { m.type = EventType::trait; m.trait = {items_.trait(n)}; Send(peer, m); }
    if (costume_.object) { m.type = EventType::costume; m.costume = costume_; Send(peer, m); }
    if (gearAt_) { m.type = EventType::gear; m.gear = gear_; Send(peer, m); }
}

void World::Tick(uint32_t now, const Peers& peers, const Snapshot& local, uint64_t savedAt) {
    const bool playing = (local.flags & Playing) != 0, dead = playing && (local.flags & Dead);
    paused_ = playing && (local.flags & Paused);
    for (int i = 0; i < kMaxPeers; ++i)
        if (const Snapshot* remote = peers.at(i).peerSnapshot(now)) if (remote->flags & Playing) peerArea_[i] = AreaHash(remote->area);
    NotePlay(now, peers, local, savedAt);

    for (int i = 0; i < kMaxPeers; ++i) {
        const Link& link = peers.at(i);
        const bool live = link.state() == State::connected || link.state() == State::lost;
        if (listPeer_[i] && (listPeer_[i] != link.peer() || !live)) ForgetPeer(i);
        if (link.state() != State::connected) { greeted_[i] = 0; continue; }  // events of a gap are lost: tell all again after it
        if (listPeer_[i] != link.peer()) metAt_[i] = now;
        listPeer_[i] = link.peer();
        if (greeted_[i] == link.peer()) continue;
        greeted_[i] = link.peer();
        Greet(link.peer(), now);
    }
    uint32_t friends[kMaxPeers];
    for (int i = 0; i < kMaxPeers; ++i) friends[i] = Account(listPeer_[i]);
    book_.SetFriends(friends);
    claim_.Update(now, !playing || dead ? 0 : AreaHash(local.area), paused_);
    if (!claim_.deciding()) notDecidingAt_ = now;
    if (claim_.decider() && followed_ != claim_.decider()) {
        // Ids of the previous deciding game mean nothing in the next one.
        followed_ = claim_.decider();
        book_.Forget(now, claim_.deciding());
    }
    // A paused game's enemies stand still, so another one takes over when its lists stop.
    if (now - sentAt_ >= kListEveryMs && !paused_) { sentAt_ = now; SendNpcs(peers); }
}

void World::SendNpcs(const Peers& peers) {
    if (!claim_.decider()) return;
    NpcEntry entries[kNpcMax];
    HitMark marks[kMarks]{};
    size_t count = offerCount_;
    NpcKind kind = NpcKind::offer;
    if (claim_.deciding()) {
        kind = NpcKind::list;
        count = book_.List(entries);
        book_.Marks(marks);
    } else if (!count) return;
    else memcpy(entries, offers_, count * sizeof *entries);
    ++sequence_;
    const int parts = count ? int((count + kNpcPerPart - 1) / kNpcPerPart) : 1;
    for (int part = 0; part < parts; ++part) {
        const size_t from = size_t(part) * kNpcPerPart, left = count - from;
        NpcMessage m;
        const size_t bytes = EncodeNpcs(kind, claim_.area(), sequence_, part, parts, entries + from, left < kNpcPerPart ? left : kNpcPerPart, marks, m);
        for (int i = 0; i < kMaxPeers; ++i) {
            const Link& link = peers.at(i);
            if (bytes && link.state() == State::connected && (kind == NpcKind::list || link.peer() == claim_.decider()))
                send_(ctx_, link.peer(), Lane::npcs, &m, bytes);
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
        if (claim_.decider() == from && lists_[i].area() == claim_.area()) book_.SetShared(from, lists_[i].entries(), lists_[i].count(), lists_[i].marks(), metAt_[i], now);
    }
}

bool World::ReceiveEvent(const Peers& peers, uint64_t from, const void* data, size_t size, uint32_t now, EventMessage& m) {
    if (!Linked(peers, from) || !DecodeEvent(data, size, m)) return false;
    switch (m.type) {
    case EventType::damage: if (claim_.deciding()) book_.Damage(from, m.damage); return false;
    case EventType::alive: if (claim_.deciding()) book_.Alive(m.alive.id, now); return false;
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
            deaths_.PeerReloaded(from);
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
    case EventType::costume:
        for (int i = 0; i < kMaxPeers; ++i) if (peers.at(i).peer() == from) costumes_[i] = m.costume;
        return false;
    case EventType::gear:
        if (m.gear.actor) return true;
        for (int i = 0; i < kMaxPeers; ++i) if (peers.at(i).peer() == from) gears_[i] = m.gear;
        return false;
    default: return true;
    }
}

void World::Step(uint32_t now, const Peers& peers, const float lara[3], const LocalNpc* locals, size_t count, NpcOrders& out) {
    offerCount_ = 0;
    if (!claim_.decider()) return;
    book_.Step(now, claim_.area(), claim_.deciding(), lara, locals, count, deaths_, out);
    for (size_t i = 0; i < out.eventCount; ++i) {
        if (out.events[i].type != EventType::death) Send(claim_.decider(), out.events[i]);
        else SendToAll(peers, out.events[i]);
    }
    offerCount_ = out.offerCount;
    memcpy(offers_, out.offers, offerCount_ * sizeof *offers_);
}

}  // namespace coop
