#include "selftest/crash.h"

#include <stdio.h>
#include <algorithm>
#include "engine/engine.h"
#include "features/loads.h"
#include "platform/log.h"

namespace crash {

using namespace engine;

namespace {

constexpr int kSlots = 56, kSeenMax = 1500, kWords = 48, kDepth = 2;
constexpr uint32_t kObjects = 4096;
uint32_t g_seen[kSeenMax];
int g_seenCount;

void Tell(uint32_t at, int depth) {
    uint32_t words[kWords];
    if (at < 0x10000 || at & 3 || at - uint32_t(Base()) < 0x24c0000 || g_seenCount == kSeenMax || std::find(g_seen, g_seen + g_seenCount, at) != g_seen + g_seenCount) return;
    if (!ReadBytes(nullptr, at, words, sizeof words)) return;
    g_seen[g_seenCount++] = at;
    for (int row = 0; row < kWords; row += 16) {
        char line[16 * 9 + 1];
        for (int i = 0; i < 16; ++i) snprintf(line + i * 9, 10, " %08x", words[row + i]);
        Log("crash: %08x%s", at + uint32_t(row) * 4, line);
    }
    if (depth) for (const uint32_t word : words) Tell(word, depth - 1);
}

LONG CALLBACK See(EXCEPTION_POINTERS* e) {
    static LONG told;
    const CONTEXT& c = *e->ContextRecord;
    if (e->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || c.Eip - uint32_t(Base()) >= 0x24c0000 || InterlockedExchange(&told, 1)) return EXCEPTION_CONTINUE_SEARCH;
    Log("crash: at +%lx, thread %lu: eax %08lx ebx %08lx ecx %08lx edx %08lx esi %08lx edi %08lx ebp %08lx esp %08lx", c.Eip - uint32_t(Base()), GetCurrentThreadId(), c.Eax, c.Ebx, c.Ecx, c.Edx, c.Esi, c.Edi, c.Ebp, c.Esp);
    for (const uint32_t at : {uint32_t(c.Esi), uint32_t(c.Edi), uint32_t(c.Ebx), uint32_t(c.Ecx)}) Tell(at, kDepth);
    for (int i = 0; i < kSlots; ++i) Tell(Get<uint32_t>(c.Esp + uint32_t(i) * 4), kDepth);
    for (uint32_t id = 1; id < kObjects; ++id)
        if (const uint32_t object = KnownObject(id) ? loads::Object(id) : 0) Log("crash: object %u at %08x, mesh %08x", id, object, loads::MeshOf(id));
    Log("crash: told");
    return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

void Install() { AddVectoredExceptionHandler(0, &See); }

}  // namespace crash
