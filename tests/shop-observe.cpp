#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../src/shop/Observe.h"
#include <cassert>
using namespace etshop::observe;
struct Obj {
    alignas(8) uint8_t bytes[0x180]{};
    uint64_t table[6]{};
    Obj(uint32_t id) {
        Ptr klass = Ptr(table);
        std::memcpy(bytes,&klass,8);
        std::memcpy(&table[3],&id,4);
    }
    Ptr address() const {return Ptr(bytes);}
    template<class V> void put(unsigned off, V v) { std::memcpy(bytes+off,&v,sizeof v); }
};
int main() {
    Obj obj(rootType), list(0x847b8fc4), array(0);
    auto make = [](uint32_t id){return Obj(id);};
    Obj wrappers[]{make(0x3300f2b0),make(0x3300f2b0),make(0x3300f2b0),make(0x3300f2b0),make(0x3300f2b0),make(0x3300f2b0)};
    Obj items[]{make(0x25d4f78c),make(0x25d4f78c),make(0x25d4f78c),make(0x25d4f78c),make(0x25d4f78c),make(0x25d4f78c)};
    const uint32_t ids[]{0xE7FFFEEEu,0xBB56EFE1u,0x784F9A50u,0xA8994901u,0xA38D597Fu,0xEF370AE1u};
    obj.put(0xe8,list.address());
    obj.put(0xf0,25u);
    list.put(8,List{array.address(),5,120});
    array.put(8,8u);
    for(int i=0;i<6;++i) {
        array.put(0x28+8*i,wrappers[i].address());
        wrappers[i].put(8,items[i].address());
        items[i].put(8,ids[i]);
    }
    Snapshot s{};
    assert(categories(obj.address(),s) && s.count==5 && s.rows==25 && s.rev==120 && !s.has(ids[5]));
    Obj panel(0x0D7AE62Cu);
    obj.put(0xf8,panel.address());
    for (uint32_t key : {0x16B8DFF6u,0xEF370AB3u,0xEF370AB4u,0xEF370AB5u}) {
        panel.put(8,key);
        const unsigned amount=key==0x16B8DFF6u?200:5;
        panel.put(0x40,amount);
        Snapshot preview{};
        assert(categories(obj.address(),preview) && preview.focus==key && preview.quote==amount);
    }
    obj.put(0xf8,Ptr(0));
    list.put(8,List{array.address(),6,121});
    assert(categories(obj.address(),s) && s.count==6 && s.has(ids[5]));
    list.put(8,List{array.address(),9,122});
    assert(!categories(obj.address(),s));
    list.put(8,List{array.address(),6,123});
    wrappers[1].put(8,Ptr(0));
    assert(!categories(obj.address(),s));
    list.put(8,List{array.address(),0,124});
    assert(categories(obj.address(),s) && !s.has(ids[5]));
    puts("Observe: five, six, capacity mismatch, lost item and cleared list OK");
}
