#pragma once
#include <dxgi.h>

// Autotest builds: saves the drawn frame every two seconds as a bitmap to the directory in the test's option "shots".
// Works while the window is covered.
namespace shots {

void AfterDraw(IDXGISwapChain* chain);  // presenting thread

}  // namespace shots
