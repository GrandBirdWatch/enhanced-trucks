// Vehicle tab, 1.0.2.1. The game's driver-only anchor action already has
// raised/lowered states. Use its script ID on a private menu snapshot only.
// The actual truck never gets an anchor or any other new vehicle ability.
namespace cabDock {
constexpr uint32_t action = 0x39c0f7d9, title = 0xcb6c2fbe;
constexpr uint32_t raised = 0xb857716d, lowered = 0x32846852;
struct Key {
    uint32_t id, flags;
};
struct Item {
    uint32_t id, description, iconLow, iconHigh, texture;
};
struct Row {
    const Key *key;
    int type, first, count, current, flags, mode;
};
struct Menu {
    int meta, count;
    Row rows[32];
    int itemMeta, items;
    const Item *options[128];
};
static_assert(sizeof(Row) == 32 && offsetof(Menu, options) == 0x410 && sizeof(Menu) == 0x810);
struct Copy {
    Menu menu;
    Key key;
    Item choices[2];
    bool append(const Menu &src, bool down) {
        if (src.count <= 0 || src.count >= 32 || src.items < 1 || src.items > 126)
            return false;
        const Row *sample = nullptr;
        int next = src.items;
        for (int i = 0; i < src.count; ++i) {
            const auto &row = src.rows[i];
            if (row.count == 0 || row.first == -1)
                continue; // omitted by the native menu builder
            if (!row.key || row.key->id == action || row.first < 0 || row.count < 1 ||
                row.count > 128 || row.first > 128 - row.count)
                return false;
            if (row.first + row.count > next)
                next = row.first + row.count;
            if (row.key->id == 0xa395b45a) // Stock headlights use the vehicle tile layout.
                sample = &row;
        }
        if (!sample || next > 126)
            return false;
        memcpy(&menu, &src, sizeof menu);
        key = {action, sample->key->flags};
        // The game's option stores a 64-bit dictionary name, split across
        // both cells. Keep the native raise/lower labels for the actions.
        choices[0] = {raised, 0x1c3df493, 0x50ad07cf, 0x8f08a364, 0}; // vehicle_close_boot
        choices[1] = {lowered, 0x2bc7e0e1, 0x0c28fac7, 0x9938b082, 0}; // vehicle_open_boot
        menu.options[next] = &choices[0];
        menu.options[next + 1] = &choices[1];
        menu.items = next + 2;
        menu.rows[menu.count++] = {&key, sample->type, next, 2, next + int(down), 0, sample->mode};
        return true;
    }
};
using ListFn = void (*)(const Entity *, void *);
using BuildFn = void (*)(const Menu *, void *, void *, const void *);
using ChooseFn = void (*)(const Entity *, int, int, int);
using TextFn = void *(*)(void *, unsigned, unsigned, void *);
static ListFn list;
static BuildFn build;
static ChooseFn choose;
static TextFn localize;
static bool enabled{};
static SRWLOCK gate = SRWLOCK_INIT;
struct State {
    Entity truck{};
    int slot = -1;
    bool down{}, moving{}, parkedHere{};
    int rows{}, items{};
    int pending = -1;
    unsigned seen{}, titles{}, skipped{};
};
static State state;
static thread_local Entity query;
static thread_local uint64_t labelUntil;
static void identify(Entity h) {
    if (!enabled)
        return;
    if (!carrier(h) || !transporter(h))
        h = {};
    auto *vehicle = findVehicle(h);
    bool stopped = h.valid() && parked(h) && (!vehicle || vehicle->steel.mode == Idle);
    AcquireSRWLockExclusive(&gate);
    bool changed = state.truck != h;
    if (changed) {
        state = {};
        state.truck = h;
    }
    state.down = vehicle && vehicle->deck.active() && !vehicle->deck.closing;
    state.moving = vehicle && vehicle->deck.busy();
    state.parkedHere = stopped;
    ReleaseSRWLockExclusive(&gate);
    if (changed && h.valid())
        logLine("Benson dock: driver in carrier.");
}
static void readList(const Entity *h, void *out) {
    Entity save = query;
    labelUntil = 0;
    AcquireSRWLockShared(&gate);
    query = h && *h == state.truck ? *h : Entity{};
    ReleaseSRWLockShared(&gate);
    list(h, out);
    query = save;
}
static void makeMenu(const Menu *src, void *out, void *types, const void *filter) {
    if (!query.valid() || !src || !out || !types || filter)
        return build(src, out, types, filter);
    AcquireSRWLockShared(&gate);
    State s = state;
    ReleaseSRWLockShared(&gate);
    Copy copy;
    bool down = s.parkedHere && s.pending >= 0 ? s.pending != 0 : s.down;
    if (s.truck != query || !copy.append(*src, down)) {
        AcquireSRWLockExclusive(&gate);
        if (state.truck == query) {
            state.slot = -1;
            state.rows = src->count;
            state.items = src->items;
            ++state.skipped;
        }
        ReleaseSRWLockExclusive(&gate);
        return build(src, out, types, filter);
    }
    // The builder copies the values into script-owned arrays synchronously.
    // Never give the VM an ASI-owned script object or mutate the live menu.
    build(&copy.menu, out, types, filter);
    int index = 0;
    for (int i = 0; i < src->count; ++i)
        index += src->rows[i].count != 0 && src->rows[i].first != -1;
    AcquireSRWLockExclusive(&gate);
    if (state.truck == query) {
        state.slot = index;
        ++state.seen;
        labelUntil = GetTickCount64() + 20;
    }
    ReleaseSRWLockExclusive(&gate);
}
static void *textForRow(void *out, unsigned table, unsigned hash, void *args) {
    if (hash == action && labelUntil && GetTickCount64() <= labelUntil) {
        labelUntil = 0;
        AcquireSRWLockExclusive(&gate);
        if (state.slot >= 0) {
            hash = title;
            ++state.titles;
        }
        ReleaseSRWLockExclusive(&gate);
    }
    return localize(out, table, hash, args);
}
static void confirm(const Entity *h, int index, int value, int source) {
    AcquireSRWLockExclusive(&gate);
    bool ours = h && *h == state.truck && index >= 0 && index == state.slot && source == 1;
    if (ours && !state.moving && state.pending < 0 && value == int(!state.down))
        state.pending = value;
    ReleaseSRWLockExclusive(&gate);
    if (!ours)
        choose(h, index, value, source);
}
static void process() {
    if (!enabled)
        return;
    // Only the script fiber may call natives or initiate a rollback.
    AcquireSRWLockExclusive(&gate);
    State s = state;
    state.pending = -1;
    auto *vehicle = findVehicle(s.truck);
    state.moving = (vehicle && vehicle->deck.busy()) || s.pending >= 0;
    state.down = vehicle && vehicle->deck.active() && !vehicle->deck.closing;
    ReleaseSRWLockExclusive(&gate);
    static Entity reported{};
    static bool added{}, named{}, skipped{};
    if (reported != s.truck) {
        reported = s.truck;
        added = named = skipped = false;
    }
    if (s.seen && !added) {
        char line[80];
        snprintf(line, sizeof line, "Benson dock: appended bed at index %d.", s.slot);
        logLine(line);
        added = true;
    }
    if (s.titles && !named) {
        logLine("Benson dock: localized bed title.");
        named = true;
    }
    if (s.skipped && !skipped) {
        char line[100];
        snprintf(line, sizeof line, "Benson dock: skipped existing action or layout rows=%d items=%d.",
                 s.rows, s.items);
        logLine(line);
        skipped = true;
    }
    if (s.pending < 0 || (vehicle && vehicle->deck.busy()) ||
        s.pending == int(vehicle && vehicle->deck.active()) || driven() != s.truck)
        return;
    auto &selected = trackVehicle(s.truck);
    auto &deck = selected.deck;
    deck.toggle(s.truck, selected.steel, selected.cargo, true);
    bool accepted = s.pending ? deck.active() : deck.closing;
    AcquireSRWLockExclusive(&gate);
    state.down = deck.active() && !deck.closing;
    state.moving = deck.busy();
    ReleaseSRWLockExclusive(&gate);
    logLine(!accepted ? "Benson dock: declined, check driver, parking, load and ramp."
                      : (s.pending ? "Benson dock: lower." : "Benson dock: raise."));
}
#ifndef MULE_TEST
static void install() {
    size_t bytes{};
    auto base = static_cast<unsigned char *>(getGameImage(&bytes));
    if (!base || bytes < 0x3826d90 || getGameVersion() != 1794606036u)
        return;
    auto add = [&](size_t offset, auto fn, auto &orig, const char *sig) {
        return hookInstall(base + offset, (void *)fn, (void **)&orig, sig, 16) > 0;
    };
    const char *entry = "\x56\x57\x53\x48\x83\xec\x30\x48\x8b\x01\x48\x8b\x49\x08\x48\x89";
    enabled = add(0x3826c00, confirm, choose, entry) &&
              add(0x3758ae0, textForRow, localize,
                  "\x48\x83\xec\x28\x4c\x89\x4c\x24\x20\x45\x31\xc9\xe8\x0f\x00\x00") &&
              add(0x3819880, makeMenu, build,
                  "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xec\x48") &&
              add(0x3826cf0, readList, list, entry);
    logLine(enabled ? "Benson dock: vehicle tab ready." : "Benson dock: unavailable.");
}
#endif
} // namespace cabDock
