namespace deckWarning {
constexpr uint32_t reverseCue = 0x84000321; // Reversing in the factory vehicle audio profile.
constexpr size_t reverseState = 0x576;
using Update = void (*)(unsigned char *);
using Play = void (*)(unsigned char *, uint32_t);
using SetLevel = void (*)(unsigned char *, uint32_t, float);
static Update originalUpdate;
static Play play;
static SetLevel setLevel;
static std::atomic<bool> requestedSound{};

static SRWLOCK steelLock = SRWLOCK_INIT;
static std::list<const unsigned char *> movingSteel;
static std::atomic<bool> hasMovingSteel{};

static bool steelInMotion(Mode mode) {
    return mode == Extend || mode == Retract || mode == Lower || mode == Raise;
}

static void setSteelMotion(const unsigned char *vehicle, bool moving) {
    if (!vehicle)
        return;
    AcquireSRWLockExclusive(&steelLock);
    const auto it = std::find(movingSteel.begin(), movingSteel.end(), vehicle);
    if (moving && it == movingSteel.end())
        movingSteel.push_back(vehicle);
    else if (!moving && it != movingSteel.end())
        movingSteel.erase(it);
    hasMovingSteel.store(!movingSteel.empty(), std::memory_order_release);
    ReleaseSRWLockExclusive(&steelLock);
}

static bool needsWarning(const unsigned char *vehicle) {
    if (!vehicle)
        return false;
    if (deckDraw::isMoving(vehicle))
        return true;
    if (!hasMovingSteel.load(std::memory_order_acquire))
        return false;
    AcquireSRWLockShared(&steelLock);
    const bool moving = std::find(movingSteel.begin(), movingSteel.end(), vehicle) != movingSteel.end();
    ReleaseSRWLockShared(&steelLock);
    return moving;
}

static void keepReversing(unsigned char *engine) {
    auto &playing = engine[reverseState];
    const bool wasPlaying = playing == 1;
    // On the audio worker, skip the stock stop for this update. Leave the
    // stock latch set so the next ordinary update can stop the cue itself.
    playing = 0;
    originalUpdate(engine);
    if (playing == 1)
        return; // The truck was actually reversing.
    if (!wasPlaying) {
        play(engine, reverseCue);
        requestedSound.store(true, std::memory_order_relaxed);
    }
    setLevel(engine, reverseCue, .15f);
    playing = 1;
}

#ifndef MULE_TEST
using Resolve = const unsigned char *(*)(const void *);
using Alarm = bool (*)(const unsigned char *);
using ResolveHandle = const unsigned char *(*)(const Entity *);
static Resolve resolveVehicle, resolveSource;
static ResolveHandle resolveHandle;
static Alarm originalAlarm;
static const unsigned char *lightCaller;

// A local copy of the game's reversing beep can be used when the truck's
// own audio profile silently drops the reversing event.
namespace localBeep {
using PlayFile = BOOL (WINAPI *)(LPCWSTR, HMODULE, DWORD);
static HMODULE module{};
static PlayFile playFile{};
static wchar_t path[MAX_PATH]{};
static std::atomic<bool> available{};
static bool playing{};

static void load() {
    const DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    auto *slash = len && len < MAX_PATH ? wcsrchr(path, L'\\') : nullptr;
    if (!slash || wcscpy_s(slash + 1, MAX_PATH - (slash + 1 - path),
                           L"plugins\\EnhancedTrucks-assets\\warning-v1\\ramp-warning.wav") != 0)
        return;
    const DWORD attributes = GetFileAttributesW(path);
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) {
        logLine("Enhanced Trucks warning: missing ramp-warning.wav. Run the installer. Using vehicle audio.");
        return;
    }
    module = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module)
        playFile = reinterpret_cast<PlayFile>((void *)GetProcAddress(module,"PlaySoundW"));
    available.store(playFile != nullptr, std::memory_order_release);
    if (playFile)
        logLine("Enhanced Trucks warning: local reversing beep available.");
}

static void tick(bool moving) {
    if (!playFile || moving == playing)
        return;
    if (!moving) {
        playFile(nullptr,nullptr,0);
        playing = false;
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

static void update(unsigned char *engine) {
    if (!localBeep::available.load(std::memory_order_acquire) &&
        (deckDraw::hasMovingDeck.load(std::memory_order_acquire) ||
         hasMovingSteel.load(std::memory_order_acquire))) {
        auto data = deckDraw::field<const unsigned char *>(engine + 0x10);
        auto owner = data ? deckDraw::field<const unsigned char *>(data + 0x40) : nullptr;
        auto vehicle = owner ? resolveVehicle(owner) : nullptr;
        if (needsWarning(vehicle)) {
            int channel = deckDraw::field<int>(engine + 0x538);
            if (channel >= 0 && channel < 2) {
                auto source = resolveSource(engine + 0x500 + 16 * channel);
                if (source && (source[0xfe] & 3) == 2 && resolveSource(engine + 0x520 + 8 * channel))
                    return keepReversing(engine);
            }
        }
    }
    originalUpdate(engine);
}

static bool flashing(const unsigned char *vehicle) {
    // The light controller already applies the stock flash pattern. Its
    // call alone treats a moving deck as a request to flash the lamps.
    return (__builtin_return_address(0) == lightCaller && deckDraw::isMoving(vehicle)) ||
           originalAlarm(vehicle);
}

static void install() {
    size_t size{};
    auto image = static_cast<unsigned char *>(getGameImage(&size));
    resolveHandle = nullptr;
    if (!image || size < 0x4ec3410 || getGameVersion() != 1794606036u)
        return;
    constexpr size_t updateAt = 0x839c10, playAt = 0x83ff90, levelAt = 0x83f960;
    constexpr size_t vehicleAt = 0x4da3250, sourceAt = 0x4da31b0;
    constexpr size_t alarmAt = 0x4ec33c0, lightCallAt = 0x4ec19ab;
    if (memcmp(image + playAt, "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53", 12) ||
        memcmp(image + levelAt, "\x56\x48\x83\xec\x30\xc5\xf8\x29\x74\x24\x20", 11) ||
        memcmp(image + vehicleAt, "\x48\x85\xc9\x74\x1e\x48\x8b\x01", 8) ||
        memcmp(image + sourceAt, "\x44\x0f\xb6\x41\x06\x44\x89\xc2", 8))
        return logLine("Enhanced Trucks warning: factory reversing audio layout unavailable.");
    play = reinterpret_cast<Play>(image + playAt);
    setLevel = reinterpret_cast<SetLevel>(image + levelAt);
    resolveVehicle = reinterpret_cast<Resolve>(image + vehicleAt);
    resolveSource = reinterpret_cast<Resolve>(image + sourceAt);
    constexpr unsigned char updateCode[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                                            0x48, 0x83, 0xec, 0x58, 0xc5, 0xf8, 0x29, 0x7c};
    bool sound = hookInstall(image + updateAt, (void *)update, (void **)&originalUpdate,
                             updateCode, sizeof updateCode) > 0;
    if (sound && !memcmp(image + 0xd35050, "\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff", 10))
        resolveHandle = reinterpret_cast<ResolveHandle>(image + 0xd35050);
    lightCaller = image + lightCallAt + 5;
    constexpr unsigned char alarmCode[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                                           0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x3d};
    bool lights = deckDraw::enabled && !memcmp(image + lightCallAt, "\xe8\x10\x1a\0\0\x48\x8d\x8c\x24", 9) &&
                  hookInstall(image + alarmAt, (void *)flashing, (void **)&originalAlarm,
                              alarmCode, sizeof alarmCode) > 0;
    char line[110];
    snprintf(line, sizeof line, "Enhanced Trucks warning: reversing audio hook=%d, factory flash hook=%d.", sound, lights);
    logLine(line);
}

static void report() {
    static bool printed{};
    if (!printed && requestedSound.load(std::memory_order_relaxed)) {
        printed = true;
        logLine("Enhanced Trucks warning: requested factory reversing cue for moving load equipment.");
    }
}
#endif
} // namespace deckWarning
