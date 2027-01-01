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
    bool matches(uint64_t now, Entity h, uint64_t key, uintptr_t instance, uintptr_t skeleton) const {
        return format == 0x4554445700010ED8ull && time && now >= time && now-time <= 10000 &&
               h.valid() && h == truck && key && key == model && instance && instance == vehicle &&
               skeleton && skeleton == rig;
    }
};
static_assert(sizeof(Snapshot) == 56);
inline Snapshot record(uint64_t now, Entity h, uint64_t key, uintptr_t instance, uintptr_t skeleton) {
    return {0x4554445700010ED8ull,now,h,key,instance,skeleton};
}
#ifndef MULE_TEST
extern "C" {
__declspec(dllexport) Snapshot et_deck_handoff_v1{};
}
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
inline bool readPrevious(Snapshot &value) {
    wchar_t file[MAX_PATH]{};
    HMODULE self{}, prior{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&et_deck_handoff_v1), &self)) return false;
    auto length = GetModuleFileNameW(self,file,MAX_PATH);
    if (!length || length >= MAX_PATH || !previous(file,GetCurrentProcessId()) ||
        !GetModuleHandleExW(0,file,&prior)) return false;
    auto *data = reinterpret_cast<const void *>(GetProcAddress(prior,"et_deck_handoff_v1"));
    MEMORY_BASIC_INFORMATION region{};
    SIZE_T copied{};
    bool ok = data && VirtualQuery(data,&region,sizeof region) && region.AllocationBase == prior &&
              ReadProcessMemory(GetCurrentProcess(),data,&value,sizeof value,&copied) && copied == sizeof value;
    FreeLibrary(prior);
    return ok;
}
#endif
}
