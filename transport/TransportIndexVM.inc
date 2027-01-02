// 1.0.2.1 only. Called from the game UI list reset. No persistent VM addresses.
namespace activityIndex {
using Reset = void (*)(Ptr, unsigned, int);
static Reset original{};
struct Live {
    Ptr heap{}, items{};
    unsigned owner{};
    Lookup stage{};
    Ptr base{game::image.base_address};
    template<class T> bool read(Ptr address, T &value) const { return steelSpawn::read(address, value); }
    Ptr ptr(Ptr a) const { Ptr p{}; return read(a, p) ? p : 0; }
    unsigned word(Ptr a) const { unsigned v{}; return read(a, v) ? v : 0; }
    Hash kind(Ptr obj) const { return word(ptr(obj) + 0x18); }
    bool write(Ptr address, const void *bytes, size_t size) const {
        return memWrite(reinterpret_cast<void *>(address), bytes, size);
    }
    // A shared field notifier can be owned by ViceGarage. It is only used
    // for the choice counter, never for creating or rebinding the list.
    bool canNotify() const {
        unsigned char bytes[11];
        return read(base + 0x1517F10, bytes) &&
               !memcmp(bytes, "\x56\x57\x53\x48\x83\xec\x30\x48\x89\xce\xe8", sizeof bytes);
    }
    bool supported() const {
        if (!base || !game::supportedImage(game::image.coff_timestamp, game::image.image_size))
            return false;
        const auto matches = [&](Ptr rva, const char *sig) {
            unsigned char bytes[8];
            return read(base + rva, bytes) && !memcmp(bytes, sig, sizeof bytes);
        };
        return matches(0x7CD470, "\x56\x57\x53\x48\x83\xec\x30\x48") &&
               matches(0x230E4C0, "\x41\x57\x41\x56\x56\x57\x55\x53");
    }
    Ptr source() {
        return resolve(*this, base + 0x9E24948, heap, owner, items, stage);
    }
    Ptr makeRow(Ptr type) const {
        Ptr result{};
        reinterpret_cast<void (*)(Ptr *, Ptr)>(base + 0x7CD470)(&result, type);
        return result;
    }
    bool install(Ptr field, Ptr value) const {
        // VISE store_phone_reference: mark an old-to-young reference for GC.
        const auto young = ptr(base + 0xABCE178), old = ptr(base + 0xABCE1E8), cards = ptr(base + 0xABCE1F8);
        if (!young || !old || !cards)
            return false;
        constexpr unsigned char dirty = 1;
        if (value - young < 0x200000 && field - old < 0x1000000 &&
            !write(cards + ((field - old) >> 9), &dirty, 1))
            return false;
        return write(field, &value, sizeof value);
    }
};

// Only the gameplay script owns the mission. The pause VM consumes the most
// recent complete set of offers when it builds its own list, even while gameplay is paused.
static std::atomic<int> offerId{}, published[sizeof depotTitles / sizeof *depotTitles]{};
static std::atomic<unsigned> sequence{};
static void publish(const Offers &offers, int single = 0) {
    ++sequence;
    for (unsigned i = 0; i < std::size(published); ++i) published[i] = offers.ids[i];
    offerId = single;
    ++sequence;
}
static std::atomic_flag updating = ATOMIC_FLAG_INIT;
static std::atomic<bool> seenReset{};
static void onReset(Ptr fields, unsigned count, int focus) {
    const bool enabled = mule::settings::vt();
    Live vm;
    const Ptr items = fields - 8;
    if (!seenReset.exchange(true))
        logLine("Transport: native list refresh observed.");
    if (!fields || !count || count >= limit || vm.word(items + 0x120) != bindingName ||
        vm.kind(items) != 0x4EAF4AFE || updating.test_and_set()) {
        original(fields, count, focus);
        return;
    }
    struct Guard { ~Guard() { updating.clear(); } } guard;
    const Ptr tls = steelSpawn::block();
    vm.heap = steelSpawn::collector(tls);
    vm.owner = vm.word(vm.ptr(vm.ptr(tls + 0x1478) + 8) + 0x348);
    vm.items = items;
    Offers offers;
    const unsigned start = sequence.load();
    for (unsigned i = 0; i < std::size(published); ++i) offers.ids[i] = published[i].load();
    if (!enabled) offers = {};
    const int wanted = enabled ? offerId.load() : 0;
    if ((start & 1) || sequence.load() != start) return original(fields, count, focus);
    const auto result = board(vm, offers, wanted, count, focus,
        [&](unsigned rows, int selected) { original(fields, rows, selected); });
    if (!result.status)
        return;
    const auto src = vm.source();
    const auto manager = vm.ptr(src + 0x10);
    const auto queue = vm.ptr(manager + 0x20);
    const auto map = vm.ptr(manager + 0x28);
    char msg[384];
    snprintf(msg, sizeof msg,
             "Transport: Activities %s owner=%u lookup=%u title=%08X requested=%u filled=%u total=%u "
             "window=%u VT=%d offers=%d,%d,%d,%d,%d slot=%u template=%08X manager=%08X queue=%08X/%u map=%08X/%u",
             result.status, vm.owner, unsigned(vm.stage), vm.word(src + 0x18), count, result.loaded,
             result.total, vm.word(items + 0x114), wanted, offers.ids[0], offers.ids[1], offers.ids[2],
             offers.ids[3], offers.ids[4], result.slot, result.tailLayout,
             vm.kind(manager), vm.kind(queue), vm.word(queue + 24), vm.kind(map), vm.word(map + 24));
    logLine(msg);
}

static void install() {
    Live vm;
    const char *signature = "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x83\xec\x28\x8b\xa9\x20\x01";
    const bool enabled = vm.supported() && steelSpawn::runtime.slot >= 0 &&
        hookInstall(reinterpret_cast<void *>(vm.base + 0x230E4C0), (void *)onReset,
                    (void **)&original, signature, 16) > 0;
    logLine(enabled ? "Transport: Activities refresh hook ready." :
                      "Transport: Activities refresh unavailable, leaving stock lists alone.");
    if (enabled && !vm.canNotify())
        logLine("Transport: shared counter notifier changed, using native list reset only.");
}
} // namespace activityIndex
