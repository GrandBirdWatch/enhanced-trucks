#pragma once
#include "../common/Native.h"
#include <cwchar>

namespace deckReload {
// VISE keeps a hook provider mapped after retirement. Export only a value
// snapshot for its immediate successor. Neither side calls into the other
// DLL or dereferences any address stored by the other version.
struct Snapshot {
    uint64_t format{}, time{};
    Entity truck{};
    uint64_t model{}, vehicle{}, rig{};
    bool fresh(uint64_t now) const {
        return format == 0x4554445700010ED8ull && time && now >= time && now-time <= 10000 &&
               truck.valid() && model && vehicle && rig;
    }
    bool matches(uint64_t now, Entity h, uint64_t key, uintptr_t instance, uintptr_t skeleton) const {
        return fresh(now) && h == truck && key == model && instance == vehicle && skeleton == rig;
    }
};
static_assert(sizeof(Snapshot) == 56);
struct Surfaces {
    Snapshot owner{};
    Entity left{}, right{};
};
inline Snapshot record(uint64_t now, Entity h, uint64_t key, uintptr_t instance, uintptr_t skeleton) {
    return {0x4554445700010ED8ull,now,h,key,instance,skeleton};
}
#ifndef MULE_TEST
extern "C" {
__declspec(dllexport) inline Snapshot et_deck_handoff_v1{};
__declspec(dllexport) inline Surfaces et_wide_surfaces_v1{};
}
#endif
inline bool previous(wchar_t (&file)[MAX_PATH], DWORD pid) {
    auto *name = std::wcsrchr(file, L'\\');
    if (!name || name-file < 10 || _wcsnicmp(name-10,L"\\.vise-hot",10)) return false;
    ++name;
    if (_wcsnicmp(name,L"MuleRamp.",9)) return false;
    auto *p = name + 9;
    unsigned version = 0;
    if (*p == L'0') return false;
    for (; *p >= L'0' && *p <= L'9'; ++p) {
        if (version > 9999999) return false;
        version = 10*version + unsigned(*p - L'0');
    }
    wchar_t suffix[32]{};
    if (version < 2 || swprintf(suffix,32,L".%lu.asi",pid) < 0 || _wcsicmp(p,suffix)) return false;
    return swprintf(name,MAX_PATH - (name-file),L"MuleRamp.%u%ls",version-1,suffix) > 0;
}
// VISE numbers all plugins together. Search only for our own still-loaded
// module in this hot directory and PID. Stop at the newest match even if
// its export is absent or empty. Never load an older DLL off disk.
template<class Lookup> inline bool findPrevious(wchar_t (&file)[MAX_PATH], DWORD pid, Lookup lookup) {
    for (int i=0; i<64 && previous(file,pid); ++i)
        if (lookup(file)) return true;
    return false;
}
#ifndef MULE_TEST
template<class T> inline bool readExport(const char *name, T &value) {
    wchar_t file[MAX_PATH]{};
    HMODULE self{}, prior{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&et_deck_handoff_v1), &self)) return false;
    auto length = GetModuleFileNameW(self,file,MAX_PATH);
    if (!length || length >= MAX_PATH || !findPrevious(file,GetCurrentProcessId(),
        [&](const wchar_t *candidate) { return GetModuleHandleExW(0,candidate,&prior) != FALSE; }))
        return false;
    auto *data = reinterpret_cast<const void *>(GetProcAddress(prior,name));
    MEMORY_BASIC_INFORMATION region{};
    SIZE_T copied{};
    bool ok = data && VirtualQuery(data,&region,sizeof region) && region.AllocationBase == prior &&
              ReadProcessMemory(GetCurrentProcess(),data,&value,sizeof value,&copied) && copied == sizeof value;
    FreeLibrary(prior);
    return ok;
}
inline bool readPrevious(Snapshot &value) { return readExport("et_deck_handoff_v1", value); }
#endif
}
