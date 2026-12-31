namespace localBeep {
using PlayFile = BOOL (WINAPI *)(LPCWSTR, HMODULE, DWORD);
static HMODULE module{};
static PlayFile playFile{};
static wchar_t path[MAX_PATH]{};
static std::atomic<bool> available{};
static bool playing{};

// Tequila's active process is native\tequila.exe. The loaded VISE core,
// not the process executable or the shadow ASI, owns the plugins directory.
static bool assetPath(wchar_t (&file)[MAX_PATH], DWORD len, const wchar_t *relative) {
    auto *slash = len && len < MAX_PATH ? wcsrchr(file, L'\\') : nullptr;
    if (!slash || !relative)
        return false;
    const size_t offset = size_t(slash + 1 - file);
    if (wcslen(relative) >= MAX_PATH - offset)
        return false;
    return wcscpy_s(file + offset, MAX_PATH - offset, relative) == 0;
}

static void load(const wchar_t *relative) {
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (!core || !assetPath(path, GetModuleFileNameW(core, path, MAX_PATH), relative)) {
        logLine("Enhanced Trucks warning: cannot resolve the VISE root. Using vehicle audio.");
        return;
    }
    const DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        logLine("Enhanced Trucks warning: missing ramp-warning.wav under VISE plugins. Using vehicle audio.");
        return;
    }
    module = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module)
        playFile = reinterpret_cast<PlayFile>((void *)GetProcAddress(module,"PlaySoundW"));
    available.store(playFile != nullptr, std::memory_order_release);
    if (playFile)
        logLine("Enhanced Trucks warning: local reversing beep available. Source: VISE plugins.");
    else
        logLine("Enhanced Trucks warning: PlaySoundW unavailable. Using vehicle audio.");
}

static void tick(bool moving) {
    if (!playFile || moving == playing)
        return;
    if (!moving) {
        playFile(nullptr,nullptr,0);
        playing = false;
        logLine("Enhanced Trucks warning: local reversing beep stopped.");
        return;
    }
    constexpr DWORD asyncLoopFile = 0x00020000 | 0x0008 | 0x0002 | 0x0001; // filename, loop, no default, async
    playing = playFile(path,nullptr,asyncLoopFile) != 0;
    if (playing) {
        logLine("Enhanced Trucks warning: local reversing beep started.");
    } else {
        playFile = nullptr;
        available.store(false, std::memory_order_release);
        logLine("Enhanced Trucks warning: local beep failed to start; using vehicle audio.");
    }
}

static void unload() {
    tick(false);
    available.store(false, std::memory_order_release);
    playFile = nullptr;
    if (module)
        FreeLibrary(module);
    module = nullptr;
}
} // namespace localBeep
