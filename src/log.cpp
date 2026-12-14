#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <wchar.h>

namespace {
HANDLE g_file = INVALID_HANDLE_VALUE;
SRWLOCK g_lock = SRWLOCK_INIT;
}  // namespace

void LogOpen(HMODULE module) {
    wchar_t path[MAX_PATH];
    const DWORD n = GetModuleFileNameW(module, path, MAX_PATH);
    if (!n || n >= MAX_PATH) return;
    wchar_t* slash = wcsrchr(path, L'\\');
    if (!slash || slash + 12 >= path + MAX_PATH) return;
    wcscpy(slash + 1, L"trcoop.log");
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

void Log(const char* format, ...) {
    if (g_file == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    char line[512];
    int n = snprintf(line, sizeof line, "%02u:%02u:%02u.%03u ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list args;
    va_start(args, format);
    const int m = vsnprintf(line + n, sizeof line - n - 2, format, args);
    va_end(args);
    if (m > 0) n += m < int(sizeof line) - n - 2 ? m : int(sizeof line) - n - 3;
    line[n++] = '\r';
    line[n++] = '\n';
    AcquireSRWLockExclusive(&g_lock);
    DWORD written;
    WriteFile(g_file, line, DWORD(n), &written, nullptr);
    ReleaseSRWLockExclusive(&g_lock);
}
