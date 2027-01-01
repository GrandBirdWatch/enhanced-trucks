#pragma once
#include "Common.h"
#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <new>

// Layout references: Maze Wheels, see Store-LICENSE.txt. Only the active
// script thread publishes descriptors. Never edit a donor or its subarrays.
namespace etshop::store {
constexpr uint32_t donor = 0xBE651661u, donorPart = 0x73C57F61u;
constexpr uint32_t widthCategory = 0xEF370AD6u, widthLink = 0xEF370AD7u;
constexpr uint32_t pageId = 0xEF370AD8u, groupId = 0xEF370AD9u;
constexpr uint32_t options[] = {itemWide, itemStock};
constexpr uint32_t partsList[] = {partWide, partStock};

struct Rows {
    uint8_t *data;
    uint16_t count, capacity;
    uint32_t extra;
    bool valid() const { return data && count && count <= capacity; }
};
static_assert(sizeof(Rows) == 16);
inline bool same(const Rows &a, const Rows &b) { return !std::memcmp(&a, &b, sizeof a); }
template<class T> inline T load(const void *p) {
    T v{};
    if (!memRead(p, &v, sizeof v)) return {};
    return v;
}
template<class T> inline T &field(uint8_t *row, size_t offset = 0) {
    return *reinterpret_cast<T *>(row + offset);
}
inline Rows list(void *ptr, size_t count) {
    return {static_cast<uint8_t *>(ptr), uint16_t(count), uint16_t(count), 0};
}
inline bool exchange(Rows *address, const Rows &from, const Rows &to) {
    if (!address || !same(load<Rows>(address), from)) return false;
    // Keep any neighbouring fields untouched. Shrink the count before
    // switching back to a smaller allocation.
    const bool grow = from.count <= to.count;
    auto ptr = [&] { return memWrite(&address->data, &to.data, sizeof to.data); };
    auto size = [&] { return memWrite(&address->count, &to.count, 4); };
    if ((grow ? ptr() && size() : size() && ptr()) && same(load<Rows>(address), to)) return true;
    Rows partial = grow ? from : to;
    partial.data = grow ? to.data : from.data;
    if (same(load<Rows>(address), partial))
        memWrite(address, &from, offsetof(Rows, extra));
    return false;
}

struct Arena {
    uint8_t *data{};
    size_t used{}, capacity{};
    uint8_t *alloc(size_t size) {
        size = (size + 7) & ~size_t(7);
        if (!data || !size || size > capacity - used) return nullptr;
        used += size;
        return data + used - size;
    }
    bool clone(Rows &rows, size_t stride, unsigned maxCount, unsigned spare = 0) {
        if (!rows.valid() || rows.count > maxCount || rows.count + spare > 65535) return false;
        auto *buf = alloc((size_t(rows.count) + spare) * stride);
        if (!buf || !memRead(rows.data, buf, rows.count * stride)) return false;
        rows.data = buf;
        rows.capacity = uint16_t(rows.count + spare);
        return true;
    }
};

// Insert into a private, size-checked, sorted copy. Preserve the original
// category pointers of unrelated SKUs even when their own row index changes.
inline uint8_t *find(Rows rows, size_t stride, uint32_t id) {
    unsigned lo = 0, hi = rows.count;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        auto *row = rows.data + mid * stride;
        const uint32_t key = field<uint32_t>(row);
        if (key == id) return row;
        if (key < id) lo = mid + 1;
        else hi = mid;
    }
    return nullptr;
}
inline uint8_t *insert(Rows &rows, size_t stride, uint32_t id, uint32_t copy = 0) {
    if (!rows.valid() || rows.count == rows.capacity) return nullptr;
    size_t index = 0;
    for (size_t i = 0; i < rows.count; ++i) {
        uint32_t value = field<uint32_t>(rows.data + i * stride);
        if (value == id || (i && value <= field<uint32_t>(rows.data + (i - 1) * stride))) return nullptr;
        index += value < id;
    }
    auto *dest = rows.data + index * stride;
    auto *source = copy ? find(rows, stride, copy) : nullptr;
    if (copy && !source) return nullptr;
    if (source && source >= dest) source += stride;
    std::memmove(dest + stride, dest, (rows.count++ - index) * stride);
    if (source) std::memcpy(dest, source, stride);
    else std::memset(dest, 0, stride);
    field<uint32_t>(dest) = id;
    return dest;
}

enum Table : unsigned { Categories, Kinds, Names, Bundles, Prices, Resale, Terms, Stock, TableCount };
constexpr size_t strides[] = {56, 104, 48, 64, 40, 40, 32, 24};
// A native category keeps its original database pointer and fit rules.
// Only the offline width prototype needs a synthetic category.
struct Pattern {
    uint32_t item, part, names, category;
};
constexpr Pattern prototype{donor, donorPart, 0x6BDB9C85u, 0};
constexpr Pattern truckBed{0x9EF6D594u, 0x5A72592Eu, 0x9EF6D594u, 0xA622966Bu};
struct Copy {
    Rows *address{};
    Rows old{}, next{};
    bool live{};
    template<size_t N=2> bool stage(Arena &arena, Table table, const uint32_t (&keys)[N] = options,
               Pattern source = prototype) {
        old = next = load<Rows>(address);
        if (table == Categories && source.category) return old.valid();
        if (!arena.clone(next, strides[table], 65534, table == Categories ? 1 : N)) return false;
        if (table == Categories) return insert(next, 56, widthCategory) != nullptr;
        for (uint32_t id : keys)
            if (!insert(next, strides[table], id, table == Names ? source.names : source.item)) return false;
        return true;
    }
    bool current() const { return address && same(load<Rows>(address), live ? next : old); }
};

struct Tables {
    Copy table[TableCount]{};
    Arena arena{};
    bool published{};
    uint8_t *row(Table i, uint32_t key) const { return find(table[i].next, strides[i], key); }

    bool compatibility() {
        struct Target { uint32_t key, category; };
        constexpr Target trucks[] = {
            {0x4004CE02u, 0x4A4C698Du}, {0x43E58E02u, 0xCD707149u}, {0xA87A2B1Du, 0x834226F5u}
        };
        auto *category = row(Categories, widthCategory);
        auto *link = arena.alloc(4);
        if (!category || !link) return false;
        field<uint32_t>(link) = widthLink;
        field<Rows>(category, 40) = list(link, 1);
        for (auto target : trucks) {
            auto *truck = row(Kinds, target.key), *cat = row(Categories, target.category);
            if (!truck || !cat || field<uint32_t>(truck, 20) != target.category ||
                load<uint32_t>(field<uint8_t *>(truck, 8)) != target.category) return false;
            auto &has = field<Rows>(cat, 24);
            if (!arena.clone(has, 12, 256, 1)) return false;
            auto *allowed = insert(has, 12, widthLink);
            if (!allowed) return false;
            field<uint32_t>(allowed, 4) = 1;
            field<uint32_t>(allowed, 8) = UINT32_MAX;
            field<uint8_t *>(truck, 8) = cat;
        }
        return true;
    }

    bool product(uint32_t id, uint32_t part, unsigned price, Pattern source = prototype) {
        auto *sku = row(Kinds, id), *name = row(Names, id), *bundle = row(Bundles, id);
        auto *terms = row(Terms, id);
        if (!sku || !name || !bundle || !terms || field<uint32_t>(sku, 16) != source.item ||
            field<uint32_t>(sku, 48) != source.part || field<uint32_t>(name, 8) != source.names ||
            field<uint32_t>(bundle, 8) != source.item || field<uint32_t>(terms, 8) != source.item) return false;
        field<uint32_t>(sku, 16) = field<uint32_t>(name, 8) = id;
        field<uint32_t>(bundle, 8) = field<uint32_t>(terms, 8) = id;
        if (source.category) {
            if (field<uint32_t>(sku, 20) != source.category ||
                load<uint32_t>(field<uint8_t *>(sku, 8)) != source.category) return false;
        } else {
            field<uint8_t *>(sku, 8) = row(Categories, widthCategory);
            field<uint32_t>(sku, 20) = widthCategory;
        }
        field<uint64_t>(sku, 40) = 0;
        field<uint32_t>(sku, 48) = part;
        auto &names = field<Rows>(name, 16);
        if (!arena.clone(names, 24, 4) || field<Rows>(name, 32).count) return false;
        for (unsigned i = 0; i < names.count; ++i) {
            auto &labels = field<Rows>(names.data + 24 * i, 8);
            if (!arena.clone(labels, 4, 1)) return false;
            field<uint32_t>(labels.data) = id;
        }
        auto &contents = field<Rows>(bundle, 32);
        if (!arena.clone(contents, 48, 1) || field<uint32_t>(contents.data) != source.item) return false;
        field<uint32_t>(contents.data) = id;
        for (auto type : {Prices, Resale}) {
            auto *entry = row(type, id);
            if (!entry || field<uint32_t>(entry, 16) != source.item) return false;
            field<uint32_t>(entry, 16) = id;
            auto &costs = field<Rows>(entry, 24);
            if (!arena.clone(costs, 48, 4)) return false;
            unsigned currencies = 0;
            for (unsigned i = 0; i < costs.count; ++i) {
                auto &money = field<Rows>(costs.data + 48 * i, 16);
                if (!money.count) continue;
                if (!arena.clone(money, 8, 1) || field<uint32_t>(money.data) != 0x7C407083u) return false;
                field<uint32_t>(money.data, 4) = type == Prices ? price : 0;
                ++currencies;
            }
            if (currencies != 1) return false;
        }
        return true;
    }
    bool stage() {
        for (unsigned i = 0; i < TableCount; ++i)
            if (!table[i].stage(arena, Table(i))) return false;
        return compatibility() && product(itemWide, partWide, 1) && product(itemStock, partStock, 0);
    }
    bool current() const {
        for (const auto &t : table) if (!t.current()) return false;
        return true;
    }
    bool restore() {
        if (!current()) return false;
        bool ok = true;
        for (unsigned i = TableCount; i; --i) {
            auto &t = table[i - 1];
            if (!t.live) continue;
            if (exchange(t.address, t.next, t.old)) t.live = false;
            else ok = false;
        }
        return ok;
    }
    bool publish() {
        if (!current()) return false;
        for (auto &t : table) {
            if (same(t.old, t.next)) continue;
            if (!exchange(t.address, t.old, t.next)) {
                restore();
                return false;
            }
            t.live = published = true;
        }
        if (current()) return true;
        restore();
        return false;
    }
};
} // namespace etshop::store
