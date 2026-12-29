#include <initializer_list>
#include <stdio.h>
#include <string.h>
#include "selftest/script.h"

using namespace script;

static int failures;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

struct Game : Host {
    double height = 0, speed = 0;
    int carried = 0, lastAction = -1;
    uint32_t takes = 0;
    const char* refuse = nullptr;
    char log[400] = "";
    const char* const* SeenNames() const override { static const char* const names[] = {"height", "speed", nullptr}; return names; }
    double See(int i) override { return i ? speed : height; }
    bool Carry(const Line& line, uint32_t elapsed, const char** problem) override {
        if (!elapsed) { ++carried; strcat(log, line.command->name); strcat(log, " "); lastAction = line.action; }
        *problem = refuse;
        return elapsed >= takes;
    }
};
struct Play {
    Game game;
    Runner runner;
    uint32_t now = 1000;
    explicit Play(const char* text) { runner.Load(text, game); }
    void Run(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 50) { now += 50; runner.Step(now, game); } }
};

static void Refuses(const char* text, const char* why) {
    Play p(text);
    CHECK(p.runner.failed() && strstr(p.runner.failure(), why));
    p.Run(100);
    CHECK(!p.game.carried);
}

static void WrongScripts() {
    Refuses("", "empty");
    Refuses("wait 10\n\nfly 3", "line 3: unknown command 'fly'");
    Refuses("wait", "missing");
    Refuses("wait soon", "not a number");
    Refuses("wait 5 6", "too much");
    Refuses("expect height ~ 3", "not one of");
    Refuses("expect depth > 3", "nothing called 'depth'");
    Refuses("until height < depth 5", "not a number: 'depth'");
    Refuses("wait -5", "not from 0");
    Refuses("repeat 3000000000", "not from 0");
    Refuses("press jump -5", "not from 0");
    Refuses("press fly", "unknown action");
    Refuses("press 532", "no such action");
    Refuses("aim sky", "not one of");
    Refuses("repeat 2\nwait 1", "no end");
    Refuses("leave-if height > 2", "nothing to leave");
    Refuses("end", "nothing to close");
    Refuses("level", "missing");
    Refuses("level AC_Forest", "not a level name");
    Refuses("level ac_forest.drm", "not a level name");
    Refuses("level ac_forest 2 3", "too much");
    Refuses("level ac_forest there", "not a number");
    Refuses("story ac_forest", "something is missing");
    char longest[120] = "level ";
    memset(longest + 6, 'a', kNoteLength);
    Refuses(longest, "not a level name");
}

// Two ticks can fall in one step of the system clock; a command must not start twice.
static void StartsOnce() {
    Play p("press jump 200");
    p.game.takes = 50;
    for (int i = 0; i < 3; ++i) p.runner.Step(p.now, p.game);
    CHECK(p.game.carried == 1);
    p.Run(50);
    CHECK(p.runner.finished());
}

static void InOrder() {
    Play p("# a comment\r\n  press jump 200  # with one behind\r\nwalk 90 500\r\npress 7\r\n");
    p.game.takes = 200;
    p.Run(100);
    CHECK(p.game.carried == 1 && p.game.lastAction == 116 && p.runner.current()->number == 2);
    p.Run(200);
    CHECK(p.game.carried == 2);
    p.Run(1000);
    CHECK(p.runner.finished() && !p.runner.failed() && !strcmp(p.game.log, "press walk press ") && p.game.lastAction == 7);
}

static void Levels() {
    struct Named : Game {
        char name[kNoteLength] = "";
        bool Carry(const Line& line, uint32_t elapsed, const char** problem) override { strcpy(name, line.text); return Game::Carry(line, elapsed, problem); }
    } game;
    Runner runner;
    CHECK(runner.Load("may-leave\nlevel ww2sos_04  # a comment", game));
    runner.Step(1000, game);
    CHECK(runner.finished() && !runner.failed() && !strcmp(game.log, "may-leave level ") && !strcmp(game.name, "ww2sos_04"));
}

static void FriendCommands() {
    Play p("friend-asks 2\nfriend-dies\nfriend-reloads\nfriend-quiet 4000\nfriend-climbs 1\nfriend-walks 90 500\nfriend-scene-raw 57 2");
    p.Run(100);
    CHECK(p.runner.finished() && !p.runner.failed() && !strcmp(p.game.log, "friend-asks friend-dies friend-reloads friend-quiet friend-climbs friend-walks friend-scene-raw "));
    Refuses("friend-asks", "missing");
    Refuses("friend-quiet", "missing");
    Refuses("friend-quiet -1", "not from 0");
    Refuses("friend-scene-raw 57", "missing");
    Refuses("friend-scene-raw 57 -1", "not from 0");
    Refuses("friend-dies 1", "too much");
}

static void Waits() {
    Play p("wait 500\nuntil height > 5 1000\nsave");
    p.Run(400);
    CHECK(!p.runner.finished());
    p.game.height = 6;
    p.Run(300);
    CHECK(p.runner.finished() && !p.runner.failed() && p.game.carried == 1 && strstr(p.runner.lines(), "line-2 PASS"));
    Play late("until height > 5 1000\nsave");
    late.Run(900);
    CHECK(!late.runner.finished());
    late.Run(300);
    CHECK(late.runner.failed() && strstr(late.runner.failure(), "line 1") && !late.game.carried);
}

static void Compares() {
    for (const char* good : {"expect height < 11", "expect height > 9", "expect height = 10", "expect height ! 9"}) { Play p(good); p.game.height = 10; p.Run(50); CHECK(p.runner.finished() && !p.runner.failed()); }
    for (const char* bad : {"expect height < 10", "expect height > 10", "expect height = 9", "expect height ! 10"}) { Play p(bad); p.game.height = 10; p.Run(50); CHECK(p.runner.failed()); }
}

static void AgainstAnother() {
    Play p("until speed = height 1000\nexpect speed < height");
    p.game.height = 10;
    p.Run(300);
    CHECK(p.runner.current() && p.runner.current()->number == 1);
    p.game.speed = 10;
    p.Run(50);
    CHECK(p.runner.failed() && strstr(p.runner.failure(), "line 2") && strstr(p.runner.failure(), "wanted < 10.0"));
}

static void SinceTheMark() {
    Play p("mark\nwait 100\nexpect +height = 3\nshow +height\nshow height");
    p.game.height = 10;
    p.Run(50);
    p.game.height = 13;
    p.Run(200);
    CHECK(p.runner.finished() && !p.runner.failed() && strstr(p.runner.lines(), "+height is 3.0") && strstr(p.runner.lines(), " height is 13.0"));
}

static void Repeats() {
    Play p("repeat 3\nsave\nrepeat 2\ndie\nend\nend\nrepeat 0\nhurt 5\nend");
    p.Run(500);
    CHECK(p.runner.finished() && !p.runner.failed() && !strcmp(p.game.log, "save die die save die die save die die "));
    Play endless("repeat 1000000\nend");
    endless.Run(100);  // comes back every tick
    CHECK(!endless.runner.finished());
}

static void LeavesALoop() {
    Play p("repeat 5\nsave\nrepeat 3\nleave-if height > 5\ndie\nend\nleave-if height > 5\nend\nhurt 1");
    p.Run(200);
    CHECK(p.runner.finished() && !strcmp(p.game.log, "save die die die save die die die save die die die save die die die save die die die hurt "));
    Play q("repeat 5\nsave\nrepeat 3\nleave-if height > 5\ndie\nend\nleave-if height > 5\nend\nhurt 1");
    q.game.height = 6;
    q.Run(200);
    CHECK(q.runner.finished() && !q.runner.failed() && !strcmp(q.game.log, "save hurt "));
    Play inner("repeat 2\nrepeat 3\nleave-if height > 5\nend\nsave\nend");
    inner.game.height = 6;
    inner.Run(200);
    CHECK(inner.runner.finished() && !strcmp(inner.game.log, "save save "));
}

static void Problems() {
    Play p("wait 100\nsave\ndie");
    p.game.refuse = "no way";
    p.Run(500);
    CHECK(p.runner.failed() && p.game.carried == 1 && !strcmp(p.runner.failure(), "line 2, save: no way"));
}

int main() {
    WrongScripts(); StartsOnce(); InOrder(); Levels(); FriendCommands(); Waits(); Compares(); AgainstAnother(); SinceTheMark(); Repeats(); LeavesALoop(); Problems();
    printf(failures ? "script_test: FAILED\n" : "script_test: ok\n");
    return failures != 0;
}
