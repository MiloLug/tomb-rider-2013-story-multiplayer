#pragma once
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Pure step logic of the in-game self-test; selftest.cpp feeds it observations and performs its actions.
namespace selftest {

enum class Action { none, previewOn, previewOff, modelsOff, modelsOn, killNpc, killNpcAsLocal };
enum class Verdict { running, pass, fail, skip };

constexpr int kExpectedVisible = 1;
constexpr int kExpectedAnimated = 1;
constexpr uint32_t kBurst = 10;

struct Observation {
    uint32_t now = 0;
    bool captureOk = false;
    bool slot0Busy = false;
    int visible = 0, animated = 0;
    uint32_t drawn = 0, spawned = 0, removed = 0;
    // Shared kills: an NPC the test may replay (0: none), the listener and the last replay.
    bool listener = false;
    uint32_t npcId = 0;
    bool npcPlaced = false;  // npcId is below the shared-id limit
    uint32_t runtimeBorn = 0;
    uint32_t listenerCalls = 0, lastVictim = 0, queued = 0;
    uint32_t replaySeq = 0, replayId = 0, replayFlags = 0;
    int replayHpBefore = 0, replayHpAfter = 0, xp = 0;
    int replayKillsBefore = 0, replayKillsAfter = 0, replayXpBefore = 0, replayXpAfter = 0;
};

struct Limits {
    uint32_t settleMs = 2000, appearMs = 20000, holdMs = 4000, checkMs = 1000, goneMs = 10000;
    uint32_t npcMs = 5000, replayMs = 10000, xpMs = 1000;
};

class Runner {
public:
    explicit Runner(Limits limits = {}) : limits_(limits) {}

    Verdict verdict() const { return verdict_; }
    // True while the next step needs a placed NPC to replay a kill on.
    bool wantsNpc() const {
        return phase_ == Phase::killPick || phase_ == Phase::killLocalPick || (phase_ == Phase::killBurst && !burstWaiting_);
    }
    // One "STEP <name> PASS|FAIL <detail>" line per finished step.
    const char* steps() const { return steps_; }
    // "RUNNING", "PASS", "FAIL <step>: <detail>" or "SKIP <reason>".
    const char* result() const { return result_; }

    // A fact about the setup, listed with the steps.
    void Note(const char* text) {
        const size_t used = strlen(steps_);
        snprintf(steps_ + used, sizeof steps_ - used, "NOTE %s\n", text);
    }

    // For a precondition the test cannot create itself, e.g. no save to continue from.
    void Skip(const char* reason) {
        if (verdict_ == Verdict::running) Finish(Verdict::skip, reason);
    }

    Action Step(const Observation& o) {
        if (verdict_ != Verdict::running) return Action::none;
        const uint32_t waited = o.now - entered_;
        switch (phase_) {
        case Phase::waitCapture:
            if (!o.captureOk) { haveReady_ = false; return Action::none; }
            if (!haveReady_) { haveReady_ = true; readyAt_ = o.now; }
            if (o.now - readyAt_ < limits_.settleMs) return Action::none;
            if (o.slot0Busy || o.visible != 0) { Finish(Verdict::skip, "slot 0 occupied"); return Action::none; }
            return Enter(Phase::previewOn, o, Action::previewOn);
        case Phase::previewOn:
            if (Shown(o)) {
                Pass("preview-on", "visible %d animated %d drawn +%u after %u ms", o.visible, o.animated,
                     o.drawn - drawnAtEntry_, waited);
                phase_ = Phase::hold;
                holdStart_ = checkAt_ = o.now;
                lastDrawn_ = holdDrawn_ = o.drawn;
            } else if (waited > limits_.appearMs) {
                Fail("preview-on", "visible %d animated %d drawn +%u after %u ms", o.visible, o.animated,
                     o.drawn - drawnAtEntry_, waited);
            }
            return Action::none;
        case Phase::hold:
            if (o.now - checkAt_ >= limits_.checkMs) {
                if (o.drawn == lastDrawn_) { Fail("hold", "draw counter stalled at %u", o.drawn); return Action::none; }
                if (o.visible != kExpectedVisible) { Fail("hold", "visible %d", o.visible); return Action::none; }
                checkAt_ = o.now;
                lastDrawn_ = o.drawn;
            }
            if (o.now - holdStart_ < limits_.holdMs) return Action::none;
            Pass("hold", "drawn +%u over %u ms", o.drawn - holdDrawn_, o.now - holdStart_);
            return Enter(Phase::modelsOff, o, Action::modelsOff);
        case Phase::modelsOff:
            if (o.visible == 0) { Pass("models-off", "visible 0 after %u ms", waited); return Enter(Phase::modelsOn, o, Action::modelsOn); }
            if (waited > limits_.goneMs) Fail("models-off", "visible %d after %u ms", o.visible, waited);
            return Action::none;
        case Phase::modelsOn:
            if (Shown(o)) {
                Pass("models-on", "visible %d animated %d drawn +%u after %u ms", o.visible, o.animated,
                     o.drawn - drawnAtEntry_, waited);
                return Enter(Phase::previewOff, o, Action::previewOff);
            }
            if (waited > limits_.appearMs)
                Fail("models-on", "visible %d animated %d drawn +%u after %u ms", o.visible, o.animated,
                     o.drawn - drawnAtEntry_, waited);
            return Action::none;
        case Phase::previewOff:
            if (o.visible == 0) { Pass("preview-off", "visible 0 after %u ms", waited); Enter(Phase::settle, o, Action::none); return Action::none; }
            if (waited > limits_.goneMs) Fail("preview-off", "visible %d after %u ms", o.visible, waited);
            return Action::none;
        case Phase::settle:
            if (o.spawned >= 1 && o.spawned == o.removed) {
                Pass("lifecycle", "spawned %u removed %u", o.spawned, o.removed);
                Enter(Phase::killListener, o, Action::none);
            } else if (waited > limits_.goneMs) {
                Fail("lifecycle", "spawned %u removed %u", o.spawned, o.removed);
            }
            return Action::none;
        case Phase::killListener:
            if (o.listener) { Pass("kills-listener", "registered after %u ms", waited); Enter(Phase::killPick, o, Action::none); }
            else if (waited > limits_.appearMs) Fail("kills-listener", "not registered after %u ms", waited);
            return Action::none;
        case Phase::killPick:
            if (o.npcId) {
                target_ = o.npcId;
                calls0_ = o.listenerCalls;
                queued0_ = o.queued;
                seq0_ = o.replaySeq;
                xp0_ = o.xp;
                runtime0_ = o.runtimeBorn;
                return Enter(Phase::killWatch, o, Action::killNpc);
            }
            if (waited > limits_.npcMs) Finish(Verdict::skip, "no NPC loaded");
            return Action::none;
        case Phase::killWatch:
            if (o.replaySeq == seq0_) {
                if (waited > limits_.replayMs) Fail("kills-replay", "id %u: no result after %u ms", target_, waited);
                return Action::none;
            }
            if (o.replayId != target_) { Fail("kills-replay", "replayed id %u, expected %u", o.replayId, target_); return Action::none; }
            if (o.replayHpAfter > 0) {
                Fail("kills-replay", "id %u hp %d -> %d, flags 0x%04x: survived", o.replayId, o.replayHpBefore,
                     o.replayHpAfter, o.replayFlags);
                return Action::none;
            }
            Pass("kills-replay", "id %u hp %d -> %d, flags 0x%04x, after %u ms", o.replayId, o.replayHpBefore,
                 o.replayHpAfter, o.replayFlags, waited);
            // The engine must have reported the death to the listener, which must then ignore it.
            if (o.listenerCalls == calls0_ || o.lastVictim != target_) {
                Fail("kills-listener-fired", "calls %u -> %u, last victim %u, expected %u", calls0_, o.listenerCalls,
                     o.lastVictim, target_);
                return Action::none;
            }
            Pass("kills-listener-fired", "calls %u -> %u, last victim %u", calls0_, o.listenerCalls, o.lastVictim);
            // RecordKill ran for the local Lara: her kill counter rose by one.
            if (o.replayKillsAfter != o.replayKillsBefore + 1) {
                Fail("kills-credit", "kill counter %d -> %d", o.replayKillsBefore, o.replayKillsAfter);
                return Action::none;
            }
            Pass("kills-credit", "kill counter %d -> %d, xp %d -> %d", o.replayKillsBefore, o.replayKillsAfter,
                 o.replayXpBefore, o.replayXpAfter);
            // A runtime-born victim is only counted, a placed one queued: an echo shows in one of the two.
            if (o.queued != queued0_ || o.runtimeBorn != runtime0_) {
                Fail("kills-no-echo", "local queue %u -> %u, runtime-born %u -> %u", queued0_, o.queued, runtime0_, o.runtimeBorn);
                return Action::none;
            }
            Pass("kills-no-echo", "local queue stays %u, runtime-born stays %u", o.queued, o.runtimeBorn);
            Enter(Phase::killXp, o, Action::none);
            return Action::none;
        case Phase::killXp:
            if (waited < limits_.xpMs) return Action::none;
            {
                char note[96];
                snprintf(note, sizeof note, "xp %d -> %d after the replay of id %u", xp0_, o.xp, target_);
                Note(note);
            }
            Enter(Phase::killLocalPick, o, Action::none);
            return Action::none;
        case Phase::killLocalPick:
            // The same death as the player's own kill: the listener must queue a placed NPC and only count a runtime-born one.
            if (o.npcId) {
                target_ = o.npcId;
                placed_ = o.npcPlaced;
                queued0_ = o.queued;
                runtime0_ = o.runtimeBorn;
                seq0_ = o.replaySeq;
                return Enter(Phase::killLocalWatch, o, Action::killNpcAsLocal);
            }
            if (waited > limits_.npcMs) {
                Note("no second NPC for the local-kill check");
                burstSeq_ = o.replaySeq;
                Enter(Phase::killBurst, o, Action::none);
            }
            return Action::none;
        case Phase::killLocalWatch:
            if (o.replaySeq == seq0_) {
                if (waited > limits_.replayMs) Fail("kills-local-filter", "id %u: no result after %u ms", target_, waited);
                return Action::none;
            }
            if (placed_ ? (o.queued != queued0_ + 1 || o.runtimeBorn != runtime0_)
                        : (o.queued != queued0_ || o.runtimeBorn != runtime0_ + 1)) {
                Fail("kills-local-filter", "%s id %u: queue %u -> %u, runtime-born %u -> %u", placed_ ? "placed" : "runtime-born",
                     target_, queued0_, o.queued, runtime0_, o.runtimeBorn);
                return Action::none;
            }
            Pass("kills-local-filter", "%s id %u: queue %u -> %u, runtime-born %u -> %u", placed_ ? "placed" : "runtime-born",
                 target_, queued0_, o.queued, runtime0_, o.runtimeBorn);
            burstSeq_ = o.replaySeq;
            Enter(Phase::killBurst, o, Action::none);
            return Action::none;
        case Phase::killBurst:
            if (burstWaiting_) {
                if (o.replaySeq != burstSeq_) {
                    burstSeq_ = o.replaySeq;
                    if (o.replayId != burstTarget_) return Action::none;  // a retry of an earlier survivor
                    burstWaiting_ = false;
                    ++burstCount_;
                    if (o.replayHpAfter <= 0) ++burstDied_;
                    else {
                        char note[120];
                        snprintf(note, sizeof note, "burst: id %u survived, hp %d -> %d, flags 0x%04x", o.replayId,
                                 o.replayHpBefore, o.replayHpAfter, o.replayFlags);
                        Note(note);
                    }
                } else if (waited > limits_.replayMs) {
                    Fail("kills-burst", "no result for the replay %u after %u ms", burstCount_ + 1, waited);
                }
                return Action::none;
            }
            if (burstCount_ >= kBurst || !o.npcId) {
                Pass("kills-burst", "%u more replays, %u died, %u survived", burstCount_, burstDied_, burstCount_ - burstDied_);
                Finish(Verdict::pass, "");
                return Action::none;
            }
            burstWaiting_ = true;
            burstTarget_ = o.npcId;
            return Enter(Phase::killBurst, o, Action::killNpc);
        }
        return Action::none;
    }

private:
    enum class Phase { waitCapture, previewOn, hold, modelsOff, modelsOn, previewOff, settle, killListener, killPick,
                       killLocalPick, killLocalWatch,
                       killWatch, killXp, killBurst };

    // The draw signal is required: visible/animated are set before anything is drawn.
    bool Shown(const Observation& o) const {
        return o.visible == kExpectedVisible && o.animated == kExpectedAnimated && o.drawn > drawnAtEntry_;
    }

    Action Enter(Phase phase, const Observation& o, Action action) {
        phase_ = phase;
        entered_ = o.now;
        drawnAtEntry_ = o.drawn;
        return action;
    }

    __attribute__((format(printf, 4, 5))) void Record(const char* name, bool ok, const char* format, ...) {
        char detail[160];
        va_list args;
        va_start(args, format);
        vsnprintf(detail, sizeof detail, format, args);
        va_end(args);
        const size_t used = strlen(steps_);
        snprintf(steps_ + used, sizeof steps_ - used, "STEP %s %s %s\n", name, ok ? "PASS" : "FAIL", detail);
        if (!ok) snprintf(result_, sizeof result_, "FAIL %s: %s", name, detail);
    }
    template<class... A> void Pass(const char* name, const char* format, A... a) { Record(name, true, format, a...); }
    template<class... A> void Fail(const char* name, const char* format, A... a) {
        Record(name, false, format, a...);
        verdict_ = Verdict::fail;
    }
    void Finish(Verdict verdict, const char* reason) {
        verdict_ = verdict;
        if (verdict == Verdict::pass) snprintf(result_, sizeof result_, "PASS");
        else if (verdict == Verdict::skip) snprintf(result_, sizeof result_, "SKIP %s", reason);
    }

    Limits limits_;
    Phase phase_ = Phase::waitCapture;
    Verdict verdict_ = Verdict::running;
    bool haveReady_ = false;
    uint32_t target_ = 0, calls0_ = 0, queued0_ = 0, seq0_ = 0, burstSeq_ = 0, burstCount_ = 0, burstDied_ = 0;
    int xp0_ = 0;
    uint32_t runtime0_ = 0, burstTarget_ = 0;
    bool placed_ = false;
    bool burstWaiting_ = false;
    uint32_t readyAt_ = 0, entered_ = 0, holdStart_ = 0, checkAt_ = 0, lastDrawn_ = 0, holdDrawn_ = 0, drawnAtEntry_ = 0;
    char steps_[3072] = "";
    char result_[256] = "RUNNING";
};

}  // namespace selftest
