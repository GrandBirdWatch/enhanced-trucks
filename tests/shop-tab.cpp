#undef NDEBUG
#include <cassert>
#include "../common/Runtime.h"
static int failAt = -1, writes{};
static bool testWrite(void *p, const void *source, size_t n) {
    if (writes++ == failAt) return false;
    std::memcpy(p, source, n);
    return true;
}
#define memWrite testWrite
#include "../src/shop/Tab.h"
#undef memWrite
using namespace etshop::tab;
int main() {
    Page root{0x3CCEB8F5u, 0xB9FDE434u};
    Page tabs[] = {
        {0x0169856Bu,0xBAEE5C24u}, {0xE7FFFEEEu,0xBAEE5C24u}, {0xBB56EFE1u,0xBAEE5C24u},
        {0x784F9A50u,0xBAEE5C24u,0x20u}, {0xA8994901u,0xBAEE5C24u}, {0xA38D597Fu,0xBAEE5C24u},
        {0xABCD1234u,0xBAEE5C24u}
    };
    Page *list[] = {&tabs[0], &tabs[1], &tabs[2], &tabs[3], &tabs[4], &tabs[5], &tabs[6]};
    Page bed{0x015D0497u,0xB9FDE434u}, style{0xB594AFA4u,0x5AB69BD4u}, leaf{0x1C9DD6FEu,0xF797A3D8u};
    Page *layers[] = {&bed,&style,&leaf};
    uint32_t item[] = {0x16B8DFF6u,0xD3B360C4u,0,0,0,0};
    style.items = {reinterpret_cast<Page **>(item),1,1,0};
    style.pages = {layers+2,1,1,0};
    Page second = style, third = style, fourth = style;
    second.id = 0xF4785975u;
    third.id = 0xFF0287CBu;
    third.type = 0x89BA4F9Au;
    fourth.id = 0xD94A0DDBu;
    Page *options[] = {&style, &second, &third, &fourth};
    bed.pages = {options,4,4,0};
    tabs[2].pages = {layers,1,1,0};
    for (uint16_t size : {6,7}) {
        root.pages = {list,size,size,0x12123434};
        const auto before = root.pages;
        NativeTab t{};
        assert(t.build(&root));
        for (unsigned i = 0; i < 1000; ++i) {
            assert(t.switchTo(true));
            assert(root.pages.count == size + 1 && root.pages.capacity == size + 1);
            assert(child(root.pages, cargoId) == &t.cargo);
            assert(child(t.cargo.pages,bedId) == &t.bed);
            assert(t.bed.text == bedId && t.cargo.text == cargoId);
            for (unsigned j=0; j<4; ++j) {
                auto *page = child(t.bed.pages,listBase+j);
                assert(page && page != options[j] && page->text == options[j]->id);
                assert(same(page->pages,options[j]->pages) && same(page->items,options[j]->items));
            }
            assert(child(bed.pages,style.id) == &style);
            assert(child(style.pages,leaf.id) == &leaf);
            assert(!t.switchTo(true));
            assert(t.switchTo(false) && same(root.pages,before));
            assert(!t.switchTo(false));
        }
        for (int fail = 0; fail < 2; ++fail) {
            writes = 0; failAt = fail;
            assert(!t.switchTo(true) && t.matches(false));
            failAt = -1;
            assert(t.switchTo(true));
            writes = 0; failAt = fail;
            assert(!t.switchTo(false) && t.matches(true));
            failAt = -1;
            assert(t.switchTo(false));
        }
        assert(t.switchTo(true));
        root.pages.data[0] = &style;
        assert(!t.switchTo(false) && root.pages.data[0] == &style);
        root.pages.data[0] = &tabs[0];
        assert(t.switchTo(false));
        assert(!std::memcmp(list,t.original,sizeof(Page *) * size));
    }
    NativeTab rejected{};
    tabs[6].id = cargoId;
    assert(!rejected.build(&root));
    tabs[6].id = 0xABCD1234u;
    leaf.id = 1;
    assert(!rejected.build(&root));
    assert(bed.id == 0x015D0497u && style.id == 0xB594AFA4u && root.pages.data == list);
    std::puts("PASS native tab: 2000 attach/detach cycles, 8 write faults, foreign tabs and duplicate ID guards.");
}
