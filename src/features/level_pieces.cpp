#include "features/level_pieces.h"

#include <string.h>

#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"

namespace pieces {
namespace {

using namespace engine;

constexpr uint32_t kLayersMs = 5000;  // a piece that never loads must not keep the scene from starting

coop::LayerLoan g_loan;
uint32_t g_loanAt;                          // of its start, later of its return
float g_loanStood[3];                       // where Lara stood on her own ground
struct FriendLayers { uint32_t unit; coop::LayerSet layers; } g_friendLayers;
uint32_t g_markedAt;
bool g_arrived, g_ordered;
uint32_t g_borrowed[2048];  // objects standing in the added pieces
size_t g_borrowedCount;
bool g_loanInDoubt;  // play stopped: the level may have been loaded again

uintptr_t UnitOf(uint32_t id) { return Function<uintptr_t (__cdecl*)(uint32_t)>(0x316ad0)(id); }
void* Manager() { return Function<void* (__cdecl*)()>(0x322e90)(); }
void OrderLayers(bool off) {
    if (!Manager()) return;
    g_loan.Orders([](int layer, coop::LayerLoan::Do what) {
        g_ordered = true;
        Switch(g_loan.unit(), layer, what);
        Log("scenes: level piece %d %s", layer, what == coop::LayerLoan::Do::on ? "on" : "off");
    }, off);
}
// Whether all pieces are there, or also gone; true as well when it takes too long.
bool LayersDone(uint32_t now, bool (coop::LayerLoan::*done)(const coop::LayerSet&, const coop::LayerSet&) const) {
    if (!g_loan.active() || now - g_loanAt > kLayersMs) return true;
    coop::LayerSet shown{}, ready{};
    return !pieces::ReadLayers(g_loan.unit(), Kind::shown, shown) || !pieces::ReadLayers(g_loan.unit(), Kind::ready, ready) || (g_loan.*done)(shown, ready);
}
// The copy of the last save the game keeps in memory: a list of blocks.
uint8_t* KeptSave(size_t& size) {
    const uintptr_t save = Get<uint32_t>(Base() + 0x1cdec40);
    size = save ? Get<uint32_t>(save + 0x2148) : 0;
    if (size > 1294000) size = 0;
    return reinterpret_cast<uint8_t*>(save + 0x214c);
}
void BorrowLayers(uint32_t id, uint32_t now) {
    if (!g_friendLayers.layers.bits[0] || g_friendLayers.unit != id) return;
    // Until the own pieces are back, what is shown is not what the player owns.
    if (g_loan.active()) return;
    coop::LayerSet own{}, loaded{};
    const uintptr_t unit = UnitOf(id);
    if (!unit || !pieces::ReadLayers(id, Kind::shown, own) || !pieces::ReadLayers(id, Kind::loaded, loaded)) return;
    g_loan.Begin(id, Count(id), own, loaded, g_friendLayers.layers);
    g_borrowedCount = 0;  // a reload ends a loan without a return
    g_ordered = true;
    g_loanAt = now;
    coop::Snapshot local;
    game::ReadSnapshot(reinterpret_cast<uint8_t*>(Base()), &local);
    memcpy(g_loanStood, local.position, sizeof g_loanStood);
    size_t size;
    const uint8_t* save = KeptSave(size);
    g_loan.Remember(save, size);
    OrderLayers(false);
}
void ListBorrowed() {
    g_ordered = false;
    g_borrowedCount = 0;
    const uintptr_t unit = UnitOf(g_loan.unit()), placed = unit ? Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x30) : 0;
    const uint32_t count = placed ? Get<uint32_t>(placed + 0x14) : 0, list = placed ? Get<uint32_t>(placed + 0x18) : 0;
    struct Placed { uint32_t id; uint8_t unused[0xb8 - 0x5c]; int layer; };  // of an intro, from +0x58
    uint32_t block[256];
    for (uint32_t i = 0; i < count && i < 20000; ++i) {
        if (i % 256 == 0) {
            const uint32_t left = count - i;
            if (!ReadBytes(nullptr, list + i * 4, block, (left < 256 ? left : 256) * 4)) return;
        }
        Placed intro;
        if (!Read(block[i % 256] + 0x58, intro) || intro.layer < 0 || intro.layer >= coop::kLayerMax || !g_loan.Added(intro.layer)) continue;
        if (g_borrowedCount == sizeof g_borrowed / sizeof *g_borrowed) { Log("scenes: too many objects in the borrowed pieces"); return; }
        g_borrowed[g_borrowedCount++] = intro.id;
    }
    Log("scenes: %u of %u objects stand in the borrowed pieces", unsigned(g_borrowedCount), count);
}
// What stands in the friend's pieces belongs to another point of the story: its state must not reach the save.
void MarkBorrowed(uint32_t now) {
    g_markedAt = now;
    if (g_ordered) ListBorrowed();
    for (size_t i = 0; i < g_borrowedCount; ++i)
        if (const uintptr_t born = FindInstance(g_borrowed[i])) KeepFromSave(born);
}
void ReturnLayers(uint32_t now) {
    if (!g_loan.active() || g_loan.returning()) return;
    MarkBorrowed(now);
    g_loan.Return();
    g_loanAt = now;
    OrderLayers(false);
}
// The game may save at any time, a checkpoint within one frame. The copy it keeps gets the own pieces and is written again.
void WriteOwnPieces() {
    const uintptr_t manager = Get<uint32_t>(Base() + 0x1ddbc2c);
    size_t size;
    uint8_t* save = KeptSave(size);
    if (!manager || !g_loan.Correct(save, size)) return;
    Log("scenes: saved during the scene, own level pieces put into the save");
    Function<void (__thiscall*)(uintptr_t, bool)>(0x33fd30)(manager, true);
}
// Her ground may be one of the pieces that are off before the scene has begun and right after it.
void KeepStanding(const coop::SceneInput& in) {
    const uintptr_t lara = LaraInstance();
    if (!lara || in.dead || !coop::NearHome(g_loanStood, in.position)) return;
    Place(lara, {g_loanStood[0], g_loanStood[1], g_loanStood[2], 0});
}

}  // namespace

void SetFriends(uint32_t unit, const coop::LayerSet& layers) { g_friendLayers = {unit, layers}; }
void ForgetFriends() { g_friendLayers = {}; }

void Prepare(uint32_t unit, bool wanted, uint32_t now) {
    if (g_loan.active() && (!wanted || g_loan.unit() != unit)) ReturnLayers(now);  // left over from the scene before
    else if (wanted) BorrowLayers(unit, now);
}

bool Ready(uint32_t now) {
    if (g_loan.returning() || !LayersDone(now, &coop::LayerLoan::Arrived)) return false;
    if (g_loan.active()) { MarkBorrowed(now); OrderLayers(true); }
    return true;
}

void PlayStopped() { g_loanInDoubt = true; }

// Play goes on after a stop. After a reload the pieces come from the save, where they are the own ones.
void PlayGoesOn(uint32_t now) {
    if (!g_loanInDoubt) return;
    g_loanInDoubt = false;
    if (!g_loan.active()) return;
    coop::LayerSet shown{};
    if (pieces::ReadLayers(g_loan.unit(), Kind::shown, shown) && g_loan.InPlace(shown)) { ReturnLayers(now); return; }
    Log("scenes: the level was loaded again, its pieces come from the save");
    g_loan.Drop();
}

void CorrectSave(bool playing) {
    // The first update without play may follow a save of a level change. Later the kept save may be another one, just loaded.
    static bool played;
    if (g_loan.active() && !g_loanInDoubt && (playing || played)) WriteOwnPieces();
    played = playing;
}

void Update(const coop::SceneInput& in, State state) {
    if (!in.playing) return;
    if (!g_loan.active()) return;
    if (g_loan.returning() || !state.forced || state.pending) KeepStanding(in);
    if (!g_loan.returning()) {
        if (!state.forced) { ReturnLayers(in.now); return; }
        const bool changed = g_friendLayers.unit == g_loan.unit() && state.watching && g_loan.Follow(g_friendLayers.layers);
        if (changed) g_loanAt = in.now;
        // While the pieces load, a save could come between the birth of an object and the next mark.
        const bool arrived = LayersDone(in.now, &coop::LayerLoan::Arrived);
        if (changed || in.now - g_markedAt > 250 || !arrived || !g_arrived) MarkBorrowed(in.now);
        g_arrived = arrived;
        OrderLayers(!state.pending);
        return;
    }
    OrderLayers(LayersDone(in.now, &coop::LayerLoan::Arrived));
    if (!LayersDone(in.now, &coop::LayerLoan::Settled)) return;
    Log(in.now - g_loanAt > kLayersMs ? "scenes: own level pieces are still loading, no longer waiting" : "scenes: own level pieces are back");
    g_loan.Drop();
}

bool ReadLayers(uint32_t id, Kind which, coop::LayerSet& out) {
    const uintptr_t unit = UnitOf(id);
    return unit && Read(Get<uint32_t>(unit + uint32_t(which)), out);
}
int Count(uint32_t id) {
    const uintptr_t unit = UnitOf(id);
    return unit ? Get<int>(Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x2c) + 0xdb4) : 0;
}
void Switch(uint32_t unit, int layer, coop::LayerLoan::Do what) {
    const uint32_t call = what == coop::LayerLoan::Do::on ? 0x322790 : what == coop::LayerLoan::Do::hide ? 0x323060 : 0x322ba0;
    if (void* manager = Manager()) Function<void (__thiscall*)(void*, int, int)>(call)(manager, int(unit), layer);
}

}  // namespace pieces
