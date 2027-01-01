#pragma once
#include "Store.h"
#include <cstdio>

// A material purchase is a set of native items. Preserve the game's prices,
// unlock state, ownership and checkout. Only extend the MB2-10 category's
// list of allowed inventory slots for the duration of the shop offer.
namespace etshop::trim {
using store::Rows;
using store::load;
struct Rule { uint32_t slot, limit, flags; };
static_assert(sizeof(Rule)==12);
struct Material { uint32_t item, category, part, slot; };
// Inventory slots are distinct from the vehicle's visual part slots.
// The reference Bison 3800 permits these six material and four service categories.
constexpr Material materials[] = {
    {0x8837E654u,0x9EEAA25Bu,0x416B99D4u,0xFFE183B4u}, // leather
    {0x50ECA2D5u,0xB8556CDDu,0x416805ABu,0x59345805u}, // stitching
    {0x0059653Cu,0x33F9B3A7u,0xE87DB686u,0x50D41FE6u}, // colourway
    {0xB134F2F9u,0x1CF1D664u,0xA0898D9Eu,0x3B7587B9u}, // fill
    {0x08BBA870u,0xB025C624u,0x117B4D89u,0xCC1FF9CAu}, // accent
    {0x1C471A85u,0xC1628704u,0x5CF371C1u,0xB85396B9u}, // layout
    // Each restore slot maps to just its own native service. Paint is a fee
    // without a slot. Leave the prompt and worn-part checks to the script.
    {0x7521F812u,0x274DDDBDu,0x0BAF33D1u,0xB1C9AA43u}, // body
    {0x83CAB5F0u,0x2FD2407Du,0x2C12F116u,0x9D22D02Bu}, // engine bay
    {0x9B13BCEBu,0x4F9F11D8u,0x94B4B4BCu,0x2AF02E2Cu}, // wheels
    {0xD43AD209u,0xE49923A6u,0x1296D630u,0x39898797u}, // interior
};
constexpr unsigned count = sizeof(materials)/sizeof(*materials);
constexpr uint32_t truck = 0x4004CE02u, category = 0x4A4C698Du;
inline uint8_t *lookup(Rows rows, size_t stride, uint32_t id) {
    if (!id || !rows.valid()) return nullptr;
    unsigned lo=0, hi=rows.count;
    while (lo<hi) {
        const auto mid=(lo+hi)/2;
        auto *p=rows.data+mid*stride;
        const auto key=load<uint32_t>(p);
        if (!key) return nullptr;
        if (key==id) return p;
        if (key<id) lo=mid+1;
        else hi=mid;
    }
    return nullptr;
}
inline uint8_t *resolve(uint8_t *db, uint32_t item, uint32_t cat, uint32_t part, uint32_t type) {
    if (!db) return nullptr;
    auto *row=lookup(load<Rows>(db+88),104,item);
    auto *group=lookup(load<Rows>(db+8),56,cat);
    if (!row || !group || load<uint8_t *>(row+8)!=group ||
        load<uint32_t>(row+16)!=item || load<uint32_t>(row+20)!=cat ||
        load<uint32_t>(row+24)!=type || load<uint32_t>(row+48)!=part) return nullptr;
    return group;
}
inline Rows *target(uint8_t *db) {
    auto *group=resolve(db,truck,category,0xE63A8533u,0xDD245B9Cu);
    return group ? reinterpret_cast<Rows *>(group+24) : nullptr;
}
struct Lease {
    static constexpr unsigned limit=256;
    Rows *address{};
    Rows before{}, after{};
    Rule original[limit]{}, planned[limit+count]{};
    uint32_t slots[count]{};
    bool active{};
    bool unchanged(Rows rows, const Rule *snapshot) const {
        Rule temp[limit+count]{};
        return rows.valid() && rows.count<=limit+count &&
            memRead(rows.data,temp,rows.count*sizeof(Rule)) &&
            !std::memcmp(temp,snapshot,rows.count*sizeof(Rule));
    }
    bool current(uint8_t *db) const {
        return active && address && target(db)==address &&
            store::same(load<Rows>(address),after) && unchanged(after,planned);
    }
    bool stage(uint8_t *db) {
        if (active) return false;
        *this={};
        address=target(db);
        auto *reference=resolve(db,0x190A0949u,0x9FEE299Bu,0x3D2E9D56u,0xDD245B9Cu);
        if (!address || !reference) return false;
        before=load<Rows>(address);
        const auto donor=load<Rows>(reference+24);
        if (!before.valid() || before.extra || before.count>limit || !donor.valid() ||
            donor.count>limit || !memRead(before.data,original,before.count*sizeof(Rule))) return false;
        for (unsigned i=0;i<before.count;++i) {
            if (!original[i].slot || (i && original[i].slot<=original[i-1].slot)) return false;
            planned[i]=original[i];
        }
        unsigned size=before.count;
        for (unsigned i=0;i<count;++i) {
            const auto &m=materials[i];
            auto *cat=resolve(db,m.item,m.category,m.part,0x7A5E4819u);
            if (!cat) return false;
            const auto fits=load<Rows>(cat+40);
            auto *from=lookup(donor,sizeof(Rule),m.slot);
            if (!from || !fits.valid() || fits.count>1024 || !lookup(fits,4,m.slot)) return false;
            const auto rule=load<Rule>(from);
            if (rule.slot!=m.slot || rule.limit!=1 || rule.flags!=UINT32_MAX) return false;
            // Prefer a compatible rule already installed by the game or another mod.
            for (unsigned j=0;j<size;++j) {
                if (!lookup(fits,4,planned[j].slot)) continue;
                if (slots[i] || planned[j].limit!=1) return false;
                slots[i]=planned[j].slot;
            }
            if (slots[i]) continue;
            unsigned at=size;
            while (at && planned[at-1].slot>rule.slot) {
                planned[at]=planned[at-1];
                --at;
            }
            planned[at]=rule;
            ++size;
            slots[i]=rule.slot;
        }
        after=before;
        if (size!=before.count) {
            after.count=after.capacity=uint16_t(size);
            after.data=nullptr;
        }
        return true;
    }
    bool close(uint8_t *db) {
        if (!active) return true;
        if (after.data!=before.data) {
            if (!current(db) || !unchanged(before,original) || !store::exchange(address,after,before))
                return false;
            HeapFree(GetProcessHeap(),0,after.data);
        }
        *this={};
        return true;
    }
    template<class Verify> bool open(uint8_t *db, Verify verify) {
        if (active) return current(db);
        if (!stage(db) || target(db)!=address || !store::same(load<Rows>(address),before) ||
            !unchanged(before,original)) return false;
        if (after.count!=before.count) {
            const size_t n=after.count*sizeof(Rule);
            after.data=static_cast<uint8_t *>(HeapAlloc(GetProcessHeap(),0,n));
            if (!after.data) return false;
            std::memcpy(after.data,planned,n);
            if (!store::exchange(address,before,after)) {
                if (load<Rows>(address).data!=after.data) HeapFree(GetProcessHeap(),0,after.data);
                return false;
            }
        }
        active=true;
        bool ok=current(db);
        for (unsigned i=0; i<count && ok; ++i) ok=verify(materials[i],slots[i]);
        if (ok && current(db)) return true;
        if (!close(db)) logLine("TrimShop: inventory changed during rollback, retaining the active copy.");
        return false;
    }
};
inline bool verify(const Material &m, uint32_t slot) {
    using namespace vise::natives::ITEMDATABASE;
    const auto found=game::invoke<uint32_t>(_ITEMDATABASE_GET_DEFAULT_ITEM_SLOT,m.item,truck,0);
    const bool fits=game::invoke<bool>(_ITEMDATABASE_CAN_EQUIP_ITEM_ON_CATEGORY,m.item,category,slot,0);
    const auto maxCount=game::invoke<uint32_t>(_ITEMDATABASE_GET_ITEM_MAX_COUNT_IN_SLOT,m.item,slot,0);
    const auto prices=game::invoke<uint32_t>(_ITEMDATABASE_GET_ACQUIRE_COSTS_COUNT,m.item,0);
    const auto blocked=game::invoke<bool>(_ITEMDATABASE_IS_ITEM_BLOCKED,m.item);
    char line[192]{};
    snprintf(line,sizeof line,"TrimShop: sku=%08x slot=%08x default=%08x accepts=%d limit=%u prices=%u blocked=%d",
        m.item,slot,found,fits,maxCount,prices,blocked);
    logLine(line);
    return found==slot && fits && maxCount==1 && prices && !blocked;
}
inline Lease lease{};
inline bool offer(bool enable) {
    if (!enable && !lease.active) return true;
    store::Bindings b{};
    if (!game::host || !b.identify() || !b.signatures()) return false;
    const bool was=lease.active;
    const bool ok=enable ? lease.open(b.items,verify) : lease.close(b.items);
    if (ok && was!=lease.active) {
        if (enable) logLine("TrimShop: MB2-10 interior and restore inventory fit verified. UI and checkout pending.");
        else logLine("TrimShop: MB2-10 inventory restored.");
    }
    return ok;
}
} // namespace etshop::trim
