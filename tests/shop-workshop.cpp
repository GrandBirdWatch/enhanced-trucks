#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "../common/World.h"
#include "../common/Runtime.h"
#include "vise/game_ui.hpp"
#include "../src/shop/Tab.h"
#include "../src/shop/Observe.h"
#include "../src/shop/FactoryBeds.h"
namespace mule {
using namespace game::world;
constexpr uint64_t MB210 = 0x449A8943A9DA8B26ull, Biff = 0xDDEF8843112B2F92ull, Rubble = 0xA8E5B3B75595F855ull;
static bool workshopBlocked(Entity) {return false;}
#include "../src/shop/Workshop.inc"
}
int main() {
    using namespace mule::deckShop;
    using namespace etshop::parts::detail;
    etshop::factory::Lease trial{};
    Entry rows[4]{};
    Part defs[4]{};
    for (unsigned i=0; i<4; ++i) {
        rows[i].id=defs[i].id=i<2 ? etshop::factory::beds[i] : etshop::factory::groups[i-2];
        rows[i].flags[1]=1;
        trial.rows[i]=uintptr_t(&rows[i]);
        trial.defs[i]=rows[i].definition=uintptr_t(&defs[i]);
        trial.writes[2+i]={trial.defs[i]+0x40,0,etshop::shops};
        if (i<2) trial.writes[i]={trial.defs[i]+0x10,0,etshop::tab::bedSkus[i],true};
    }
    for(int i=0;i<100;++i) {
        assert(trial.apply() && trial.current() && !trial.apply());
        assert(defs[0].item==etshop::tab::bedSkus[0] && defs[1].item==etshop::tab::bedSkus[1]);
        assert(trial.restore() && trial.restore() && !defs[0].item && !defs[1].mask);
    }
    defs[3].mask=4;
    assert(!trial.apply() && !trial.applied && defs[3].mask==4 && !defs[0].item && !defs[2].mask);
    defs[3].mask=0;
    assert(trial.apply());
    defs[3].mask=16;
    assert(!trial.restore() && defs[3].mask==16);
    defs[3].mask=etshop::shops;
    assert(trial.restore());
    {
        using namespace etshop::carrier;
        Resident own{{},stamp,{bed,wideId}};
        own.part.id=wideId;
        Entry native{};
        native.flags[1]=1;
        native.id=wideId;
        native.definition=uintptr_t(&own);
        Group group{};
        uint32_t first=bed;
        group.id=groupId;
        group.parts={1,1,uintptr_t(&first)};
        Entry parent{};
        parent.id=groupId;
        parent.flags[1]=1;
        parent.definition=uintptr_t(&group);
        Extension ext{};
        ext.row=uintptr_t(&native);
        ext.def=native.definition;
        for (int i=0;i<100;++i) {
            assert(matches(own,Part{}));
            assert(ext.apply(uintptr_t(&parent),parent.definition) && ext.current());
            assert(group.parts.count==2 && group.parts.ptr==uintptr_t(own.group));
            assert(own.part.item==etshop::tab::bedSkus[2] && own.part.mask==etshop::shops);
            assert(ext.restore() && ext.restore() && !own.part.item && !own.part.mask);
            assert(group.parts.count==1 && group.parts.ptr==uintptr_t(&first));
        }
        own.part.mask=32;
        assert(!ext.apply(uintptr_t(&parent),parent.definition) && !own.part.item && own.part.mask==32);
        assert(!matches(own,Part{}));
        puts("PASS independent sliding group, 100 cycles and foreign ownership");
    }
    puts("PASS factory bed SKU and group rollback, 100 cycles, partial failure, foreign mask guard");
    // Removing the entire truckbed and re-entering the shop must not
    // eliminate the tab. No transporter or part-list mock is supplied.
    for (auto key : {mule::MB210,mule::Biff,mule::Rubble}) {
        assert(eligible(key,false,false,false));
        assert(!eligible(key,true,false,false) && !eligible(key,false,true,false));
        assert(!eligible(key,false,false,true));
        assert(!eligible(0,false,false,false) && eligible(key,false,false,false));
    }
    assert(etshop::factory::trialPrice==5);
    for (auto truck : etshop::factory::truckProducts) {
        const auto slot=truck.referenceSlot;
        etshop::factory::Fit check{slot,1,2,true};
        assert(check.matches(slot) && !check.matches(etshop::store::widthLink));
        check.slot=0xA1212100u;
        assert(!check.matches(slot));
        check.slot=slot;
        check.accepts=false;
        assert(!check.matches(slot));
        check.accepts=true;
        check.limit=0;
        assert(!check.matches(slot));
        check.limit=1;
        check.prices=0;
        assert(!check.matches(slot));
    }
    puts("PASS factory reset, bare chassis re-entry, blocked job and driver switch");
    assert(!start());
    retry = 100;
    tick(10,{});
    assert(refreshDue({1,2},11));
    assert(!refreshDue({1,2},12));
    assert(refreshDue({1,3},13));
    assert(refreshDue({},14));
    assert(!refreshDue({},513));
    assert(refreshDue({},514));
    stop();
    assert(!retry);
    assert(parse(game::view(R"({"vehicle":3862594867,"shop_types":[3,11,16]})")) == spec(mule::MB210));
    assert(!parse(game::view(R"({"vehicle":3862594867,"shop_types":[]})")));
    assert(!parse(game::view(R"({"vehicle":3862594867,"shop_types":[48]})")));
    assert(!parse(game::view(R"({"vehicle":4294967296,"shop_types":[3]})")));
    assert(!parse(game::view(R"({"vehicle":123,"shop_types":[3]}x)")));
    assert(!spec(0) && spec(mule::Biff) && spec(mule::Rubble));
    puts("PASS native mod shop event payload and model filters");
}
