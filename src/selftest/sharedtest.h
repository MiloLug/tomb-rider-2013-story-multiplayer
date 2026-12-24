#pragma once
#include <stdint.h>
#include "core/snapshot.h"

namespace sharedtest {
void Tick(uint32_t now, const coop::Snapshot& local);
bool Finished();
bool Failed();
const char* Lines();
const char* Failure();
}  // namespace sharedtest
