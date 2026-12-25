#pragma once
#include <atomic>
#include <cwchar>
#include <windows.h>

namespace mule::settings {
// The overlay publishes preferences only. Apply them on the game script.
inline std::atomic<bool> master{true}, transport{true}, dirty{};
inline bool vt() { return master.load() && transport.load(); }

inline bool path(wchar_t (&file)[MAX_PATH]) {
    const DWORD n = GetModuleFileNameW(nullptr, file, MAX_PATH);
    auto *slash = n && n < MAX_PATH ? wcsrchr(file, L'\\') : nullptr;
    return slash && wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - file), L"MuleRamp.ini") == 0;
}
inline void load() {
    wchar_t file[MAX_PATH]{};
    if (path(file)) {
        master = GetPrivateProfileIntW(L"Modules", L"Enabled", 1, file) != 0;
        transport = GetPrivateProfileIntW(L"Modules", L"Transport", 1, file) != 0;
    }
}
inline bool save() {
    wchar_t file[MAX_PATH]{};
    return path(file) &&
           WritePrivateProfileStringW(L"Modules", L"Enabled", master ? L"1" : L"0", file) &&
           WritePrivateProfileStringW(L"Modules", L"Transport", transport ? L"1" : L"0", file);
}
} // namespace mule::settings
