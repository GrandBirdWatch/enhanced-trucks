#pragma once
#include "Parts.h"
#include "Tab.h"

// Adapted from Maze Exhausts' AddLate and Late.h (Common-LICENSE.txt).
// Only allow a sorted append with room to spare. Never relocate or sort a
// live shared list. Once added, the game's entry can outlive this plugin:
// leave it inert outside our offer so already fitted trucks still resolve.
namespace etshop::carrier {
using namespace parts::detail;
constexpr uint32_t wideId = 0xFFFFF3D8u, groupId = 0x72DF6892u;
constexpr uint64_t stamp = 0x45544445434B3031ull;
struct Resident {
    Part part;
    uint64_t marker;
    uint32_t group[2];
};
inline bool matches(const Resident &r, Part original) {
    original.id=wideId;
    return r.marker==stamp && r.group[0]==bed && r.group[1]==wideId &&
           !std::memcmp(&r.part,&original,sizeof original);
}
inline bool source(CatalogueView &v,Part &p) {
    Entry src{};
    uint32_t element{};
    return v.load() && v.parts.find(v.base,bed,src) && read(src.definition,p) &&
        p.id==bed && p.slot==bedSlot && !p.item && !p.mask &&
        p.tags.valid(24) && p.tags.count==24 && p.elements.valid(1) &&
        read(p.elements.ptr,element) && element==0x2BA29A3Du && v.methods(p.methods,0xA79280);
}
inline bool append(CatalogueView &v,Part p) {
    const auto &list=v.parts.rows;
    uint32_t end{};
    Entry last{};
    if (list.capacity<=list.count+1 || !read(list.ptr+4*(list.count-1),end) || !end ||
        !read(v.base+end,last) || !last.valid(last.id) || last.id>=wideId) return false;
    const uintptr_t create=v.image+0xA79280, link=v.image+0x2E0EF70;
    const uint8_t createCode[]={0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x48,0x89,0xce,0xb9,0x78};
    const uint8_t linkCode[]={0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x80,0x79,0x24,0x01};
    List check{};
    if (std::memcmp((void *)create,createCode,sizeof createCode) ||
        std::memcmp((void *)link,linkCode,sizeof linkCode) ||
        !read(v.parts.address+16,check) || std::memcmp(&check,&list,sizeof check)) return false;
    auto *memory=HeapAlloc(GetProcessHeap(),0,sizeof(Resident));
    if (!memory) return false;
    p.id=wideId;
    auto *r=new(memory) Resident{p,stamp,{bed,wideId}};
    auto *added=reinterpret_cast<Entry *(*)(Part *)>(create)(&r->part);
    if (!added) return false;
    added->flags[2]=1;
    // The last position is verified before declaring the index sorted.
    List after{};
    uint32_t offset{};
    if (!read(v.parts.address+16,after) || after.ptr!=list.ptr || after.count!=list.count+1 ||
        !read(after.ptr+4*list.count,offset) || v.base+offset!=uintptr_t(added) ||
        added->id!=wideId || added->definition!=uintptr_t(r)) return false;
    MemoryBarrier();
    *reinterpret_cast<volatile uint8_t *>(v.parts.address+0x21)=0;
    reinterpret_cast<void (*)(uintptr_t)>(link)(v.parts.address);
    return true;
}
struct Extension {
    uintptr_t row{},def{},group{},groupDef{};
    Field changes[4]{};
    unsigned applied{};
    bool ensure() {
        CatalogueView view{};
        Entry entry{};
        Part p{};
        if (applied || !source(view,p)) return false;
        auto found=view.parts.find(view.base,wideId,entry);
        if (!found) {
            if (!append(view,p) || !view.load()) return false;
            found=view.parts.find(view.base,wideId,entry);
        }
        Resident clone{};
        if (!found || !read(entry.definition,clone) || !matches(clone,p) || slotOf(wideId)!=bedSlot) return false;
        if (!row) logLine("DeckShop: independent 3.80 m part FFFFF3D8 linked to native carrier element.");
        row=found;
        def=entry.definition;
        return true;
    }
    bool owns() const {
        return Binding::owns(row,def,wideId) && Binding::owns(group,groupDef,groupId);
    }
    bool current() const {
        if (applied!=4 || !owns()) return false;
        for (auto w : changes) {
            uint64_t value{};
            if (!memRead((void *)w.addr,&value,w.small?4:8) || value!=w.after) return false;
        }
        return true;
    }
    bool restore() {
        while (applied) {
            if (!owns() || !changes[applied-1].restore()) return false;
            --applied;
        }
        return true;
    }
    bool apply(uintptr_t g,uintptr_t d) {
        if (applied) return false;
        group=g;
        groupDef=d;
        List members{};
        uint32_t id{};
        if (!owns() || !read(d+0x20,members) || !members.valid(1) ||
            !read(members.ptr,id) || id!=bed) return false;
        changes[0]={def+0x10,0,tab::bedSkus[2],true};
        changes[1]={def+0x40,0,shops};
        changes[2]={d+0x28,members.ptr,def+offsetof(Resident,group)};
        changes[3]={d+0x20,0x100000001ull,0x200000002ull};
        for (auto w : changes) {
            if (!w.replace(w.before,w.after)) { restore(); return false; }
            ++applied;
        }
        return current();
    }
};
inline Extension extra{};
}
