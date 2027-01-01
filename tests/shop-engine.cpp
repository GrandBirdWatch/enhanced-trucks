#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/shop/EngineBay.h"
#include <cassert>

int main() {
    using namespace etshop;
    using namespace etshop::engine;
    observe::Snapshot s{};
    s.count=6;
    for (int i=0;i<5;++i) {
        s.labels[i]=entries[i].category;
        s.current=i;
        assert(lookup(s)==&entries[i]);
    }
    s.current=5;
    s.labels[5]=0xEF370AE1u;
    assert(!lookup(s));
    s.current=-1;
    assert(!lookup(s));
    s.current=2;
    assert(lookup(s)->item==0x83CAB5F0u);
    s.count=0;
    assert(!lookup(s));

    alignas(8) uint8_t root[0x180]{};
    uint64_t klass[4]{0,0,0,observe::rootType};
    auto put=[&](unsigned offset, auto x) { std::memcpy(root+offset,&x,sizeof x); };
    put(0,Ptr(klass));
    put(8+0x34,1u);
    Prompt p{};
    auto expect=[&](const char *state) {
        assert(prompt(Ptr(root),p));
        assert(!std::strcmp(state,p.reason()));
    };
    expect("no-offer");
    put(8+4,4u);
    assert(!prompt(Ptr(root),p));
    put(8+0x78,uint8_t(1));
    expect("quote-or-eligibility");
    put(8+8,4u);
    put(8+16,4u);
    expect("shop-disabled");
    put(8+16,0u);
    put(8+0x79,uint8_t(1));
    expect("ready");
    put(8+0x34,3u);
    expect("ready");
    put(8+12,4u);
    put(8+0x78,uint8_t(0));
    expect("shop-hidden");
    put(8+0x79,uint8_t(0));
    put(8,uint8_t(1));
    expect("transition");
    klass[3]=0;
    assert(!prompt(Ptr(root),p));
    uint32_t cash[]{0x7C407083u,50};
    alignas(8) uint8_t price[3*40]{},costs[2*48]{};
    auto item=entries[2].item;
    store::field<uint32_t>(price,40)=item;
    store::field<uint32_t>(price,80)=item+1;
    store::field<store::Rows>(price,40+24)=store::list(costs,2);
    store::field<store::Rows>(costs,48+16)=store::list(cash,1);
    auto table=store::list(price,3);
    assert(basePrice(Ptr(&table),item)==50);
    assert(basePrice(Ptr(&table),item+2)==-1);
    uint32_t other[]{0x7C407083u,75};
    store::field<store::Rows>(costs,16)=store::list(other,1);
    assert(basePrice(Ptr(&table),item)==-1);
    other[1]=50;
    assert(basePrice(Ptr(&table),item)==50);
    cash[0]=0;
    assert(basePrice(Ptr(&table),item)==-1);
    table.capacity=0;
    assert(basePrice(Ptr(&table),item)==-1);
    assert(query(0u)==-1);
    tick(1);
    puts("PASS native restoration pages, masks, blocked eligibility, transitions and base price");
}
