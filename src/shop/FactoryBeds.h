#pragma once
#include "Tab.h"
#include "Parts.h"
#include "Store.h"
#include "CarrierPart.h"
#include "Trim.h"
#include "EngineBay.h"

// Only the native truckbed slot. One new sliding part, no global slots, sticker
// controls or replacement shop screen. The game handles preview and checkout.
namespace etshop::factory {
using namespace parts::detail;
// Positive quote for comparison with native items.
// $5 is the smallest positive amount observed for a vehicle modification.
constexpr uint32_t trialPrice = 5;
constexpr uint32_t flat = 0x1C20A854u;
constexpr uint32_t beds[] = {bed, flat, carrier::wideId}, elements[] = {0x2BA29A3Du,0x2BF65E4Eu};
constexpr uint32_t groups[] = {0x72DF6892u,0x64D9C82Eu};
struct Lease {
    uintptr_t rows[4]{}, defs[4]{};
    Field writes[6]{};
    unsigned applied{};
    bool current() const {
        for (unsigned i=0; i<4; ++i)
            if (!Binding::owns(rows[i],defs[i],i<2 ? beds[i] : groups[i-2])) return false;
        for (unsigned i=0; i<applied; ++i) {
            const auto &w = writes[i];
            uint64_t v{};
            if (!memRead((const void *)w.addr,&v,w.small?4:8) || v != w.after) return false;
        }
        return true;
    }
    bool inspect(uint64_t modelKey) {
        CatalogueView view{};
        Entry e{};
        if (applied || !kit(modelKey) || !view.load()) return false;
        *this = {};
        auto truck = view.models.find(view.base,kit(modelKey),e);
        uint64_t actual{};
        List list{};
        if (!truck || !read(e.definition+24,actual) || actual!=modelKey ||
            !read(truck+0x58,list) || !list.valid(512)) return false;
        uintptr_t links[512]{};
        if (!memRead((void *)list.ptr,links,list.count*8)) return false;
        for (unsigned i=0; i<2; ++i) {
            rows[i]=view.parts.find(view.base,beds[i],e);
            Part p{};
            uint32_t element{};
            if (!rows[i] || !read(e.definition,p) || !view.methods(p.methods,0xA79280) ||
                p.id!=beds[i] || p.slot!=bedSlot || p.item || p.mask || !p.elements.valid(1) ||
                !read(p.elements.ptr,element) || element!=elements[i]) return false;
            defs[i]=e.definition;
            for (unsigned j=0; j<list.count; ++j) {
                if (!read(links[j],e)) return false;
                if (e.id!=groups[i]) continue;
                Group g{};
                uint32_t slot{}, ids[7]{};
                if (rows[2+i] || !e.valid(groups[i]) || !read(e.definition,g) ||
                    !view.methods(g.methods,0x32D3320) || g.id!=groups[i] || g.mask ||
                    !g.slots.valid(1) || !read(g.slots.ptr,slot) || slot!=bedSlot ||
                    !g.parts.valid(7) || !memRead((void *)g.parts.ptr,ids,4*g.parts.count)) return false;
                unsigned matches{};
                for (unsigned k=0; k<g.parts.count; ++k) {
                    Part member{};
                    Entry row{};
                    if (!view.parts.find(view.base,ids[k],row) || !read(row.definition,member) ||
                        member.id!=ids[k] || member.mask || member.slot!=bedSlot) return false;
                    matches += ids[k]==beds[i];
                }
                if (matches!=1) return false;
                rows[2+i]=links[j];
                defs[2+i]=e.definition;
            }
            if (!rows[2+i]) return false;
            writes[i]={defs[i]+0x10,0,tab::bedSkus[i],true};
            writes[2+i]={defs[i]+0x40,0,shops};
            writes[4+i]={defs[2+i]+0x40,0,shops};
        }
        return current();
    }
    bool restore() {
        while (applied) {
            const unsigned index=applied-1, id=index<2 ? index : index-2;
            if (!Binding::owns(rows[id],defs[id],id<2?beds[id]:groups[id-2]) ||
                !writes[index].restore()) return false;
            --applied;
        }
        return true;
    }
    bool apply() {
        if (applied || !current()) return false;
        while (applied<6) {
            const auto &w=writes[applied];
            if (!w.replace(w.before,w.after)) { restore(); return false; }
            ++applied;
        }
        return current();
    }
};
// Read the same installed-item relationship as the inventory script. No
// parent inventory or transaction is created. The truck's item key is
// different from both its model hash and the native vehicle-spec key.
struct TruckProduct { uint32_t item, category, referenceSlot; };
constexpr TruckProduct truckProducts[] = {
    {0x4004CE02u,0x4A4C698Du,0x72D87B06u},
    {0x43E58E02u,0xCD707149u,0xED90550Bu},
    {0xA87A2B1Du,0x834226F5u,0x3ABDB155u}
};
struct Fit {
    uint32_t slot{}, limit{}, prices{};
    bool accepts{};
    bool matches(uint32_t expected) const {
        return slot == expected && accepts && limit == 1 && prices > 0;
    }
};
inline Fit checkFit(TruckProduct owner, uint32_t id, uint32_t slot) {
    using namespace vise::natives::ITEMDATABASE;
    Fit fit{};
    fit.slot=game::invoke<uint32_t>(_ITEMDATABASE_GET_DEFAULT_ITEM_SLOT,id,owner.item,0);
    fit.accepts=game::invoke<bool>(_ITEMDATABASE_CAN_EQUIP_ITEM_ON_CATEGORY,id,owner.category,slot,0);
    fit.limit=game::invoke<uint32_t>(_ITEMDATABASE_GET_ITEM_MAX_COUNT_IN_SLOT,id,slot,0);
    fit.prices=game::invoke<uint32_t>(_ITEMDATABASE_GET_ACQUIRE_COSTS_COUNT,id,0);
    const bool blocked=game::invoke<bool>(_ITEMDATABASE_IS_ITEM_BLOCKED,id);
    char line[220]{};
    snprintf(line,sizeof line,"DeckShop: truck=%08x sku=%08x expected=%08x default=%08x accepts=%d limit=%u prices=%u match=%d blocked=%d",
        owner.item,id,slot,fit.slot,fit.accepts,fit.limit,fit.prices,fit.matches(slot),blocked);
    logLine(line);
    return fit;
}
inline void inspectFit() {
    for (auto truck : truckProducts) {
        checkFit(truck,store::truckBed.item,truck.referenceSlot);
        for (auto id : tab::bedSkus) checkFit(truck,id,truck.referenceSlot);
    }
}
struct Shop {
    store::Bindings db{};
    store::Tables tables{};
    store::Unlocks unlocks{};
    Lease lease{};
    bool ready{}, active{}, failed{};
    bool stage() {
        if (!db.identify() || !db.signatures() || !db.bind(tables)) return false;
        auto &a=tables.arena;
        a.capacity=20u<<20;
        a.data=static_cast<uint8_t *>(HeapAlloc(GetProcessHeap(),0,a.capacity));
        if (!a.data) return false;
        for (unsigned i=0;i<store::TableCount;++i)
            if (!tables.table[i].stage(a,store::Table(i),tab::bedSkus,store::truckBed)) return false;
        for (unsigned i=0;i<3;++i)
            if (!tables.product(tab::bedSkus[i],beds[i],trialPrice,store::truckBed)) return false;
        return ready=db.current() && tables.current();
    }
    bool close() {
        if (!carrier::extra.restore()) return false;
        if (lease.applied && (!db.current() || !lease.restore())) return false;
        if ((unlocks.granted[0] || unlocks.granted[1] || unlocks.granted[2]) && !unlocks.change(db,false,tab::bedSkus)) return false;
        if (tables.published && (!db.current() || !tables.restore())) return false;
        if (active) logLine("DeckShop: native bed items withdrawn.");
        active=false;
        if (!tables.published && tables.arena.data) {
            HeapFree(GetProcessHeap(),0,tables.arena.data);
            tables={};
            ready=false;
        }
        return true;
    }
    bool abort(const char *reason) {
        logLine(reason);
        failed=true;
        if (!close()) logLine("DeckShop: foreign catalogue change, restoration incomplete.");
        return false;
    }
    bool open(uint64_t key) {
        if (failed || !game::host) return false;
        if (active) {
            if (db.current() && tables.current() && lease.current() && (!carrier::extra.applied || carrier::extra.current())) return true;
            return abort("DeckShop: provider changed.");
        }
        const bool linked=carrier::extra.ensure();
        if (!lease.inspect(key)) return abort("DeckShop: native bed slot or group differs.");
        if (!ready && !stage()) return abort("DeckShop: native catalogue staging failed.");
        if (!db.current() || !tables.current() || !tables.publish())
            return abort("DeckShop: catalogue changed before publish.");
        if (!unlocks.change(db,true,tab::bedSkus)) return abort("DeckShop: native item flags unavailable.");
        if (!lease.apply()) return abort("DeckShop: bed group unavailable.");
        if (linked && carrier::extra.apply(lease.rows[2],lease.defs[2]))
            logLine("DeckShop: wide part FFFFF3D8 listed in sliding group 72DF6892, sku EF370AB5, $5.");
        else if (!carrier::extra.restore()) return abort("DeckShop: extended group changed.");
        else logLine("DeckShop: wide part unavailable, preserving factory offers.");
        active=true;
        inspectFit();
        logLine("DeckShop: native sliding 09C65B81 and fixed 1C20A854 offered at $5 each. Checkout unverified.");
        return true;
    }
};
inline Shop shop{};
}
