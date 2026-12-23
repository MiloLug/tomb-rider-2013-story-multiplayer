#pragma once

// Autotest builds: lets the game run behind the user's windows. It never takes the focus, the cursor or the top place,
// and does not pause for the lack of them.
namespace background {

// From DllMain, once the test's options can be read.
void Install();
bool On();
void Mute();  // every tick; the volume in the player's profile stays as it is

}  // namespace background
