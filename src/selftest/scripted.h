#pragma once
#include <stdint.h>
#include "core/snapshot.h"

// Plays trcoop-selftest-script.txt, which run.ps1 -Script puts next to the DLL.
namespace scripted {
void Tick(uint32_t now, const coop::Snapshot& local);
bool Finished();
bool Failed();
const char* Lines();
const char* Failure();
}  // namespace scripted
