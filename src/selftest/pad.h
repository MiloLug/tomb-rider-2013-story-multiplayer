#pragma once

// A controller with two motors that nobody has plugged in: the game works out how strongly to shake it, and we read that.
namespace pad {

bool Plug(bool in);  // false when the game's code is not the known one
void Shake();  // an own shake of 3 s, as the game starts them
float Strength();    // of the stronger motor, 0 to 1, as last handed over

}  // namespace pad
