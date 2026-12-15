#pragma once
#include <windows.h>

// Creates or truncates a file next to the given module; INVALID_HANDLE_VALUE on failure.
HANDLE CreateBeside(HMODULE module, const wchar_t* name);
// Starts a fresh trcoop.log next to the given module.
void LogOpen(HMODULE module);
void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
