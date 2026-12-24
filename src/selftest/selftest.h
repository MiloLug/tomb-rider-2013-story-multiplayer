#pragma once
#include <stdint.h>
#include <windows.h>

// Autotest build only: runs once per game start and writes trcoop-selftest.txt next to the DLL.
namespace selftest {

// Writes "RESULT RUNNING", so a crash never leaves a stale verdict.
void Open(HMODULE module);
// Called every mod tick; starts once the local player state reads ok.
void Tick(uint32_t now, bool captureOk, bool slot0Busy);

// Reads a whole text file next to the DLL; false, with an empty text, when it is not there or does not fit.
bool ReadBeside(const wchar_t* name, char* out, size_t size);
// A value from trcoop-selftest-options.txt next to the DLL ("key=value" lines, written by run.ps1); "" when absent.
void Option(const char* key, char* out, size_t size);
int Option(const char* key, int fallback);

}  // namespace selftest
