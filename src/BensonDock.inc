// Vehicle tab, 1.0.2.1. The game's driver-only anchor action already has
// raised/lowered states. Use its script ID on a private menu snapshot only.
// The actual truck never gets an anchor or any other new vehicle ability.
namespace cabDock {
constexpr uint32_t action = 0x39c0f7d9, title = 0xcb6c2fbe;
constexpr uint32_t raised = 0xb857716d, lowered = 0x32846852;
// 1.0.2.1 vehicle action catalogue, Tow Hook. The in-car UNHOOK
// interaction is a text label and has no entry in this catalogue.
constexpr uint32_t towHook = 0x98da7b25, towGroup = 0x431b3730;
constexpr uint32_t detached = 0x82e01912, attached = 0x7c28b6fc;
constexpr int detachValue = 0, attachedValue = 1;
constexpr int unhook = 2; // internal command only, never a bed option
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
    Key key, releaseKey;
    Item choices[4];
    int bedSlot = -1, releaseSlot = -1, visible = 0;
    bool append(const Menu &src, bool down, bool allowRelease) {
        bedSlot = releaseSlot = -1;
        visible = 0;
        int sixth = -1;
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
            if (row.key->id == towHook || row.key->id == TrackUnhook::title) allowRelease = false;
            if (visible++ == 5) sixth = i;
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
        const Row bed{&key, sample->type, next, 2, next + int(down), 0, sample->mode};
        bedSlot = visible;
        if (allowRelease && menu.items <= 126 && menu.count <= 30) {
            // Keep the factory state order, descriptions and hook icons.
            choices[2] = {detached, 0xc8295ae4, 0xa42219db, 0x05bd811a, 0};
            choices[3] = {attached, 0xe19ef016, 0xc4bdf551, 0x42f7c548, 0};
            releaseKey = {towHook, towGroup};
            const Row release{&releaseKey, sample->type, menu.items, 2, menu.items+attachedValue, 0, sample->mode};
            menu.options[menu.items++] = &choices[2];
            menu.options[menu.items++] = &choices[3];
            if (sixth >= 0) {
                // Keep both controls in the first seven positions, preserving
                // every stock row. Translate displaced indices on confirmation.
                memmove(menu.rows+sixth+2,menu.rows+sixth,(src.count-sixth)*sizeof(Row));
                menu.rows[sixth] = release;
                menu.rows[sixth+1] = bed;
                menu.count += 2;
                releaseSlot = 5;
                bedSlot = 6;
            } else {
                menu.rows[menu.count++] = bed;
                menu.rows[menu.count++] = release;
                releaseSlot = bedSlot+1;
            }
        } else {
            menu.rows[menu.count++] = bed;
        }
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
    Entity eligible{}, shown{}, requested{};
    int slot = -1, releaseSlot = -1, stockCount{};
    bool verified{};
    bool down{}, moving{}, parkedHere{};
    int rows{}, items{};
    int pending = -1;
    unsigned seen{}, titles{}, skipped{};
};
static State state;
static thread_local Entity query;
// Keep only the handle of the last truck offered our controls. A tile
// retained by the VM can outlive the cargo, driver or parking permission.
static Entity lastMenuTruck;
static thread_local bool selectorRead;
struct Selection {
    Entity truck{};
    int bed = -1, release = -1, stock{};
};
static thread_local Selection selection;
static bool selectorPc(uint32_t pc) {
    // gamemodes 1.0.2.1 reads current at 1dfb22, then independently
    // queries count and index via 166624. A missing row gives count zero
    // and the script computes (current + 1) % count at 1dfb76.
    return pc == 0x1dfb22 || pc == 0x16669b;
}
static thread_local uint64_t labelUntil;
// gamemodes 1.0.2.1 calls the visibility predicate at 1ae66a after
// building the list. Its Tow Hook branch requires an existing towed
// entity. A bed attachment is deliberately not a physical tow rope.
struct TowCheck {
    Entity truck{}, car{};
    uint64_t until{};
    uint32_t source{};
};
static thread_local TowCheck check;
static bool dockList(uint32_t pc) {
    return pc == 0x23e867 || pc == 0x23eb0d || pc == 0x23ecb3;
}
static bool supplyLoad(const TowCheck &ticket, const State &current, uint64_t now,
                       uint32_t pc, Entity vehicle, Entity &result) {
    if (pc != 0x1ae88c || !dockList(ticket.source) || now > ticket.until ||
        result.valid() || !vehicle.valid() || vehicle != ticket.truck || vehicle != current.truck ||
        !current.verified || current.releaseSlot < 0 || current.moving || current.pending >= 0 ||
        !ticket.car.valid() || ticket.car != current.shown || ticket.car != current.eligible)
        return false;
    result = ticket.car;
    return true;
}
#ifndef MULE_TEST
// The VM records the bytecode address immediately before calling a native
// (3de74fb). Use the loader's TLS mapping, never the native caller's return
// address: all script native calls share the same interpreter call site.
static uint32_t scriptPc() {
    auto tls = steelSpawn::block();
    int depth{};
    uint32_t pc{};
    if (!tls || !steelSpawn::read(tls+0xf30,depth) || depth<0 || depth>=128 ||
        !steelSpawn::read(tls+0xb2c+8*depth,pc)) return 0;
    return pc;
}
struct TowNative {
    const Entity *args;
    Entity *result;
    int inputs, outputs;
};
static void (*stockTow)(TowNative *);
static void towForDock(TowNative *ctx) {
    stockTow(ctx);
    if (!check.car.valid() || !ctx || ctx->inputs!=2 || ctx->outputs!=2 ||
        !ctx->args || !ctx->result || *ctx->args!=check.truck) return;
    const auto now = GetTickCount64();
    if (now > check.until) { check = {}; return; }
    const auto pc = scriptPc();
    AcquireSRWLockShared(&gate);
    const bool supplied = supplyLoad(check,state,now,pc,*ctx->args,*ctx->result);
    ReleaseSRWLockShared(&gate);
    static thread_local Entity reported{};
    if (supplied && reported != check.car) {
        reported = check.car;
        logLine("Benson dock: Tow Hook visibility check received confirmed cargo.");
    }
    check = {};
}
#endif
static Entity releaseTarget(Entity truck, const VehicleState *v) {
    if (!v || v->deck.busy() || v->deck.waitingRig || npcRelease::busy(truck) ||
        (v->steel.mode != Idle && v->steel.mode != Down && v->steel.mode != Ready) ||
        !v->cargo.car.valid() || !securedForSlide(truck, v->cargo) ||
        (v->cargo.mount.active && !trackedModel(v->cargo.model)))
        return {};
    return v->cargo.car;
}
static void identify(Entity h) {
    if (!enabled)
        return;
    if (!carrier(h) || !transporter(h))
        h = {};
    auto *vehicle = findVehicle(h);
    bool stopped = h.valid() && parked(h);
    Entity target = stopped ? releaseTarget(h, vehicle) : Entity{};
    AcquireSRWLockExclusive(&gate);
    bool changed = state.truck != h;
    if (changed) {
        state = {};
        state.truck = h;
    }
    state.down = vehicle && vehicle->deck.active() && !vehicle->deck.closing;
    state.moving = vehicle && vehicle->deck.busy();
    state.parkedHere = stopped && (!vehicle || vehicle->steel.mode == Idle);
    state.eligible = target;
    if (state.shown != target)
        state.shown = {};
    if (state.requested != target)
        state.requested = {};
    ReleaseSRWLockExclusive(&gate);
    if (changed && h.valid())
        logLine("Benson dock: driver in carrier.");
}
static void readListAt(const Entity *h, void *out, uint32_t pc) {
    Entity save = query;
    const bool priorRead = selectorRead;
    selection = {};
    check = {};
    labelUntil = 0;
    AcquireSRWLockShared(&gate);
    selectorRead = selectorPc(pc) && h && h->valid() && (*h == state.truck || *h == lastMenuTruck);
    query = h && (*h == state.truck || selectorRead) ? *h : Entity{};
    ReleaseSRWLockShared(&gate);
    list(h, out);
    query = save;
    selectorRead = priorRead;
}
static void readList(const Entity *h, void *out) {
#ifndef MULE_TEST
    readListAt(h, out, scriptPc());
#else
    readListAt(h, out, 0);
#endif
}
#ifndef MULE_TEST
// Inspect the synchronous builder result once per offered pair. Its script
// arrays contain values copied from the rows, never pointers to our Row.
static bool verifySelector(void *out, int slot, uint32_t key, uint32_t option) {
    struct Array { uint64_t header; uint32_t size, capacity, stride, flags; };
    struct Selector { const unsigned char *options; int current; Key id; int type; };
    static_assert(sizeof(Selector)==24 && offsetof(Selector,id)==12);
    const unsigned char *rows{};
    Array list{}, items{};
    Selector row{};
    uint32_t finalId{};
    return slot>=0 && PoseView::read(static_cast<unsigned char *>(out),rows) &&
           PoseView::read(rows,list) && list.size>unsigned(slot) && list.size<=32 &&
           !(list.flags&1) && list.stride==sizeof(Selector) &&
           PoseView::read(rows+0x28+slot*list.stride,row) && row.id.id==key &&
           PoseView::read(row.options,items) && items.size==2 && !(items.flags&1) &&
           items.stride>=20 && items.stride<=64 &&
           PoseView::read(row.options+0x28+items.stride,finalId) && finalId==option;
}
#endif
static void makeMenu(const Menu *src, void *out, void *types, const void *filter) {
    if (!query.valid() || !src || !out || !types || filter)
        return build(src, out, types, filter);
    AcquireSRWLockShared(&gate);
    State s = state;
    ReleaseSRWLockShared(&gate);
    Copy copy;
    bool down = s.parkedHere && s.pending >= 0 && s.pending != unhook ? s.pending != 0 : s.down;
    const bool offer = s.truck == query && s.eligible.valid() && !s.moving && s.pending < 0;
    if ((!selectorRead && s.truck != query) || !copy.append(*src, down, selectorRead || offer)) {
        AcquireSRWLockExclusive(&gate);
        if (state.truck == query) {
            state.slot = state.releaseSlot = -1;
            state.shown = {};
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
    if (selectorRead) {
        // Rebuilding the selector is read-only. It must neither expose a
        // hidden tile nor re-arm it for a replacement load.
        selection = {query,copy.bedSlot,copy.releaseSlot,copy.visible};
        return;
    }
    bool verified = false;
#ifndef MULE_TEST
    if (copy.releaseSlot>=0)
        verified = (s.verified && s.shown.valid() && s.releaseSlot==copy.releaseSlot) ||
                   (verifySelector(out,copy.releaseSlot,towHook,attached) &&
                    verifySelector(out,copy.bedSlot,action,lowered));
#endif
    AcquireSRWLockExclusive(&gate);
    if (state.truck == query) {
        state.slot = copy.bedSlot;
        state.releaseSlot = copy.releaseSlot;
        state.stockCount = copy.visible;
        state.verified = verified;
        lastMenuTruck = query;
        state.shown = state.releaseSlot >= 0 && offer && s.eligible == state.eligible
                          ? s.eligible : Entity{};
        ++state.seen;
        labelUntil = GetTickCount64() + 20;
#ifndef MULE_TEST
        if (verified && state.shown.valid()) {
            const auto pc = scriptPc();
            if (dockList(pc)) check = {query,state.shown,labelUntil,pc};
            static thread_local uint32_t lastPc = UINT32_MAX;
            if (lastPc != pc && (lastPc == UINT32_MAX || dockList(pc))) {
                lastPc = pc;
                char line[96];
                snprintf(line,sizeof line,"Benson dock: vehicle list script pc=%x filter=%d.",pc,dockList(pc));
                logLine(line);
            }
        }
#endif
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
    // Use the same index mapping that supplied this click's option count.
    // Drop stale custom actions instead of forwarding them to a stock tile.
    const Selection layout = h && *h == selection.truck && selection.truck.valid()
        ? selection : Selection{state.truck,state.slot,state.releaseSlot,state.stockCount};
    selection = {};
    const bool release = index == layout.release;
    const bool driver = h && *h == layout.truck && index >= 0 && source == 1;
    const bool ours = driver && (index == layout.bed || release);
    if (driver && !ours && layout.release>=0 && layout.release<layout.bed &&
        index>layout.bed && index<layout.stock+2) index -= 2;
    if (ours && state.truck == layout.truck && !state.moving && state.pending < 0) {
        if (release && value == detachValue && state.shown.valid() && state.shown == state.eligible) {
            state.requested = state.shown;
            state.pending = unhook;
        } else if (!release && value == int(!state.down)) {
            state.pending = value;
        }
    }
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
    state.requested = {};
    if (s.pending >= 0)
        state.shown = state.eligible = {};
    auto *vehicle = findVehicle(s.truck);
    state.moving = (vehicle && vehicle->deck.busy()) || s.pending >= 0;
    state.down = vehicle && vehicle->deck.active() && !vehicle->deck.closing;
    ReleaseSRWLockExclusive(&gate);
    static Entity reported{}, offered{};
    static bool added{}, named{}, skipped{};
    if (reported != s.truck) {
        reported = s.truck;
        offered = {};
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
    if (offered != s.shown) {
        offered = s.shown;
        if (offered.valid()) {
            char line[128];
            snprintf(line,sizeof line,"Benson dock: Tow Hook slot=%d bed=%d stock=%d action=%08x vm=%d.",
                     s.releaseSlot,s.slot,s.stockCount,towHook,s.verified);
            logLine(line);
        }
    }
    if (s.skipped && !skipped) {
        char line[100];
        snprintf(line, sizeof line, "Benson dock: skipped existing action or layout rows=%d items=%d.",
                 s.rows, s.items);
        logLine(line);
        skipped = true;
    }
    if (s.pending == unhook) {
        if (!s.requested.valid() || s.requested != s.eligible || driven() != s.truck ||
            !parked(s.truck) || !carrier(s.truck) || !transporter(s.truck) ||
            releaseTarget(s.truck, vehicle) != s.requested)
            return logLine("Benson dock: stale or unsafe unhook cancelled.");
        auto &load = vehicle->cargo;
        if (load.mount.active) {
            requestTrackRelease(load);
            logLine("Benson dock: tracked unhook requested.");
        } else {
            load.mount.releasing = true;
            load.timeout = 1.f;
            load.wait = 0;
            game::invoke<void>(vise::natives::VEHICLE::_DETACH_VEHICLE_FROM_ANY_CARRIER, load.car);
            logLine("Benson dock: native unhook requested.");
        }
        // Normal cargo monitoring confirms the disconnect, cleans the slot
        // and blocks re-latching until a fresh approach. It also handles
        // asynchronous releases on subsequent ticks.
        auto &deck = vehicle->deck;
        monitor(0.f, deck.active() ? deck.lowered : vehicle->steel, load, deck.active());
        return;
    }
    if (s.pending < 0 || npcRelease::busy(s.truck) || (vehicle && vehicle->deck.busy()) ||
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
template<class Add, class Remove>
static bool installTab(Add add, Remove remove) {
    const char *entry = "\x56\x57\x53\x48\x83\xec\x30\x48\x8b\x01\x48\x8b\x49\x08\x48\x89";
    const int selection = add(0x3826c00, confirm, choose, entry);
    if (!selection)
        return false;
    const int builder = add(0x3819880, makeMenu, build,
        "\x41\x57\x41\x56\x41\x55\x41\x54\x56\x57\x55\x53\x48\x83\xec\x48");
    if (!builder || !add(0x3826cf0, readList, list, entry)) {
        if (builder)
            remove(builder);
        remove(selection);
        return false;
    }
    // Shared text lookup may already belong to another plugin after a switch.
    // The icons and selection use the native action independently of its title.
    if (!add(0x3758ae0, textForRow, localize,
             "\x48\x83\xec\x28\x4c\x89\x4c\x24\x20\x45\x31\xc9\xe8\x0f\x00\x00"))
        logLine("Benson dock: using native action title.");
    return true;
}
#ifndef MULE_TEST
static void install() {
    size_t bytes{};
    auto base = static_cast<unsigned char *>(getGameImage(&bytes));
    if (!base || bytes < 0x3826d90 || getGameVersion() != 1794606036u)
        return;
    enabled = installTab([&](size_t offset, auto fn, auto &orig, const char *sig) {
        return hookInstall(base + offset, (void *)fn, (void **)&orig, sig, 16);
    }, hookRemove);
    logLine(enabled ? "Benson dock: vehicle tab ready." : "Benson dock: unavailable.");
    if (enabled && bytes >= 0x4a82fc0) {
        const char *entry = "\x56\x57\x53\x48\x83\xec\x40\x83\x79\x10\x00\x48\x89\xce\x78\x47";
        const int token = hookInstall(base+0x4a82fb0,(void *)towForDock,(void **)&stockTow,entry,16);
        logLine(token ? "Benson dock: Tow Hook visibility adapter ready."
                      : "Benson dock: Tow Hook visibility adapter unavailable.");
    }
}
#endif
} // namespace cabDock
