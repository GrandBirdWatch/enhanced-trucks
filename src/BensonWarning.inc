namespace deckWarning {
static bool steelInMotion(Mode mode) {
    return mode == Extend || mode == Retract || mode == Lower || mode == Raise;
}

struct Request {
    const unsigned char *vehicle;
    const uint64_t started = GetTickCount64();
    std::atomic<uint64_t> delay{};
    std::atomic<bool> controllerSeen{}, matched{}, bound{};
    explicit Request(const unsigned char *v) : vehicle(v) {}
};
using Ticket = std::shared_ptr<Request>;
static SRWLOCK lock = SRWLOCK_INIT;
static std::list<Ticket> requests;
static std::atomic<bool> active{};
static Ticket begin(const unsigned char *vehicle) {
    auto ticket = std::make_shared<Request>(vehicle);
    AcquireSRWLockExclusive(&lock);
    requests.push_back(ticket);
    active = true;
    ReleaseSRWLockExclusive(&lock);
    return ticket;
}
static void end(Ticket &ticket) {
    if (!ticket) return;
    AcquireSRWLockExclusive(&lock);
    requests.remove(ticket);
    active = !requests.empty();
    ReleaseSRWLockExclusive(&lock);
    ticket.reset();
}
static Ticket find(const unsigned char *vehicle) {
    Ticket result;
    AcquireSRWLockShared(&lock);
    for (const auto &entry : requests)
        if (entry->vehicle == vehicle) {
            result = entry;
            break;
        }
    ReleaseSRWLockShared(&lock);
    return result;
}

#include "RampAudio.inc"

#ifndef MULE_TEST
using Alarm = bool (*)(const unsigned char *);
using ResolveHandle = const unsigned char *(*)(const Entity *);
static ResolveHandle resolveHandle;
static Alarm originalAlarm;
static const unsigned char *lightCaller;
static bool factoryReady;

static bool flashing(const unsigned char *vehicle) {
    // The light controller already applies the stock flash pattern. Its
    // call alone treats a moving deck as a request to flash the lamps.
    return (__builtin_return_address(0) == lightCaller && deckDraw::isMoving(vehicle)) ||
           originalAlarm(vehicle);
}

static void install() {
    size_t size{};
    auto image = static_cast<unsigned char *>(getGameImage(&size));
    factoryReady = false;
    resolveHandle = nullptr;
    if (!image || size < 0x5f18c26 || getGameVersion() != 1794606036u)
        return;
    constexpr size_t alarmAt = 0x4ec33c0, lightCallAt = 0x4ec19ab;
    constexpr unsigned char entry[] = {0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xd8,0x03,0,0,0x48,0x89,0xce,0x48,0x8b,0x49,0x40};
    // ReverseWarning type, handle, play parameters and definition on 1.0.2.1.
    if (!memcmp(image + 0x5f18c20, "\xb8\x7d\xa8\x1a\xa9\xc3", 6) &&
        !memcmp(image + 0x19517c7, "\x48\x8d\x7e\x68\x48\x89\xf9\xe8\xdd\x19\x45\x03", 12) &&
        !memcmp(image + 0x1951850, "\xe8\x1b\x18\x96\x03\xc6\x83\x90\x03\0\0\0\x80\x8b\x96\x03\0\0\x82", 19) &&
        !memcmp(image + 0x195186c, "\x48\x8b\x46\x48\x48\x8b\x40\x10\x48\x8b\x50\x0c\xc6\x44\x24\x20\x01\xe8\x3e\x5a\xb5\xfe", 22) &&
        !memcmp(image + 0x1951882, "\x48\x8d\x8c\x24\xaa\x03\0\0\xe8\xf1\xfa\x48\x03", 13) &&
        !memcmp(image + 0x4da3250, "\x48\x85\xc9\x74\x1e\x48\x8b\x01", 8) &&
        !memcmp(image + 0x4da31b0, "\x44\x0f\xb6\x41\x06\x44\x89\xc2", 8)) {
        resolveVehicle = reinterpret_cast<Resolve>(image + 0x4da3250);
        resolveVoice = reinterpret_cast<Resolve>(image + 0x4da31b0);
        initParams = reinterpret_cast<Init>(image + 0x52b3070);
        releaseParams = reinterpret_cast<Release>(image + 0x4de1380);
        play = reinterpret_cast<Play>(image + 0x4a72c0);
        factoryReady = hookInstall(image + 0x1951770, (void *)update, (void **)&originalUpdate,
                                   entry, sizeof entry) > 0;
    }
    constexpr unsigned char controllerEntry[] = {
        0x56,0x57,0x48,0x83,0xec,0x58,0x48,0x89,0xce,0x48,0x8b,0x49,0x48,0x48,0x85,0xc9};
    bool wake = false;
    if (factoryReady &&
        !memcmp(image + 0x5123456, "\x48\x89\xf1\xe8\x42\xfb\xff\xff", 8) &&
        !memcmp(image + 0x4dd9c90, "\x56\xf6\x41\x46\x08\x74\x70\x0f\xb7\x41\x20", 11) &&
        !memcmp(image + 0x835b70, "\x56\x53\x48\x83\xec\x28\x44\x89\xc3\x48\x89\xce\xe8\x0f\x41\x5a\x04", 17) &&
        !memcmp(image + 0x835b8d, "\x48\x89\xf2\x45\x31\xc0\x41\xb9\x01\0\0\0", 12) &&
        !memcmp(image + 0x835bab, "\xe9\x10\0\0\0", 5)) {
        lookup = reinterpret_cast<Lookup>(image + 0x4dd9c90);
        requestSlot = reinterpret_cast<RequestSlot>(image + 0x835b70);
        wake = hookInstall(image + 0x51233a0, (void *)prepare, (void **)&originalController,
                           controllerEntry, sizeof controllerEntry) > 0;
    }
    if (factoryReady && !memcmp(image + 0xd35050, "\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff", 10))
        resolveHandle = reinterpret_cast<ResolveHandle>(image + 0xd35050);
    lightCaller = image + lightCallAt + 5;
    constexpr unsigned char alarmCode[] = {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53,
                                           0x48, 0x83, 0xec, 0x28, 0x44, 0x8b, 0x3d};
    bool lights = deckDraw::enabled && !memcmp(image + lightCallAt, "\xe8\x10\x1a\0\0\x48\x8d\x8c\x24", 9) &&
                  hookInstall(image + alarmAt, (void *)flashing, (void **)&originalAlarm,
                              alarmCode, sizeof alarmCode) > 0;
    char line[132];
    snprintf(line, sizeof line, "Enhanced Trucks warning: ReverseWarning hook=%d, wake=%d, steel=%d, flash=%d.",
             factoryReady, wake, resolveHandle != nullptr, lights);
    logLine(line);
}
#endif
} // namespace deckWarning
