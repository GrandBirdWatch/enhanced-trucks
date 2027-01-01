#undef NDEBUG
#include <cassert>
#include <algorithm>
#include "../src/shop/Trim.h"

using namespace etshop::trim;
using etshop::store::field;
using etshop::store::list;
struct Fixture {
    struct Item { uint32_t item,cat,part; };
    alignas(8) uint8_t data[104]{}, categories[count+2][56]{}, items[count+2][104]{};
    Rule mb[4]{{1,1,UINT32_MAX},{0x72D87B06,1,UINT32_MAX},{0x90000000,1,UINT32_MAX}};
    Rule donor[count]{};
    uint32_t matches[count]{};
    Fixture() {
        Item ids[count+2]{{truck,category,0xE63A8533},{0x190A0949,0x9FEE299B,0x3D2E9D56}};
        for (unsigned i=0;i<count;++i) {
            auto m=materials[i];
            ids[i+2]={m.item,m.category,m.part};
            matches[i]=m.slot;
            donor[i]={m.slot,1,UINT32_MAX};
        }
        std::sort(donor,donor+count,[](auto a,auto b){return a.slot<b.slot;});
        std::sort(ids,ids+count+2,[](auto a,auto b){return a.cat<b.cat;});
        field<Rows>(data,8)=list(categories,count+2);
        field<Rows>(data,88)=list(items,count+2);
        unsigned idx=0;
        for (auto row:ids) {
            auto *cat=categories[idx++];
            field<uint32_t>(cat)=row.cat;
            if (row.item==truck) field<Rows>(cat,24)=list(mb,3);
            else if (row.item==0x190A0949) field<Rows>(cat,24)=list(donor,count);
            else for (unsigned i=0;i<count;++i) {
                if (materials[i].item==row.item) field<Rows>(cat,40)=list(matches+i,1);
            }
        }
        std::sort(ids,ids+count+2,[](auto a,auto b){return a.item<b.item;});
        idx=0;
        for(auto id:ids) {
            auto *row=items[idx++];
            field<uint32_t>(row)=field<uint32_t>(row,16)=id.item;
            field<uint8_t *>(row,8)=lookup(field<Rows>(data,8),56,id.cat);
            field<uint32_t>(row,20)=id.cat;
            field<uint32_t>(row,24)=(id.item==truck || id.item==0x190A0949) ? 0xDD245B9C : 0x7A5E4819;
            field<uint32_t>(row,48)=id.part;
        }
    }
};
int main(){
    Fixture f{}, other{};
    Lease l{};
    auto *rows=target(f.data);
    const auto original=*rows;
    unsigned probes{};
    auto check=[&](const Material &m,uint32_t slot) {
        ++probes;
        return m.slot==slot && lookup(*rows,12,slot) && lookup(*rows,12,0x72D87B06);
    };
    for (unsigned i=0;i<100;++i) {
        assert(l.open(f.data,check) && l.open(f.data,check) && rows->count==3+count);
        assert(l.current(f.data) && !l.current(other.data));
        assert(!l.close(other.data));
        assert(l.close(f.data) && l.close(f.data) && same(original,*rows));
    }
    assert(probes==count*100);
    for(unsigned i=0;i<count;++i){
        assert(!l.open(f.data,[&](const Material &m,uint32_t){return m.item!=materials[i].item;}));
        assert(!l.active && same(original,*rows));
    }
    f.donor[0].limit=2;
    assert(!l.open(f.data,check) && same(original,*rows));
    f.donor[0].limit=1;
    f.matches[0]=2;
    assert(!l.open(f.data,check) && same(original,*rows));
    f.matches[0]=materials[0].slot;
    f.mb[3]={materials[0].slot,1,UINT32_MAX};
    *rows=list(f.mb,4);
    assert(l.open(f.data,check) && rows->count==3+count);
    auto *first=reinterpret_cast<Rule *>(rows->data);
    first->limit=7;
    assert(!l.close(f.data) && first->limit==7);
    first->limit=1;
    assert(l.close(f.data) && rows->count==4 && rows->data==reinterpret_cast<uint8_t *>(f.mb));
    auto *item=lookup(field<Rows>(f.data,88),104,truck);
    field<uint32_t>(item,48)=0x133B5DA6;
    assert(!l.open(f.data,check) && rows->count==4);
    puts("PASS six material and four service fits, 100 restore cycles, 10 checkout guard rollbacks, donor and foreign-edit guards");
}
