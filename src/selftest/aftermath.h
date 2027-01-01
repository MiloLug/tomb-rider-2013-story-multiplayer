#pragma once

// The level as a scene has left it: the pieces shown in every unit, and what is placed there. Two plays are compared.
namespace aftermath {

void Keep();       // as it is now
int Compare(const char* when);  // units whose pieces differ from what was kept; the log names them, and the placed objects that differ

}  // namespace aftermath
