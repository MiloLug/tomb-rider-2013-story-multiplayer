#pragma once

// Checks the game's own counts of shared resources: a shader library whose count is too low goes while materials still
// point to it, and the game crashes when one of them is drawn.
namespace shared_refs {

void Watch(bool on);
void Tick();
int Faults();

}  // namespace shared_refs
