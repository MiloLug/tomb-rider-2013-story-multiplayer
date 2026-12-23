#pragma once
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// Pure step logic of the in-game self-test; selftest.cpp feeds it observations and performs its actions.
namespace selftest {

enum class Action { none, previewOn, previewOff, modelsOff, modelsOn };
enum class Verdict { running, pass, fail, skip };

constexpr int kExpectedVisible = 1;
constexpr int kExpectedAnimated = 1;

struct Observation {
    uint32_t now = 0;
    bool captureOk = false;
    bool sharedFinished = false;       // the shared-world steps, run while wantsShared()
    const char* sharedFailure = nullptr;
    bool slot0Busy = false;
    int visible = 0, animated = 0;
    uint32_t drawn = 0, spawned = 0, removed = 0;
};

struct Limits {
    uint32_t settleMs = 2000, appearMs = 20000, holdMs = 4000, checkMs = 1000, goneMs = 10000;
};

class Runner {
public:
    explicit Runner(Limits limits = {}) : limits_(limits) {}

    Verdict verdict() const { return verdict_; }
    bool wantsShared() const { return verdict_ == Verdict::running && phase_ == Phase::shared; }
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
                Enter(Phase::shared, o, Action::none);
            } else if (waited > limits_.goneMs) {
                Fail("lifecycle", "spawned %u removed %u", o.spawned, o.removed);
            }
            return Action::none;
        case Phase::shared:
            if (!o.sharedFinished) return Action::none;
            if (!o.sharedFailure) { Finish(Verdict::pass, ""); return Action::none; }
            verdict_ = Verdict::fail;
            snprintf(result_, sizeof result_, "FAIL %s", o.sharedFailure);
            return Action::none;
        }
        return Action::none;
    }

private:
    enum class Phase { waitCapture, previewOn, hold, modelsOff, modelsOn, previewOff, settle, shared };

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
    uint32_t readyAt_ = 0, entered_ = 0, holdStart_ = 0, checkAt_ = 0, lastDrawn_ = 0, holdDrawn_ = 0, drawnAtEntry_ = 0;
    char steps_[3072] = "";
    char result_[640] = "RUNNING";
};

}  // namespace selftest
