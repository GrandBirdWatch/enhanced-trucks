#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/shop/Parts.h"
#include <cassert>
#include <cstdio>
using namespace etshop;
using namespace etshop::parts;
using namespace etshop::parts::detail;
int main() {
    constexpr uint64_t mb = 0x449A8943A9DA8B26ull;
    auto slot = [](uint32_t id) { return id == bed || id == 7 ? bedSlot : id == 8 ? 0u :
        id == partWide || id == partStock ? slotWidth : id; };
    uint32_t ids[]{bed, partWide, partStock};
    for (auto model : {mb, uint64_t(0xDDEF8843112B2F92ull), uint64_t(0xA8E5B3B75595F855ull)}) {
        assert(classify(model, ids, 1, slot) == State::Factory);
        assert(classify(model, ids, 2, slot) == State::Wide);
        assert(classify(model, ids, 3, slot) == State::Unknown);
        assert(classify(model, ids+1, 1, slot) == State::Ineligible);
    }
    assert(classify(mb, ids, -1, slot) == State::Unknown);
    assert(classify(mb, ids, 513, slot) == State::Unknown);
    assert(classify(0, ids, 1, slot) == State::Ineligible);
    ids[1] = partStock;
    assert(classify(mb, ids, 2, slot) == State::Stock);
    ids[1] = 7;
    assert(classify(mb, ids, 2, slot) == State::Ineligible);
    ids[1] = 8;
    assert(classify(mb, ids, 2, slot) == State::Unknown);
    for (auto s : stickerSlots) {
        ids[1] = s;
        assert(classify(mb, ids, 2, slot) == State::Ineligible);
    }
    const Entity h{10,20}, other{10,21};
    Receipt r{};
    assert(r.verified(h, mb, State::Wide) == State::Ineligible);
    r = {h, mb, State::Wide};
    assert(r.verified(h, mb, State::Wide) == State::Wide);
    assert(r.verified(other, mb, State::Wide) == State::Ineligible);
    assert(r.verified(h, mb+1, State::Wide) == State::Ineligible);
    assert(r.verified(h, mb, State::Stock) == State::Ineligible);
    assert(r.verified(h, mb, State::Factory) == State::Factory);

    Part wide{}, stock{};
    Group group{};
    wide.id = partWide;
    stock.id = partStock;
    group.id = 0x82D352B5;
    Entry a{}, b2{}, c{};
    a.id = wide.id;
    b2.id = stock.id;
    c.id = group.id;
    a.flags[1] = b2.flags[1] = c.flags[1] = 1;
    a.definition = uintptr_t(&wide);
    b2.definition = uintptr_t(&stock);
    c.definition = uintptr_t(&group);
    group.mask = 0x2000000047Dull;
    Binding b{a.definition, b2.definition, c.definition, group.mask, uintptr_t(&a), uintptr_t(&b2), uintptr_t(&c)};
    Lease trial{};
    for (int i=0; i<100; ++i) {
        assert(trial.apply(b));
        assert(!trial.apply(b));
        assert(wide.item == itemWide && stock.item == itemStock && group.mask == (b.oldMask | shops));
        assert(trial.restore() && trial.restore());
        assert(!wide.item && !stock.item && !wide.mask && !stock.mask && group.mask == b.oldMask);
    }
    stock.mask = 4;
    assert(!trial.apply(b));
    assert(!trial.owned && !wide.item && !stock.item && !wide.mask && stock.mask == 4 && group.mask == b.oldMask);
    stock.mask = 0;
    assert(trial.apply(b));
    c.definition = 0;
    assert(!trial.restore() && trial.owned == 31 && wide.item == itemWide);
    c.definition = b.group;
    wide.item = 42;
    assert(!trial.restore() && trial.owned == 1u && wide.item == 42 && group.mask == b.oldMask);
    wide.item = itemWide;
    assert(trial.restore() && !wide.item);
    assert(!prepare() && !ready() && !offer(h) && !commit(h, itemWide));
    assert(close() && shutdown());
    puts("shop parts: guards, receipts, scalar rollback and 100 switch cycles passed");
}
