#pragma once
#include <stddef.h>
#include <stdint.h>

// Test scripts: a text file, one command a line, played in the running game. The language is in tests/ingame/scripts/README.md.
// Pure: a Host supplies what is seen and carries out the commands. scripted.cpp is the one for the game.
namespace script {

constexpr size_t kLines = 600, kNames = 192, kArgs = 4, kWord = 24, kNoteLength = 96;

enum class Do : uint8_t {
    // carried out here
    wait, until, expect, show, mark, note, repeat, end, leaveIf,
    // Lara and the camera
    walk, go, face, place, press, hold, release, look, lookAt, aim,
    // the friend, enemies and scenes
    chooseFriend, friendJoins, friendLeaves, friendAt, friendLate, friendHurts, friendKills, friendScene, friendSceneRaw, friendSceneEnds,
    friendAsks, friendLooks, friendDies, friendReloads, friendQuiet, friendClimbs, friendWalks, friendLocks, friendBusy, friendFollows, friendWaits, friendPoint, friendAway, friendDraws,
    enemy, enemyAt, sameEnemy, hurt, askScene, askSceneNow, dropScene, lockWalking, wear, friendWears, friendWearsObject, friendDirt, friendPiece, friendSwap, friendActorDirt, friendBoneDirt, actorBoneDirt, actorLooks, ownSwap, friendSceneVersion, friendPicture, friendHair, ownHair, friendNode, friendNodesOver, friendHolds, friendHangs, friendRope, giveItem, nodeIn, nodeOut, objective, friendGives, giftUnmark, friendGains, ownNode, pad, ownPicture, menuPicture, pictureSlot, denyCostume, simulatedHair, room, keepLoaded, holdLibraries, die, pause, save, savePart, level, story, watch, ownAsks, mayLeave, ledges
};
enum class Target : uint8_t { enemy, friendly, home };

struct Command {
    const char* name;
    const char* args;  // n number, m number from 0 to a million, a action, s seen value, o comparison, v number or seen value, t target, l level name, w rest of the line; the ones after ? may be missing
    Do what;
};
struct ActionName { const char* name; int action; };
struct Line {
    int number;  // in the file
    const Command* command;
    double value[kArgs];
    int count;      // of values given
    int action;
    int seen;       // index into the host's names
    bool change;    // "+name": since the last mark
    int against;    // index of the value compared with, -1 for the number
    char compare;   // < > = !
    Target target;
    size_t partner; // repeat and end: the other one; leave-if: the end
    char text[kNoteLength];
};

class Host {
public:
    virtual ~Host() = default;
    virtual const char* const* SeenNames() const = 0;  // ends with nullptr
    virtual double See(int index) = 0;
    // Called every tick until it returns true. elapsed: ms since the first call, 0 only in
    // that call though the clock may stand still for several ticks. Sets problem when it cannot be done.
    virtual bool Carry(const Line& line, uint32_t elapsed, const char** problem) = 0;
};

class Runner {
public:
    // False with a failure text that names the line.
    bool Load(const char* text, const Host& host);
    void Step(uint32_t now, Host& host);
    bool finished() const { return finished_; }
    bool failed() const { return failed_; }
    const char* failure() const { return failure_; }
    const char* lines() const { return report_; }
    void Fail(const char* what);  // at the line being played
    // The line being played, for the log.
    const Line* current() const { return !finished_ && at_ < count_ ? &lines_[at_] : nullptr; }

private:
    bool Parse(char* text, Line& line, const Host& host);
    bool Refuse(int number, const char* why, const char* word);
    double Value(const Line& line, Host& host);
    double Wanted(const Line& line, Host& host);
    __attribute__((format(printf, 2, 3))) void Report(const char* format, ...);

    Line lines_[kLines];
    size_t count_ = 0, at_ = 0;
    int rounds_[kLines]{};
    double marked_[kNames]{};
    bool entered_ = false, finished_ = false, failed_ = false;
    uint32_t enteredAt_ = 0;
    char report_[16384] = "", failure_[300] = "";
};

}  // namespace script
