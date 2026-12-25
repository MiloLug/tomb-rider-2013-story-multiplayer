#include "features/lara_clothes.h"

#include "core/scene.h"
#include "engine/engine.h"
#include "features/costumes.h"
#include "features/loads.h"
#include "features/scene_materials.h"
#include "platform/log.h"

namespace clothes {
namespace {

using coop::Outfit;

constexpr uint32_t kWaitMs = 5000;

coop::OutfitLoan g_loan;
// Both meshes stay loaded for the whole loan: the change is then done within one call.
loads::Book g_held("clothes", true, costume::kLargestMb);
uint64_t g_lara;            // whose clothes they are
uint32_t g_since;
bool g_waits;               // for a mesh
Outfit g_first;             // her own as the loan began
coop::SwapsEvent g_swaps;   // of that mesh instance, which goes with the change
uint32_t g_refused;         // object there was no room for

// The nearest to the friend's that her own outfit has.
Outfit Nearest(const Outfit& own, const coop::CostumeEvent& theirs, bool sceneVersion) {
    const int state = int(theirs.state);
    const Outfit choices[] = {{own.number, state, sceneVersion}, {own.number, state, false}, {own.number, own.state, sceneVersion}};
    for (const Outfit& o : choices) if (costumes::ObjectFor(o)) return o;
    return own;
}
bool Loaded(uint32_t object, uint32_t now) {
    g_held.Ask(object, now);
    return g_held.Ready(object);
}

}  // namespace

void Update(const coop::CostumeEvent* theirs, bool sceneVersion, uint32_t now) {
    const uintptr_t lara = engine::LaraInstance();
    if (!lara) return;
    g_held.Follow(now);
    const uint64_t handle = engine::Get<uint64_t>(lara + 0xc8);
    if (g_loan.active() && handle != g_lara) {
        Log("clothes: Lara was made anew, in her own");
        g_loan = {};
    }
    const bool waited = g_waits;
    g_waits = false;
    Outfit worn;
    if ((!theirs && !g_loan.active()) || !costumes::Current(worn)) return;
    if (g_loan.active()) g_loan.See(worn);
    const Outfit own = g_loan.active() ? g_loan.own() : worn;
    const Outfit goal = theirs ? Nearest(own, *theirs, sceneVersion) : own;
    if (goal == worn) {
        if (!g_loan.active()) return;
        if (goal == own) {
            if (own == g_first) scene_materials::PutBack(lara, g_swaps);  // a change of her own script loses them in the game too
            Log("clothes: her own again");
            g_loan = {};
            return;
        }
    }
    if (g_loan.active()) Loaded(costumes::ObjectFor(worn), now);
    const uint32_t object = costumes::ObjectFor(goal), ownObject = costumes::ObjectFor(own);
    if (!object || !ownObject) return;
    if (g_loan.active()) Loaded(ownObject, now);
    if (!g_held.Holds(object) && theirs && !costumes::HasRoom(now, costume::kRoomMb)) {
        if (g_refused != object) Log("clothes: too little address space for object %u, she keeps her own", object);
        g_refused = object;
        return;
    }
    if (!g_loan.active()) {
        g_loan.Begin(own);
        g_first = own;
        size_t size;
        const uint8_t* save = engine::KeptSave(size);
        g_loan.Remember(save, size);
        g_lara = handle;
        g_swaps = {};
        scene_materials::Return(lara);  // or the friend's would count as hers
        scene_materials::Collect(lara, coop::kLaraLook, g_swaps);
    }
    const bool ownThere = Loaded(ownObject, now), both = Loaded(object, now) && ownThere;
    if (goal == worn) return;
    g_waits = !both && !g_held.Failed(object);
    if (g_waits && !waited) g_since = now;
    if (!both || !costumes::PutOn(goal)) return;
    g_loan.Asked(goal);
    Log("clothes: outfit %d, state %d%s, object %u; her own is state %d%s", goal.number, goal.state, goal.scene ? ", version for scenes" : "", object,
        own.state, own.scene ? ", version for scenes" : "");
}

bool Ready(uint32_t now) { return !g_waits || now - g_since > kWaitMs; }

void CorrectSave(bool playing) {
    // The first update without play may follow a save of a level change. Later the kept save may be another one, just loaded.
    static bool played;
    const uintptr_t lara = engine::LaraInstance();
    // Another Lara comes from another save, which was right as it was loaded.
    const bool hers = !lara || engine::Get<uint64_t>(lara + 0xc8) == g_lara;
    size_t size;
    uint8_t* save = engine::KeptSave(size);
    if (hers && (playing || played) && g_loan.Correct(save, size)) {
        Log("clothes: saved during the scene, her own state put into the save");
        engine::WriteSaveAgain();
    }
    played = playing;
}
bool Lent() { return g_loan.active(); }

}  // namespace clothes
