#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <new>
#include "core/world.h"

// Decides when a requested scene starts: held until every connected friend is close and their own script has asked for it
// too, then started together with one of them, picked by chance, acting while the others watch. No Windows calls and no engine access.
namespace coop {

// Friends must be this close to each other: wide enough for four players who are solid to each other.
constexpr float kSceneRadius = 170.f, kSceneSpotRange = 200.f;
constexpr uint32_t kSceneSampleMs = 3000;  // a short lag must not count as "cannot come"
constexpr uint32_t kSceneArriveMs = 500;  // a scene asked for this soon after play began opens the level: Lara may have no ground to wait on
constexpr uint32_t kSceneChainMs = 2000, kSceneJoinMs = 3000, kSceneRepeatMs = 1000, kSceneSilentMs = 5000;
constexpr uint32_t kSceneLockMs = 2000;  // the game's menus also lock walking, for a moment before and after the pause
constexpr uint32_t kSceneBeginMs = 15000, kSceneSettleMs = 1000;
constexpr float kWallWidth = 1000.f, kWallHeight = 500.f;
constexpr float kWallStep = 100.f;  // farther past the wall than one frame's walk: a teleport, or she came round
constexpr uint32_t kForcedBeginMs = 10000;
constexpr uint32_t kSceneNoShowMs = 14000;  // more than kSceneJoinMs and kForcedBeginMs together
constexpr uint32_t kOwnWayMs = 1000;  // her own trigger may be a step farther on than the friend's
constexpr size_t kHeldMax = 4, kPlayedMax = 64, kSceneSendMax = 12, kRowMax = 4;
constexpr uint32_t kRowOwnMs = 500;  // the own script, which played the scene before, may be about to ask for the next
constexpr uint32_t kRowGapMs = 600;  // from the end of a scene until the friend tells of the next

struct SceneKey {
    uint32_t unit, cine;
    bool operator==(const SceneKey& o) const { return unit == o.unit && cine == o.cine; }
};
// What a friend told of each scene: of the one shown here and of those they have gone on to since.
template<class T> class PerScene {
public:
    T* Find(SceneKey key) {
        for (Told& t : told_) if (t.used && t.key == key) return &t.what;
        return nullptr;
    }
    const T* Find(SceneKey key) const { return const_cast<PerScene*>(this)->Find(key); }
    // Empty when it is new; the scene told of the longest ago makes room.
    T& Of(SceneKey key) {
        if (T* found = Find(key)) return *found;
        Told& t = told_[next_];
        next_ = (next_ + 1) % kKept;
        new (static_cast<void*>(&t.what)) T();  // too large for a temporary on the stack
        t.key = key;
        t.used = true;
        return t.what;
    }
    void Drop(SceneKey key) { for (Told& t : told_) if (t.key == key) t.used = false; }
    void Clear() { for (Told& t : told_) t.used = false; next_ = 0; }
    template<class Visit> void Each(Visit visit) { for (Told& t : told_) if (t.used) visit(t.what); }

private:
    static constexpr size_t kKept = kRowMax + 1;
    struct Told { SceneKey key; bool used; T what; } told_[kKept]{};
    size_t next_ = 0;
};
enum class Where : uint8_t { away, dead, elsewhere, here };  // away: in a menu, loading or not heard of; elsewhere: in a level unit not loaded here
struct SceneFriend {
    uint64_t id;       // 0: empty slot
    bool present;      // connected, alive, in this area, heard of within kSceneSampleMs
    float position[3]; // in this game's coordinates unless elsewhere
    bool busy;         // climbs, struggles or is in a scene: no place to be put beside
    Where where;
    bool lost;  // no word for a while: still waited for, but no longer followed
};
// What a scene takes from the player, known once its list of actors has been read.
enum class Cast : uint8_t { unread, taken, open };  // open: neither Lara nor the camera, so she can walk meanwhile
struct SceneInput {
    uint32_t now;
    bool playing, dead;  // the local player
    bool paused;
    bool running;        // a scene is on screen
    bool busy;           // struggle or hosted sequence
    bool locked;         // the level's script keeps the player from walking
    bool hosted;         // locked by a sequence alone, which she may have begun herself, not by the walking controls
    Cast cast;           // of the scene this player acts in or follows; with neither, of the one on screen
    float position[3];
    SceneFriend friends[kMaxPeers];
    uint32_t story;   // changes with the checkpoint and the level's pieces
    uint32_t chance;  // any number, another one each time
};
// Fills in the connected friends; now and playing are already there. local: the player's own state.
void SeeFriends(const Peers& peers, const Snapshot& local, const UnitOrigins& origins, SceneInput& in);
// What a held scene waits for with one friend.
enum class Wait : uint8_t { none, away, dead, elsewhere, distant, behind, soon };  // soon: in a scene, or their script is being asked
enum class Own : uint8_t { fired, refused, passed };  // what came of asking the own script
struct SceneOrders {
    SceneKey release[kHeldMax];  // held calls to let through now
    size_t releaseCount;
    bool direct;                 // start `scene` without a script asking for it
    bool move;                   // put the local player at `to`
    bool die;                    // the acting player died: so does the watcher
    SceneKey scene;
    float to[3];
    bool own;                    // ask the own script for ownKey, as ownFrom's game was asked, and answer with OwnAnswer
    SceneKey ownKey;
    uint64_t ownFrom;
    EventMessage send[kSceneSendMax];
    size_t sendCount;
};

// The level around the acting player may not be there in this game once a scene is over, or its start is given up. Lara, whom
// the scene took there, is then put to the acting player if she falls or was left far away.
constexpr uint32_t kNetSettleMs = 500, kNetFarMs = 2000, kNetFallMs = 1000, kNetAgainMs = 2000, kNetMs = 10000;
constexpr float kNetNear = 600.f, kNetCalm = 5.f;
constexpr float kNetFall = 300.f;  // within kNetSettleMs; swimming down is no fall
constexpr int kNetTries = 3;
struct NetInput {
    uint32_t now;
    bool lives;   // in play and alive
    bool scene;   // one runs, or a friend's is about to
    bool taken;   // it moves her, or she was put to it
    bool stands, climbs;
    float position[3];
    const SceneFriend* actor;  // of the scene, or of the last one; nullptr: gone
};
class SceneNet {
public:
    bool Step(const NetInput& in);  // true: put her to in.actor now

private:
    bool armed_ = false, open_ = false, sawActor_ = false, calm_ = false, falls_ = false;
    int tries_ = 0;
    uint32_t openedAt_ = 0, stoodAt_ = 0, movedAt_ = 0, sampleAt_ = 0;
    float z_ = 0, actorZ_ = 0;
};

// Blocks the way through a held scene's spot, across the direction the player came from. Whoever walks round it is
// left alone on the far side.
class SceneWall {
public:
    // Each frame. True: put the player at `to`, where they last stood on the near side.
    bool Step(SceneKey key, const float spot[3], const float heading[2], const float position[3], float to[2]);
    void Reset() { on_ = false; }

private:
    SceneKey key_{};
    bool on_ = false, near_ = false;
    float last_[2]{};
};

struct ForcedInput {
    uint32_t now;
    bool playing, dead;
    bool wanted;   // still watching the friend who started it
    bool listed;   // the game has read which actors it needs
    bool ready;    // actors and level pieces are there; once a scene plays, it can no longer wait for them
    bool begun;    // its first frame is done; "running" alone is also true while it waits for actors
    bool running;
};
// A scene the mod starts because no script of this game asked for it: waits for its actors, runs, is let go.
class ForcedStart {
public:
    enum class Do { nothing, load, play, checkActors, finish, stop };  // finish: only let go of it; stop: end it as well
    void Begin(SceneKey key, uint32_t now) { *this = ForcedStart(); active_ = true; key_ = key; since_ = now; }
    // A script asks for a scene. True: a start still waiting has to be stopped first.
    bool HandToScript(SceneKey key);
    Do Update(const ForcedInput& input);
    void Drop() { active_ = false; }
    bool active() const { return active_; }
    bool pending() const { return active_ && !begun_; }
    bool owned() const { return owned_; }  // the own script has asked for it since

private:
    SceneKey key_{};
    bool active_ = false, begun_ = false, loaded_ = false, played_ = false, owned_ = false;
    uint32_t since_ = 0;
};

// Whether a player at `now` dropped from `stood`, rather than being taken elsewhere by a scene.
bool NearHome(const float stood[3], const float now[3]);

// An actor's hidden draw groups while it looks as in the acting player's game. What the own script
// changes meanwhile survives, unless it sets just what is lent.
class LookLoan {
public:
    // now: the mask as it stands. Returns the one to set.
    uint64_t Lend(uint64_t now, uint64_t theirs) {
        own_ = Own(now);
        changed_ = own_ ^ theirs;
        return theirs;
    }
    uint64_t Own(uint64_t now) const { return (now & ~changed_) | (own_ & changed_); }
    bool lent() const { return changed_ != 0; }

private:
    uint64_t own_ = 0, changed_ = 0;
};

// Dirt and blood per bone, two values each, lent for a scene. What is written meanwhile belongs to the scene.
class SkinLoan {
public:
    // now: the bone constants of the drawable, changed in place; the third and fourth value of a bone stay.
    void Lend(float (*now)[4], int bones, const uint8_t (*theirs)[2]);
    void Return(float (*now)[4], int bones);
    void Drop() { bones_ = 0; }
    bool active() const { return bones_ != 0; }

private:
    int bones_ = 0;
    float own_[kSkinBones][2]{};
};

// The engine's record of one kind of picture values at one priority; the values follow it.
struct PictureSlot {
    uint32_t table;
    uint8_t on, unused[3];
    float start, target;
    int32_t ease;
    float t, duration, rate;  // t goes from 0 to 1, by rate each second
    uint32_t block, source;   // block: 0 when no script put it on
    void Fade(float from, float to, uint32_t ms, int32_t how) {
        start = from; target = to; ease = how;
        duration = float(ms) / 1000.f;
        t = ms ? 0.f : 1.f;
        rate = ms ? 1.f / duration : 0.f;
    }
    bool Fading() const { return t < 1 && rate > 0; }
    // The engine leaves `on` set until it next draws.
    bool Shows() const { return on && (target > 0 || (Fading() && start > 0)); }
    uint32_t FadeMs() const { return Fading() ? uint32_t((1 - t) / rate * 1000.f) : 0; }
};
static_assert(sizeof(PictureSlot) == 0x28, "the engine's layout");
constexpr size_t kPictureBytes = 0x8e0;  // the largest kind

// One such record while it shows what the acting player's does. Every call gets the engine's record, `bytes` long.
class PictureLoan {
public:
    // Keeps the own one, unless it is kept already. The caller then writes the lent one and calls Lent.
    void Take(const void* slot, size_t bytes);
    void Lent(const void* slot);
    // Somebody else has written to it since: what stands there is the own one now.
    bool Overwritten(const void* slot) const;
    // Changes the own and the lent one over, so that a script's node meets its own; the same call undoes it.
    void Swap(void* slot);
    void Return(void* slot);
    void Drop() { bytes_ = 0; }
    void Pass(float seconds);  // the own fade goes on
    PictureSlot* own() { return reinterpret_cast<PictureSlot*>(own_); }
    bool active() const { return bytes_ != 0; }

private:
    size_t bytes_ = 0;
    PictureSlot lent_{};
    alignas(16) uint8_t own_[kPictureBytes]{};
};
// Whether two entries, or lists, want the same, whatever their fades have come to.
bool SamePicture(const PictureEntry& a, const PictureEntry& b);
bool SamePicture(const PictureEvent& a, const PictureEvent& b);
// The scripts that follow a scene shot by shot run in every game, a little earlier or later than in the other one.
constexpr uint32_t kPictureSettleMs = 700, kPictureFreshMs = 2500;

// A block that covers the whole picture, put on by the level's script while the mod showed a scene. The step of the story
// that takes it off again never comes for a player who only watched. One of these per priority.
constexpr uint32_t kBlackLateMs = 1000, kBlackWaitMs = 3000;
class BlackLeft {
public:
    enum class Shows { nothing, mods, others };  // others: a scene the own script asked for
    // covers: the own block that covers the picture now, 0 for none. True: take it off.
    bool Step(uint32_t now, Shows scene, uint32_t starts, uint32_t covers, bool loading);
    void Forget() { *this = BlackLeft(); }
    uint32_t left() const { return left_; }

private:
    bool known_ = false, listens_ = false;
    uint32_t starts_ = 0, seen_ = 0, left_ = 0, endedAt_ = 0;
};

bool SamePlays(const NodesEvent& a, const NodesEvent& b);  // but for their ages
inline bool SameList(const PictureEvent& a, const PictureEvent& b) { return SamePicture(a, b); }
inline bool SameList(const NodesEvent& a, const NodesEvent& b) { return SamePlays(a, b); }
bool SameList(const LooksEvent& a, const LooksEvent& b);
bool SameList(const SwapsEvent& a, const SwapsEvent& b);
bool SameList(const ThingsEvent& a, const ThingsEvent& b);
bool SameList(const PlacesEvent& a, const PlacesEvent& b);
bool SameList(const PartsEvent& a, const PartsEvent& b);
bool SameList(const PiecesEvent& a, const PiecesEvent& b);
bool SameList(const LinksEvent& a, const LinksEvent& b);
bool SameList(const RopesEvent& a, const RopesEvent& b);  // what swings on a rope moves its end

bool SameList(const CrowdEvent& a, const CrowdEvent& b);  // a few steps do not count
// Whom the other list lacks: each of theirs is the nearest one of its kind here.
void SurplusIn(const CrowdOne* own, size_t count, const CrowdEvent& theirs, bool* surplus);

// Finds each of the ropes among the others. at: index there, kNoRope for none.
constexpr uint8_t kNoRope = 0xff;
void MatchRopes(const RopeEntry* ropes, size_t count, const RopeEntry* others, size_t otherCount, uint8_t* at);

// A switch of the level that stands as in the acting player's game while their scene shows.
class SwitchLoan {
public:
    SwitchLoan(bool own = false) : own_(own), lent_(own) {}
    // now: how it stands. What it is to be set to. A change nobody asked for came from the own script, and is what goes back.
    bool Lend(bool now, bool theirs) { Heed(now); return lent_ = theirs; }
    bool Return(bool now) { Heed(now); return own_; }
    bool own() const { return own_; }
private:
    void Heed(bool now) { if (now != lent_) own_ = lent_ = now; }
    bool own_, lent_;
};

// What the acting player's game told of a scene, held back until the own copy of the scene has come to the same frame.
// kMax: a friend whose game loads or stops for a tutorial is seconds behind.
template<class List, size_t kMax = 128> class SceneQueue {
public:
    void Add(const List& list, uint32_t now) {
        Lane* lane = &lanes_.Of({list.unit, list.cine});
        lane->heard = true;
        lane->heardAt = now;
        lane->heardNext = int(list.frame) + 1;
        if (lane->count && list.frame < lane->waiting[lane->count - 1].frame) lane->count = 0;  // the scene began again
        const List* last = lane->count ? &lane->waiting[lane->count - 1] : lane->shows ? &lane->shown : nullptr;
        if (last && SameList(*last, list)) return;
        if (lane->count == kMax) memmove(lane->waiting, lane->waiting + 1, --lane->count * sizeof *lane->waiting);
        lane->waiting[lane->count++] = list;
    }
    // The one that counts at this frame, nullptr before the first.
    const List* At(SceneKey key, int frame, uint32_t now) {
        Lane* lane = lanes_.Find(key);
        if (!lane) return nullptr;
        size_t due = 0;
        while (due < lane->count && int(lane->waiting[due].frame) <= frame) ++due;
        if (due) {
            lane->shown = lane->waiting[due - 1];
            lane->shows = true;
            lane->since = now;
            lane->count -= due;
            memmove(lane->waiting, lane->waiting + due, lane->count * sizeof *lane->waiting);
        }
        return lane->shows ? &lane->shown : nullptr;
    }
    // The same, but before the first the first one: for what the scene must not begin without.
    const List* Soonest(SceneKey key, int frame, uint32_t now) {
        const List* due = At(key, frame, now);
        const Lane* lane = due ? nullptr : lanes_.Find(key);
        return lane && lane->count ? &lane->waiting[0] : due;
    }
    // The friend still tells of this scene.
    bool fresh(SceneKey key, uint32_t now) const { const Lane* lane = lanes_.Find(key); return lane && lane->heard && now - lane->heardAt < kPictureFreshMs; }
    uint32_t since(SceneKey key) const { const Lane* lane = lanes_.Find(key); return lane ? lane->since : 0; }  // when At last changed
    // How far their copy had come at the last word, -1 before the first. While their world stands still the own one gets ahead.
    int heardFrame(SceneKey key) const { const Lane* lane = lanes_.Find(key); return lane ? lane->heardNext - 1 : -1; }
    void Forget() { lanes_.Each([](Lane& lane) { lane.heard = false; }); }  // no more to come from this friend
    void Clear(SceneKey key) { lanes_.Drop(key); }
    void Clear() { lanes_.Clear(); }

private:
    struct Lane {
        List waiting[kMax]{}, shown{};
        size_t count = 0;
        bool shows = false, heard = false;
        uint32_t heardAt = 0, since = 0;
        int heardNext = 0;  // the frame after the last one heard of
    };
    PerScene<Lane> lanes_;
};
// Which things of the level appeared or went in the own game while the scene plays. The acting player's list may not say so yet.
class OwnChanges {
public:
    void Begin() { began_ = false; }
    void See(const uint32_t (&seen)[kThingWords], int frame);
    // Their list counts for this thing.
    bool Known(uint32_t bit, int frame, int heardFrame) const { return !at_[bit] || (frame >= at_[bit] + kFrames && heardFrame >= at_[bit] + kFrames); }
private:
    static constexpr int kFrames = 6;  // the lists of both games are read ten times a second
    bool began_ = false;
    uint32_t seen_[kThingWords]{};
    int at_[kThingWords * 32]{};  // the frame, 0 for never
};
using PictureQueue = SceneQueue<PictureEvent>;

// Which plays of the acting player's script nodes are shown here by the mod. The own scripts follow the scene as well, so a
// play is lent only when the own copy of the node stays idle.
constexpr uint32_t kPlaySettleMs = 300;
class PlayLoans {
public:
    // Once a frame with what counts now. own(play): the own node did it too. begin(place, play): false when it can't be shown
    // here. end(place, play). first: the scene has only just begun to be followed, so own scripts have had their time.
    template<class Own, class Begin, class End> void Update(const NodesEvent& theirs, bool first, uint32_t now, Own own, Begin begin, End end) {
        for (int k = 0; k < int(kPlayMax); ++k) {
            Loan& l = loans_[k];
            if (l.state == State::free) continue;
            bool listed = false;
            for (uint32_t i = 0; i < theirs.count; ++i) listed |= Same(l.play, theirs.plays[i]);
            if (listed) continue;
            if (l.state == State::shown) end(k, l.play);
            l.state = State::free;
        }
        for (uint32_t i = 0; i < theirs.count; ++i) {
            const int k = PlaceOf(theirs.plays[i], now);
            Loan& l = loans_[k];
            if (l.state != State::waiting && l.state != State::shown) continue;
            if (own(theirs.plays[i])) {
                if (l.state == State::shown) end(k, l.play);
                l.state = State::settled;
            } else if (l.state == State::waiting && (first || now - l.since >= kPlaySettleMs))
                l.state = begin(k, theirs.plays[i]) ? State::shown : State::settled;
        }
    }
    template<class End> void EndAll(End end) {
        for (int k = 0; k < int(kPlayMax); ++k) if (loans_[k].state == State::shown) end(k, loans_[k].play);
        *this = {};
    }
    template<class Visit> void Each(Visit visit) const { for (int k = 0; k < int(kPlayMax); ++k) if (shown(k)) visit(k, loans_[k].play); }
    bool shown(int k) const { return loans_[k].state == State::shown; }

private:
    enum class State : uint8_t { free, waiting, shown, settled };  // settled: done here by the own node, or not possible
    struct Loan { NodePlay play; State state; uint32_t since; } loans_[kPlayMax]{};
    static bool Same(const NodePlay& a, const NodePlay& b) { return !memcmp(&a.node, &b.node, sizeof a.node) && a.nth == b.nth; }
    // Never without one: a list has no more plays than there are places, and those of earlier lists are free by now.
    int PlaceOf(const NodePlay& play, uint32_t now) {
        int free = 0;
        for (int k = 0; k < int(kPlayMax); ++k) {
            if (loans_[k].state == State::free) free = k;
            else if (Same(loans_[k].play, play)) return k;
        }
        loans_[free] = {play, State::waiting, now};
        return free;
    }
};

struct Outfit {
    int number = -1, state = 0;  // state: how worn it is
    bool scene = false;          // the version for scenes
    bool operator==(const Outfit& o) const { return number == o.number && state == o.state && scene == o.scene; }
};
// The state and version of the own outfit while it is worn as in the acting player's game.
class OutfitLoan {
public:
    void Begin(const Outfit& own) { *this = OutfitLoan(); active_ = true; own_ = asked_ = own; }
    // now: what is worn. What differs from the last order is the own script's change; it may set the version alone and keep
    // a lent state. A change to exactly what is lent cannot be told apart.
    void See(const Outfit& now);
    void Asked(const Outfit& outfit);  // the game has put it on
    const Outfit& own() const { return own_; }
    bool active() const { return active_; }
    // The save as it was at the start. save: the engine's list of blocks.
    void Remember(const uint8_t* save, size_t size);
    // Puts the own state into a save made since; an older one is right as it is. True if that changed it.
    bool Correct(uint8_t* save, size_t size);

private:
    static constexpr size_t kPlayers = 8;
    struct Saved { uint32_t time; struct { int32_t number, state; } worn[kPlayers]; };
    bool active_ = false;
    Outfit own_, asked_;
    uint32_t lentStates_ = 0;  // a bit per state that a save may have met
    Saved saved_{};
};

constexpr uint32_t kHeedMs = 500;
// The friend's level pieces during a scene this game would not play by itself, and the own ones back afterwards.
class LayerLoan {
public:
    enum class Do { on, hide, off };  // hide keeps the piece in memory
    // count: layers of the unit in this game. loaded: own pieces in memory, shown or not.
    void Begin(uint32_t unit, int count, const LayerSet& own, const LayerSet& loaded, const LayerSet& theirs);
    // True when the pieces to show have changed.
    bool Follow(const LayerSet& theirs) {
        if (returning_ || !memcmp(&goal_, &theirs, sizeof theirs)) return false;
        goal_ = theirs;
        return true;
    }
    void Return() { returning_ = true; goal_ = own_; heeded_ = {}; }
    void Drop() { *this = LayerLoan(); }
    // Calls visit(layer, Do) once for each change still to be ordered; without `off` only for pieces to add, so that a
    // floor never goes before the other one is there.
    // most: how many it may order now; the others stay due. Returns how many it ordered.
    template<class Visit> int Orders(Visit visit, bool off = true, int most = kLayerMax) {
        int ordered = 0;
        for (int k = -1; active_ && k < count_ && ordered < most; ++k) {
            if (goal_.Has(k) == asked_.Has(k) || heeded_.Has(k)) continue;
            const bool on = goal_.Has(k);
            if (!on && !off) continue;
            asked_.Set(k, on);
            touched_.Set(k, true);
            visit(k, on ? Do::on : loaded_.Has(k) ? Do::hide : Do::off);
            ++ordered;
        }
        return ordered;
    }
    bool Ordered() const;  // nothing is due
    // The own story switched a piece: it is the own state from now on, and while the scene shows the friend's comes back.
    // That waits, because the same script may run in the friend's game a moment later.
    void Heed(int layer, bool on, uint32_t now);
    void GoOn(uint32_t now) { if (now - heededAt_ > kHeedMs) heeded_ = {}; }  // every frame, before Orders
    // Orders again what the level does not show as asked.
    void Repeat(const LayerSet& shown);
    // Every piece to add is there.
    bool Arrived(const LayerSet& shown, const LayerSet& ready) const;
    // Every change has happened. ready: pieces that finished loading.
    bool Settled(const LayerSet& shown, const LayerSet& ready) const;
    // The level still shows what was ordered: it was not loaded anew from a save.
    bool InPlace(const LayerSet& shown) const;
    // The save as it was at the start. save: the engine's list of blocks.
    void Remember(const uint8_t* save, size_t size);
    // Puts the own pieces into a save made since; an older one is right as it is. True if that changed it.
    bool Correct(uint8_t* save, size_t size);
    bool Added(int layer) const { return touched_.Has(layer) && !own_.Has(layer); }
    bool active() const { return active_; }
    bool returning() const { return returning_; }
    uint32_t unit() const { return unit_; }

private:
    bool active_ = false, returning_ = false;
    uint32_t unit_ = 0;
    int count_ = 0;
    LayerSet own_{}, loaded_{}, goal_{}, asked_{}, touched_{}, heeded_{};
    uint32_t heededAt_ = 0;
    LayerSet saved_[3]{};  // shown, ready, loaded
};

class SceneGate {
public:
    explicit SceneGate(uint64_t self = 0) : self_(self) {}
    void SetSelf(uint64_t self) { self_ = self; }
    // A script asks for a scene. True: hold the call until an order releases it. input: the current frame.
    bool Ask(SceneKey key, bool loading, const SceneInput& input);
    // scene events of a linked friend
    void Receive(uint64_t from, const SceneEvent& event, uint32_t now);
    void PeerReloaded(uint64_t peer);
    void OwnAnswer(SceneKey key, Own answer);
    void Passed(SceneKey key) { if (!Holds(key)) MarkPlayed(self_, key); }  // by the save's word
    Wait WaitsFor(const SceneFriend& who, SceneKey key, uint32_t now) const;
    bool Behind() const { return try_.on && try_.step == Step::refused; }  // a friend waits, and her own story has not come to it
    void Update(const SceneInput& input, SceneOrders& out);
    // The local player died or left the level: the scripts that asked are gone.
    void Reset();

    bool ownWaits() const { return try_.on && try_.step == Step::waits; }  // a friend waits, and her own script is not asked yet
    bool holding() const { return heldCount_ != 0; }
    const float* spot() const { return held_[0].spot; }
    SceneKey key() const { return held_[0].key; }  // of the call held longest
    bool acting() const { return acting_; }
    bool engaged() const { return acting_ || actor_; }
    SceneKey scene() const { return scene_; }  // while engaged
    uint64_t follows() const { return actor_; }  // the friend whose scene is or will be shown here, 0 for none
    bool started() const { return started_; }    // it was told to play here
    bool due() const { return playDue_; }        // it plays there, and will be told to here
    // The friend's scene is over here, and the friend may be going on to another.
    bool mayGoOn(uint32_t now) const { return actor_ && started_ && shown_ && !overDue_ && !elsewhere_ && !last_.running && now - runningAt_ < kRowGapMs; }
    uint64_t watching() const { return loose_ ? 0 : actor_; }  // the same while that takes the controls
    // What this friend tells of a scene is of use, now or once she is free.
    bool Hears(uint64_t peer) const { return peer && peer == (actor_ ? actor_ : missedCount_ ? missed_[0].peer : 0); }
    bool Hears() const { return actor_ || missedCount_; }
    bool loose() const { return loose_; }  // the scene leaves the player free to walk
    // A friend's held request the local player should walk to.
    bool Invited(uint64_t* from) const;

private:
    struct Held { SceneKey key; float spot[3]; uint32_t sentAt; bool sent, stood; uint32_t freeAt; };  // stood: at the place when last free to walk, at freeAt
    struct Request { uint64_t peer; SceneKey key; bool active; uint32_t at; float spot[3]; bool behind; uint32_t behindAt; };
    enum class Step : uint8_t { waits, fired, refused };
    struct Try { SceneKey key; uint64_t from; bool on; Step step; uint32_t since, toldAt, story; };
    struct Heard { uint64_t peer; uint32_t at; };  // told of a scene that plays there
    struct Played { uint64_t peer; SceneKey key; };
    // plays: begun there. gather: the friend has walked since the scene before.
    struct Next { SceneKey key; float to[3]; bool plays, gather, locked; };
    struct Missed { uint64_t peer; Next scene; bool over; };
    bool Expected(const SceneFriend& who, SceneKey key) const { return who.id && !HasPlayed(who.id, key); }
    bool Holds(SceneKey key) const;
    const SceneFriend* FriendOf(uint64_t peer) const;
    bool Linked(uint64_t peer) const { const SceneFriend* f = FriendOf(peer); return f && !f->lost; }
    void TryOwn(const SceneInput& input, SceneOrders& out);
    bool Start(const SceneInput& input, SceneOrders& out, size_t i);
    void Unplay(uint64_t peer, SceneKey key);
    bool HasPlayed(uint64_t peer, SceneKey key) const;
    void MarkPlayed(uint64_t peer, SceneKey key);
    bool CanJoin(uint64_t actor, SceneKey key) const;
    void NoteCast(const SceneInput& input);
    bool Loose(const SceneInput& input) const;
    bool Open() const { return cast_ == Cast::open; }  // also while a script keeps the acting player from walking
    void Turn(SceneKey key) { scene_ = key; cast_ = Cast::unread; }
    void GoOn(SceneKey key, uint32_t now) { Turn(key); followedAt_ = now; started_ = true; reads_ = playDue_ = moveDue_ = shown_ = false; }  // following
    bool InScene(uint64_t peer, uint32_t now) const;
    void HearScene(uint64_t peer, bool plays, uint32_t now);
    void Follow(uint64_t from, const Next& scene, uint32_t now);
    void Miss(uint64_t peer, const Next& scene);
    static Next StartOf(const SceneEvent& e);
    Missed* MissedOf(uint64_t peer, SceneKey key);
    bool Free() const { return !engaged() && last_.playing && !last_.dead && !last_.busy; }
    void ShowMissed(uint64_t peer, uint32_t now);
    void Forget(uint64_t peer);
    void Forget(uint64_t peer, SceneKey key);
    size_t InRow(SceneKey key) const;
    Next TakeOut(size_t i);
    void ShowNext(uint32_t now);
    Request* RequestOf(uint64_t peer, SceneKey key, bool create);
    void Release(size_t i, SceneOrders& out);
    void Began(SceneKey key, bool gathered, uint32_t now);
    void Queue(SceneOrders& out, ScenePhase phase, SceneKey key, const float position[3], uint64_t actor = 0);
    void StopWatching();

    uint64_t self_;
    SceneInput last_{};  // of the latest Update
    Held held_[kHeldMax]{};
    size_t heldCount_ = 0;
    Request requests_[kMaxPeers * kHeldMax]{};
    Heard heard_[kMaxPeers]{};
    Played played_[kPlayedMax]{};
    size_t playedNext_ = 0;
    Try try_{};
    bool drawn_ = false;  // to act in drawnKey_
    SceneKey drawnKey_{};
    // Acting: from the start message until the sequence is over.
    bool acting_ = false, ran_ = false, startDue_ = false;
    bool away_ = false, arrived_ = false;  // play has stopped, and begun again, as Update saw it
    uint32_t arrivedAt_ = 0;
    bool arriving_ = false;  // the scene was asked for before play began here
    SceneKey scene_{};
    Cast cast_ = Cast::unread;
    bool loose_ = false, sentLocked_ = false;
    uint32_t beganAt_ = 0, activeAt_ = 0, sentAt_ = 0;
    uint32_t runningAt_ = 0, takenAt_ = 0;  // a scene was last on screen; one that took the player
    bool everRan_ = false, everTaken_ = false, cancelled_ = false, announce_ = false;
    SceneKey cancelKey_{}, announceKey_{};
    // Watching.
    uint64_t actor_ = 0;
    uint32_t heardAt_ = 0, followedAt_ = 0;
    float to_[3]{};
    bool moveDue_ = false, playDue_ = false, dieDue_ = false, overDue_ = false, started_ = false;
    bool reads_ = false;      // it is played only once it has been read and she stands beside the friend
    bool shown_ = false;      // the own copy of scene_ has run
    bool ownScript_ = false;  // that has asked for scene_
    bool elsewhere_ = false;  // the friend is in a scene that is not shown here
    bool gone_ = false, theirsLocked_ = false;
    bool asksOwn_ = false, ownDue_ = false;  // of scene_, before it is shown: ownDue_ until the own script has answered
    Next row_[kRowMax]{};  // scenes the friend has gone on to; scene_ is still shown here
    size_t rowCount_ = 0;
    Missed missed_[kMaxPeers * (kRowMax + 1)]{};  // scenes that began while she could not follow, in this order; she is owed them
    size_t missedCount_ = 0;
};

}  // namespace coop
