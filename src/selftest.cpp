#include "selftest.h"

#include <stdio.h>

#include "build_id.h"
#include "game.h"
#include "kills.h"
#include "log.h"
#include "mod.h"
#include "models.h"
#include "selftest_steps.h"

namespace selftest {
namespace {

HMODULE g_module;
SYSTEMTIME g_loaded;
Runner g_runner;
size_t g_written;
bool g_menuPressed, g_slotPressed;
uint32_t g_menuTriedAt, g_slotSeenAt;
uint32_t g_tried[32];  // NPC ids already replayed, so a survivor is not picked again
size_t g_triedCount;
uint32_t g_asLocalSeq = ~0u;  // replay sequence at which local mode was switched on

// Menu state layouts (UiMenuStateManager, UiMenuStateMainMenu, UiMenuStateSelectSaveSlot, SaveManager) of Steam
// build 9573671, from the exe. Offsets are RVAs or struct offsets.
constexpr uint32_t kManager = 0x20cf83c, kStatesOffset = 8, kCurrentStateOffset = 0x1ac, kStateCount = 89;
constexpr uint32_t kMainMenuVtable = 0x99925c, kMainMenuSelect = 0x67a8b0;
constexpr uint32_t kSlotVtable = 0x9992e0, kSlotSelect = 0x67b0e0;
constexpr uint32_t kSelectionOffset = 0x24, kHasSaveOffset = 0x18a0, kEnteredOffset = 0x18a1, kLastCampSlotsOffset = 0x1478;
constexpr uint32_t kSaveManager = 0x20cef60, kSaveExists = 0x63e060, kProgressData = 0x296f80;
constexpr uint32_t kSlotSettleMs = 2000, kMaxSlot = 99;

struct SaveProgress {
    uint8_t unrelated[0x20];
    bool corrupted;
    uint8_t pad[3];
    float percentComplete;
};
static_assert(sizeof(SaveProgress) == 0x28, "SaveProgressData layout");

template<class T> bool Read(uintptr_t address, T& out) {
    SIZE_T got = 0;
    return address && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address), &out, sizeof out, &got) &&
           got == sizeof out;
}

void Press(uint32_t state, uint32_t handler, int index) {
    *reinterpret_cast<int*>(state + kSelectionOffset) = index;
    reinterpret_cast<void(__thiscall*)(void*, signed char)>(handler)(reinterpret_cast<void*>(state), 0);
}

// Optional trcoop-selftest-slot.txt next to the DLL (run.ps1 -Slot): the save slot to continue from, 0 for none.
int ConfiguredSlot() {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(g_module, path, MAX_PATH);
    wchar_t* slash = n && n < MAX_PATH ? wcsrchr(path, L'\\') : nullptr;
    if (!slash || slash + 1 + wcslen(L"trcoop-selftest-slot.txt") >= path + MAX_PATH) return 0;
    wcscpy(slash + 1, L"trcoop-selftest-slot.txt");
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return 0;
    char text[16] = {};
    DWORD got = 0;
    ReadFile(file, text, sizeof text - 1, &got, nullptr);
    CloseHandle(file);
    const int slot = atoi(text);
    return slot >= 1 && slot <= int(kMaxSlot) ? slot : 0;
}

// The list index of the configured save, else of the save with the lowest completion; slot 0 of the list is the last-camp copy.
const char* LeastCompleteSave(uintptr_t at, uint32_t state, int* index, int* slot, float* percent) {
    uint32_t lastCampSlots = 0, saves = 0;
    if (!Read(state + kLastCampSlotsOffset, lastCampSlots) || lastCampSlots > 1 || !Read(at + kSaveManager, saves) || !saves)
        return "save list unreadable";
    *slot = 0;
    const int wanted = ConfiguredSlot();
    for (uint32_t candidate = 1; candidate <= kMaxSlot; ++candidate) {
        const bool exists = reinterpret_cast<bool(__thiscall*)(void*, int)>(at + kSaveExists)(reinterpret_cast<void*>(saves), int(candidate));
        if (!exists) continue;
        const auto* progress = reinterpret_cast<const SaveProgress*(__cdecl*)(uint32_t)>(at + kProgressData)(candidate);
        SaveProgress data;
        if (!Read(reinterpret_cast<uintptr_t>(progress), data) || data.corrupted || !(data.percentComplete >= 0)) continue;
        Log("selftest: save slot %u is %.1f%% complete", candidate, data.percentComplete);
        if (wanted) {
            if (int(candidate) == wanted) { *slot = wanted; *percent = data.percentComplete; }
            continue;
        }
        if (!*slot || data.percentComplete < *percent) { *slot = int(candidate); *percent = data.percentComplete; }
    }
    if (!*slot) return wanted ? "configured save missing" : "no usable save";
    *index = *slot - 1 + int(lastCampSlots);
    return nullptr;
}

// Walks the menus to a loaded level: Continue on the main menu, then the least complete save in the list.
// Returns why it cannot act yet; sets *final when it never will.
const char* LeaveMenus(const uint8_t* base, uint32_t now, bool* final) {
    const uintptr_t at = reinterpret_cast<uintptr_t>(base);
    uint32_t manager = 0, state = 0, vtable = 0, handler = 0;
    int16_t current = 0;
    if (!Read(at + kManager, manager) || !Read(manager + kCurrentStateOffset, current)) return "no menu manager";
    if (current < 0 || uint32_t(current) >= kStateCount) return "no menu state";
    if (!Read(manager + kStatesOffset + 4 * uint32_t(current), state) || !Read(state, vtable) || !Read(vtable + 4, handler))
        return "no menu state";
    if (vtable != at + kMainMenuVtable && vtable != at + kSlotVtable) return "not a menu this test handles";
    const bool slotList = vtable == at + kSlotVtable;
    if (handler != at + (slotList ? kSlotSelect : kMainMenuSelect)) { *final = true; return "unexpected menu layout"; }
    if (!slotList) {
        if (g_menuPressed) return "waiting for the save list";
        uint8_t hasSave = 0, entered = 0;
        if (!Read(state + kEnteredOffset, entered) || !Read(state + kHasSaveOffset, hasSave) || !entered) return "menu not entered";
        if (!hasSave) { *final = true; return "no save available"; }
        g_menuPressed = true;
        Press(state, handler, 0);
        return "continue pressed";
    }
    if (!g_slotSeenAt) g_slotSeenAt = now ? now : 1;
    if (now - g_slotSeenAt < kSlotSettleMs) return "save list loading";
    int index = 0, slot = 0;
    float percent = 0;
    if (const char* why = LeastCompleteSave(at, state, &index, &slot, &percent)) { *final = true; return why; }
    g_slotPressed = true;
    char note[96];
    snprintf(note, sizeof note, "save slot %d, %.1f%% complete (%s), list index %d", slot, percent,
             ConfiguredSlot() ? "configured" : "least of the saves", index);
    g_runner.Note(note);
    Log("selftest: %s", note);
    Press(state, handler, index);
    return "save pressed";
}

void Write() {
    HANDLE file = CreateBeside(g_module, L"trcoop-selftest.txt");
    if (file == INVALID_HANDLE_VALUE) return;
    char text[4096];
    const int n = snprintf(text, sizeof text, "build %s\r\nloaded %04u-%02u-%02u %02u:%02u:%02u\r\n%s", EXPANDED_TEXT_OF(BUILD_ID),
                           g_loaded.wYear, g_loaded.wMonth, g_loaded.wDay, g_loaded.wHour, g_loaded.wMinute,
                           g_loaded.wSecond, g_runner.steps());
    const int m = snprintf(text + n, sizeof text - n, "RESULT %s\r\n", g_runner.result());
    DWORD written;
    WriteFile(file, text, DWORD(n + m), &written, nullptr);
    CloseHandle(file);
}

}  // namespace

void Open(HMODULE module) {
    g_module = module;
    GetLocalTime(&g_loaded);
    Write();
}

void Tick(uint32_t now, bool captureOk, bool slot0Busy) {
    if (g_runner.verdict() != Verdict::running) return;
    static const uint8_t* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
    static const bool supported = game::Matches(base);
    static bool skippedUnsupported = false;
    if (!supported && !skippedUnsupported) {
        skippedUnsupported = true;
        g_runner.Skip("unsupported exe build");
    }
    if (!captureOk && !g_slotPressed && supported && now - g_menuTriedAt >= 1000) {
        g_menuTriedAt = now;
        bool final = false;
        static const char* lastWhy = "";
        const char* why = LeaveMenus(base, now, &final);
        if (why && strcmp(why, lastWhy)) Log("selftest: menu: %s", why);
        lastWhy = why ? why : "";
        if (final) { g_slotPressed = true; g_runner.Skip(why); }
    }
    Observation o;
    o.now = now;
    o.captureOk = captureOk;
    o.slot0Busy = slot0Busy;
    o.visible = models::Visible();
    o.animated = models::Animated();
    o.drawn = models::Drawn();
    o.spawned = models::Spawned();
    o.removed = models::Removed();
    o.listener = kills::ListenerReady();
    o.listenerCalls = kills::ListenerCalls();
    o.lastVictim = kills::LastVictim();
    o.queued = kills::LocalQueued();
    o.runtimeBorn = kills::RuntimeBorn();
    kills::ReplayInfo replay{};
    o.replaySeq = kills::LastReplay(&replay);
    o.replayId = replay.id;
    o.replayFlags = replay.flags;
    o.replayHpBefore = replay.hpBefore;
    o.replayHpAfter = replay.hpAfter;
    o.replayKillsBefore = replay.killsBefore;
    o.replayKillsAfter = replay.killsAfter;
    o.replayXpBefore = replay.xpBefore;
    o.replayXpAfter = replay.xpAfter;
    kills::LaraXp(&o.xp);
    if (g_runner.wantsNpc() && g_triedCount < sizeof g_tried / sizeof *g_tried) {
        uint32_t id = 0, flags = 0;
        // Any distance and any id: the replay needs the instance to exist, not to be placed or near.
        if (kills::NearestNpc(&id, &flags, 1e9f, true, g_tried, g_triedCount)) {
            o.npcId = id;
            o.npcPlaced = id < coop::kPlacedIdLimit;
            static uint32_t lastLogged;
            if (id != lastLogged) { Log("selftest: placed NPC candidate id %u flags 0x%04x", id, flags); lastLogged = id; }
        } else {
            static uint32_t censusAt;
            if (now - censusAt >= 2000) { censusAt = now; kills::LogCensus(); }
        }
    }
    if (g_asLocalSeq != ~0u && o.replaySeq != g_asLocalSeq) { kills::AsLocal(false); g_asLocalSeq = ~0u; }
    switch (g_runner.Step(o)) {
    case Action::previewOn: mod::SetPreview(true); break;
    case Action::previewOff: mod::SetPreview(false); break;
    case Action::modelsOff: mod::SetModels(false); break;
    case Action::modelsOn: mod::SetModels(true); break;
    case Action::killNpcAsLocal:
        kills::AsLocal(true);
        g_asLocalSeq = o.replaySeq;
        [[fallthrough]];
    case Action::killNpc:
        g_tried[g_triedCount++] = o.npcId;
        Log("selftest: replay kill of id %u: %s", o.npcId, mod::ReplayKill(o.npcId) ? "queued" : "refused");
        break;
    case Action::none: break;
    }
    if (const size_t written = strlen(g_runner.steps()); written != g_written || g_runner.verdict() != Verdict::running) {
        g_written = written;
        Write();
        Log("selftest: %s", g_runner.result());
    }
}

}  // namespace selftest
