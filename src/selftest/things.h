#pragma once
#include <stdint.h>

// What stands in the level besides the scene's actors: placed objects and groups of ground, drawn or not, and where.
namespace things {

void Clear();
void Record(int frame);                    // the acting player's, a few times a second
void Compare(int frame);                   // the friend's, against that
void Before();                             // the friend's own, ahead of the scene
bool Back(bool say);                       // whether they are as before; say: name what is not
int Faults();                              // since the last Before
int NotHere();                             // different for a reason
int Rows();
int Shots();

}  // namespace things
