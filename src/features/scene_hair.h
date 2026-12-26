#pragma once
#include <stdint.h>

// The look of simulated hair, dry or wet, is one for the whole game and set by level scripts. In a scene the mod starts it is
// the acting player's.
namespace scene_hair {

bool Matches(const uint8_t* base);
bool Install();
uint32_t Look();  // coop::kDefaultHair, or 1 + the number of a look in Lara's data. While it fades: the last one
void Learn();     // now and then: what the game's default is like, which it does not keep itself
void Show(uint32_t theirs, bool first, bool fresh, uint32_t now);  // every frame
void GiveBack();

#ifdef TRCOOP_AUTOTEST
bool Lent();
int Drawn();  // the look that is drawn, as Look names it; -1 while it fades
double Wet();  // of what is drawn, 0 to 100
bool Set(uint32_t number, float seconds);  // as a script does
#endif

}  // namespace scene_hair
