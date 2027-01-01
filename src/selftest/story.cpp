#include "selftest/story.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine/engine.h"
#include "features/forced_scene.h"
#include "features/items.h"
#include "features/level_pieces.h"
#include "features/npcs.h"
#include "features/scenes.h"
#include "features/script_nodes.h"
#include "platform/log.h"
#include "selftest/sceneprobe.h"
#include "selftest/selftest.h"
#include "selftest/stage.h"
#include "selftest/witness.h"

namespace story {
namespace {

using coop::LayerSet;
using coop::SceneKey;
using pieces::Kind;

constexpr uint32_t kSettleMs = 500, kLoadMs = 10000, kStepMs = 3000, kStateMs = 3000, kFileMs = 20000, kSelfMs = 6000;
constexpr int kSignal = 1, kNumber = 5, kKindClean = 2;

Entry g_list[160];
size_t g_count;
struct Start { uint32_t level, checkpoint, unit; LayerSet on, off; } g_starts[900];  // what the checkpoint's state surely switches
size_t g_startCount;

struct Ledger {
    uint32_t unit;
    LayerSet set, on;             // switched by scripts, and how last
    LayerSet everOn, everOff;
    uint32_t wrongSince;
    bool told;
} g_ledger[64];
size_t g_units;
bool g_coming, g_clean, g_checked, g_lent, g_film;
uint32_t g_heldAt;
constexpr uint32_t kHeldMs = 500, kHurtFrom = 0x150;  // of a health part: the game time from which she can be hurt, -1 never
uint32_t g_checkpoint, g_arrivedAt, g_backAt;
int g_faults;

const Entry* g_entry;
const Try* g_try;
int g_next;
uint32_t g_firedAt, g_askedBefore, g_loadingAt;
bool g_reached[sizeof Try::event / sizeof *Try::event], g_fired[sizeof g_reached];
LayerSet g_stood;  // pieces seen while the scene played
bool g_playing, g_short;

void Broken(const char* what) { ++g_faults; Log("story: FAULT, %s", what); }

bool Words(const char*& at, LayerSet& out) {
    int used = 0;
    if (sscanf(at, " %x %x %x %x%n", &out.bits[0], &out.bits[1], &out.bits[2], &out.bits[3], &used) != 4) return false;
    at += used;
    return true;
}
void Load() {
    static bool loaded;
    if (loaded) return;
    loaded = true;
    static char text[1 << 18];
    selftest::ReadBeside(L"trcoop-selftest-story.txt", text, sizeof text);
    Entry* entry = nullptr;
    for (char* line = strtok(text, "\r\n"); line; line = strtok(nullptr, "\r\n")) {
        unsigned a, b, c;
        int used = 0;
        char found[12], level[48];
        if (sscanf(line, "scene %u %u %*u %11s %47s", &a, &b, found, level) == 4) {
            entry = g_count < sizeof g_list / sizeof *g_list ? &g_list[g_count++] : nullptr;
            if (!entry) { Log("story: too many scenes in the list"); return; }
            *entry = {};
            entry->key = {a, b};
            strcpy(entry->found, found);
            strcpy(entry->level, level);
        } else if (entry && entry->tries < 3 && sscanf(line, "try %u%n", &a, &used) == 1) {
            Try& t = entry->at[entry->tries++];
            t = {};
            t.checkpoint = a;
            const char* at = line + used;
            if (sscanf(at, " %u%n", &t.owner, &used) != 1) continue;
            for (at += used; t.events < int(sizeof t.event / sizeof *t.event) && sscanf(at, " %u:%u:%u%n", &a, &b, &c, &used) == 3; at += used) {
                const bool hers = at[used] == 'p';
                used += hers;
                t.event[t.events++] = {uint16_t(a), uint16_t(b), uint16_t(c), hers};
            }
        } else if (entry && !strncmp(line, "items", 5)) {
            for (const char* at = line + 5; entry->things < 7 && sscanf(at, " %u:%u%n", &a, &b, &used) == 2; at += used) entry->thing[entry->things++] = {a, b};
        } else if (entry && sscanf(line, "looks %u", &a) == 1) {
            entry->looks = int(a);
        } else if (char side[8]; entry && entry->others < 2 && sscanf(line, "other %u %7s %u", &a, side, &b) == 3) {
            entry->other[entry->others++] = {a, b, side[0] == 'a'};
        } else if (const char* at = line + 6; entry && !strncmp(line, "actors", 6)) {
            Words(at, entry->actors);
        } else if (Start s{}; sscanf(line, "start %u %u %u%n", &s.level, &s.checkpoint, &s.unit, &used) == 3) {
            at = line + used;
            if (g_startCount == sizeof g_starts / sizeof *g_starts) { Log("story: too many starts in the list"); return; }
            if (Words(at, s.on) && Words(at, s.off)) g_starts[g_startCount++] = s;
        }
    }
    Log("story: %u scenes, %u starts", unsigned(g_count), unsigned(g_startCount));
}

Ledger* Of(uint32_t unit) {
    for (size_t i = 0; i < g_units; ++i) if (g_ledger[i].unit == unit) return &g_ledger[i];
    if (g_units == sizeof g_ledger / sizeof *g_ledger) { Broken("the scripts switch pieces of too many units"); return nullptr; }
    g_ledger[g_units] = {};
    g_ledger[g_units].unit = unit;
    return &g_ledger[g_units++];
}
// The pieces a unit shows when nothing has switched any.
LayerSet Defaults(uintptr_t data) {
    LayerSet out{};
    out.Set(-1, true);
    const uint32_t list = engine::Get<uint32_t>(data + 0xdac);
    const int count = engine::Get<int>(data + 0xdb4);
    for (int i = 0; i < count && i < coop::kLayerMax; ++i) if (engine::Get<uint8_t>(list + uint32_t(i) * 0x18 + 4)) out.Set(i, true);
    return out;
}
// False: nothing can be said of this unit now.
bool PiecesOf(uint32_t unit, uintptr_t data, const Ledger& l, LayerSet& shown, LayerSet& wanted) {
    LayerSet ready{};
    if (!pieces::ReadLayers(unit, Kind::shown, shown) || !pieces::ReadLayers(unit, Kind::ready, ready)) return false;
    const LayerSet first = Defaults(data);
    for (int i = 0; i < 4; ++i) wanted.bits[i] = (first.bits[i] & ~l.set.bits[i]) | (l.on.bits[i] & l.set.bits[i]);
    return true;
}
void CheckUnit(uint32_t unit, uintptr_t data) {
    LayerSet shown{}, wanted{};
    Ledger* l = Of(unit);
    if (!l || !PiecesOf(unit, data, *l, shown, wanted)) return;
    if (!memcmp(&shown, &wanted, sizeof shown)) { l->wrongSince = 0; l->told = false; return; }
    if (!l->wrongSince) l->wrongSince = stage::now;
    if (stage::now - l->wrongSince < kSettleMs || l->told) return;
    l->told = true;
    for (int k = -1; k < coop::kLayerMax; ++k)
        if (shown.Has(k) != wanted.Has(k)) Log("story: level piece %u:%d %s", unit, k, wanted.Has(k) ? "is missing" : "does not belong there");
    Broken("the level shows other pieces than its story gives");
}
// What no condition can have kept from being switched.
void CheckStart() {
    g_checked = true;
    int known = 0;
    for (size_t i = 0; i < g_startCount; ++i) {
        const Start& s = g_starts[i];
        if (s.level != stage::unit || s.checkpoint != g_checkpoint) continue;
        const Ledger* l = Of(s.unit);
        for (int k = -1; l && k < coop::kLayerMax; ++k) {
            const bool on = s.on.Has(k);
            if (!on && !s.off.Has(k)) continue;
            ++known;
            if ((on ? l->everOn : l->everOff).Has(k)) continue;
            Log("story: the state of checkpoint %u did not switch %u:%d %s", g_checkpoint, s.unit, k, on ? "on" : "off");
            Broken("the level did not begin in the state of the checkpoint");
        }
    }
    for (size_t i = 0; i < g_units; ++i) {
        const Ledger& l = g_ledger[i];
        Log("story: scripts switched of unit %u %08x %08x %08x %08x, on %08x %08x %08x %08x", l.unit, l.set.bits[0], l.set.bits[1], l.set.bits[2], l.set.bits[3], l.on.bits[0], l.on.bits[1], l.on.bits[2], l.on.bits[3]);
    }
    Log("story: began at checkpoint %u, %d switches of its state are certain", g_checkpoint, known);
}

uint32_t Inputs(uint32_t owner, uint32_t node) {
    const uintptr_t at = script_nodes::OfScript(owner, node);
    return at ? engine::Get<uint32_t>(at + 0x14) : 0;
}
bool FileIsThere(SceneKey key, bool load) {
    const uintptr_t reference = engine::fn::SceneReference(key.unit, key.cine);
    if (!reference) return false;
    uintptr_t stream = engine::StreamOf(reference);
    if (!stream && load) { engine::fn::LoadScene(reference, false); stream = engine::StreamOf(reference); }
    const bool there = stream && engine::StreamState(stream) >= engine::kStreamReady;
    if (!load) forced::Release(reference);  // the loading one is kept: the game drops a scene nobody refers to
    return there;
}

}  // namespace

const Entry* Find(const char* level, uint32_t cine) {
    Load();
    for (size_t i = 0; i < g_count; ++i) if (g_list[i].key.cine == cine && !strcmp(g_list[i].level, level)) return &g_list[i];
    return nullptr;
}

void LogMissing() {
    engine::AnyScene([](uintptr_t handler, uintptr_t stream) {
        Log("story: a scene of %d actors, stream state %d, file read %d, may play %d", engine::ActorCount(handler), engine::StreamState(stream), engine::SceneIsRead(handler), engine::SceneIsRead(handler) && engine::fn::SceneCanPlay(handler));
        const auto byte = [stream](uint32_t at) { return engine::Get<uint8_t>(stream + at); };
        Log("story: its stream: to be played %d, reads %d, splices %d, voice busy %d, starves %d, sound %x, other file %x, waits %.1f s, step %d", byte(0x3cf8), byte(0x3cf9), byte(0x3ce8), byte(0x3cff), byte(0x3cfb), engine::Get<uint32_t>(stream + 0x3cec), engine::Get<uint32_t>(stream + 0x3d14), double(engine::Get<float>(stream + 0x1e7c)), engine::Get<int>(stream + 0x8c));
        for (int i = 0; engine::SceneIsRead(handler) && i < engine::ActorCount(handler) && i < 32; ++i) {
            const uintptr_t entry = engine::ActorEntry(handler, i);
            const int id = engine::Get<int>(entry), thing = engine::Get<int>(entry + 4);
            if (id >= 0 ? !engine::FindInstance(uint32_t(id)) : id == -1 && !engine::fn::SceneThing(-1, thing))
                Log("story: it lacks %s %d", id < 0 ? "Lara's thing" : "actor", id < 0 ? thing : id);
        }
        return false;
    });
}

void ShowActors(const Entry& entry) {
    LayerSet shown{};
    const uint32_t unit = entry.key.unit;
    if (!pieces::ReadLayers(unit, Kind::shown, shown)) return;
    for (int k = 0; k < coop::kLayerMax; ++k) {
        if (const Ledger* l = Of(unit); !l || !entry.actors.Has(k) || shown.Has(k) || l->on.Has(k)) continue;
        Log("story: the test switched on piece %u:%d, where actors stand and which no checkpoint shows", unit, k);
        pieces::Switch(unit, k, coop::LayerLoan::Do::on);
        Switched(unit, k, true);
        witness::StartsNow();
    }
}

int LeaveFor(uint32_t checkpoint) {
    Load();
    engine::fn::StartAtCheckpoint(int(checkpoint));
    g_coming = true;
    g_faults = 0;
    g_checkpoint = checkpoint;
    return kKindClean;
}
bool Clean() { return g_clean; }
bool Arrived() {
    g_coming = false;
    g_clean = true;
    g_checked = false;
    g_arrivedAt = stage::now;
    return engine::fn::PlacementOf(int(stage::unit), int(g_checkpoint)) != 0;
}

void GiveThings(const Entry& entry) {
    // A clean start gives what the level gives. The rest she has from levels before it, or from play that is skipped here.
    for (int i = 0; i < entry.things; ++i) {
        if (items::Has(entry.thing[i].type)) continue;
        Log("story: she gets object %u, which the scene puts in her hands", entry.thing[i].object);
        engine::fn::AddItem(engine::Get<uint32_t>(engine::LaraPlayer() + 0x2310), int(entry.thing[i].object), 1, 0, true);
    }
}
void Begin(const Entry& entry, int attempt, bool shortWay) {
    GiveThings(entry);
    g_entry = &entry;
    g_try = &entry.at[attempt];
    g_short = shortWay;
    if (shortWay) Log("story: the short way in, the event nearest to the scene first");
    g_next = 0;
    g_firedAt = stage::now;
    g_loadingAt = 0;
    memset(g_reached, 0, sizeof g_reached);
    memset(g_fired, 0, sizeof g_fired);
    g_askedBefore = scenes::Asked().times;
    g_stood = {};
    g_playing = false;
}
void SkipFilm() {
    if (!engine::fn::FilmPlays()) { g_film = false; return; }
    if (!g_film) Log("story: a film is skipped");
    g_film = true;
    g_firedAt = stage::now;
    engine::fn::StopFilm();
}
void Guard() {
    const uintptr_t lara = engine::LaraInstance(), health = lara ? engine::fn::HealthOf(lara) : 0;
    if (health) *reinterpret_cast<int*>(health + kHurtFrom) = -1;
    if (!lara || !npcs::InStruggle(lara)) { g_heldAt = 0; return; }
    if (!g_heldAt) g_heldAt = stage::now;
    if (stage::now - g_heldAt < kHeldMs) return;
    g_heldAt = 0;
    uintptr_t enemy = 0;
    engine::EachInstance([&](uintptr_t instance, uint16_t flags) { if (flags & engine::kNpc && !(flags & (engine::kPlayer | engine::kRemoving)) && npcs::InStruggle(instance)) enemy = instance; });
    Log("story: %s", enemy ? "who holds her is beaten" : "NOBODY HOLDS HER, and she struggles");
    if (enemy) npcs::Hurt(enemy, 1000000);
}
void Unguard() {
    const uintptr_t lara = engine::LaraInstance(), health = lara ? engine::fn::HealthOf(lara) : 0;
    if (health) *reinterpret_cast<int*>(health + kHurtFrom) = 0;
}
void Send(const Try& way, int i) {
    const auto& e = way.event[i];
    const uintptr_t node = script_nodes::OfScript(way.owner, e.node);
    Log("story: event %u:%u of script %u%s", e.node, e.output, way.owner, node ? "" : " IS NOT THERE");
    // What a player does to an object comes with that player, and later nodes read it without a check.
    const uint32_t lara = engine::InstanceId(engine::LaraInstance());
    if (node) engine::fn::SendOutput(node, e.output, e.hers ? &lara : nullptr, e.hers ? kNumber : kSignal);
}
bool Approach(const Entry& entry, int attempt, int step) {
    const Try& way = entry.at[attempt];
    int last = way.events - 1;
    while (last > 0 && !way.event[last].hers) --last;
    if (step >= last) return false;
    Send(way, step);
    return true;
}
End Fire() {
    for (int i = 0; i < g_try->events; ++i) g_reached[i] |= Inputs(g_try->owner, g_try->event[i].next) != 0;
    SceneKey runs;
    const bool scene = scenes::Playing() && sceneprobe::Running(&runs);
    if (scene && runs == g_entry->key) return End::asked;
    const bool held = scenes::Current().holding;
    if (held && scenes::Asked().key == g_entry->key) return End::asked;
    if (scene || held) { g_firedAt = stage::now; return End::goesOn; }  // many scenes follow another
    if (g_loadingAt) {
        if (!FileIsThere(g_entry->key, false)) return stage::now - g_loadingAt > kFileMs ? End::never : End::goesOn;
        Log("story: the scene's file is there, its script is asked again");
        g_loadingAt = 0;
        g_next = g_next ? g_next - 1 : 0;
        g_reached[g_short ? g_try->events - 1 - g_next : g_next] = false;
        g_firedAt = stage::now - kStepMs;
    }
    const scenes::AskedFor asked = scenes::Asked();
    if (asked.times != g_askedBefore) {
        g_askedBefore = asked.times;
        g_firedAt = stage::now;
        // On the way to it the level loads the file; here nobody has gone that way.
        if (asked.key == g_entry->key && asked.refused) { FileIsThere(asked.key, true); g_loadingAt = stage::now; }
        return End::goesOn;
    }
    if (stage::now - g_firedAt < (g_next ? kStepMs : kSelfMs)) return End::goesOn;
    const auto which = [](int step) { return g_short ? g_try->events - 1 - step : step; };
    while (g_next < g_try->events && g_reached[which(g_next)]) ++g_next;  // the script has come so far by itself
    if (g_next >= g_try->events) return stage::now - g_firedAt < 2 * kStepMs ? End::goesOn : End::never;
    Send(*g_try, which(g_next++));
    g_firedAt = stage::now;
    return End::goesOn;
}

void Switched(uint32_t unit, int layer, bool on) {
    if (!(g_clean || g_coming) || layer < -1 || layer >= coop::kLayerMax) return;
    Ledger* l = Of(unit);
    if (!l) return;
    l->set.Set(layer, true);
    l->on.Set(layer, on);
    (on ? l->everOn : l->everOff).Set(layer, true);
}
void Tick(bool paused) {
    if (!g_clean) return;
    // While the mod shows a friend's scene the pieces are the friend's; the own ones have some time to come back.
    if (forced::active() || scenes::Current().follows) { g_backAt = stage::now; g_lent = true; }
    if (g_lent && stage::now - g_backAt < kLoadMs) return;
    g_lent = false;
    // The engine removes a level piece only while the world goes on.
    if (paused) for (size_t i = 0; i < g_units; ++i) g_ledger[i].wrongSince = 0;
    else engine::AnyUnit([](uintptr_t unit) { CheckUnit(engine::Get<uint32_t>(unit), engine::DataOfUnit(unit)); return false; });
    if (!g_checked && stage::now - g_arrivedAt > kStateMs) CheckStart();
    SceneKey runs;
    const bool plays = g_entry && scenes::Playing() && sceneprobe::Running(&runs) && runs == g_entry->key;
    LayerSet shown{};
    if (plays && pieces::ReadLayers(g_entry->key.unit, Kind::shown, shown)) for (int i = 0; i < 4; ++i) g_stood.bits[i] |= shown.bits[i];
    if (g_playing && !plays) {
        if (g_entry->looks) Log("story: scripts change the looks of its actors in %d more ways, which this way in may have left out", g_entry->looks);
        for (int k = 0; k < coop::kLayerMax; ++k) if (g_entry->actors.Has(k) && !g_stood.Has(k)) {
            Log("story: piece %u:%d, in which an actor stands, never showed", g_entry->key.unit, k);
            Broken("the scene lacked a piece its actors stand in");
        }
        g_entry = nullptr;
    }
    g_playing = plays;
}
void LevelLeft() {
    g_clean = false;
    g_entry = nullptr;
    g_playing = false;
    g_lent = false;
    g_units = 0;  // the next level switches its own only after this
}
bool PiecesBack() {
    return !g_clean || !engine::AnyUnit([](uintptr_t at) {
        LayerSet shown{}, wanted{};
        const uint32_t unit = engine::Get<uint32_t>(at);
        const Ledger* l = Of(unit);
        return l && !l->told && PiecesOf(unit, engine::DataOfUnit(at), *l, shown, wanted) && memcmp(&shown, &wanted, sizeof shown);
    });
}
int Faults() { return g_faults; }

}  // namespace story
