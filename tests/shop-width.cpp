#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "../src/shop/WidthSession.h"

using namespace etshop;
using namespace etshop::store;
using namespace etshop::width;

namespace {
struct Fixture {
    alignas(8) uint8_t bytes[4096]{};
    Arena arena{bytes, 0, sizeof bytes};
    Rows rows[TableCount]{};
    Sources source{};
    explicit Fixture(Pattern pattern=prototype) {
        for (unsigned i = 0; i < TableCount; ++i) {
            source.rows[i] = &rows[i];
            rows[i] = list(arena.alloc(5 * strides[i]), 1);
            rows[i].capacity = 5;
            field<uint32_t>(rows[i].data) = i == Names ? pattern.names : pattern.item;
        }
        for (auto &t : trucks) {
            auto *category = insert(rows[Categories],56,t.category);
            assert(category);
            auto &has = field<Rows>(category,24);
            has = list(arena.alloc(12),1);
            field<uint32_t>(has.data) = 0x11;
            auto *entry = insert(rows[Kinds],104,t.item);
            assert(entry);
            field<uint32_t>(entry,20) = t.category;
        }
        for (auto &t : trucks) {
            auto *entry = find(rows[Kinds],104,t.item);
            field<uint8_t *>(entry,8) = find(rows[Categories],56,t.category);
        }
        auto *item = find(rows[Kinds],104,pattern.item);
        field<uint32_t>(item,16) = pattern.item;
        field<uint64_t>(item,40) = 12345;
        field<uint32_t>(item,48) = pattern.part;
        field<uint32_t>(rows[Names].data,8) = pattern.names;
        auto &names = field<Rows>(rows[Names].data,16);
        names = list(arena.alloc(48),2);
        for (unsigned i = 0; i < 2; ++i) field<Rows>(names.data + 24*i,8) = list(arena.alloc(4),1);
        field<uint32_t>(rows[Terms].data,8) = field<uint32_t>(rows[Bundles].data,8) = pattern.item;
        auto &contents = field<Rows>(rows[Bundles].data,32);
        contents = list(arena.alloc(48),1);
        field<uint32_t>(contents.data) = pattern.item;
        for (auto t : {Prices, Resale}) {
            field<uint32_t>(rows[t].data,16) = pattern.item;
            auto &cost = field<Rows>(rows[t].data,24);
            cost = list(arena.alloc(96),2);
            auto &money = field<Rows>(cost.data + 48,16);
            money = list(arena.alloc(8),1);
            field<uint32_t>(money.data) = 0x7C407083u;
            field<uint32_t>(money.data,4) = 99;
        }
    }
};
void testNativeBeds() {
    Fixture f{truckBed};
    uint32_t tag = 0x4D72CD13u;
    auto *cat = insert(f.rows[Categories],56,truckBed.category);
    assert(cat);
    // Refresh original pointers after fixture insertion.
    for (auto t : trucks)
        field<uint8_t *>(find(f.rows[Kinds],104,t.item),8)=find(f.rows[Categories],56,t.category);
    auto *original = find(f.rows[Kinds],104,truckBed.item);
    field<uint8_t *>(original,8)=cat;
    field<uint32_t>(original,20)=truckBed.category;
    field<Rows>(original,56)=list(&tag,1);
    uint8_t before[sizeof f];
    std::memcpy(before,&f,sizeof f);
    alignas(8) uint8_t data[8192]{};
    Tables tables{};
    tables.arena={data,0,sizeof data};
    for (unsigned i=0;i<TableCount;++i) {
        tables.table[i].address=&f.rows[i];
        assert(tables.table[i].stage(tables.arena,Table(i),tab::bedSkus,truckBed));
    }
    uint32_t parts[]={0x09C65B81u,0x1C20A854u,0xFFFFF3D8u};
    for (int i=0;i<3;++i) {
        auto id=tab::bedSkus[i];
        assert(tables.product(id,parts[i],5,truckBed));
        auto *row=tables.row(Kinds,id);
        assert(field<uint8_t *>(row,8)==cat && field<uint32_t>(row,20)==truckBed.category);
        assert(field<uint32_t>(row,48)==parts[i] && load<uint32_t>(field<Rows>(row,56).data)==tag);
    }
    assert(tables.publish() && !tables.table[Categories].live);
    for (auto t : trucks) assert(!std::memcmp(tables.row(Kinds,t.item),find(tables.table[Kinds].old,104,t.item),104));
    assert(tables.restore() && !std::memcmp(before,&f,sizeof f));
    std::puts("PASS native bed category, three distinct products, unchanged truck slots and rollback");
}
void testCatalog() {
    Fixture f{};
    uint8_t before[sizeof f];
    std::memcpy(before, &f, sizeof f);
    Catalog c{};
    assert(!c.page() && !c.row(Kinds,itemStock));
    assert(c.build(f.source));
    assert(!c.build(f.source));
    auto *page = c.page();
    assert(page->id == tab::cargoId && page->pages.count == 1);
    auto *bed = page->pages.data[0];
    assert(bed->id == tab::bedId && !bed->items.count && bed->pages.count == 1);
    auto *leaf = bed->pages.data[0];
    assert(leaf->id == group && leaf->text == querySlot && querySlot != slotWidth);
    for (auto &t : trucks) {
        uint32_t list[2]{};
        assert(!c.query(t.model,t.spec,group,slotWidth,list));
        assert(!c.query(t.model,t.spec + 1,group,querySlot,list));
        assert(!list[0] && !list[1]);
        assert(c.query(t.model,t.spec,group,querySlot,list));
        assert(list[0] == choices[0].part && list[1] == choices[1].part);
        auto *category = c.row(Categories,t.category);
        const auto has = load<Rows>(category + 24);
        assert(has.count == 2 && find(has,12,widthLink));
        assert(load<const uint8_t *>(c.row(Kinds,t.item)+8) == category);
    }
    for (auto &choice : choices) {
        for (auto t : {Kinds,Names,Bundles,Prices,Resale,Terms,Stock})
            assert(load<uint32_t>(c.row(t,choice.sku)) == choice.sku);
        auto *sku = c.row(Kinds,choice.sku);
        assert(load<uint32_t>(sku+48) == choice.part && choice.part != partStock && choice.part != partWide);
        assert(!load<uint64_t>(sku+40) && load<uint32_t>(sku+20) == widthCategory);
        for (auto t : {Prices,Resale}) {
            const auto costs = load<Rows>(c.row(t,choice.sku)+24);
            auto money = load<Rows>(costs.data+48+16);
            assert(money.count == 1 && !load<uint32_t>(money.data+4));
        }
    }
    assert(!std::memcmp(before, &f, sizeof f));
    for (auto t : {Kinds,Names,Bundles,Prices,Resale,Terms,Stock}) {
        Fixture bad{};
        assert(insert(bad.rows[t],strides[t],itemWide));
        Catalog x{};
        assert(!x.build(bad.source) && !x.page());
    }
    Fixture bad{};
    bad.rows[Categories].count = 0;
    Catalog rejected{};
    assert(!rejected.build(bad.source) && !rejected.page());
}
void testReceipt() {
    constexpr uint32_t ok = 0xB841988Cu, focus = 0x984750E7u, useFocus = 0xAE6E6837u;
    const Route original{{11,22},trucks[0].model,1,trucks[0].spec,5,2,tab::bedId,2,{itemWide,itemStock},true};
    Session s;
    unsigned fits = 0;
    auto fit = [&](Entity vehicle, bool wide) {
        assert(vehicle == original.vehicle && wide);
        ++fits;
        return true;
    };
    for (unsigned i=0; i<1000; ++i) {
        assert(s.begin(original,100,10));
        assert(s.dispatch(original,{focus,0,0,11},110,false,fit) == Result::Focus);
        assert(s.dispatch(original,{ok,1,useFocus,12},120,true,fit) == Result::Applied);
        assert(s.dispatch(original,{ok,1,useFocus,12},130,true,fit) == Result::Ignore);
    }
    for (unsigned i=0; i<11; ++i) {
        Route v = original;
        switch (i) {
            case 0: v.vehicle.b++; break;
            case 1: v.generation++; break;
            case 2: v.owner++; break;
            case 3: v.revision++; break;
            case 4: v.model = trucks[1].model; break;
            case 5: v.labels[0] = itemStock; break;
            case 6: v.page++; break;
            case 7: v.eligible = false; break;
            case 8: v.count = 1; break;
            case 9: v.spec++; break;
            case 10: v.labels[0] = itemStock; v.labels[1] = itemWide; break;
        }
        assert(s.begin(original,100,10));
        assert(s.dispatch(v,{ok,0,0,11},110,true,fit) == Result::Ignore);
    }
    assert(s.begin(original,100,10));
    assert(s.dispatch(original,{ok,0,0,11},110,false,fit) == Result::Rejected);
    assert(s.begin(original,100,10));
    assert(s.dispatch(original,{ok,0,0,11},21000,true,fit) == Result::Ignore);
    assert(s.begin(original,100,10));
    assert(s.dispatch(original,{ok,0,useFocus,11},110,true,fit) == Result::Rejected);
    assert(s.begin(original,100,10));
    assert(s.dispatch(original,{ok,0,0x728E4B44u,11},110,true,fit) == Result::Close);
    assert(s.dispatch(original,{ok,0,0,12},120,true,fit) == Result::Ignore);
    assert(s.begin(original,100,10));
    assert(s.dispatch(original,{ok,1,0,11},110,true,[](Entity,bool wide) { return !wide; }) == Result::Applied);
    assert(fits == 1000);
}
}
int main() {
    testNativeBeds();
    testCatalog();
    testReceipt();
    std::puts("PASS private width catalogue, native query guard, stock/wide, 1000 dispatch cycles, stale/observer rejection, source unchanged");
}
