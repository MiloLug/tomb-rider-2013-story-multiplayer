// Two links joined by in-memory queues, plus the shot detector.
#include <stdio.h>
#include <string.h>

#include "game.h"
#include "link.h"

using namespace coop;

static int failures;
#define CHECK(x)                                          \
    do {                                                  \
        if (!(x)) {                                       \
            printf("line %d: %s\n", __LINE__, #x);        \
            failures++;                                   \
        }                                                 \
    } while (0)

struct Queue {
    Packet packets[64];
    int count = 0;
};

static void Push(void* ctx, uint64_t, const Packet& p) {
    Queue* q = static_cast<Queue*>(ctx);
    if (q->count < 64) q->packets[q->count++] = p;
}

constexpr uint64_t A = 1, B = 2, STRANGER = 3;

struct Pair {
    Queue fromA, fromB;
    Link a{Push, &fromA}, b{Push, &fromB};
    uint32_t now = 1000;

    void Deliver() {
        for (int i = 0; i < fromA.count; i++) b.Receive(A, &fromA.packets[i], sizeof(Packet), now);
        for (int i = 0; i < fromB.count; i++) a.Receive(B, &fromB.packets[i], sizeof(Packet), now);
        fromA.count = fromB.count = 0;
    }
    void Run(int steps, bool aFires = false) {
        for (int i = 0; i < steps; i++) {
            now += kSendEveryMs;
            a.Tick(now, aFires);
            b.Tick(now, false);
            Deliver();
        }
    }
    void Connect() {
        a.Call(B, now);
        Run(1);
        b.Accept(now);
        Run(3);
    }
};

static void CallAndAccept() {
    Pair p;
    p.a.Call(B, p.now);
    p.Run(2);
    CHECK(p.a.state() == State::calling);
    CHECK(p.b.state() == State::ringing);
    CHECK(p.b.peer() == A);
    CHECK(p.fromB.count == 0);
    p.b.Accept(p.now);
    p.Run(3);
    CHECK(p.a.state() == State::connected);
    CHECK(p.b.state() == State::connected);
    CHECK(p.a.pingMs() >= 0);
}

static void PingExcludesHeldTime() {
    Pair p;
    p.Connect();
    p.now += 10;
    p.a.Tick(p.now + kSendEveryMs, false);
    p.now += kSendEveryMs;
    p.Deliver();             // b holds the stamp of this packet
    p.now += 700;
    p.b.Tick(p.now, false);  // and answers 700 ms later
    p.Deliver();
    CHECK(p.a.pingMs() < 100);
}

static void ShotCrosses() {
    Pair p;
    p.Connect();
    p.Run(2, true);
    CHECK(p.b.peerFiring());
    CHECK(!p.a.peerFiring());
    p.Run(2, false);
    CHECK(!p.b.peerFiring());
}

static void SilenceAndRecovery() {
    Pair p;
    p.Connect();
    p.now += kLostAfterMs + 1;
    p.a.Tick(p.now, false);
    CHECK(p.a.state() == State::lost);
    p.Run(2);
    CHECK(p.a.state() == State::connected);
}

static void HangUp() {
    Pair p;
    p.Connect();
    p.a.HangUp(p.now);
    p.Deliver();
    CHECK(p.a.state() == State::idle);
    CHECK(p.b.state() == State::idle);
}

static void CallAgainAfterHangUp() {
    Pair p;
    p.Connect();
    p.b.HangUp(p.now);
    p.Deliver();
    p.a.Call(B, p.now);  // the session is still open, so no request callback fires
    p.Run(2);
    CHECK(p.b.state() == State::ringing);
}

static void BothCall() {
    Pair p;
    p.a.Call(B, p.now);
    p.b.Call(A, p.now);
    p.Run(2);
    CHECK(p.a.state() == State::connected);
    CHECK(p.b.state() == State::connected);
}

static void NoAnswer() {
    Pair p;
    p.a.Call(B, p.now);
    p.now += kGiveUpAfterMs + 1;
    p.a.Tick(p.now, false);
    CHECK(p.a.state() == State::noAnswer);
}

static void ForeignPackets() {
    Pair p;
    p.Connect();
    Packet hangup{};
    hangup.magic = kMagic;
    hangup.protocol = kProtocol;
    hangup.type = Msg::hangup;
    p.a.Receive(STRANGER, &hangup, sizeof hangup, p.now);
    CHECK(p.a.state() == State::connected);
    p.a.Receive(B, &hangup, sizeof hangup - 1, p.now);
    CHECK(p.a.state() == State::connected);
    hangup.magic ^= 1;
    p.a.Receive(B, &hangup, sizeof hangup, p.now);
    CHECK(p.a.state() == State::connected);
    hangup.magic = kMagic;
    hangup.protocol = kProtocol + 1;
    p.a.Receive(B, &hangup, sizeof hangup, p.now);
    CHECK(p.a.state() == State::connected);
    CHECK(p.a.peerProtocol() == kProtocol + 1);
}

static void Dismissed() {
    Pair p;
    p.a.Call(B, p.now);
    p.Run(1);
    p.b.HangUp(p.now);
    p.now += 1000;
    p.b.Incoming(A, p.now);  // Steam asks again while the caller keeps sending
    CHECK(p.b.state() == State::idle);
    p.now += kGiveUpAfterMs + 1;
    p.b.Incoming(A, p.now);  // a new call after they stopped
    CHECK(p.b.state() == State::ringing);
}

static void Shots() {
    game::ShotDetector d;
    CHECK(!d.Update(0x100, 5, 1000));  // first sight of a counter is no shot
    CHECK(d.Update(0x100, 6, 1100));
    CHECK(d.Update(0x100, 6, 1100 + game::kShotHoldMs - 1));
    CHECK(!d.Update(0x100, 6, 1100 + game::kShotHoldMs));
    CHECK(!d.Update(0x100, 0, 3000));  // level reload
    CHECK(!d.Update(0x200, 9, 3100));  // another player object
}

int main() {
    CallAndAccept();
    PingExcludesHeldTime();
    ShotCrosses();
    SilenceAndRecovery();
    HangUp();
    CallAgainAfterHangUp();
    BothCall();
    NoAnswer();
    ForeignPackets();
    Dismissed();
    Shots();
    printf("link_test: %s\n", failures ? "FAILED" : "ok");
    return failures != 0;
}
