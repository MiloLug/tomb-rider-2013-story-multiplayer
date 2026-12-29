#pragma once

// Autotest builds: the game's own crash dump holds no heap, so the memory behind the stack of a crash goes to the log.
namespace crash {

void Install();

}  // namespace crash
