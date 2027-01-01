#pragma once
#include "Tab.h"
#include "StoreTables.h"

// Draft native products. This object never becomes a game database. Only rows
// copied into its own arena are changed. No original part ID is used as a flag.
// The two selection IDs, group and query slot are local to this catalogue.
namespace etshop::width {
constexpr uint32_t querySlot = 0xEF370AE3u, group = 0xEF370AE4u;
struct Choice {
    uint32_t sku, part;
    unsigned millimetres;
    uiText::Id title;
    bool wide;
};
inline constexpr Choice choices[] = {
    {itemStock, 0xEF370AE5u, 2750, uiText::Id::OriginalDeck, false},
    {itemWide,  0xEF370AE6u, 3800, uiText::Id::ExcavatorDeck, true}
};
struct Truck { uint64_t model; uint32_t spec, item, category; };
inline constexpr Truck trucks[] = {
    {0x449A8943A9DA8B26ull, 0xE63A8533u, 0x4004CE02u, 0x4A4C698Du},
    {0xDDEF8843112B2F92ull, 0x133B5DA6u, 0x43E58E02u, 0xCD707149u},
    {0xA8E5B3B75595F855ull, 0x2F0CAB8Fu, 0xA87A2B1Du, 0x834226F5u}
};
inline const Choice *choice(uint32_t key) {
    for (auto &c : choices) if (c.sku == key) return &c;
    return nullptr;
}
inline bool supported(uint64_t model, uint32_t spec) {
    for (auto &t : trucks) if (t.model == model && t.spec == spec) return true;
    return false;
}
struct Sources {
    const store::Rows *rows[store::TableCount]{};
    bool bind() {
        size_t bytes{};
        auto *base = static_cast<uint8_t *>(getGameImage(&bytes));
        if (!base || !game::supportedImage(getGameVersion(), bytes)) return false;
        auto *items = store::load<uint8_t *>(base + 0xABB75A0);
        auto *costs = store::load<uint8_t *>(base + 0xABB9AA8);
        auto *stock = store::load<uint8_t *>(base + 0xABB81F8);
        if (!items || !costs || !stock) return false;
        const auto shops = store::load<store::Rows>(stock+24);
        if (!shops.valid() || shops.count > 4096) return false;
        uint8_t *shop{};
        for (unsigned i = 0; i < shops.count; ++i) {
            auto *s = shops.data + 112*i;
            if (store::load<uint32_t>(s) != 0xE3A29974u) continue;
            if (shop) return false;
            shop = s;
        }
        if (!shop) return false;
        const uint8_t *address[] = {items+8, items+88, items+272, costs+24,
                                    costs+48, costs+96, costs+144, shop+48};
        for (unsigned i = 0; i < store::TableCount; ++i)
            rows[i] = reinterpret_cast<const store::Rows *>(address[i]);
        return true;
    }
};
class Catalog {
    alignas(8) uint8_t bytes[16384]{};
    // No game table address is ever assigned to these copies. The table
    // helper only assembles compatibility links, bundles, text and prices.
    store::Tables data{};
    tab::Page cargo{}, bed{}, leaf{}, *categories[1]{}, *groups[1]{};
    bool ready{};
    static bool locate(store::Rows src, size_t stride, uint32_t id, const uint8_t *&out) {
        out = nullptr;
        if (!src.valid()) return false;
        unsigned first = 0, last = src.count;
        while (first < last) {
            unsigned mid = first + (last-first)/2;
            const auto *p = src.data + stride*mid;
            uint32_t key{};
            if (!memRead(p, &key, sizeof key)) return false;
            if (key == id) { out = p; return true; }
            if (key < id) first = mid + 1;
            else last = mid;
        }
        return true;
    }
    bool copyTable(store::Table t, store::Rows src) {
        const size_t stride = store::strides[t];
        auto &dest = data.table[t].next;
        const size_t n = t == store::Categories ? 4 : t == store::Kinds ? 5 : 2;
        dest = store::list(data.arena.alloc(n*stride), n);
        if (!dest.data) return false;
        const uint8_t *p{};
        if (t == store::Categories || t == store::Kinds) {
            // The three vehicle item and category tables have different orders.
            for (unsigned i = 0; i < 3; ++i) {
                const Truck &truck = trucks[t == store::Categories && i ? 3-i : i];
                auto key = t == store::Categories ? truck.category : truck.item;
                if (!locate(src, stride, key, p) || !p || !memRead(p, dest.data + i*stride, stride)) return false;
            }
        }
        if (t == store::Categories) {
            if (!locate(src,stride,store::widthCategory,p) || p) return false;
            auto *row = dest.data + 3*stride;
            std::memset(row, 0, stride);
            store::field<uint32_t>(row) = store::widthCategory;
            return true;
        }
        for (unsigned i = 0; i < 2; ++i) {
            auto id = store::options[i]; // sorted by unsigned key
            if (!locate(src, stride, id, p) || p) return false;
            auto *row = dest.data + (n - 2 + i)*stride;
            if (!locate(src, stride, t == store::Names ? 0x6BDB9C85u : store::donor, p) ||
                !p || !memRead(p, row, stride)) return false;
            store::field<uint32_t>(row) = id;
        }
        return true;
    }
public:
    Catalog() = default;
    Catalog(const Catalog &) = delete;
    Catalog &operator=(const Catalog &) = delete;
    bool build(const Sources &source) {
        if (ready) return false;
        data = {};
        data.arena = {bytes, 0, sizeof bytes};
        store::Rows before[store::TableCount]{};
        for (unsigned i = 0; i < store::TableCount; ++i) {
            before[i] = store::load<store::Rows>(source.rows[i]);
            if (!copyTable(store::Table(i), before[i])) return false;
        }
        if (!data.compatibility()) return false;
        for (auto &c : choices) if (!data.product(c.sku, c.part, 0)) return false;
        for (unsigned i = 0; i < store::TableCount; ++i)
            if (!store::same(before[i], store::load<store::Rows>(source.rows[i]))) return false;
        // Group/slot leaf convention: Maze Wheels and BooMoonRimShop. Do
        // not inherit any paid stock action or an unrelated vehicle slot.
        leaf = {group, 0xF797A3D8u, 0, querySlot};
        groups[0] = &leaf;
        bed = {tab::bedId, 0x5AB69BD4u, 0, 0, 0, {groups,1,1,0}};
        categories[0] = &bed;
        cargo = {tab::cargoId, 0xBAEE5C24u, 0, 0, 0, {categories,1,1,0}};
        ready = true;
        return true;
    }
    const tab::Page *page() const { return ready ? &cargo : nullptr; }
    const uint8_t *row(store::Table t, uint32_t key) const {
        return ready && t < store::TableCount ? data.row(t, key) : nullptr;
    }
    bool query(uint64_t model, uint32_t spec, uint32_t requestGroup, uint32_t slot,
               uint32_t (&parts)[2]) const {
        if (!ready || requestGroup != group || slot != querySlot || !supported(model, spec)) return false;
        parts[0] = choices[0].part;
        parts[1] = choices[1].part;
        return true;
    }
};
} // namespace etshop::width
