#pragma once
#include <atomic>
#include <cwchar>
#include <windows.h>

namespace mule::settings {
// The overlay publishes preferences only. Apply them on the game script.
// Read once before callbacks are registered. Older builds saved Transport=1
// even when the player only changed the master switch.
inline bool showVT{};
inline std::atomic<bool> master{true}, transport{false}, dirty{};
inline std::atomic<bool> externalSteel{false};
inline std::atomic<int> warningVolume{100};
inline std::atomic<bool> volumeDirty{};
inline void setWarningVolume(int percent) {
    if (percent >= 0 && percent <= 100 && warningVolume.exchange(percent) != percent)
        volumeDirty = true;
}
inline bool writeVolume(const wchar_t *file, int percent) {
    wchar_t value[4]{};
    return percent >= 0 && percent <= 100 && swprintf(value, 4, L"%d", percent) > 0 &&
           WritePrivateProfileStringW(L"Debug", L"RampWarningVolume", value, file);
}
inline bool vt() { return showVT && master.load() && transport.load(); }

inline bool path(wchar_t (&file)[MAX_PATH]) {
    const DWORD n = GetModuleFileNameW(nullptr, file, MAX_PATH);
    auto *slash = n && n < MAX_PATH ? wcsrchr(file, L'\\') : nullptr;
    return slash && wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - file), L"MuleRamp.ini") == 0;
}
inline void loadFrom(const wchar_t *file) {
    master = GetPrivateProfileIntW(L"Modules", L"Enabled", 1, file) != 0;
    externalSteel = GetPrivateProfileIntW(L"Debug", L"ExternalSteel", 0, file) == 1;
    wchar_t value[16]{};
    GetPrivateProfileStringW(L"Debug", L"RampWarningVolume", L"100", value, 16, file);
    wchar_t *end{};
    const long percent = wcstol(value, &end, 10);
    warningVolume = end != value && !*end && percent >= 0 && percent <= 100 ? int(percent) : 100;
    showVT = GetPrivateProfileIntW(L"Debug", L"ShowVT", 0, file) == 1;
    transport = showVT && GetPrivateProfileIntW(L"Modules", L"Transport", 0, file) == 1;
}
inline void load() {
    wchar_t file[MAX_PATH]{};
    if (path(file))
        loadFrom(file);
}
inline bool save() {
    wchar_t file[MAX_PATH]{};
    return path(file) &&
           WritePrivateProfileStringW(L"Modules", L"Enabled", master ? L"1" : L"0", file) &&
           WritePrivateProfileStringW(L"Debug", L"ExternalSteel", externalSteel ? L"1" : L"0", file) &&
           (!showVT || WritePrivateProfileStringW(L"Modules", L"Transport", transport ? L"1" : L"0", file));
}
} // namespace mule::settings
