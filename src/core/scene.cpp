#include "core/scene.h"

#include <math.h>
#include <string.h>

namespace coop {
namespace {

bool Close(const float a[3], const float b[3], float range) {
    float sum = 0;
    for (int i = 0; i < 3; ++i) sum += (a[i] - b[i]) * (a[i] - b[i]);
    return sum <= range * range;
}

}  // namespace

void SeeFriends(const Peers& peers, const Snapshot& local, const UnitOrigins& origins, SceneInput& in) {
    for (int i = 0; i < kMaxPeers; ++i) {
        const Link& link = peers.at(i);
        // A gap in the connection is no goodbye: only hanging up ends the wait.
        if (link.state() != State::connected && link.state() != State::lost) continue;
        in.friends[i].id = link.peer();
        in.friends[i].lost = link.state() == State::lost;
        const Snapshot* remote = link.peerSnapshot(in.now, kSceneSampleMs);
        in.friends[i].present = in.playing && remote && SameArea(local, *remote) && !(remote->flags & Dead);
        in.friends[i].busy = remote && (remote->flags & (Busy | InScene));
        float shift[3];
        if (!remote) { in.friends[i].where = Where::away; continue; }
        const bool near = ShiftFrom(*remote, origins, shift);
        in.friends[i].where = remote->flags & Dead ? Where::dead : near ? Where::here : Where::elsewhere;
        for (int k = 0; k < 3; ++k) in.friends[i].position[k] = remote->position[k] + shift[k];
    }
}

bool SceneGate::HasPlayed(uint64_t peer, SceneKey key) const {
    for (const auto& p : played_) if (p.peer && p.peer == peer && p.key == key) return true;
    return false;
}

void SceneGate::MarkPlayed(uint64_t peer, SceneKey key) {
    if (!peer || HasPlayed(peer, key)) return;
    played_[playedNext_++ % kPlayedMax] = {peer, key};
}

void SceneGate::Unplay(uint64_t peer, SceneKey key) { for (auto& p : played_) if (p.peer == peer && p.key == key) p = {}; }
bool SceneGate::Holds(SceneKey key) const {
    for (size_t i = 0; i < heldCount_; ++i) if (held_[i].key == key) return true;
    return false;
}
const SceneFriend* SceneGate::FriendOf(uint64_t peer) const {
    for (const auto& f : last_.friends) if (f.id && f.id == peer) return &f;
    return nullptr;
}
Wait SceneGate::WaitsFor(const SceneFriend& f, SceneKey key, uint32_t now) const {
    if (!Expected(f, key)) return Wait::none;
    if (f.where != Where::here) return f.where == Where::dead ? Wait::dead : f.where == Where::elsewhere ? Wait::elsewhere : Wait::away;
    if (!Close(f.position, last_.position, kSceneRadius)) return Wait::distant;
    for (const auto& r : requests_) {
        if (r.peer != f.id || !(r.key == key)) continue;
        if (r.active && now - r.at <= kSceneJoinMs) return InScene(f.id, now) ? Wait::soon : Wait::none;
        if (r.behind && now - r.behindAt <= kSceneJoinMs) return Wait::behind;
    }
    return Wait::soon;
}

bool SceneGate::InScene(uint64_t peer, uint32_t now) const {
    for (const auto& h : heard_) if (h.peer && h.peer == peer) return now - h.at <= kSceneSilentMs;
    return false;
}
void SceneGate::HearScene(uint64_t peer, bool plays, uint32_t now) {
    Heard* use = nullptr;
    for (auto& h : heard_) if (h.peer == peer) { if (!plays) h = {}; use = &h; }
    for (auto& h : heard_) if (!use && (!h.peer || now - h.at > kSceneSilentMs)) use = &h;
    if (use && plays) *use = {peer, now};
}

bool SceneWall::Step(SceneKey key, const float spot[3], const float heading[2], const float position[3], float to[2]) {
    const float dx = position[0] - spot[0], dy = position[1] - spot[1];
    const float past = dx * heading[0] + dy * heading[1], aside = dy * heading[0] - dx * heading[1];
    if (!on_ || !(key_ == key)) {
        on_ = true;
        key_ = key;
        near_ = past < kWallStep;
        last_[0] = position[0] - fmaxf(past, 0) * heading[0];
        last_[1] = position[1] - fmaxf(past, 0) * heading[1];
    }
    if (fabsf(aside) > kWallWidth || fabsf(position[2] - spot[2]) > kWallHeight || past > kWallStep) { near_ = false; return false; }
    if (past <= 0) { near_ = true; memcpy(last_, position, sizeof last_); return false; }
    if (!near_) return false;
    memcpy(to, last_, sizeof last_);
    return true;
}

bool ForcedStart::HandToScript(SceneKey key) {
    if (!active_) return false;
    if (key == key_) owned_ = true;
    return !owned_ && !begun_;
}

ForcedStart::Do ForcedStart::Update(const ForcedInput& in) {
    if (!active_) return Do::nothing;
    if (!in.playing) { active_ = false; return Do::finish; }
    if (begun_) {
        if (in.running) return Do::nothing;
        active_ = false;
        return Do::finish;
    }
    if (in.begun) { begun_ = true; return Do::checkActors; }
    if (in.dead || !in.wanted || in.now - since_ > kForcedBeginMs) {
        active_ = false;
        return owned_ ? Do::finish : Do::stop;
    }
    if (in.listed && !loaded_) { loaded_ = true; return Do::load; }
    if (in.ready && !played_ && !owned_) { played_ = true; return Do::play; }
    return Do::nothing;
}

bool SceneNet::Step(const NetInput& in) {
    if (!in.lives) { *this = SceneNet(); return false; }
    if (in.scene) { const bool armed = in.taken || (armed_ && !open_); *this = SceneNet(); armed_ = armed; return false; }
    if (!armed_) return false;
    const bool there = in.actor && in.actor->present && !in.actor->busy;
    const float z = in.position[2], actorZ = there ? in.actor->position[2] : 0;
    const bool first = !open_;
    if (first) { open_ = true; openedAt_ = stoodAt_ = in.now; }
    if (first || in.now - sampleAt_ >= kNetSettleMs) {
        falls_ = !first && z_ - z > kNetFall;
        calm_ = !first && there && sawActor_ && fabsf(actorZ - actorZ_) < kNetCalm;
        sampleAt_ = in.now;
        z_ = z;
        actorZ_ = actorZ;
        sawActor_ = there;
    }
    const uint32_t age = in.now - openedAt_;
    if (age < kNetSettleMs) return false;
    if (age > kNetMs || in.climbs || tries_ == kNetTries) { armed_ = false; return false; }
    bool far = false;
    if (there && age <= kNetFarMs) {
        const float dx = in.actor->position[0] - in.position[0], dy = in.actor->position[1] - in.position[1], dz = actorZ - z;
        far = dx * dx + dy * dy + dz * dz > kNetNear * kNetNear;
    }
    if (in.stands) {
        stoodAt_ = in.now;
        if (!far) { armed_ = false; return false; }
    }
    if (!(far || (falls_ && in.now - stoodAt_ >= kNetFallMs)) || !calm_ || (tries_ && in.now - movedAt_ < kNetAgainMs)) return false;
    ++tries_;
    movedAt_ = stoodAt_ = sampleAt_ = in.now;
    z_ = actorZ_ = actorZ;
    falls_ = false;
    return true;
}

bool BlackLeft::Step(uint32_t now, Shows scene, uint32_t starts, uint32_t covers, bool loading) {
    const bool begins = scene == Shows::others || (scene == Shows::mods && (!listens_ || starts != starts_));
    const bool comes = !known_ || covers != seen_;
    if (comes) left_ = known_ && (scene == Shows::mods || (listens_ && scene == Shows::nothing && now - endedAt_ <= kBlackLateMs)) ? covers : 0;
    known_ = true;
    seen_ = covers;
    if (scene == Shows::mods) { listens_ = true; starts_ = starts; endedAt_ = now; }
    if (scene == Shows::others) listens_ = false;
    // One that comes with the next scene is that scene's.
    if (!left_ || !((begins && !comes) || now - endedAt_ >= kBlackWaitMs) || loading) return false;
    left_ = seen_ = 0;
    return true;
}

void LayerLoan::Begin(uint32_t unit, int count, const LayerSet& own, const LayerSet& loaded, const LayerSet& theirs) {
    *this = LayerLoan();
    active_ = true;
    unit_ = unit;
    count_ = count < 0 ? 0 : count < kLayerMax ? count : kLayerMax;
    own_ = asked_ = own;
    loaded_ = loaded;
    goal_ = theirs;
}
bool NearHome(const float stood[3], const float now[3]) {
    const float dx = now[0] - stood[0], dy = now[1] - stood[1];
    return dx * dx + dy * dy < 200.f * 200.f && now[2] < stood[2] + 50.f;
}
void SkinLoan::Lend(float (*now)[4], int bones, const uint8_t (*theirs)[2]) {
    if (bones > int(kSkinBones)) bones = int(kSkinBones);
    for (int i = 0; i < bones; ++i)
        for (int k = 0; k < 2; ++k) {
            if (i >= bones_) own_[i][k] = now[i][k];
            now[i][k] = float(theirs[i][k]) / 255.f;
        }
    bones_ = bones;
}
void SkinLoan::Return(float (*now)[4], int bones) {
    for (int i = 0; i < bones && i < bones_; ++i)
        for (int k = 0; k < 2; ++k) now[i][k] = own_[i][k];
    bones_ = 0;
}
void OwnChanges::See(const uint32_t (&seen)[kThingWords], int frame) {
    if (!began_) { began_ = true; memset(at_, 0, sizeof at_); }
    else for (uint32_t bit = 0; bit < kThingWords * 32; ++bit) if ((seen[bit / 32] ^ seen_[bit / 32]) >> (bit % 32) & 1) at_[bit] = frame;
    memcpy(seen_, seen, sizeof seen_);
}
bool LayerLoan::Ordered() const {
    for (int k = -1; k < count_; ++k) if (goal_.Has(k) != asked_.Has(k)) return false;
    return true;
}
void LayerLoan::Heed(int layer, bool on, uint32_t now) {
    if (!active_ || layer < -1 || layer >= count_) return;
    own_.Set(layer, on);
    if (on) loaded_.Set(layer, true);
    if (returning_) goal_.Set(layer, on);
    else if (asked_.Has(layer) != on) { heeded_.Set(layer, true); heededAt_ = now; }
    asked_.Set(layer, on);
}
void LayerLoan::Repeat(const LayerSet& shown) {
    for (int k = -1; k < count_; ++k) if (touched_.Has(k)) asked_.Set(k, shown.Has(k));
}
bool LayerLoan::InPlace(const LayerSet& shown) const {
    for (int k = -1; k < count_; ++k) if (touched_.Has(k) && shown.Has(k) != asked_.Has(k)) return false;
    return true;
}
// A save is a row of blocks: the kind in the first byte, the length in words above it. 0 at the end, or when it is broken.
static size_t BlockLength(const uint8_t* save, size_t size, size_t at) {
    if (at + 4 > size) return 0;
    uint32_t head;
    memcpy(&head, save + at, sizeof head);
    const size_t length = size_t(head >> 8) * 4;
    return length > size - at ? 0 : length;
}
// Where the save keeps the three sets of a unit (shown, ready, loaded); 0 when it has none.
static size_t SavedSets(const uint8_t* save, size_t size, uint32_t unit) {
    constexpr size_t kUnits = 0xc0c, kEntries = 0xc10, kEntry = 0x3c;
    constexpr uint8_t kLayerBlock = 11;
    const auto word = [&](size_t at) { uint32_t v; memcpy(&v, save + at, sizeof v); return v; };
    for (size_t at = 0, length; (length = BlockLength(save, size, at)) != 0; at += length) {
        const uint32_t units = save[at] == kLayerBlock && length >= kEntries ? word(at + kUnits) : 0;
        for (size_t i = 0; i < units && kEntries + (i + 1) * kEntry <= length; ++i)
            if (word(at + kEntries + i * kEntry + 4) == unit) return at + kEntries + i * kEntry + 0xc;
    }
    return 0;
}
void OutfitLoan::See(const Outfit& now) {
    if (now.number != asked_.number) own_.number = now.number;
    if (now.state != asked_.state) own_.state = now.state;
    if (now.scene != asked_.scene) own_.scene = now.scene;
    asked_ = now;
}
void OutfitLoan::Asked(const Outfit& outfit) {
    asked_ = outfit;
    if (outfit.state >= 0 && outfit.state < int(kCostumeStates)) lentStates_ |= 1u << outfit.state;
}
// Where the players' part of the save begins; size when there is none.
static size_t SavedPlayers(const uint8_t* save, size_t size) {
    constexpr size_t kTracker = 0x7cd8;
    constexpr uint8_t kPlayerBlock = 7;
    for (size_t at = 0, length; (length = BlockLength(save, size, at)) != 0; at += length)
        if (save[at] == kPlayerBlock) return length >= kTracker ? at : size;
    return size;
}
constexpr size_t kSavedTime = 0x9c, kSavedPlayer = 0x374, kSavedPlayerSize = 0xf2c, kSavedOutfit = 0x424;
void OutfitLoan::Remember(const uint8_t* save, size_t size) {
    const size_t at = SavedPlayers(save, size);
    if (at == size) return;
    memcpy(&saved_.time, save + at + kSavedTime, sizeof saved_.time);
    for (size_t i = 0; i < kPlayers; ++i) memcpy(&saved_.worn[i], save + at + kSavedPlayer + i * kSavedPlayerSize + kSavedOutfit, sizeof saved_.worn[i]);
}
bool OutfitLoan::Correct(uint8_t* save, size_t size) {
    const Saved before = saved_;
    const size_t at = active_ ? SavedPlayers(save, size) : size;
    if (at == size) return false;
    Remember(save, size);
    if (!memcmp(&before, &saved_, sizeof before)) return false;
    bool changed = false;
    for (size_t i = 0; i < kPlayers; ++i) {
        uint8_t* player = save + at + kSavedPlayer + i * kSavedPlayerSize;
        uint32_t valid;
        memcpy(&valid, player, sizeof valid);
        const int32_t state = saved_.worn[i].state;
        if (!valid || saved_.worn[i].number != own_.number || state == own_.state || state < 0 || state >= int(kCostumeStates) || !(lentStates_ >> state & 1)) continue;
        saved_.worn[i].state = own_.state;
        memcpy(player + kSavedOutfit, &saved_.worn[i], sizeof saved_.worn[i]);
        changed = true;
    }
    return changed;
}
void LayerLoan::Remember(const uint8_t* save, size_t size) {
    const size_t at = SavedSets(save, size, unit_);
    if (at) memcpy(saved_, save + at, sizeof saved_);
}
bool LayerLoan::Correct(uint8_t* save, size_t size) {
    const size_t at = active_ ? SavedSets(save, size, unit_) : 0;
    if (!at || !memcmp(save + at, saved_, sizeof saved_)) return false;
    LayerSet state[3];
    memcpy(state, save + at, sizeof state);
    for (int k = -1; k < count_; ++k) {
        if (!touched_.Has(k)) continue;
        state[0].Set(k, own_.Has(k));
        state[1].Set(k, loaded_.Has(k));
        state[2].Set(k, loaded_.Has(k));
    }
    const bool changed = memcmp(save + at, state, sizeof state) != 0;
    memcpy(save + at, state, sizeof state);
    memcpy(saved_, state, sizeof saved_);
    return changed;
}
bool LayerLoan::Arrived(const LayerSet& shown, const LayerSet& ready) const {
    for (int k = -1; k < count_; ++k)
        if (goal_.Has(k) && (!asked_.Has(k) || (touched_.Has(k) && !(shown.Has(k) && ready.Has(k))))) return false;
    return true;
}
bool LayerLoan::Settled(const LayerSet& shown, const LayerSet& ready) const {
    for (int k = -1; k < count_; ++k) {
        if (goal_.Has(k) != asked_.Has(k)) return false;
        if (touched_.Has(k) && (shown.Has(k) != asked_.Has(k) || (asked_.Has(k) && !ready.Has(k)))) return false;
    }
    return true;
}

// A start goes to every linked friend, also to one in another level or one who has seen the scene.
bool SceneGate::CanJoin(uint64_t actor, SceneKey key) const {
    if (!last_.playing || last_.dead || HasPlayed(self_, key)) return false;
    const SceneFriend* f = FriendOf(actor);
    // Without her own script it is shown by what the friend's game tells, and that fits only in the same unit.
    return f && (f->present || Holds(key));
}

SceneGate::Request* SceneGate::RequestOf(uint64_t peer, SceneKey key, bool create) {
    Request* use = nullptr;
    for (auto& r : requests_) {
        if (r.peer == peer && r.key == key) return &r;
        if (!use || (use->active && (!r.active || int32_t(r.at - use->at) < 0))) use = &r;
    }
    if (!create) return nullptr;
    *use = {};
    use->peer = peer;
    use->key = key;
    return use;
}

void SceneGate::Queue(SceneOrders& out, ScenePhase phase, SceneKey key, const float position[3], uint64_t actor) {
    if (out.sendCount == kSceneSendMax) return;
    EventMessage& m = out.send[out.sendCount++];
    m = {};
    m.type = EventType::scene;
    m.scene = {key.unit, key.cine, phase, {position[0], position[1], position[2]}, last_.locked, 0, actor};
}

// The game forgets a scene's actors at its end, before this gate is done with it: the answer is kept.
void SceneGate::NoteCast(const SceneInput& in) {
    if (in.cast != Cast::unread || !engaged()) cast_ = in.cast;
}

bool SceneGate::Loose(const SceneInput& in) const {
    return Open() && !(actor_ ? theirsLocked_ : in.locked);
}

void SceneGate::Began(SceneKey key, bool gathered, uint32_t now) {
    acting_ = true;
    startDue_ = !gathered;
    ran_ = false;
    Turn(key);
    beganAt_ = activeAt_ = now;
    sentAt_ = now - kSceneRepeatMs;  // announce with the next update
}

bool SceneGate::Ask(SceneKey key, bool loading, const SceneInput& in) {
    arriving_ = !in.playing;
    for (size_t i = 0; i < heldCount_; ++i) if (held_[i].key == key) return true;
    if (actor_ && key == scene_ && !started_) {
        // The watcher's own script arrived; it goes on together with the acting player's.
        if (heldCount_ == kHeldMax) return false;
        held_[heldCount_++] = {key, {in.position[0], in.position[1], in.position[2]}, 0, false, true, 0};
        return true;
    }
    bool someone = false;
    for (const auto& f : in.friends) someone |= Expected(f, key);
    // From a scene that leaves the players free they may be far apart, so the next one gathers them again.
    NoteCast(in);
    const bool open = Open(), again = engaged() && key == scene_;
    const bool chained = (in.running && !open) || (everTaken_ && in.now - takenAt_ <= kSceneChainMs);
    const bool opens = away_ || (arrived_ && in.now - arrivedAt_ < kSceneArriveMs);
    if ((engaged() && (!open || again)) || loading || opens || in.busy || chained || !someone || heldCount_ == kHeldMax) {
        if (!actor_ && !acting_) Began(key, false, in.now);
        else if (acting_) {
            startDue_ |= !(key == scene_);
            Turn(key);
            ran_ = false;
            beganAt_ = activeAt_ = in.now;
            sentAt_ = in.now - kSceneRepeatMs;
        } else {
            if (!started_ && !(key == scene_) && rowCount_ < kRowMax) {  // the friend's comes after the own one
                memmove(row_ + 1, row_, rowCount_++ * sizeof *row_);
                row_[0] = {scene_, {to_[0], to_[1], to_[2]}, playDue_, true, theirsLocked_};
            }
            GoOn(key, in.now);
            ownScript_ = announce_ = true;
            announceKey_ = key;
        }
        return false;
    }
    held_[heldCount_++] = {key, {in.position[0], in.position[1], in.position[2]}, 0, false, true, 0};
    return true;
}

void SceneGate::Follow(uint64_t from, const Next& scene, uint32_t now) {
    actor_ = from;
    Turn(scene.key);
    theirsLocked_ = scene.locked;
    heardAt_ = followedAt_ = now;
    memcpy(to_, scene.to, sizeof to_);
    moveDue_ = reads_ = true;
    playDue_ = scene.plays;
    Forget(from, scene.key);
    overDue_ = dieDue_ = started_ = loose_ = shown_ = ownScript_ = elsewhere_ = gone_ = false;
    asksOwn_ = ownDue_ = false;
}

SceneGate::Missed* SceneGate::MissedOf(uint64_t peer, SceneKey key) {
    for (size_t i = 0; i < missedCount_; ++i) if (missed_[i].peer == peer && missed_[i].scene.key == key) return &missed_[i];
    return nullptr;
}
void SceneGate::Miss(uint64_t peer, const Next& scene) {
    if (MissedOf(peer, scene.key)) return;
    if (missedCount_ == sizeof missed_ / sizeof *missed_) memmove(missed_, missed_ + 1, --missedCount_ * sizeof *missed_);
    missed_[missedCount_++] = {peer, scene, false};
}
void SceneGate::Forget(uint64_t peer, SceneKey key) {
    const Missed* m = MissedOf(peer, key);
    if (!m) return;
    const size_t at = size_t(m - missed_);
    memmove(missed_ + at, missed_ + at + 1, (--missedCount_ - at) * sizeof *missed_);
}
void SceneGate::Forget(uint64_t peer) {
    size_t kept = 0;
    for (size_t i = 0; i < missedCount_; ++i) if (missed_[i].peer != peer) missed_[kept++] = missed_[i];
    missedCount_ = kept;
}
// The scenes of this friend she is owed, the first at once and the others in the row.
void SceneGate::ShowMissed(uint64_t peer, uint32_t now) {
    bool first = true;
    for (size_t i = 0; i < missedCount_;) {
        const Missed m = missed_[i];
        if (m.peer != peer || !(m.scene.plays || m.over)) { ++i; continue; }
        Forget(peer, m.scene.key);
        if (HasPlayed(self_, m.scene.key)) continue;
        if (first) { rowCount_ = 0; Follow(peer, m.scene, now); }
        else if (rowCount_ < kRowMax) row_[rowCount_++] = m.scene;
        overDue_ = m.over;
        first = false;
    }
}

size_t SceneGate::InRow(SceneKey key) const {
    size_t i = 0;
    while (i < rowCount_ && !(row_[i].key == key)) ++i;
    return i;
}
SceneGate::Next SceneGate::TakeOut(size_t i) {
    const Next next = row_[i];
    memmove(row_ + i, row_ + i + 1, (--rowCount_ - i) * sizeof *row_);
    return next;
}
void SceneGate::ShowNext(uint32_t now) {
    const Next next = TakeOut(0);
    if (next.plays && !next.gather) {
        GoOn(next.key, now);
        started_ = ownScript_ = false;
        playDue_ = true;
        theirsLocked_ = next.locked;
        return;
    }
    const bool over = overDue_;
    const uint32_t heard = heardAt_;
    Follow(actor_, next, now);
    overDue_ = over && next.plays;
    heardAt_ = heard;
}

SceneGate::Next SceneGate::StartOf(const SceneEvent& e) { return {{e.unit, e.cine}, {e.position[0], e.position[1], e.position[2]}, false, false, e.locked != 0}; }

void SceneGate::Receive(uint64_t from, const SceneEvent& e, uint32_t now) {
    const SceneKey key{e.unit, e.cine};
    switch (e.phase) {
    case ScenePhase::request: {
        Request* r = RequestOf(from, key, true);
        Unplay(from, key);
        // Seen before the two connected, so nobody told the friend not to wait.
        if (HasPlayed(self_, key) && !Holds(key) && !announce_) { announce_ = true; announceKey_ = key; }
        r->active = true;
        r->behind = false;
        r->at = now;
        memcpy(r->spot, e.position, sizeof r->spot);
        return;
    }
    case ScenePhase::cancel:
        if (Request* r = RequestOf(from, key, false)) r->active = false;
        Forget(from, key);  // of any other scene this says nothing
        if (from != actor_) return;
        if (const size_t at = InRow(key); at < rowCount_) overDue_ |= TakeOut(at).gather;
        if (key == scene_ && !started_) StopWatching();
        return;
    case ScenePhase::start: {
        // One who was drawn acts at once. If this game is not linked to whom another one drew, its own scene goes on alone.
        if (e.actor && Holds(key) && (e.actor == self_ || !Linked(e.actor))) { drawn_ = true; drawnKey_ = key; }
        if (e.actor && (e.actor == self_ || !Linked(e.actor))) return;
        const uint64_t sender = from;
        from = e.actor ? e.actor : sender;
        if (!CanJoin(from, key) || (engaged() && key == scene_ && (acting_ || started_ || playDue_))) return;
        // Of two games that act at once each shows its own scene first.
        const bool row = actor_ == from && (playDue_ || (started_ && !Open()));  // who walks freely has nothing to see to its end
        if (acting_ || (last_.busy && !row)) { Miss(from, StartOf(e)); return; }
        // Of three games two may ask at once, too: everyone follows the same one, and nobody changes over in a running scene.
        if (actor_ && actor_ != from && (started_ || actor_ < from)) { Miss(from, StartOf(e)); return; }
        const Next next{key, {e.position[0], e.position[1], e.position[2]}, false, overDue_, e.locked != 0};
        if (row) {
            if (InRow(key) < rowCount_) return;
            if (rowCount_ == kRowMax) { Miss(from, StartOf(e)); return; }
            row_[rowCount_++] = next;
            overDue_ = elsewhere_ = false;
            heardAt_ = now;
            return;
        }
        if (actor_ && actor_ != from) { Miss(actor_, {scene_, {to_[0], to_[1], to_[2]}, playDue_, false, theirsLocked_}); rowCount_ = 0; }
        Follow(from, next, now);
        asksOwn_ = ownDue_ = !e.actor && !Holds(key) && Close(e.position, last_.position, kSceneRadius);
        return;
    }
    case ScenePhase::playing:
        MarkPlayed(from, key);
        HearScene(from, true, now);
        if (Request* r = RequestOf(from, key, false)) r->active = false;
        // The scene she waits with has begun, whoever was to act in it.
        if (Holds(key) && !acting_ && last_.playing && !last_.dead && e.actor != self_ && (!actor_ || (key == scene_ && !started_ && !e.actor && actor_ != from)))
            Follow(Linked(e.actor) ? e.actor : from, StartOf(e), now);
        if (Missed* m = MissedOf(from, key)) {
            m->scene = StartOf(e);
            m->scene.plays = true;
            m->over = false;
            if (Free() && CanJoin(from, key)) ShowMissed(from, now);
        }
        if (from != actor_) return;
        heardAt_ = now;
        elsewhere_ = false;
        if (key == scene_) playDue_ |= !started_;
        else if (const size_t at = InRow(key); at < rowCount_) { row_[at].plays = true; row_[at].locked = e.locked != 0; }
        else elsewhere_ = started_;
        theirsLocked_ = key == scene_ && e.locked;
        return;
    case ScenePhase::ended:  // also the answer to a request for a scene seen before
        MarkPlayed(from, key);
        if (e.actor) { if (Request* r = RequestOf(from, key, false)) r->active = r->behind = false; return; }
        HearScene(from, false, now);
        if (Missed* m = MissedOf(from, key)) { if (m->scene.plays) m->over = true; else Forget(from, key); }
        if (Request* r = RequestOf(from, key, false)) r->active = r->behind = false;
        if (from != actor_ || !(started_ || playDue_ || key == scene_)) return;
        overDue_ = true;
        if (const size_t at = InRow(key); at < rowCount_ && !row_[at].plays) TakeOut(at);
        return;
    case ScenePhase::actorDied:
        HearScene(from, false, now);
        Forget(from);
        if (from == actor_) dieDue_ = true;
        return;
    case ScenePhase::behind:
        if (Request* r = RequestOf(from, key, true)) { r->active = false; r->behind = true; r->behindAt = now; }
        return;
    }
}

void SceneGate::PeerReloaded(uint64_t peer) {
    for (auto& p : played_) if (p.peer == peer) p = {};
    for (auto& r : requests_) if (r.peer == peer) r = {};
    Forget(peer);
    if (actor_ == peer) { overDue_ = gone_ = true; rowCount_ = 0; }
}

void SceneGate::StopWatching() {
    actor_ = 0;
    rowCount_ = 0;
    moveDue_ = playDue_ = dieDue_ = overDue_ = started_ = loose_ = elsewhere_ = gone_ = asksOwn_ = ownDue_ = false;
}

void SceneGate::Reset() {
    if (heldCount_) { cancelled_ = true; cancelKey_ = held_[0].key; }
    heldCount_ = 0;
    drawn_ = false;
    try_ = {};
    acting_ = arriving_ = ran_ = everRan_ = everTaken_ = announce_ = false;
    for (auto& p : played_) if (p.peer == self_) p = {};
    missedCount_ = 0;
    StopWatching();
}

void SceneGate::Release(size_t i, SceneOrders& out) {
    out.release[out.releaseCount++] = held_[i].key;
    for (; i + 1 < heldCount_; ++i) held_[i] = held_[i + 1];
    --heldCount_;
}

bool SceneGate::Invited(uint64_t* from) const {
    if (engaged() && !loose_) return false;
    for (const auto& r : requests_) {
        if (!r.active || last_.now - r.at > kSceneSilentMs || HasPlayed(self_, r.key)) continue;
        *from = r.peer;
        return true;
    }
    return false;
}

void SceneGate::Update(const SceneInput& in, SceneOrders& out) {
    const uint32_t now = in.now;
    // Back from a menu, a loading screen or a gap, perhaps with an older save: their game is asked anew.
    for (const auto& f : in.friends)
        if (const SceneFriend* before = FriendOf(f.id); f.id && f.where != Where::away && (!before || before->where == Where::away))
            for (auto& p : played_) if (p.peer == f.id) p = {};
    last_ = in;
    out.releaseCount = out.sendCount = 0;
    out.direct = out.move = out.die = out.own = false;
    if (!in.playing) away_ = true;
    else if (away_) { away_ = false; arrived_ = true; arrivedAt_ = now; }
    NoteCast(in);
    loose_ = Loose(in);
    if (in.running) { everRan_ = true; runningAt_ = now; }
    if (in.running && !Open()) { everTaken_ = true; takenAt_ = now; }
    for (auto& r : requests_) {
        if (r.peer && !FriendOf(r.peer)) r = {};
    }
    if (cancelled_) { cancelled_ = false; Queue(out, ScenePhase::cancel, cancelKey_, in.position); }
    if (announce_) {
        announce_ = false;
        MarkPlayed(self_, announceKey_);
        sentAt_ = now - kSceneRepeatMs;  // the friends take the latest word for what plays here
        const bool plays = acting_ && announceKey_ == scene_;
        Queue(out, plays ? ScenePhase::playing : ScenePhase::ended, announceKey_, in.position, acting_ && !plays ? self_ : 0);
    }

    if (Free()) for (size_t i = 0; i < missedCount_; ++i) if (missed_[i].over) {
        bool linked = false;
        for (const auto& f : in.friends) linked |= f.id == missed_[i].peer;
        if (linked) { ShowMissed(missed_[i].peer, now); break; }
        Forget(missed_[i--].peer);
    }
    if (actor_) {
        bool linked = false;
        for (const auto& f : in.friends) linked |= f.id == actor_ && !f.lost;
        shown_ |= started_ && in.running && in.cast != Cast::unread;
        // In a world that a tutorial or a menu has stopped no scene goes on, so its time does not count.
        if (in.paused && !shown_) followedAt_ = now;
        const bool noShow = !shown_ && now - followedAt_ > kSceneNoShowMs;
        if (dieDue_) { out.die = !in.dead; StopWatching(); }
        // It is silent after the end of the friend's last scene, and while their game loads, but the own copy goes on.
        else if (!linked || in.dead || !in.playing || (!overDue_ && !(shown_ && in.running) && now - heardAt_ > kSceneSilentMs)) StopWatching();
        else {
            while (rowCount_ && HasPlayed(self_, row_[0].key)) TakeOut(0);
            // A struggle the scene led into goes on after it, but her controls cannot wait for it for ever.
            const bool struggles = in.busy && now - runningAt_ <= kSceneNoShowMs;
            const bool over = started_ && shown_ && !in.running && !struggles && !(ownScript_ && now - runningAt_ < kRowOwnMs);
            const bool leaves = started_ && shown_ && Open();
            if (rowCount_ && leaves) row_[0].gather = true;
            if (rowCount_ && (over || leaves || noShow)) ShowNext(now);
            else if (noShow) StopWatching();
        }
        if (actor_) {
            const bool ready = ((!reads_ || (cast_ != Cast::unread && !moveDue_)) && !ownDue_) || now - followedAt_ >= kSceneJoinMs;
            if (moveDue_ && cast_ != Cast::unread && !in.paused) { moveDue_ = false; out.move = !loose_; memcpy(out.to, to_, sizeof to_); }
            if (playDue_ && ready && !in.paused) {
                playDue_ = asksOwn_ = ownDue_ = false;
                started_ = true;
                ownScript_ = false;
                for (size_t i = 0; i < heldCount_; ++i) if (held_[i].key == scene_) { Release(i, out); ownScript_ = true; break; }
                if (!ownScript_) { out.direct = true; out.scene = scene_; }
                MarkPlayed(self_, scene_);
                Queue(out, ScenePhase::playing, scene_, in.position, actor_);
            }
            // The own copy may run a little longer than the acting player's, or have begun later.
            const bool seen = gone_ || shown_ || !(started_ || playDue_);
            if ((overDue_ || elsewhere_) && seen && !rowCount_ && !(everRan_ && now - runningAt_ < kSceneSettleMs)) StopWatching();
        }
    }

    arriving_ &= !in.playing;
    if (acting_ && arriving_) beganAt_ = now;
    else if (acting_) {
        if (in.dead || !in.playing) {
            Queue(out, in.dead ? ScenePhase::actorDied : ScenePhase::ended, scene_, in.position);
            acting_ = false;
        } else {
            if (in.running) ran_ = true;
            if (in.running || in.busy) activeAt_ = now;
            const bool over = ran_ ? now - activeAt_ > kSceneSettleMs : now - beganAt_ > kSceneBeginMs;
            if (over) { Queue(out, ScenePhase::ended, scene_, in.position); acting_ = false; }
            else if (now - sentAt_ >= kSceneRepeatMs || sentLocked_ != in.locked) {
                sentAt_ = now;
                sentLocked_ = in.locked;
                MarkPlayed(self_, scene_);
                if (startDue_) { startDue_ = false; Queue(out, ScenePhase::start, scene_, in.position); }
                Queue(out, ScenePhase::playing, scene_, in.position);
            }
        }
    }

    if (in.dead || !in.playing) return;
    TryOwn(in, out);
    if (drawn_) {
        // Two may draw while a link breaks: the latest word counts until something plays, or two would wait for each other.
        // Of two drawn at once for two scenes the lower id goes first, as with starts.
        if (actor_ && (scene_ == drawnKey_ || self_ < actor_) && !started_ && !playDue_) StopWatching();
        drawn_ = Holds(drawnKey_) && Open() && engaged();  // an event she walks through ends first
        for (size_t i = 0; i < heldCount_ && !engaged(); ++i) if (held_[i].key == drawnKey_) { Release(i, out); Began(drawnKey_, true, now); }
    }
    if (acting_ && !Open()) return;
    for (size_t i = 0; i < heldCount_; ++i) {
        const Held& h = held_[i];
        if (actor_ && (!Open() || h.key == scene_)) continue;
        if (Start(in, out, i)) return;
    }
}

// True when the held call goes on or its actor was drawn.
bool SceneGate::Start(const SceneInput& in, SceneOrders& out, size_t i) {
    const uint32_t now = in.now;
    Held& h = held_[i];
    const SceneKey key = h.key;
    const bool waits = Open() && (engaged() || in.running), near = Close(h.spot, in.position, kSceneSpotRange);
    uint64_t all[kMaxPeers + 1] = {self_}, lowest = self_;
    size_t count = 1;
    // Another player's script may have asked at another place: any of them will do.
    bool ready = near;
    for (const auto& r : requests_) ready |= r.active && r.key == key && now - r.at <= kSceneJoinMs && Close(r.spot, in.position, kSceneSpotRange);
    ready &= !waits;
    for (size_t k = 0; k < missedCount_; ++k) ready &= missed_[k].over || !InScene(missed_[k].peer, now);  // joined with its next word
    for (const auto& f : in.friends) {
        if (!Expected(f, key)) continue;
        all[count++] = f.id;
        if (f.id < lowest) lowest = f.id;
        ready &= WaitsFor(f, key, now) == Wait::none;
        for (const auto& g : in.friends) if (Expected(g, key)) ready &= Close(f.position, g.position, kSceneRadius);
    }
    // A scripted move that only the scene ends has taken her away: nobody can come together at the place any more.
    // One that began elsewhere, at a camp or a lever, is no such move.
    if (!in.locked && !in.paused) h.stood = near;
    if (!in.locked || in.hosted) h.freeAt = now;
    const bool taken = !waits && in.locked && !near && (h.stood || now - h.freeAt >= kSceneLockMs);
    if (count == 1 || taken) {
        if (count == 1) Queue(out, ScenePhase::cancel, key, in.position);
        Release(i, out);
        if (actor_) StopWatching();
        Began(key, count == 1, now);
        return true;
    }
    if (ready && lowest == self_) {
        const uint64_t actor = all[in.chance % count];
        const SceneFriend* other = FriendOf(actor);
        Queue(out, ScenePhase::start, key, other ? other->position : in.position, actor);
        if (other) { Follow(actor, {key, {other->position[0], other->position[1], other->position[2]}, false, false, false}, now); return true; }
        Release(i, out);
        Began(key, true, now);
        return true;
    }
    if (!h.sent || now - h.sentAt >= kSceneRepeatMs) {
        h.sent = true;
        h.sentAt = now;
        Queue(out, ScenePhase::request, key, h.spot);
    }
    return false;
}

// A friend waits here with a scene, and her own script has not asked for it.
void SceneGate::TryOwn(const SceneInput& in, SceneOrders& out) {
    if (asksOwn_ && !Holds(scene_)) { out.own = true; out.ownKey = scene_; out.ownFrom = actor_; return; }
    ownDue_ &= !Holds(scene_);
    const Request* asked = nullptr;
    for (const auto& r : requests_) {
        const SceneFriend* f = r.active && in.now - r.at <= kSceneJoinMs && !HasPlayed(self_, r.key) && !Holds(r.key) ? FriendOf(r.peer) : nullptr;
        if (f && f->where == Where::here && Close(f->position, in.position, kSceneRadius) && Close(r.spot, in.position, kSceneSpotRange) && (!asked || r.key == try_.key)) asked = &r;
    }
    if (!asked || engaged()) { try_.on = false; return; }
    if (!try_.on || !(try_.key == asked->key)) try_ = {asked->key, asked->peer, true, Step::waits, in.now, in.now - kSceneRepeatMs, in.story};
    try_.from = asked->peer;
    if (try_.step == Step::fired) return;
    const bool fit = !in.busy && !in.running && !in.locked && !in.paused;
    if (!fit || in.story != try_.story) { try_.step = Step::waits; try_.since = in.now; try_.story = in.story; }
    if (try_.step == Step::refused) {
        if (in.now - try_.toldAt >= kSceneRepeatMs) { try_.toldAt = in.now; Queue(out, ScenePhase::behind, try_.key, in.position); }
    } else if (in.now - try_.since >= kOwnWayMs) { out.own = true; out.ownKey = try_.key; out.ownFrom = try_.from; }
}
void SceneGate::OwnAnswer(SceneKey key, Own answer) {
    if (actor_ && key == scene_) { asksOwn_ = false; ownDue_ = answer == Own::fired; return; }
    if (answer == Own::passed) { Passed(key); announce_ = true; announceKey_ = key; return; }
    if (!try_.on || !(try_.key == key)) return;
    try_.step = answer == Own::fired ? Step::fired : Step::refused;
    try_.story = last_.story;
}

void PictureLoan::Take(const void* slot, size_t bytes) {
    if (active() || bytes > sizeof own_) return;
    memcpy(own_, slot, bytes);
    bytes_ = bytes;
}
void PictureLoan::Lent(const void* slot) { memcpy(&lent_, slot, sizeof lent_); }
bool PictureLoan::Overwritten(const void* slot) const {
    PictureSlot now;
    memcpy(&now, slot, sizeof now);
    return active() && (now.block != lent_.block || now.source != lent_.source || now.target != lent_.target);
}
void PictureLoan::Swap(void* slot) {
    if (!active()) return;
    uint8_t* there = static_cast<uint8_t*>(slot);
    for (size_t i = 0; i < bytes_; ++i) { const uint8_t kept = own_[i]; own_[i] = there[i]; there[i] = kept; }
}
void PictureLoan::Return(void* slot) {
    if (active() && !Overwritten(slot)) memcpy(slot, own_, bytes_);
    Drop();
}
void PictureLoan::Pass(float seconds) {
    if (active() && own()->Fading()) own()->t = fminf(own()->t + own()->rate * seconds, 1.f);
}
bool SamePicture(const PictureEntry& a, const PictureEntry& b) {
    return a.block == b.block && a.strength == b.strength && a.kind == b.kind && a.priority == b.priority && a.ease == b.ease;
}
bool SamePicture(const PictureEvent& a, const PictureEvent& b) {
    bool same = a.unit == b.unit && a.cine == b.cine && a.count == b.count && a.hair == b.hair && !memcmp(a.focus, b.focus, sizeof a.focus);
    for (uint32_t i = 0; same && i < a.count; ++i) same = SamePicture(a.entries[i], b.entries[i]);
    return same;
}
bool SameList(const LooksEvent& a, const LooksEvent& b) {
    return a.unit == b.unit && a.cine == b.cine && a.count == b.count && a.sceneVersion == b.sceneVersion && !memcmp(a.entries, b.entries, a.count * sizeof *a.entries);
}
bool SameList(const SwapsEvent& a, const SwapsEvent& b) {
    return a.unit == b.unit && a.cine == b.cine && a.count == b.count && !memcmp(a.entries, b.entries, a.count * sizeof *a.entries);
}
bool SameList(const ThingsEvent& a, const ThingsEvent& b) {
    return a.unit == b.unit && a.cine == b.cine && a.count == b.count && !memcmp(a.units, b.units, sizeof a.units) && !memcmp(a.seen, b.seen, sizeof a.seen);
}
bool SameList(const PlacesEvent& a, const PlacesEvent& b) {
    return a.unit == b.unit && a.cine == b.cine && a.count == b.count && !memcmp(a.places, b.places, a.count * sizeof *a.places);
}
bool SameList(const LinksEvent& a, const LinksEvent& b) { return a.unit == b.unit && a.cine == b.cine && a.count == b.count && !memcmp(a.things, b.things, a.count * sizeof *a.things); }
bool SameList(const PiecesEvent& a, const PiecesEvent& b) { return a.unit == b.unit && a.cine == b.cine && a.count == b.count && !memcmp(a.units, b.units, a.count * sizeof *a.units); }
bool SameList(const PartsEvent& a, const PartsEvent& b) {
    return a.unit == b.unit && a.cine == b.cine && a.count == b.count && a.more == b.more && !memcmp(a.masks, b.masks, sizeof a.masks) && !memcmp(a.things, b.things, a.count * sizeof *a.things);
}
static int Away(const CrowdOne& a, const CrowdOne& b) { return abs(a.at[0] - b.at[0]) + abs(a.at[1] - b.at[1]) + abs(a.at[2] - b.at[2]); }
static bool SameKind(const CrowdOne& a, const CrowdOne& b) { return a.object == b.object && a.dead == b.dead; }
bool SameList(const CrowdEvent& a, const CrowdEvent& b) {
    constexpr int kSteps = 12;
    bool same = a.unit == b.unit && a.cine == b.cine && a.count == b.count && a.tooMany == b.tooMany;
    for (uint32_t i = 0; same && i < a.count; ++i) same = SameKind(a.people[i], b.people[i]) && Away(a.people[i], b.people[i]) <= kSteps;
    return same;
}
void SurplusIn(const CrowdOne* own, size_t count, const CrowdEvent& theirs, bool* surplus) {
    // Farther off he is somebody else: whom the camera sees there is told exactly, so nobody is there.
    constexpr int kSame = 40;
    bool taken[kCrowdMax]{};
    for (size_t i = 0; i < count; ++i) surplus[i] = true;
    for (;;) {
        int best = INT_MAX;
        size_t mine = 0;
        uint32_t other = 0;
        for (size_t i = 0; i < count; ++i) for (uint32_t k = 0; surplus[i] && k < theirs.count; ++k)
            if (const int away = Away(own[i], theirs.people[k]); !taken[k] && SameKind(own[i], theirs.people[k]) && away <= kSame && away < best) { best = away; mine = i; other = k; }
        if (best == INT_MAX) return;
        surplus[mine] = false;
        taken[other] = true;
    }
}
void MatchRopes(const RopeEntry* ropes, size_t count, const RopeEntry* others, size_t otherCount, uint8_t* at) {
    constexpr float kNear = 50;
    const auto apart = [](const float (&a)[3], const float (&b)[3]) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) + fabsf(a[2] - b[2]); };
    const auto length = [](const RopeEntry& r) { return hypotf(hypotf(r.from[0] - r.to[0], r.from[1] - r.to[1]), r.from[2] - r.to[2]); };
    bool taken[kNoRope]{};
    for (size_t i = 0; i < count; ++i) at[i] = kNoRope;
    // The closest two first: short ones hang close together, and one would take the other's.
    for (;;) {
        float best = INFINITY;
        size_t mine = 0, theirs = 0;
        for (size_t i = 0; i < count; ++i) for (size_t k = 0; at[i] == kNoRope && k < otherCount; ++k) {
            const float from = apart(ropes[i].from, others[k].from), to = apart(ropes[i].to, others[k].to);
            // One end may swing, and several may hang on one post.
            if (taken[k] || fminf(from, to) >= kNear || from + to >= best || fabsf(length(ropes[i]) - length(others[k])) >= kNear) continue;
            best = from + to;
            mine = i;
            theirs = k;
        }
        if (best == INFINITY) return;
        at[mine] = uint8_t(theirs);
        taken[theirs] = true;
    }
}
bool SameList(const RopesEvent& a, const RopesEvent& b) {
    uint8_t at[kRopeMax];
    if (a.unit != b.unit || a.cine != b.cine || a.count != b.count) return false;
    MatchRopes(a.ropes, a.count, b.ropes, b.count, at);
    for (uint32_t i = 0; i < a.count; ++i) if (at[i] == kNoRope) return false;
    return true;
}
bool SamePlays(const NodesEvent& a, const NodesEvent& b) {
    if (a.unit != b.unit || a.cine != b.cine || a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; ++i) {
        NodePlay x = a.plays[i];
        x.ageMs = b.plays[i].ageMs;
        if (memcmp(&x, &b.plays[i], sizeof x)) return false;
    }
    return true;
}

}  // namespace coop
