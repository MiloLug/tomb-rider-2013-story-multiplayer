#include "selftest/script.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace script {
namespace {

constexpr Command kCommands[] = {
    {"wait", "m", Do::wait}, {"until", "sovm", Do::until}, {"expect", "sov", Do::expect}, {"show", "s", Do::show}, {"mark", "", Do::mark},
    {"note", "w", Do::note}, {"repeat", "m", Do::repeat}, {"end", "", Do::end}, {"leave-if", "sov", Do::leaveIf},
    {"walk", "nm", Do::walk}, {"go", "nn?m", Do::go}, {"face", "n", Do::face}, {"place", "nn?n", Do::place},
    {"press", "a?m", Do::press}, {"hold", "a", Do::hold}, {"release", "a", Do::release},
    {"look", "n?n", Do::look}, {"look-at", "t", Do::lookAt}, {"aim", "t?n", Do::aim},
    {"friend", "n", Do::chooseFriend}, {"friend-joins", "", Do::friendJoins}, {"friend-leaves", "", Do::friendLeaves}, {"friend-at", "nn?n", Do::friendAt}, {"friend-late", "m", Do::friendLate},
    {"friend-hurts", "n", Do::friendHurts}, {"friend-kills", "", Do::friendKills}, {"friend-scene", "n", Do::friendScene}, {"friend-scene-raw", "mm", Do::friendSceneRaw}, {"friend-scene-ends", "", Do::friendSceneEnds},
    {"friend-asks", "n", Do::friendAsks}, {"friend-looks", "nnnn", Do::friendLooks}, {"friend-dies", "", Do::friendDies}, {"friend-reloads", "", Do::friendReloads}, {"friend-quiet", "m", Do::friendQuiet}, {"friend-climbs", "n", Do::friendClimbs}, {"friend-walks", "nn", Do::friendWalks}, {"friend-locks", "n", Do::friendLocks}, {"friend-busy", "n", Do::friendBusy}, {"friend-follows", "", Do::friendFollows}, {"friend-waits", "n", Do::friendWaits}, {"friend-point", "n", Do::friendPoint}, {"friend-away", "n", Do::friendAway}, {"friend-draws", "n", Do::friendDraws},
    {"enemy", "?n", Do::enemy}, {"enemy-at", "nn", Do::enemyAt}, {"same-enemy", "", Do::sameEnemy}, {"hurt", "n", Do::hurt},
    {"ask-scene", "n", Do::askScene}, {"ask-scene-now", "n?n", Do::askSceneNow}, {"drop-scene", "", Do::dropScene}, {"lock-walking", "n", Do::lockWalking}, {"wear", "nn", Do::wear}, {"friend-wears", "nn", Do::friendWears}, {"friend-wears-object", "n", Do::friendWearsObject}, {"friend-dirt", "n", Do::friendDirt}, {"friend-piece", "mnn", Do::friendPiece}, {"friend-swap", "nnn", Do::friendSwap}, {"friend-actor-dirt", "n", Do::friendActorDirt}, {"friend-bone-dirt", "nn?n", Do::friendBoneDirt}, {"actor-bone-dirt", "nn?n", Do::actorBoneDirt}, {"actor-looks", "nnn", Do::actorLooks}, {"own-swap", "nn", Do::ownSwap}, {"friend-scene-version", "n", Do::friendSceneVersion}, {"friend-picture", "mnm?m", Do::friendPicture}, {"friend-hair", "n", Do::friendHair}, {"own-hair", "mm", Do::ownHair}, {"friend-node", "nm?mn", Do::friendNode}, {"friend-nodes-over", "", Do::friendNodesOver}, {"friend-holds", "nm?nm", Do::friendHolds}, {"friend-hangs", "nn?n", Do::friendHangs}, {"friend-rope", "mmm", Do::friendRope}, {"give-item", "m", Do::giveItem}, {"node-in", "nnn", Do::nodeIn}, {"node-out", "nnn", Do::nodeOut}, {"objective", "nnn", Do::objective}, {"friend-gives", "", Do::friendGives}, {"gift-unmark", "", Do::giftUnmark}, {"friend-gains", "nn", Do::friendGains}, {"own-node", "nm", Do::ownNode}, {"pad", "n", Do::pad}, {"own-picture", "mm", Do::ownPicture}, {"menu-picture", "n", Do::menuPicture}, {"picture-slot", "nn", Do::pictureSlot}, {"deny-costume", "n", Do::denyCostume}, {"simulated-hair", "n", Do::simulatedHair}, {"room", "m", Do::room}, {"keep-loaded", "m", Do::keepLoaded}, {"hold-libraries", "n", Do::holdLibraries}, {"die", "", Do::die}, {"pause", "n", Do::pause}, {"save", "", Do::save}, {"save-part", "", Do::savePart},
    {"level", "l?m", Do::level}, {"story", "lm?m", Do::story}, {"watch", "?m", Do::watch}, {"own-asks", "?mm", Do::ownAsks}, {"may-leave", "", Do::mayLeave}, {"ledges", "n", Do::ledges},
};
// Any other action goes by its number.
constexpr ActionName kActions[] = {
    {"climb-over", 110}, {"crouch", 111}, {"drop", 114}, {"jump", 116}, {"roll", 118}, {"sprint", 120}, {"interact", 123}, {"axe", 135},
    {"melee", 153}, {"aim", 167}, {"holster", 168}, {"bow-charge", 170}, {"bow-pull", 171}, {"bow-release", 173}, {"fire", 176}, {"reload", 179}, {"evade", 184},
    {"bow", 226}, {"gun", 227}, {"instinct", 489}, {"next-weapon", 508},
};
constexpr int kActionLimit = 532;
constexpr double kMost = 1e6;  // of milliseconds and rounds

char* Word(char*& rest) {
    rest += strspn(rest, " \t");
    char* word = rest;
    rest += strcspn(rest, " \t");
    if (*rest) *rest++ = 0;
    return word;
}
bool Number(const char* word, double& out) {
    char* end;
    out = strtod(word, &end);
    return end != word && !*end && isfinite(out);
}
int NameIndex(const Host& host, const char* word) {
    for (int i = 0; host.SeenNames()[i]; ++i) if (!strcmp(host.SeenNames()[i], word)) return i;
    return -1;
}
bool Holds(double seen, char compare, double wanted) {
    return compare == '<' ? seen < wanted : compare == '>' ? seen > wanted : (fabs(seen - wanted) < .001) == (compare == '=');
}

}  // namespace

bool Runner::Refuse(int number, const char* why, const char* word) {
    snprintf(failure_, sizeof failure_, "line %d: %s '%.40s'", number, why, word);
    finished_ = failed_ = true;
    return false;
}

bool Runner::Parse(char* text, Line& line, const Host& host) {
    char* rest = text;
    const char* name = Word(rest);
    for (const auto& c : kCommands) if (!strcmp(c.name, name)) line.command = &c;
    if (!line.command) return Refuse(line.number, "unknown command", name);
    bool optional = false;
    for (const char* a = line.command->args; *a; ++a) {
        if (*a == '?') { optional = true; continue; }
        if (*a == 'w') { rest += strspn(rest, " \t"); snprintf(line.text, sizeof line.text, "%s", rest); return true; }
        const char* word = Word(rest);
        if (!*word) return optional || Refuse(line.number, "something is missing after", name);
        if (*a == 'l') {
            if (strlen(word) >= sizeof line.text || strspn(word, "abcdefghijklmnopqrstuvwxyz0123456789_") != strlen(word)) return Refuse(line.number, "not a level name:", word);
            snprintf(line.text, sizeof line.text, "%s", word);
            continue;
        }
        if (*a == 'v') line.against = NameIndex(host, word);
        if (*a == 'n' || *a == 'm' || *a == 'v') {
            if (!(*a == 'v' && line.against >= 0) && !Number(word, line.value[line.count])) return Refuse(line.number, "not a number:", word);
            if (*a == 'm' && (line.value[line.count] < 0 || line.value[line.count] > kMost)) return Refuse(line.number, "not from 0 to 1000000:", word);
            ++line.count;
        } else if (*a == 'o') {
            if (strlen(word) != 1 || !strchr("<>=!", *word)) return Refuse(line.number, "not one of < > = !:", word);
            line.compare = *word;
        } else if (*a == 'a') {
            double number = -1;
            for (const auto& known : kActions) if (!strcmp(known.name, word)) number = known.action;
            if (number < 0 && !Number(word, number)) return Refuse(line.number, "unknown action", word);
            if (number < 0 || number >= kActionLimit || number != floor(number)) return Refuse(line.number, "no such action:", word);
            line.action = int(number);
        } else if (*a == 't') {
            if (!strcmp(word, "enemy")) line.target = Target::enemy;
            else if (!strcmp(word, "friend")) line.target = Target::friendly;
            else if (!strcmp(word, "home")) line.target = Target::home;
            else return Refuse(line.number, "not one of enemy, friend, home:", word);
        } else {
            line.change = *word == '+';
            word += line.change;
            line.seen = NameIndex(host, word);
            if (line.seen < 0) return Refuse(line.number, "nothing called", word);
        }
    }
    const char* extra = Word(rest);
    return !*extra || Refuse(line.number, "too much:", extra);
}

bool Runner::Load(const char* text, const Host& host) {
    size_t names = 0;
    while (host.SeenNames()[names]) ++names;
    if (names > sizeof marked_ / sizeof *marked_) return Refuse(0, "too many names of the host", "");
    size_t open[8], depth = 0;
    for (int number = 1; *text; ++number) {
        char line[200];
        const size_t length = strcspn(text, "\r\n");
        if (length >= sizeof line) return Refuse(number, "too long", "");
        memcpy(line, text, length);
        line[length] = 0;
        text += length;
        if (*text == '\r') ++text;
        if (*text == '\n') ++text;
        if (char* comment = strchr(line, '#')) *comment = 0;
        if (!line[strspn(line, " \t")]) continue;
        if (count_ == kLines) return Refuse(number, "too many lines", "");
        Line& l = lines_[count_] = {};
        l.number = number;
        l.against = -1;
        if (!Parse(line, l, host)) return false;
        if (l.command->what == Do::repeat) {
            if (depth == sizeof open / sizeof *open) return Refuse(number, "too deep", "repeat");
            open[depth++] = count_;
        } else if (l.command->what == Do::end) {
            if (!depth) return Refuse(number, "nothing to close with", "end");
            l.partner = open[--depth];
            lines_[l.partner].partner = count_;
            for (size_t i = l.partner + 1; i < count_; ++i) if (lines_[i].command->what == Do::leaveIf && !lines_[i].partner) lines_[i].partner = count_;
        } else if (l.command->what == Do::leaveIf && !depth) {
            return Refuse(number, "nothing to leave with", "leave-if");
        }
        ++count_;
    }
    if (depth) return Refuse(lines_[open[depth - 1]].number, "no end for", "repeat");
    return count_ || Refuse(0, "empty script", "");
}

void Runner::Report(const char* format, ...) {
    const size_t used = strlen(report_);
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(report_ + used, sizeof report_ - used, format, args);
    va_end(args);
    if (n < 0 || size_t(n) >= sizeof report_ - used) Fail("the report is full");
}

void Runner::Fail(const char* what) {
    if (finished_) return;
    finished_ = failed_ = true;
    if (at_ < count_) snprintf(failure_, sizeof failure_, "line %d, %s: %s", lines_[at_].number, lines_[at_].command->name, what);
    else snprintf(failure_, sizeof failure_, "%s", what);
}

double Runner::Wanted(const Line& line, Host& host) { return line.against < 0 ? line.value[0] : host.See(line.against); }
double Runner::Value(const Line& line, Host& host) { return host.See(line.seen) - (line.change ? marked_[line.seen] : 0); }

void Runner::Step(uint32_t now, Host& host) {
    // Commands that take no time follow each other within a tick; a loop of them must not hang the game.
    for (int n = 0; n < 50 && !finished_; ++n) {
        if (at_ == count_) { finished_ = true; return; }
        const Line& line = lines_[at_];
        const bool first = !entered_;
        if (first) { entered_ = true; enteredAt_ = now; }
        const uint32_t elapsed = now - enteredAt_;
        size_t next = at_ + 1;
        switch (line.command->what) {
        case Do::wait: if (elapsed < line.value[0]) return; break;
        case Do::until: case Do::expect: {
            const double seen = Value(line, host), wanted = Wanted(line, host);
            const bool good = Holds(seen, line.compare, wanted), wait = line.command->what == Do::until;
            if (!good && wait && elapsed < line.value[1]) return;
            char text[160];
            snprintf(text, sizeof text, "%s%s is %.1f, wanted %c %.1f", line.change ? "+" : "", host.SeenNames()[line.seen], seen, line.compare, wanted);
            if (!good) { Fail(text); return; }
            Report("STEP line-%d PASS %s, after %u ms\n", line.number, text, unsigned(elapsed));
            break;
        }
        case Do::show: Report("NOTE line %d: %s%s is %.1f\n", line.number, line.change ? "+" : "", host.SeenNames()[line.seen], Value(line, host)); break;
        case Do::mark: for (int i = 0; host.SeenNames()[i]; ++i) marked_[i] = host.See(i); break;
        case Do::note: Report("NOTE %s\n", line.text); break;
        case Do::repeat: rounds_[at_] = int(line.value[0]); if (rounds_[at_] < 1) next = line.partner + 1; break;
        case Do::leaveIf: if (Holds(Value(line, host), line.compare, Wanted(line, host))) next = line.partner + 1; break;
        case Do::end: if (--rounds_[line.partner] > 0) next = line.partner + 1; break;
        default: {
            const char* problem = nullptr;
            const bool done = host.Carry(line, first || elapsed ? elapsed : 1, &problem);
            if (problem) { Fail(problem); return; }
            if (!done) return;
        }
        }
        if (finished_) return;
        at_ = next;
        entered_ = false;
    }
}

}  // namespace script
