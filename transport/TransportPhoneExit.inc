// GTA VI 1.0.2.1 stock uiScreenHotkeyBehavior on CELLPHONE.
// Contacts_All (ac97addb607f6f8b) -> Contacts (dea641e1e70a0aae) -> Home.
enum class Screen : unsigned { Unknown, All, Main, Home, Closed };
struct UiEvent {
    uint32_t type, index, parameter, padding;
    uint64_t extra;
};
static_assert(sizeof(UiEvent) == 24);
constexpr uint32_t cellphone = 0xC44A10D7u, select = 0xB841988Cu;
constexpr uint32_t exitAll = 0x728E4B44u, exitScreen = 0xDE4D21CBu;
#ifdef MULE_TEST
static Screen testScreen = Screen::Main;
static unsigned sent{};
static UiEvent last{};
static Screen currentScreen() { return testScreen; }
static bool sendBack(UiEvent event) { ++sent; last = event; return true; }
#else
// Same symbols, 24-byte queue record and UI lock as VISE 1.2.2 game_ui.cpp.
// Resolve each object afresh under the script UI lock, never retain a GC pointer.
static bool supported() {
    activityIndex::Live vm;
    if (!vm.base || !game::supportedImage(game::image.coff_timestamp, game::image.image_size)) return false;
    auto matches = [&](uintptr_t rva, const char *signature) {
        unsigned char bytes[8];
        return vm.read(vm.base + rva, bytes) && !memcmp(bytes, signature, sizeof bytes);
    };
    return matches(0x4B40, "\x41\x57\x41\x56\x56\x57\x55\x53") &&
           matches(0x4D9DAB0, "\x48\x8B\x01\xFF\x49\x10\x75\x2A") &&
           matches(0x1540FD0, "\x56\x48\x83\xEC\x30\x85\xC9\x0F") &&
           matches(0x44D1120, "\x48\x8B\x05\x81\x38\x95\x05\xC3") &&
           matches(0x1B96760, "\x41\x57\x41\x56\x41\x55\x41\x54");
}
static Screen currentScreen() {
    if (!supported()) return Screen::Unknown;
    activityIndex::Live vm;
    using Ptr = uintptr_t;
    using Lock = void (*)(void *);
    auto lock = reinterpret_cast<void *>(vm.base + 0xAAD44E0);
    reinterpret_cast<Lock>(vm.base + 0x4B40)(lock);
    auto bound = [&](Hash name, Hash type) -> Ptr {
        activityIndex::Lookup stage{};
        Ptr binding = activityIndex::registeredBinding(vm, vm.base + 0x9E24948, name, type, stage);
        if (!binding) return 0;
        unsigned handle = vm.word(binding + 0x4C0);
        if ((handle & 0x8000000F) != 0x80000002) return 0;
        Ptr obj = reinterpret_cast<Ptr (*)(unsigned)>(vm.base + 0x1540FD0)(handle);
        return obj && vm.kind(obj) == type ? obj : 0;
    };
    Screen screen = Screen::Unknown;
    if (Ptr contacts = bound(0xC863AC9E, 0x3EE8D224)) {
        unsigned id{};
        if (vm.read(contacts + 0x10, id))
            screen = id == 0xF462DF36 ? Screen::All : Screen::Main;
    } else if (Ptr home = bound(0x5AF9E133, 0x910D6A0F)) {
        unsigned char enabled{};
        if (vm.read(home + 8 + 0x40, enabled) && enabled == 1) screen = Screen::Home;
    }
    reinterpret_cast<Lock>(vm.base + 0x4D9DAB0)(lock);
    return screen;
}
static bool sendBack(UiEvent event) {
    const auto base = game::image.base_address;
    void *queue = reinterpret_cast<void *(*)()>(base + 0x44D1120)();
    alignas(16) const UiEvent record = event;
    return queue && reinterpret_cast<int (*)(void *, unsigned, const UiEvent *)>(
        base + 0x1B96760)(queue, cellphone, &record) != 0;
}
#endif
