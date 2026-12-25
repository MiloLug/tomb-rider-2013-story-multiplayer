#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "core/world.h"

// Decides when a requested scene starts: held while a friend who can come is too far, then started together with one
// acting player while the others watch. No Windows calls and no engine access.
namespace coop {

// Friends must be this close to each other: wide enough for four players who are solid to each other.
constexpr float kSceneRadius = 170.f, kSceneSpotRange = 200.f;
constexpr uint32_t kSceneSampleMs = 3000;  // a short lag must not count as "cannot come"
constexpr uint32_t kSceneChainMs = 2000, kSceneJoinMs = 3000, kSceneRepeatMs = 1000, kSceneSilentMs = 5000;
constexpr uint32_t kSceneBeginMs = 15000, kSceneSettleMs = 1000;
constexpr float kWallWidth = 1000.f, kWallHeight = 500.f;
constexpr float kWallStep = 100.f;  // farther past the wall than one frame's walk: a teleport, or she came round
constexpr uint32_t kForcedBeginMs = 10000;
constexpr uint32_t kSceneNoShowMs = 14000;  // more than the gathering and kForcedBeginMs together
constexpr size_t kHeldMax = 4, kPlayedMax = 64, kSceneSendMax = 8;

struct SceneKey {
    uint32_t unit, cine;
    bool operator==(const SceneKey& o) const { return unit == o.unit && cine == o.cine; }
};
struct SceneFriend {
    uint64_t id;       // 0: empty slot
    bool present;      // connected, alive, in this area, heard of within kSceneSampleMs
    float position[3];
};
// What a scene takes from the player, known once its list of actors has been read.
enum class Cast : uint8_t { unread, taken, open };  // open: neither Lara nor the camera, so she can walk meanwhile
struct SceneInput {
    uint32_t now;
    bool playing, dead;  // the local player
    bool running;        // a scene is on screen
    bool busy;           // struggle or hosted sequence
    bool locked;         // the level's script keeps the player from walking
    Cast cast;           // of the scene this player acts in or follows; with neither, of the one on screen
    float position[3];
    SceneFriend friends[kMaxPeers];
};
// Fills in the connected friends; now and playing are already there. local: the player's own state.
void SeeFriends(const Peers& peers, const Snapshot& local, SceneInput& in);
struct SceneOrders {
    SceneKey release[kHeldMax];  // held calls to let through now
    size_t releaseCount;
    bool direct;                 // start `scene` without a script asking for it
    bool move;                   // put the local player at `to`
    bool die;                    // the acting player died: so does the watcher
    SceneKey scene;
    float to[3];
    EventMessage send[kSceneSendMax];
    size_t sendCount;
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

// Dirt and blood per bone, two values each, lent for a scene. A value the game writes meanwhile becomes the own one.
class SkinLoan {
public:
    // now: the bone constants of the drawable, changed in place; the third and fourth value of a bone stay.
    void Lend(float (*now)[4], int bones, const uint8_t (*theirs)[2]);
    void Return(float (*now)[4], int bones);
    bool active() const { return bones_ != 0; }

private:
    int bones_ = 0;
    float own_[kSkinBones][2]{}, lent_[kSkinBones][2]{};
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
    void Return() { returning_ = true; goal_ = own_; }
    void Drop() { *this = LayerLoan(); }
    // Calls visit(layer, Do) once for each change still to be ordered; without `off` only for pieces to add, so that a
    // floor never goes before the other one is there.
    // most: how many it may order now; the others stay due. Returns how many it ordered.
    template<class Visit> int Orders(Visit visit, bool off = true, int most = kLayerMax) {
        int ordered = 0;
        for (int k = -1; active_ && k < count_ && ordered < most; ++k) {
            if (goal_.Has(k) == asked_.Has(k)) continue;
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
    LayerSet own_{}, loaded_{}, goal_{}, asked_{}, touched_{};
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
    void Update(const SceneInput& input, SceneOrders& out);
    // The local player died or left the level: the scripts that asked are gone.
    void Reset();

    bool holding() const { return heldCount_ != 0; }
    const float* spot() const { return held_[0].spot; }
    SceneKey key() const { return held_[0].key; }  // of the call held longest
    bool acting() const { return acting_; }
    bool engaged() const { return acting_ || actor_; }
    SceneKey scene() const { return scene_; }  // while engaged
    uint64_t follows() const { return actor_; }  // the friend whose scene is or will be shown here, 0 for none
    bool started() const { return started_; }    // it was told to play here
    // The friend has gone on to scene() without a break. Nobody starts it here, but what it takes from the player is still to be read.
    bool turned() const { return turned_ && cast_ == Cast::unread; }
    uint64_t watching() const { return loose_ ? 0 : actor_; }  // the same while that takes the controls
    bool loose() const { return loose_; }  // the scene leaves the player free to walk
    // A friend's held request the local player should walk to.
    bool Invited(uint64_t* from) const;

private:
    struct Held { SceneKey key; float spot[3]; uint64_t actor; uint32_t sentAt; bool sent; };
    struct Request { uint64_t peer; SceneKey key; bool active; uint32_t at; };
    struct Heard { uint64_t peer; uint32_t at; };  // told of a scene that plays there
    struct Played { uint64_t peer; SceneKey key; };
    bool CanCome(const SceneFriend& who, SceneKey key) const;
    bool HasPlayed(uint64_t peer, SceneKey key) const;
    void MarkPlayed(uint64_t peer, SceneKey key);
    bool CanJoin(uint64_t actor, SceneKey key) const;
    void NoteCast(const SceneInput& input);
    bool Loose(const SceneInput& input) const;
    bool Open() const { return cast_ == Cast::open; }  // also while a script keeps the acting player from walking
    void Turn(SceneKey key) { scene_ = key; cast_ = Cast::unread; }
    void GoOn(SceneKey key, uint32_t now) { Turn(key); followedAt_ = now; shown_ = false; }  // following
    bool InScene(uint64_t peer, uint32_t now) const;
    void HearScene(uint64_t peer, bool plays, uint32_t now);
    void Follow(uint64_t from, const SceneEvent& event, uint32_t now);
    Request* RequestOf(uint64_t peer, bool create);
    void Release(size_t i, SceneOrders& out);
    void Began(SceneKey key, uint32_t now);
    void Queue(SceneOrders& out, ScenePhase phase, SceneKey key, const float position[3]);
    void StopWatching();
    void TakeOver(uint64_t actor);

    uint64_t self_;
    SceneInput last_{};  // of the latest Update
    Held held_[kHeldMax]{};
    size_t heldCount_ = 0;
    Request requests_[kMaxPeers]{};
    Heard heard_[kMaxPeers]{};
    Played played_[kPlayedMax]{};
    size_t playedNext_ = 0;
    // Acting: from the start message until the sequence is over.
    bool gathering_ = false, acting_ = false, ran_ = false;
    SceneKey scene_{};
    Cast cast_ = Cast::unread;
    bool loose_ = false, sentLocked_ = false;
    uint32_t gatheredAt_ = 0, beganAt_ = 0, activeAt_ = 0, sentAt_ = 0;
    uint32_t runningAt_ = 0, takenAt_ = 0;  // a scene was last on screen; one that took the player
    bool everRan_ = false, everTaken_ = false, cancelled_ = false, announce_ = false;
    SceneKey cancelKey_{}, announceKey_{};
    // Watching.
    uint64_t actor_ = 0;
    uint32_t heardAt_ = 0, followedAt_ = 0;
    float to_[3]{};
    bool moveDue_ = false, playDue_ = false, dieDue_ = false, overDue_ = false, started_ = false;
    uint64_t missedFrom_ = 0;  // a start that came while another friend's scene was still on here
    SceneKey missedKey_{};
    bool turned_ = false, shown_ = false, theirsLocked_ = false;  // shown_: the own copy of scene_ has run
};

}  // namespace coop
