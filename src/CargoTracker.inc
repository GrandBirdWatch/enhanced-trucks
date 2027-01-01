// GTA VI 1.0.2.1 fitted-part lookup. The script native and SprayGate's
// per-vehicle slot hook both delegate to this game function.
namespace cargoTracker {
constexpr uint32_t trackerSlot = 0x8c570222, bedSlot = 0x1c9dd6fe;
using ReadSlot = void (*)(uint32_t *, uint32_t, uint32_t);
static ReadSlot original;
static ReadSlot liveLookup;
static thread_local bool readPhysical;
static std::atomic<bool> masked{};
static std::atomic<bool> maskedStatus{};
constexpr uint32_t trackerComponent = 0x72;

// The vehicle status panel reads the fitted tracker directly through an
// accessory iterator, bypassing the slot lookup below.
using NextAccessory = bool (*)(const void *, void *);
static NextAccessory originalNext;
static thread_local const void *statusComponent;
#ifndef MULE_TEST
using UpdateStatus = void (*)(void *, const void *, bool, const unsigned char *, void *, void *);
static UpdateStatus originalStatus;
static void queueLoad(uint32_t vehicle);
static thread_local uint32_t statusVehicle;
#endif

static bool carrierBed(uint64_t modelKey, uint32_t bed) {
    return bed && (bed == carrierPart(modelKey) || (bed==MBWideTransport && largeCarrier(modelKey)));
}

#ifdef MULE_TEST
static bool (*hasCarrier)(uint32_t);
#else
using GetComponent = const unsigned char *(*)(uint32_t);
static GetComponent attachmentComponent, modelInfo;

static bool hasCarrier(uint32_t childIndex) {
    // Read the same live parent used by _GET_VEHICLE_TOWING_VEHICLE.
    const auto *link = attachmentComponent(childIndex);
    const unsigned char *parent{}, *archetype{}, *info{};
    uint32_t parentIndex{}, modelIndex{};
    uint64_t modelKey{};
    if (!link || !PoseView::read(link + 0x40, parent) || !parent ||
        !PoseView::read(parent + 0x9c, parentIndex) || parentIndex == childIndex ||
        !PoseView::read(parent + 0x20, archetype) || !archetype ||
        !PoseView::read(archetype + 0x5c, modelIndex))
        return false;
    info = modelInfo(modelIndex);
    if (!info || !PoseView::read(info + 0x60, modelKey) || !carrierModel(modelKey))
        return false;
    uint32_t bed{};
    original(&bed, parentIndex, bedSlot);
    return carrierBed(modelKey, bed);
}
#endif

static void read(uint32_t *item, uint32_t vehicle, uint32_t slot) {
    original(item, vehicle, slot);
    if (settings::master && !readPhysical && slot == trackerSlot && *item && hasCarrier(vehicle)) {
#ifndef MULE_TEST
        queueLoad(vehicle);
#endif
        *item = 0;
        masked.store(true, std::memory_order_relaxed);
    }
}

static bool nextAccessory(const void *component, void *query) {
    const bool found = originalNext(component, query);
    if (settings::master && found && statusComponent && component == statusComponent) {
        uint32_t kind;
        memcpy(&kind, static_cast<const unsigned char *>(query) + 0x10, sizeof kind);
        if (kind == trackerComponent) {
#ifndef MULE_TEST
            queueLoad(statusVehicle);
#endif
            maskedStatus.store(true, std::memory_order_relaxed);
            return false;
        }
    }
    return found;
}

#ifndef MULE_TEST
using ResolveHandle = const unsigned char *(*)(const Entity *);
using MakeHandle = void (*)(const unsigned char *, Entity *, int);
static GetComponent resolveIndex;
static ResolveHandle resolveHandle;
static MakeHandle makeHandle;
static bool fittedHookReady;
static SRWLOCK queueLock = SRWLOCK_INIT;
static uint32_t pending[16];
static unsigned queued;

// Game threads can observe a factory-loaded car before the script has
// handled that truck. Hand only its generation-bearing vehicle index to the
// script fiber, where the game permits an equipment change.
static void queueLoad(uint32_t vehicle) {
    AcquireSRWLockExclusive(&queueLock);
    auto end = pending + queued;
    if (queued < sizeof pending / sizeof *pending && std::find(pending, end, vehicle) == end)
        pending[queued++] = vehicle;
    ReleaseSRWLockExclusive(&queueLock);
}
#endif

struct TrackerLease {
    Entity car{}, truck{};
    uint64_t key{}, next{};
    uint32_t index{}, item{};
    unsigned attempts{};
    bool returning{}, settled{};

    bool linked() const {
        return truck.valid() ? nativeLink(truck, car) : hasCarrier(index);
    }
    uint32_t equipped() const {
        uint32_t part{};
        const bool previous = readPhysical;
        readPhysical = true;
        liveLookup(&part, index, trackerSlot);
        readPhysical = previous;
        return part;
    }
    void log(const char *action) const {
        char line[144];
        snprintf(line, sizeof line, "Enhanced Trucks cargo tracker: %s item=%08x vehicle=%08x", action, item,
                 index);
        logLine(line);
    }
    bool tick(uint64_t now) {
        if (now < next)
            return true;
        if (!same(car, key))
            return false;
        next = now + 250;
        const bool shouldRestore = !linked();
        if (returning != shouldRestore) {
            returning = shouldRestore;
            attempts = 0;
            settled = false;
        }
        if (settled)
            return true;
        const auto current = equipped();
        if (current && current != item) {
            log("tracker replaced in game");
            return false;
        }
        if (returning && current == item) {
            log("original tracker restored");
            return false;
        }
        if (!returning && !current) {
            log("tracker removal confirmed");
            settled = true;
            return true;
        }
        if (attempts == 3) {
            log(returning ? "restore unconfirmed" : "removal unconfirmed");
            ++attempts;
        } else if (attempts < 3) {
            ++attempts;
            if (returning) {
                addVehiclePart(car, item);
            } else {
                removeVehiclePart(car, item);
                if (VEHICLE::IS_VEHICLE_ALARM_ACTIVATED(car)) {
                    game::invoke<void>(0x10F7701F2CDFDC59ull, car, 0);
                    game::invoke<void>(0x2D3301DFFC5A2B99ull, car, true);
                    log("stopped existing vehicle alarm");
                }
            }
        }
        return true;
    }
};

#ifndef MULE_TEST
static std::list<TrackerLease> leases;

static void begin(Entity car, Entity truck, uint32_t index) {
    if (!car.valid())
        return;
    for (auto &lease : leases) {
        if (lease.car != car)
            continue;
        if (truck.valid())
            lease.truck = truck;
        return;
    }
    TrackerLease lease{car, truck, model(car), 0, index};
    lease.item = lease.equipped();
    if (lease.item)
        leases.push_back(lease);
}

static void trackLoad(const Cargo &load) {
    if (!fittedHookReady || !load.confirmed)
        return;
    alignas(16) Entity car = load.car;
    auto vehicle = resolveHandle(&car);
    uint32_t index{};
    if (vehicle && PoseView::read(vehicle + 0x9c, index))
        begin(car, load.truck, index);
}

static void tick() {
    if (!fittedHookReady)
        return;
    uint32_t batch[sizeof pending / sizeof *pending];
    AcquireSRWLockExclusive(&queueLock);
    const unsigned count = queued;
    std::copy_n(pending, count, batch);
    queued = 0;
    ReleaseSRWLockExclusive(&queueLock);
    for (unsigned i = 0; i < count; ++i) {
        const auto index = batch[i];
        if (!hasCarrier(index))
            continue;
        auto vehicle = resolveIndex(index);
        alignas(16) Entity car{};
        uint32_t actual{};
        if (!vehicle || !PoseView::read(vehicle + 0x9c, actual) || actual != index)
            continue;
        makeHandle(vehicle, &car, 2);
        if (car.valid() && resolveHandle(&car) == vehicle)
            begin(car, {}, index);
    }
    const auto now = GetTickCount64();
    for (auto it = leases.begin(); it != leases.end();) {
        if (it->tick(now))
            ++it;
        else
            it = leases.erase(it);
    }
}

static void restoreAll() {
    for (const auto &lease : leases) {
        if (!same(lease.car, lease.key))
            continue;
        // The unload handler cannot wait for an equipment update. Ask the
        // game to reinstall only when the original slot is still empty.
        if (!lease.equipped() && addVehiclePart(lease.car, lease.item))
            lease.log("original tracker restore requested for reload");
    }
    leases.clear();
}

static void updateStatus(void *status, const void *component, bool eligible,
                         const unsigned char *vehicle, void *context, void *events) {
    auto previous = statusComponent;
    auto previousVehicle = statusVehicle;
    uint32_t index{};
    statusComponent = vehicle && PoseView::read(vehicle + 0x9c, index) && hasCarrier(index)
                          ? component : nullptr;
    statusVehicle = index;
    originalStatus(status, component, eligible, vehicle, context, events);
    statusComponent = previous;
    statusVehicle = previousVehicle;
}

static void install() {
    constexpr size_t slotLookup = 0x1244dc0, attachmentLookup = 0x4dc3fe0, modelLookup = 0x4e929d0;
    constexpr size_t indexLookup = 0xd4def0, handleLookup = 0xd35050, handleEncode = 0x2a6520;
    constexpr unsigned char slotCode[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                          0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x30, 0x48};
    constexpr unsigned char attachmentCode[] = {0xb8, 0x11, 0x05, 0, 0, 0x48, 0x8d, 0x15};
    constexpr unsigned char modelCode[] = {0x81, 0xe1, 0xff, 0xff, 0x3f, 0, 0x81, 0xf9};
    size_t size{};
    auto image = static_cast<unsigned char *>(getGameImage(&size));
    if (!image || size < modelLookup + 32 || getGameVersion() != 1794606036u ||
        memcmp(image + attachmentLookup, attachmentCode, sizeof attachmentCode) ||
        memcmp(image + modelLookup, modelCode, sizeof modelCode) ||
        memcmp(image + indexLookup, "\x89\xca\x81\xe2\xff\xff\x01\0", 8) ||
        memcmp(image + handleLookup, "\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff", 10) ||
        memcmp(image + handleEncode, "\x41\x56\x56\x57\x53\x48\x83\xec\x38", 9))
        return logLine("Enhanced Trucks cargo tracker: game layout unavailable.");
    attachmentComponent = reinterpret_cast<GetComponent>(image + attachmentLookup);
    modelInfo = reinterpret_cast<GetComponent>(image + modelLookup);
    resolveIndex = reinterpret_cast<GetComponent>(image + indexLookup);
    resolveHandle = reinterpret_cast<ResolveHandle>(image + handleLookup);
    makeHandle = reinterpret_cast<MakeHandle>(image + handleEncode);
    liveLookup = reinterpret_cast<ReadSlot>(image + slotLookup);
    const int hook = hookInstall(image + slotLookup, (void *)read, (void **)&original,
                                 slotCode, sizeof slotCode);
    if (hook <= 0)
        return logLine("Enhanced Trucks cargo tracker: fitted-part hook unavailable.");
    fittedHookReady = true;
    constexpr unsigned char nextCode[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec,
                                          0x28, 0x48, 0x89, 0xd6, 0x8b, 0x52, 0x10};
    constexpr unsigned char statusCode[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57,
                                            0x55, 0x53, 0x48, 0x81, 0xec, 0xc0, 0, 0, 0};
    int next = hookInstall(image + 0x4e68240, (void *)nextAccessory,
                           (void **)&originalNext, nextCode, sizeof nextCode);
    bool status = next > 0 &&
        hookInstall(image + 0x38a330, (void *)updateStatus,
                    (void **)&originalStatus, statusCode, sizeof statusCode) > 0;
    if (next > 0 && !status)
        hookRemove(next);
    logLine(status ? "Enhanced Trucks cargo tracker: slot and vehicle status filters ready."
                   : "Enhanced Trucks cargo tracker: slot filter ready; vehicle status hook unavailable.");
}

static void report() {
    static bool printed{}, printedStatus{};
    if (!printed && masked.load(std::memory_order_relaxed)) {
        printed = true;
        logLine("Enhanced Trucks cargo tracker: masked a tracker on a game-attached load.");
    }
    if (!printedStatus && maskedStatus.load(std::memory_order_relaxed)) {
        printedStatus = true;
        logLine("Enhanced Trucks cargo tracker: masked the game-attached vehicle's tracker status.");
    }
}
#endif
} // namespace cargoTracker
