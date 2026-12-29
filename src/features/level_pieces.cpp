#include "features/level_pieces.h"

#include <string.h>

#include "engine/engine.h"
#include "engine/game.h"
#include "platform/log.h"

namespace pieces {
namespace {

using namespace engine;

constexpr uint32_t kLayersMs = 5000;  // a piece that never loads must not keep the scene from starting
constexpr int kBeginFrames = 15;       // a script switches its pieces in the first moments of a scene, and they take time to load
constexpr int kReturns = 3;           // times the own pieces are ordered again
constexpr int kBatch = 256;           // changes of pieces the game takes in one frame; it forgets the others

struct Loan {
    coop::LayerLoan layers;
    uint32_t since;    // the return, or its latest repeat
    int repeats;
    bool inDoubt;      // play stopped: the level may have been loaded again
} g_loans[coop::kUnitMax];
uint32_t g_start, g_wantedAt;  // the scene start that waits for pieces, and since when
float g_loanStood[3];     // where Lara stood on her own ground
struct Told { uint64_t peer; coop::SceneQueue<coop::PiecesEvent, 32> of; } g_told[coop::kMaxPeers];
uint64_t g_follows;
coop::SceneKey g_followed;
int g_frame;
uint32_t g_markedAt;
bool g_wanted, g_arrived, g_ordered;
uint32_t g_borrowed[4096];  // objects standing in the added pieces
size_t g_borrowedCount;

uintptr_t UnitOf(uint32_t id) { return fn::UnitWithId(id); }
uintptr_t Manager() { return fn::PieceManager(); }
bool AnyLoan() {
    for (const Loan& l : g_loans) if (l.layers.active()) return true;
    return false;
}
const coop::PiecesEvent* Theirs() {
    for (Told& t : g_told) if (g_follows && t.peer == g_follows) return t.of.Soonest(g_followed, g_frame, GetTickCount());
    return nullptr;
}
Told& Of(uint64_t from) {
    Told* use = nullptr;
    for (Told& t : g_told) if (t.peer == from) use = &t;
    for (Told& t : g_told) if (!use && !t.peer) use = &t;
    if (!use) use = g_told[0].peer == g_follows ? &g_told[1] : &g_told[0];  // of friends who left
    if (use->peer != from) { use->of.Clear(); use->peer = from; }
    return *use;
}
const coop::UnitPieces* Of(const coop::PiecesEvent& pieces, uint32_t unit) {
    for (uint32_t i = 0; i < pieces.count; ++i) if (pieces.units[i].unit == unit) return &pieces.units[i];
    return nullptr;
}
bool Read(uint32_t unit, coop::LayerSet& shown, coop::LayerSet& ready) {
    return pieces::ReadLayers(unit, Kind::shown, shown) && pieces::ReadLayers(unit, Kind::ready, ready);
}
// The game keeps the pieces of a unit that is not loaded any more, and saves them.
bool ReadKept(uint32_t unit, coop::LayerSet& shown) {
    const uintptr_t manager = reinterpret_cast<uintptr_t>(Manager());
    const uint32_t count = manager ? Get<uint32_t>(manager + 0x1808) : 0;
    for (uint32_t i = 0; i < count && i < 128; ++i) {
        const uintptr_t kept = manager + 0x180c + i * 0x3c;
        if (Get<uint32_t>(kept + 4) == unit) return Get<uint8_t>(kept) && engine::Read(kept + 0xc, shown);
    }
    return false;
}
void OrderLayers(Loan& loan, bool off) {
    const uintptr_t manager = reinterpret_cast<uintptr_t>(Manager());
    if (!manager || !loan.layers.active()) return;
    const uint32_t unit = loan.layers.unit();
    loan.layers.Orders([&](int layer, coop::LayerLoan::Do what) {
        g_ordered = true;
        Switch(unit, layer, what);
        Log("scenes: level piece %u:%d %s", unit, layer, what == coop::LayerLoan::Do::on ? "on" : "off");
    }, off, kBatch - Get<int>(manager + 0x1804));
}
// A unit that is not loaded has nothing to wait for.
bool Arrived(const Loan& loan) {
    coop::LayerSet shown{}, ready{};
    return !loan.layers.active() || !Read(loan.layers.unit(), shown, ready) || loan.layers.Arrived(shown, ready);
}
void BorrowLayers() {
    const coop::PiecesEvent* theirs = Theirs();
    for (uint32_t i = 0; theirs && i < theirs->count; ++i) {
        const uint32_t unit = theirs->units[i].unit;
        Loan* use = nullptr;
        for (Loan& l : g_loans) if (l.layers.active() && l.layers.unit() == unit) use = &l;
        // Until the own pieces are back, what is shown is not what the player owns.
        if (use) continue;
        for (Loan& l : g_loans) if (!l.layers.active()) use = &l;
        coop::LayerSet own{}, loaded{};
        if (!use || !pieces::ReadLayers(unit, Kind::shown, own) || !pieces::ReadLayers(unit, Kind::loaded, loaded)) continue;
        if (!AnyLoan()) g_borrowedCount = 0;  // a reload ends a loan without a return
        *use = {};
        use->layers.Begin(unit, Count(unit), own, loaded, theirs->units[i].layers);
        g_ordered = true;
        size_t size;
        const uint8_t* save = KeptSave(size);
        use->layers.Remember(save, size);
        OrderLayers(*use, false);
    }
}
// Around the acting player another unit may be loaded than here. The game drops it again itself, once Lara is in a unit that is no neighbour of it.
void LoadNeighbours() {
    const coop::PiecesEvent* theirs = Theirs();
    for (uint32_t i = 0; theirs && i < theirs->count; ++i) {
        const uint32_t wanted = theirs->units[i].unit;
        if (fn::UnitLoads(wanted)) continue;
        AnyUnit([&](uintptr_t unit) {
            const uintptr_t terrain = Get<uint32_t>(Get<uint32_t>(unit + 0xc)), ways = Get<uint32_t>(terrain + 4);
            for (int w = 0; w < Get<int16_t>(terrain + 2); ++w) {
                const uintptr_t way = ways + w * 0x100;  // begins with the name of the unit it leads to
                if (Get<uint16_t>(way + 0x84) != wanted) continue;
                fn::LoadNeighbour(way);
                if (!fn::UnitLoads(wanted)) break;
                Log("scenes: loading unit %u, which the acting player sees", wanted);
                return true;
            }
            return false;
        });
    }
}
void ListBorrowed(const coop::LayerLoan& loan) {
    const uintptr_t unit = UnitOf(loan.unit()), placed = unit ? Get<uint32_t>(Get<uint32_t>(unit + 0xc) + 0x30) : 0;
    const uint32_t count = placed ? Get<uint32_t>(placed + 0x14) : 0, list = placed ? Get<uint32_t>(placed + 0x18) : 0;
    const size_t before = g_borrowedCount;
    struct Placed { uint32_t id; uint8_t unused[0xb8 - 0x5c]; int layer; };  // of an intro, from +0x58
    uint32_t block[256];
    for (uint32_t i = 0; i < count && i < 20000; ++i) {
        if (i % 256 == 0) {
            const uint32_t left = count - i;
            if (!ReadBytes(nullptr, list + i * 4, block, (left < 256 ? left : 256) * 4)) return;
        }
        Placed intro;
        if (!engine::Read(block[i % 256] + 0x58, intro) || intro.layer < -1 || intro.layer >= coop::kLayerMax || !loan.Added(intro.layer)) continue;
        if (g_borrowedCount == sizeof g_borrowed / sizeof *g_borrowed) { Log("scenes: too many objects in the borrowed pieces"); return; }
        g_borrowed[g_borrowedCount++] = intro.id;
    }
    Log("scenes: %u of %u objects of unit %u stand in the borrowed pieces", unsigned(g_borrowedCount - before), count, loan.unit());
}
// What stands in the friend's pieces belongs to another point of the story: its state must not reach the save.
void MarkBorrowed(uint32_t now) {
    g_markedAt = now;
    if (g_ordered) {
        g_ordered = false;
        g_borrowedCount = 0;
        for (const Loan& l : g_loans) if (l.layers.active()) ListBorrowed(l.layers);
    }
    for (size_t i = 0; i < g_borrowedCount; ++i)
        if (const uintptr_t born = FindInstance(g_borrowed[i])) KeepFromSave(born);
}
void ReturnLayers(Loan& loan, uint32_t now) {
    if (!loan.layers.active() || loan.layers.returning() || loan.inDoubt) return;
    MarkBorrowed(now);
    loan.layers.Return();
    loan.since = now;
    OrderLayers(loan, false);
}
void ReturnAll(uint32_t now) { for (Loan& l : g_loans) ReturnLayers(l, now); }
// True when the friend shows other pieces than before.
bool FollowFriend(uint32_t now) {
    const coop::PiecesEvent* theirs = Theirs();
    bool changed = false;
    for (Loan& l : g_loans) {
        if (!theirs || !l.layers.active() || l.layers.returning() || l.inDoubt) continue;
        const coop::UnitPieces* unit = Of(*theirs, l.layers.unit());
        if (!unit) ReturnLayers(l, now);
        else changed |= l.layers.Follow(unit->layers);
    }
    BorrowLayers();
    return changed;
}
void GoOnReturning(Loan& loan, uint32_t now) {
    OrderLayers(loan, Arrived(loan) || now - loan.since > kLayersMs);
    coop::LayerSet shown{}, ready{};
    const uint32_t unit = loan.layers.unit();
    if (!Read(unit, shown, ready)) {
        if (!loan.layers.Ordered()) return;
        Log("scenes: unit %u is gone, its own level pieces are set for the next time", unit);
    } else if (loan.layers.Settled(shown, ready)) {
        Log("scenes: own level pieces of unit %u are back", unit);
    } else {
        if (now - loan.since <= kLayersMs) return;
        if (loan.repeats < kReturns) {
            ++loan.repeats;
            loan.since = now;
            loan.layers.Repeat(shown);
            Log("scenes: own level pieces of unit %u are ordered again", unit);
            return;
        }
        Log("scenes: own level pieces of unit %u are still loading, no longer waiting", unit);
    }
    loan = {};
}
// The game may save at any time, a checkpoint within one frame. The copy it keeps gets the own pieces and is written again.
void WriteOwnPieces() {
    size_t size;
    uint8_t* save = KeptSave(size);
    bool changed = false;
    for (Loan& l : g_loans) if (l.layers.active() && !l.inDoubt) changed |= l.layers.Correct(save, size);
    if (!changed) return;
    Log("scenes: saved during the scene, own level pieces put into the save");
    WriteSaveAgain();
}
// Her ground may be one of the pieces that are off before the scene has begun and right after it.
void KeepStanding(const coop::SceneInput& in) {
    const uintptr_t lara = LaraInstance();
    if (!lara || in.dead || !coop::NearHome(g_loanStood, in.position)) return;
    Place(lara, {g_loanStood[0], g_loanStood[1], g_loanStood[2], 0});
}

void __fastcall OnPieceNode(void* node, void*, int message, void* data) {
    constexpr int kFired = 2;
    struct { uint8_t inputs[8]; uint32_t unit; int layer; } n;
    if (message == kFired && engine::Read(reinterpret_cast<uintptr_t>(node) + 0x14, n)) {
        constexpr uint8_t kOn = 1, kInputs[] = {kOn, 2, 0x20};  // on, off, hide
        for (const uint8_t input : kInputs) {
            if (!(n.inputs[0] & input)) continue;
            for (Loan& l : g_loans) if (l.layers.unit() == n.unit) l.layers.Heed(n.layer, input == kOn, GetTickCount());
#ifdef TRCOOP_AUTOTEST
            if (heard) heard(n.unit, n.layer, input == kOn);
#endif
        }
    }
    fn::RunPiece(node, message, data);
}

}  // namespace

#ifdef TRCOOP_AUTOTEST
void (*heard)(uint32_t unit, int layer, bool on);
#endif
bool Install() { return SwapSlot(slot::kPiece, fn::RunPiece.rva, reinterpret_cast<void*>(&OnPieceNode)); }

void Send(coop::World& world, const coop::Peers& peers, coop::SceneKey scene, int frame, bool again, bool fresh) {
    static coop::PiecesEvent sent;
    static int came;  // how far the scene has come
    if (fresh || sent.unit != scene.unit || sent.cine != scene.cine) came = 0;
    if (frame > came) came = frame;
    // It is over here. A friend may still see it, and would take frame 0 for the scene from its start.
    if (frame <= 0 && came > 0) return;
    coop::EventMessage m{};
    m.type = coop::EventType::pieces;
    ReadAll(m.pieces);
    m.pieces.unit = scene.unit;
    m.pieces.cine = scene.cine;
    m.pieces.frame = uint32_t(frame < 0 ? 0 : frame);
    if (!again && coop::SameList(sent, m.pieces)) return;
    sent = m.pieces;
    world.SendToAll(peers, m);
}
void Receive(uint64_t from, const coop::PiecesEvent& theirs) {
    Of(from).of.Add(theirs, GetTickCount());
}
void Follow(uint64_t peer, coop::SceneKey scene, int frame) { g_follows = peer; g_followed = scene; g_frame = frame > kBeginFrames ? frame : kBeginFrames; }
void ForgetFriends() { for (Told& t : g_told) t.of.Clear(); }

void Prepare(bool wanted, uint32_t start, uint32_t now) {
    g_wanted = wanted;
    if (start != g_start) {
        g_start = start;
        g_wantedAt = now;
        coop::Snapshot local;
        game::ReadSnapshot(reinterpret_cast<uint8_t*>(Base()), &local);
        // In a row she may stand on borrowed ground by now.
        if (!AnyLoan() || !coop::NearHome(g_loanStood, local.position)) memcpy(g_loanStood, local.position, sizeof g_loanStood);
    }
    if (wanted) { LoadNeighbours(); FollowFriend(now); } else ReturnAll(now);
}

bool Ready(uint32_t now) {
    const coop::PiecesEvent* theirs = g_wanted ? Theirs() : nullptr;
    for (uint32_t i = 0; theirs && i < theirs->count && now - g_wantedAt <= kLayersMs; ++i)
        if (!UnitOf(theirs->units[i].unit) && fn::UnitLoads(theirs->units[i].unit)) return false;
    for (const Loan& l : g_loans) {
        if (!l.layers.active() || l.inDoubt) continue;
        const bool waits = l.layers.returning() ? !l.repeats : now - g_wantedAt <= kLayersMs;
        if (waits && (l.layers.returning() || !Arrived(l))) return false;
    }
    if (AnyLoan()) MarkBorrowed(now);
    for (Loan& l : g_loans) if (!l.inDoubt && !l.layers.returning()) OrderLayers(l, true);
    return true;
}

void PlayStopped() { for (Loan& l : g_loans) l.inDoubt = l.layers.active(); }

// Play goes on after a stop. After a reload the pieces come from the save, where they are the own ones.
void PlayGoesOn(uint32_t now) {
    for (Loan& l : g_loans) {
        coop::LayerSet shown{};
        if (!l.inDoubt) continue;
        l.inDoubt = false;
        if (ReadKept(l.layers.unit(), shown) && l.layers.InPlace(shown)) { ReturnLayers(l, now); continue; }
        Log("scenes: the level was loaded again, the pieces of unit %u come from the save", l.layers.unit());
        l = {};
    }
}

void CorrectSave(bool playing) {
    // The first update without play may follow a save of a level change. Later the kept save may be another one, just loaded.
    static bool played;
    if (AnyLoan() && (playing || played)) WriteOwnPieces();
    played = playing;
}

void Update(const coop::SceneInput& in, State state) {
    if (!state.forced) g_wanted = false;
    if (!in.playing) return;
    bool stands = false;
    for (const Loan& l : g_loans)
        stands |= l.layers.active() && !l.inDoubt && (l.layers.returning() ? !l.repeats && in.now - l.since <= kLayersMs : state.pending || state.stays || !state.forced);
    if (stands) KeepStanding(in);
    if (!state.forced) ReturnAll(in.now);
    const bool changed = g_wanted && state.watching && FollowFriend(in.now);
    bool lent = false, arrived = true;
    for (const Loan& l : g_loans) {
        if (!l.layers.active() || l.inDoubt || l.layers.returning()) continue;
        lent = true;
        arrived &= Arrived(l);
    }
    // While the pieces load, a save could come between the birth of an object and the next mark.
    if (lent && (changed || in.now - g_markedAt > 250 || !arrived || !g_arrived)) MarkBorrowed(in.now);
    g_arrived = arrived;
    for (Loan& l : g_loans) {
        if (!l.layers.active() || l.inDoubt) continue;
        l.layers.GoOn(in.now);
        if (l.layers.returning()) GoOnReturning(l, in.now); else OrderLayers(l, !state.pending);
    }
}

void ReadAll(coop::PiecesEvent& out) {
    static_assert(at::kUnitMax == coop::kUnitMax);
    out = {};
    AnyUnit([&](uintptr_t unit) {
        coop::UnitPieces& to = out.units[out.count];
        to.unit = Get<uint32_t>(unit);
        if (to.unit <= 0xffff && ReadLayers(to.unit, Kind::shown, to.layers)) ++out.count;
        else to = {};
        return false;
    });
}

bool ReadLayers(uint32_t id, Kind which, coop::LayerSet& out) {
    const uintptr_t unit = UnitOf(id);
    return unit && engine::Read(Get<uint32_t>(unit + uint32_t(which)), out);
}
int Count(uint32_t id) {
    const uintptr_t unit = UnitOf(id);
    return unit ? Get<int>(DataOfUnit(unit) + 0xdb4) : 0;
}
void Switch(uint32_t unit, int layer, coop::LayerLoan::Do what) {
    const auto& call = what == coop::LayerLoan::Do::on ? fn::ShowPiece : what == coop::LayerLoan::Do::hide ? fn::HidePiece : fn::DropPiece;
    if (const uintptr_t manager = Manager()) call(manager, int(unit), layer);
}

}  // namespace pieces
