#pragma once
#include "Common.h"
#include "../../common/Vehicle.h"
#include "../../common/World.h"

// Read-only by default. Catalogue offsets for 1.0.2.1 follow Maze Exhausts
// (see Common-LICENSE.txt). Never append a part, slot or group.
namespace etshop::parts {
enum class State { Unknown, Ineligible, Factory, Stock, Wide };
namespace detail {
constexpr uint32_t bed = 0x09C65B81u, bedSlot = 0x1C9DD6FEu;
constexpr uint32_t stickerSlots[] = {0x574AC2CD, 0x9128A436, 0x9D8534A4, 0x90F3C780, 0x24976C6B, slotWidth};
constexpr uint32_t kit(uint64_t model) {
    switch (model) {
    case 0x449A8943A9DA8B26ull: return 0xE63A8533;
    case 0xDDEF8843112B2F92ull: return 0x133B5DA6;
    case 0xA8E5B3B75595F855ull: return 0x2F0CAB8F;
    default: return 0;
    }
}
template<class Slot>
State classify(uint64_t model, const uint32_t *ids, int n, Slot slot) {
    if (!kit(model)) return State::Ineligible;
    if (!ids || n < 0 || n > 512) return State::Unknown;
    bool carrier = false;
    State selection = State::Factory;
    for (int i = 0; i < n; ++i) {
        const auto id = ids[i], s = slot(id);
        if (!id || !s || s == UINT32_MAX) return State::Unknown;
        if (s == bedSlot) {
            if (id != bed || carrier) return State::Ineligible;
            carrier = true;
        } else if (s == slotWidth) {
            if (selection != State::Factory) return State::Unknown;
            if (id == partWide) selection = State::Wide;
            else if (id == partStock) selection = State::Stock;
            else return State::Ineligible;
        } else {
            for (auto other : stickerSlots)
                if (s == other) return State::Ineligible;
        }
    }
    return carrier ? selection : State::Ineligible;
}
struct Receipt {
    Entity vehicle{};
    uint64_t model{};
    State state{};
    State verified(Entity h, uint64_t key, State observed) const {
        if (observed != State::Wide && observed != State::Stock) return observed;
        return vehicle == h && model == key && state == observed ? state : State::Ineligible;
    }
};
inline uint32_t slotOf(uint32_t id) {
    return game::invoke<uint32_t>(vise::natives::VEHICLE::_GET_VEHICLE_MOD_ITEM_SLOT, id);
}
inline State readVehicle(Entity h, uint64_t key) {
    if (!kit(key)) return State::Ineligible;
    uint32_t ids[512]{};
    int n = getVehicleParts(h, ids, 512);
    const auto state = classify(key, ids, n, slotOf);
    return game::world::same(h, key) ? state : State::Unknown;
}

template<class T>
bool read(uintptr_t p, T &v) {
    return p >= 65536 && p < 0x800000000000ull - sizeof v && memRead((const void *)p, &v, sizeof v);
}
struct List {
    uint32_t capacity, count;
    uintptr_t ptr;
    bool valid(uint32_t limit) const {
        return count && count <= capacity && capacity <= limit && ptr;
    }
};
struct Entry {
    uintptr_t methods, unknown, definition;
    uint8_t flags[8];
    uint32_t id;
    bool valid(uint32_t key) const {
        return definition && flags[1] == 1 && !flags[2] && key && id == key;
    }
};
static_assert(offsetof(Entry, id) == 0x20);
struct Catalogue {
    List rows{};
    uint8_t sortable{}, unsorted{}, changed{}, pad{}, pending{};
    uintptr_t address{};
    bool load(uintptr_t image, uintptr_t rva) {
        return read(image+rva, address) && read(address+0x10, rows) && rows.valid(131072) &&
               read(address+0x20, sortable) && sortable == 1 && read(address+0x21, unsorted) && !unsorted &&
               read(address+0x24, pending) && !pending;
    }
    uintptr_t find(uintptr_t base, uint32_t id, Entry &e) const {
        uint32_t lo = 0, hi = rows.count;
        while (lo < hi) {
            const auto mid = (lo + hi)/2;
            uint32_t offset{};
            if (!read(rows.ptr + 4*mid, offset) || !offset || !read(base + offset, e)) return 0;
            if (e.id == id) return e.valid(id) ? base + offset : 0;
            if (e.id < id) lo = mid + 1;
            else hi = mid;
        }
        return 0;
    }
};
struct Part {
    uintptr_t methods;
    uint32_t id, slot, item, extra[3];
    List elements, tags;
    uint64_t mask;
};
struct Group {
    uintptr_t methods;
    uint32_t id, flags;
    List slots, parts, exclusions;
    uint64_t mask;
};
static_assert(sizeof(Part) == 0x48 && sizeof(Group) == 0x48);
struct Binding {
    uintptr_t wide{}, stock{}, group{};
    uint64_t oldMask{};
    uintptr_t wideEntry{}, stockEntry{}, groupEntry{};
    static bool owns(uintptr_t row, uintptr_t def, uint32_t id) {
        Entry e{};
        uint32_t key{};
        return read(row, e) && e.valid(id) && e.definition == def && read(def + 8, key) && key == id;
    }
    bool current() const {
        return owns(wideEntry, wide, partWide) && owns(stockEntry, stock, partStock) &&
               owns(groupEntry, group, 0x82D352B5);
    }
};
struct CatalogueView {
    uintptr_t image{}, base{};
    Catalogue parts{}, models{}, slots{};
    bool load() {
        size_t n{};
        image = uintptr_t(getGameImage(&n));
        return image && game::supportedImage(getGameVersion(), n) && read(image + 0xAB83EC0, base) &&
               base && parts.load(image, 0xAB83EB8) && models.load(image, 0xA922F20) &&
               slots.load(image, 0x093F35B8);
    }
    bool methods(uintptr_t table, uintptr_t rva) const {
        uintptr_t fn{};
        return read(table + 0x20, fn) && fn == image + rva;
    }
    bool marker(uint32_t id, uint32_t expectedTag, uintptr_t &def, uintptr_t &row) const {
        Entry e{};
        Part p{};
        uint32_t tag{};
        row = parts.find(base, id, e);
        if (!row || !read(e.definition, p) || !methods(p.methods, 0xA79280) ||
            p.id != id || p.slot != slotWidth || p.item || p.mask || p.elements.count ||
            p.extra[0] || p.extra[1] || p.extra[2] || !p.tags.valid(1) ||
            !read(p.tags.ptr, tag) || tag != expectedTag) return false;
        def = e.definition;
        return true;
    }
    bool inspect(Binding &b) const {
        Entry e{};
        uintptr_t table{};
        return slots.find(base, slotWidth, e) && read(e.definition, table) && methods(table, 0x32D7260) &&
               marker(partWide, 0x36897FE4, b.wide, b.wideEntry) &&
               marker(partStock, 0x6787262B, b.stock, b.stockEntry) &&
               b.stock != b.wide;
    }
    bool checkGroup(uint64_t key, Binding &b) const {
        Entry e{};
        const auto model = models.find(base, kit(key), e);
        uint64_t name{};
        List groups{};
        if (!model || !read(e.definition + 0x18, name) || name != key ||
            !read(model + 0x58, groups) || !groups.valid(512)) return false;
        uintptr_t pointers[512]{};
        if (!memRead((void *)groups.ptr, pointers, groups.count * sizeof(uintptr_t))) return false;
        bool hasBed = false;
        for (unsigned i = 0; i < groups.count; ++i) {
            if (!read(pointers[i], e)) return false;
            if (e.valid(0x72DF6892)) hasBed = true;
            if (!e.valid(0x82D352B5)) continue;
            Group g{};
            if (b.group || !read(e.definition, g) || !methods(g.methods, 0x32D3320) || g.id != e.id ||
                (g.mask & shops) || g.slots.count != 6 || !g.slots.valid(6) || !g.parts.valid(256)) return false;
            uint32_t ids[256]{};
            if (!memRead((void *)g.slots.ptr, ids, 6 * sizeof(uint32_t))) return false;
            for (auto s : stickerSlots) {
                bool found = false;
                for (unsigned j = 0; j < 6; ++j) found |= ids[j] == s;
                if (!found) return false;
            }
            b.group = e.definition;
            b.groupEntry = pointers[i];
            b.oldMask = g.mask;
            if (!memRead((void *)g.parts.ptr, ids, g.parts.count * sizeof(uint32_t))) return false;
            unsigned wide = 0, stock = 0;
            for (unsigned j = 0; j < g.parts.count; ++j) {
                Part p{};
                if (!parts.find(base, ids[j], e) || !read(e.definition, p) || p.id != ids[j] ||
                    (p.mask & shops)) return false;
                wide += e.definition == b.wide;
                stock += e.definition == b.stock;
            }
            if (wide != 1 || stock != 1) return false;
        }
        return hasBed && b.group;
    }
};
// Set the shop bit last and withdraw it first. Only undo values that
// still match exactly. Never publish an allocation owned by this DLL.
struct Field {
    uintptr_t addr{};
    uint64_t before{}, after{};
    bool small{};
    bool replace(uint64_t from, uint64_t to) const {
        MEMORY_BASIC_INFORMATION m{};
        if (!addr || addr % (small ? 4 : 8) || !VirtualQuery((void *)addr, &m, sizeof m) ||
            m.State != MEM_COMMIT || m.Protect != PAGE_READWRITE || m.Type != MEM_PRIVATE) return false;
        if (small)
            return uint32_t(InterlockedCompareExchange((volatile LONG *)addr, LONG(to), LONG(from))) == from;
        return uint64_t(InterlockedCompareExchange64((volatile LONG64 *)addr, LONG64(to), LONG64(from))) == from;
    }
    bool restore() const {
        uint64_t v{};
        auto probe = [&]() {
            return memRead((void *)addr, &v, small ? 4u : 8u);
        };
        return probe() && (v == before || (v == after && replace(after, before) && probe() && v == before));
    }
};
struct Lease {
    Field edits[5]{};
    unsigned owned{};
    Binding provider{};
    bool restore() {
        if (owned && !provider.current()) return false;
        for (int i = 4; i >= 0; --i)
            if ((owned & (1u << i)) && edits[i].restore()) owned &= ~(1u << i);
        return !owned;
    }
    bool apply(const Binding &b) {
        if (owned || !b.current() || (b.oldMask & shops)) return false;
        provider = b;
        edits[0] = {b.wide + 0x10, 0, itemWide, true};
        edits[1] = {b.stock + 0x10, 0, itemStock, true};
        edits[2] = {b.wide + 0x40, 0, shops};
        edits[3] = {b.stock + 0x40, 0, shops};
        edits[4] = {b.group + 0x40, b.oldMask, b.oldMask | shops};
        for (unsigned i = 0; i < 5; ++i) {
            if (!edits[i].replace(edits[i].before, edits[i].after)) {
                restore();
                return false;
            }
            owned |= 1u << i;
        }
        return true;
    }
};
inline Lease lease{};
inline Receipt receipt{};
inline Entity active{};
inline uint64_t model{};
inline bool checked{};
} // namespace detail

inline bool prepare() {
    if (detail::lease.owned) return detail::active.valid() && detail::lease.provider.current();
    detail::CatalogueView view{};
    detail::Binding binding{};
    return detail::checked = view.load() && view.inspect(binding) &&
        detail::slotOf(partWide) == slotWidth && detail::slotOf(partStock) == slotWidth &&
        detail::slotOf(detail::bed) == detail::bedSlot;
}
inline bool ready() { return safeSlot && detail::checked; }
inline State installed(Entity h) {
    if (!game::world::alive(h)) return State::Unknown;
    const auto key = game::world::model(h);
    auto observed = detail::readVehicle(h, key);
    if (observed == State::Factory && detail::receipt.vehicle == h && !detail::active.valid())
        detail::receipt = {};
    return detail::receipt.verified(h, key, observed);
}
inline bool close() {
    detail::active = {};
    detail::model = 0;
    detail::checked = false;
    if (detail::lease.restore()) return true;
    logLine("Deck shop: a temporary catalogue field changed. Restore incomplete, refusing a new offer.");
    return false;
}
inline bool offer(Entity h) {
    if (!ready() || !h.valid() || game::world::driven() != h) {
        if (detail::lease.owned) close();
        return false;
    }
    if (detail::lease.owned) {
        if (detail::active == h && game::world::same(h, detail::model) &&
            detail::lease.provider.current()) {
            auto now = detail::readVehicle(h, detail::model);
            if (now == State::Factory || now == State::Stock || now == State::Wide) return true;
        }
        close();
        return false;
    }
    const auto key = game::world::model(h);
    if (detail::receipt.vehicle.valid() && detail::receipt.vehicle != h) return false;
    State initial = installed(h);
    if (initial != State::Factory && initial != State::Wide && initial != State::Stock) return false;
    detail::CatalogueView view{};
    detail::Binding b{};
    if (!view.load() || !view.inspect(b) || !view.checkGroup(key, b) ||
        game::world::driven() != h || !game::world::same(h, key) || installed(h) != initial) return false;
    if (!detail::lease.apply(b)) {
        close();
        return false;
    }
    detail::active = h;
    detail::model = key;
    return true;
}
// Only an explicit checkout for one of our SKUs can authorize a change.
// A preview or a matching part already present on another car cannot.
inline bool commit(Entity h, uint32_t sku) {
    if (!ready() || !h.valid() || detail::active != h || game::world::driven() != h ||
        (sku != itemWide && sku != itemStock)) return false;
    const auto state = sku == itemWide ? State::Wide : State::Stock;
    if (detail::readVehicle(h, detail::model) != state) return false;
    detail::receipt = {h, detail::model, state};
    return true;
}
inline bool shutdown() {
    detail::receipt = {};
    return close();
}
} // namespace etshop::parts
