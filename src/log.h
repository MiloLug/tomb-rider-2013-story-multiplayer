#pragma once
#include <windows.h>

// Starts a fresh trcoop.log next to the given module.
void LogOpen(HMODULE module);
void Log(const char* format, ...) __attribute__((format(printf, 1, 2)));
