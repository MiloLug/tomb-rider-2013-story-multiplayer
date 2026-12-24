#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Pure step list of the shared-world self-test. sharedtest.cpp supplies what it sees and performs the actions.
namespace selftest {

enum class Act {
    none, friendDecides, needNpc, mirrorNpc, moveNpc, hurtLocal, hurtShared, killShared, addShared, dropShared, friendFollows,
    offerNpc, killByFriend, askScene, walkAway, friendComes, friendActs, friendEnds, giveItem, disconnect,
    turn, turnCamera, moveNpcBehind, wallAround, friendForces, cutWatch, cutHold, actorDies, random
};
struct Seen {
    uint32_t now = 0;
    bool connected = false, deciding = false, following = false;
    int alive = 0;
    bool haveTarget = false;     // a live local NPC picked for the test
    bool paired = false;         // it stands for the friend's NPC
    float error = 0;             // distance between the two
    float farEnd = 0;            // the distance after the friend's NPC stopped at the far end of its walk
    uint32_t undone = 0;         // pulls taken back by walls or the engine
    uint32_t sinceAct = 0;       // ms since the step's action
    int localHp = 0, sharedHp = 0;
    uint32_t damages = 0;        // damage events the friend received
    uint32_t largeHits = 0;      // of these, as large as the friend's own hits: its own coming back
    bool copy = false;           // the friend's extra NPC exists here
    bool offered = false;        // the friend's own NPC was created here
    bool sceneAvailable = false, holding = false, playing = false, startedScene = false;
    bool pastFence = false;      // Lara got well past the spot of the held scene
    float drift = 0;             // how far she moved during a second of walking into the wall
    float walked = 0;            // since the last action
    bool watching = false, ownInput = true;
    bool itemMissing = false, itemOwned = false;  // a known story item she lacked, and has now
    bool acted = false;             // the action went through all its parts
    const char* problem = nullptr;  // a rule broken at any moment; ends the test
    float turned[2]{};              // degrees Lara turned each way since the action
    float yawError = 0;             // most degrees between her heading and what the friend sees, while she stands
    float cameraTurned[2]{};        // degrees the camera went round in each half
    uint32_t drawnAfter = 0;        // draws of the friend's model once the camera is back
    float unseen = 0;               // share of the walk during which the enemy was behind the camera
    int wallsGood = 0;              // headings from which the wall held
    uint32_t forced = 0, missing = 0;  // scenes started without a script, and actors they lacked
    bool piecesShown = true, piecesBack = true;  // the friend's level pieces during the scene, the own ones after it
    bool lastFrame = false;         // the scene ran to its end
    uint32_t sceneMs = 0;           // own length of the scene shown since the action
    float offHome = 0, fell = 0; // sideways and down from where she stood before the forced scene; the ground may slope
    uint32_t backAfter = ~0u;       // ms from the cut to control, or to the start of the held scene
    bool reloaded = false;          // she died and is back
    bool modelThere = true;         // the friend's model stands in the level
    char detail[200] = "";          // for the report
};
enum class Skip { never, noScene, noItem };
struct SharedStep {
    const char* name;
    Act act;
    bool (*done)(const Seen& now, const Seen& start);
    uint32_t holdMs, limitMs;  // done must stay true this long, within the limit and the length of a scene shown meanwhile
    Skip skip;
};

constexpr int kTestHit = 50;  // the enemy's own fire may add more hits

// The "basic" set.
inline const SharedStep kSharedSteps[] = {
    {"friend-connects", Act::friendDecides, [](const Seen& s, const Seen&) { return s.connected && s.following; }, 0, 15000, Skip::never},
    {"npc-loaded", Act::needNpc, [](const Seen& s, const Seen&) { return s.alive > 0 && s.haveTarget; }, 1000, 20000, Skip::never},
    {"npc-pair", Act::mirrorNpc, [](const Seen& s, const Seen&) { return s.paired; }, 500, 8000, Skip::never},
    {"npc-drive", Act::moveNpc, 
     [](const Seen& s, const Seen& b) { return s.paired && s.sinceAct > 8000 && s.error < 200 && s.farEnd < 160 && s.undone - b.undone < 10; }, 1000, 25000, Skip::never},
    {"npc-damage-out", Act::hurtLocal,
     [](const Seen& s, const Seen& b) { return s.damages > b.damages && s.localHp == s.sharedHp && (s.damages > b.damages + 1 ? s.localHp < b.localHp : s.localHp == b.localHp - kTestHit); }, 3000, 9000, Skip::never},
    {"npc-damage-in", Act::hurtShared,
     [](const Seen& s, const Seen& b) { return s.largeHits == b.largeHits && s.localHp == s.sharedHp && s.localHp < b.localHp; }, 3000, 9000, Skip::never},
    {"npc-death-in", Act::killShared, [](const Seen& s, const Seen& b) { return s.largeHits == b.largeHits && s.localHp <= 0; }, 2000, 9000, Skip::never},
    {"npc-create", Act::addShared, [](const Seen& s, const Seen&) { return s.copy; }, 1000, 25000, Skip::never},
    {"npc-remove", Act::dropShared, [](const Seen& s, const Seen&) { return !s.copy; }, 1000, 10000, Skip::never},
    {"friend-follows", Act::friendFollows, [](const Seen& s, const Seen&) { return s.connected && s.deciding; }, 1000, 20000, Skip::never},
    {"npc-offer", Act::offerNpc, [](const Seen& s, const Seen&) { return s.offered && s.haveTarget; }, 1000, 30000, Skip::never},
    {"npc-death-by-friend", Act::killByFriend, [](const Seen& s, const Seen&) { return s.localHp <= 0; }, 1000, 10000, Skip::never},
    {"scene-held", Act::askScene, [](const Seen& s, const Seen&) { return s.holding && !s.playing; }, 3000, 8000, Skip::noScene},
    {"scene-fence", Act::walkAway, [](const Seen& s, const Seen&) { return s.holding && !s.pastFence && s.walked > 100 && s.sinceAct > 5000 && s.drift < 10; }, 500, 9000, Skip::noScene},
    {"scene-together", Act::friendComes, [](const Seen& s, const Seen&) { return !s.holding && s.playing; }, 1000, 20000, Skip::noScene},
    {"scene-over", Act::none, [](const Seen& s, const Seen&) { return s.startedScene && !s.playing && s.ownInput; }, 2000, 30000, Skip::noScene},
    {"watch", Act::friendActs, [](const Seen& s, const Seen&) { return s.watching && !s.ownInput && s.walked > 100; }, 500, 10000, Skip::never},
    {"watch-over", Act::friendEnds, [](const Seen& s, const Seen&) { return !s.watching && s.ownInput; }, 1000, 10000, Skip::never},
    {"item", Act::giveItem, [](const Seen& s, const Seen&) { return s.itemOwned; }, 1000, 25000, Skip::noItem},
    {"friend-leaves", Act::disconnect, [](const Seen& s, const Seen&) { return !s.connected && s.ownInput; }, 500, 10000, Skip::never},
};
constexpr size_t kSharedStepCount = sizeof kSharedSteps / sizeof *kSharedSteps;

inline bool Connected(const Seen& s, const Seen&) { return s.connected && s.following; }
// The "moves" set: turning, many directions, interruptions.
inline const SharedStep kMoveSteps[] = {
    {"friend-connects", Act::friendDecides, Connected, 0, 15000, Skip::never},
    {"npc-loaded", Act::needNpc, [](const Seen& s, const Seen&) { return s.alive > 0 && s.haveTarget; }, 1000, 20000, Skip::never},
    {"npc-pair", Act::mirrorNpc, [](const Seen& s, const Seen&) { return s.paired; }, 500, 8000, Skip::never},
    {"npc-behind", Act::moveNpcBehind,
     [](const Seen& s, const Seen& b) { return s.paired && s.acted && s.unseen > .7f && s.error < 200 && s.farEnd < 160 && s.undone - b.undone < 10; }, 1000, 18000, Skip::never},
    {"npc-death-in", Act::killShared, [](const Seen& s, const Seen& b) { return s.largeHits == b.largeHits && s.localHp <= 0; }, 2000, 9000, Skip::never},
    {"turn", Act::turn, [](const Seen& s, const Seen&) { return s.acted && s.turned[0] >= 330 && s.turned[1] >= 330 && s.yawError < 15; }, 0, 30000, Skip::never},
    {"camera-turn", Act::turnCamera, [](const Seen& s, const Seen&) { return s.acted && s.cameraTurned[0] >= 330 && s.cameraTurned[1] >= 330 && s.drawnAfter > 0; }, 0, 25000, Skip::never},
    {"wall-around", Act::wallAround, [](const Seen& s, const Seen&) { return s.acted && s.wallsGood >= 2; }, 0, 90000, Skip::noScene},
    {"forced-start", Act::friendForces,
     [](const Seen& s, const Seen& b) { return s.forced == b.forced + 1 && s.missing == b.missing && s.piecesShown && s.piecesBack && s.offHome < 80 && s.fell < 50 && s.lastFrame && !s.playing && !s.watching && s.ownInput; }, 1000, 30000, Skip::noScene},
    {"cut-watch", Act::cutWatch, [](const Seen& s, const Seen&) { return s.acted && !s.connected && s.ownInput && s.backAfter <= 1000; }, 500, 8000, Skip::never},
    {"friend-again", Act::friendDecides, Connected, 0, 15000, Skip::never},
    {"cut-hold", Act::cutHold,
     [](const Seen& s, const Seen& b) { return s.acted && s.backAfter <= 1000 && s.forced == b.forced + 1 && s.lastFrame && !s.playing && s.ownInput; }, 1000, 30000, Skip::noScene},
    {"friend-returns", Act::friendDecides, Connected, 0, 15000, Skip::never},
    {"actor-dies", Act::actorDies, [](const Seen& s, const Seen&) { return s.reloaded && s.connected && !s.watching && s.ownInput && s.modelThere; }, 3000, 45000, Skip::never},
    {"random", Act::random, [](const Seen& s, const Seen&) { return s.acted; }, 0, 75000, Skip::never},
    {"friend-leaves", Act::disconnect, [](const Seen& s, const Seen&) { return !s.connected && s.ownInput; }, 500, 10000, Skip::never},
};
constexpr size_t kMoveStepCount = sizeof kMoveSteps / sizeof *kMoveSteps;
// Only one scene: the friend starts it, this game follows.
inline const SharedStep* Step(const char* name) {
    for (const auto& s : kMoveSteps) if (!strcmp(s.name, name)) return &s;
    return nullptr;
}
inline const SharedStep kSceneSteps[] = {*Step("friend-connects"), *Step("forced-start")};
constexpr size_t kSceneStepCount = sizeof kSceneSteps / sizeof *kSceneSteps;

class SharedRunner {
public:
    explicit SharedRunner(const SharedStep* steps = kSharedSteps, size_t count = kSharedStepCount) : steps_(steps), count_(count) {}
    bool finished() const { return finished_; }
    bool failed() const { return failed_; }
    const char* lines() const { return lines_; }
    const char* failure() const { return failure_; }
    const char* step() const { return at_ < count_ ? steps_[at_].name : ""; }
    void Note(const char* text) { Line("NOTE %s\n", text); }

    Act Step(const Seen& s) {
        if (finished_) return Act::none;
        if (!entered_) return Enter(s);
        const SharedStep& step = steps_[at_];
        const uint32_t waited = s.now - start_.now;
        if (s.problem) {
            snprintf(failure_, sizeof failure_, "%s: %s; %s", step.name, s.problem, s.detail);
            Line("STEP %s FAIL %s; %s\n", step.name, s.problem, s.detail);
            finished_ = failed_ = true;
            return Act::none;
        }
        if (!step.done(s, start_)) good_ = false;
        else if (!good_) { good_ = true; goodAt_ = s.now; }
        if (good_ && s.now - goodAt_ >= step.holdMs) {
            Line("STEP %s PASS %u ms, error %.0f, far end %.0f, undone %u, hp %d/%d, damage events %u, walked %.0f, drift %.0f%s%s\n", step.name, unsigned(waited), double(s.error), double(s.farEnd), unsigned(s.undone),
                 s.localHp, s.sharedHp, unsigned(s.damages), double(s.walked), double(s.drift), *s.detail ? "; " : "", s.detail);
            ++at_;
            return Enter(s);
        }
        if (waited > step.limitMs + s.sceneMs) {
            snprintf(failure_, sizeof failure_, "%s: error %.0f, far end %.0f, undone %u, hp %d/%d, damage events %u, alive %d, holding %d playing %d watching %d input %d walked %.0f drift %.0f; %s",
                     step.name, double(s.error), double(s.farEnd), unsigned(s.undone), s.localHp, s.sharedHp, unsigned(s.damages), s.alive, s.holding, s.playing, s.watching, s.ownInput, double(s.walked), double(s.drift), s.detail);
            Line("STEP %s FAIL %s\n", step.name, failure_);
            finished_ = failed_ = true;
        }
        return Act::none;
    }

private:
    Act Enter(const Seen& s) {
        for (; at_ < count_; ++at_) {
            const SharedStep& step = steps_[at_];
            const bool skip = (step.skip == Skip::noScene && !s.sceneAvailable) || (step.skip == Skip::noItem && !s.itemMissing);
            if (!skip) { start_ = s; entered_ = true; good_ = false; return step.act; }
            Line("NOTE %s skipped: %s\n", step.name, step.skip == Skip::noScene ? "no scene in this level" : "no known item is missing");
        }
        finished_ = true;
        return Act::none;
    }
    __attribute__((format(printf, 2, 3))) void Line(const char* format, ...) {
        const size_t used = strlen(lines_);
        va_list args;
        va_start(args, format);
        const int n = vsnprintf(lines_ + used, sizeof lines_ - used, format, args);
        va_end(args);
        // A report that is cut short could hide a failure.
        if (n < 0 || size_t(n) >= sizeof lines_ - used) { finished_ = failed_ = true; snprintf(failure_, sizeof failure_, "the report is full"); }
    }
    const SharedStep* steps_;
    size_t count_;
    size_t at_ = 0;
    bool entered_ = false, good_ = false, finished_ = false, failed_ = false;
    uint32_t goodAt_ = 0;
    Seen start_;
    char lines_[16384] = "", failure_[600] = "";
};

}  // namespace selftest
