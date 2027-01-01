#pragma once
#include "../../common/Runtime.h"
#include <intrin.h>

// Read the list already filtered by the shop script, independently of the
// CAR_SHOP layout. The VM can move objects. Keep only scalar snapshots.
namespace etshop::observe {
using Ptr = uintptr_t;
template<class T> inline bool peek(Ptr p, T &v) {
    return p >= 0x10000 && p <= 0x7fffffffffffULL - sizeof v &&
           memRead(reinterpret_cast<const void *>(p), &v, sizeof v);
}
constexpr uint32_t bindingName = 0x37A25411, rootType = 0x4CA5E11C;
struct Binding { uint32_t handle, owner, type; };
inline bool find(Ptr base, Binding &result) {
    // 1.0.2.1 UI binding registry. See VISE game_ui.cpp, resolve_phone_binding.
    const Ptr table = base + 0x9E24948;
    uint32_t groups{};
    Ptr storage{};
    if (!peek(table, groups) || !groups || groups > 4096 || (groups & (groups-1)) ||
        !peek(table + 8, storage) || !storage) return false;
    uint32_t key = bindingName;
    key = (key ^ (key >> 16)) * 0x85EBCA6Bu;
    key = (key ^ (key >> 13)) * 0xC2B2AE35u;
    key ^= key >> 16;
    for (unsigned probe = 0; probe < groups && probe < 16; ++probe) {
        const Ptr block = storage + (((key >> 7) + probe) & (groups-1)) * 0x190;
        uint8_t control[16]{};
        if (!peek(block, control)) return false;
        bool end = false;
        for (unsigned i = 0; i < 16; ++i) {
            if (control[i] == 0x80) end = true;
            if (control[i] != (key & 127)) continue;
            const Ptr row = block + 0x10 + i*24;
            uint32_t name{};
            Ptr holder{};
            if (peek(row, name) && name == bindingName && peek(row+8, holder) &&
                peek(holder+0x4C0, result) && result.owner && result.type == rootType &&
                (result.handle & 0x8000000Fu) == 0x80000002u) return true;
        }
        if (end) break;
    }
    return false;
}
inline bool type(Ptr object, uint32_t expected) {
    Ptr cls{};
    uint32_t actual{};
    return object && !(object & 7) && peek(object, cls) &&
           peek((cls & 0x00FFFFFFFFFFFFFFull) + 0x18, actual) && actual == expected;
}
inline Ptr resolve(Ptr base, uint32_t handle) {
    // Read the VM's handle pool from the active script thread. The type and
    // storage stride are checked before reading any field through the handle.
    Ptr tls = __readgsqword(0x58), block{}, heap{}, data{}, obj{};
    uint32_t index{}, stride{};
    if (!peek(base+0x6E08B2C, index) || index >= 128 || !peek(tls+8*index, block) ||
        !peek(block+0x1470, heap) || !heap || !peek(heap+0x1610, data) ||
        !peek(heap+0x161C, stride) || stride != 8 ||
        !peek(data + ((handle >> 4) & 0xffff) * stride, obj)) return 0;
    obj &= 0x00FFFFFFFFFFFFFFull;
    return type(obj, rootType) ? obj : 0;
}
struct Snapshot {
    uint32_t owner{}, rev{}, count{}, rows{};
    int current{}, requested{};
    uint32_t labels[32]{}, focus{}, quote{};
    bool has(uint32_t id) const {
        for (unsigned i = 0; i < count; ++i)
            if (labels[i] == id) return true;
        return false;
    }
};
struct List { Ptr array; uint32_t count, version; };
inline bool categories(Ptr obj, Snapshot &out) {
    // VM fields at object + 8. The script clears this list when drilling
    // down, so an empty list alone says nothing about top-level filtering.
    Ptr list{};
    List before{}, after{};
    uint32_t capacity{};
    if (!peek(obj+8+0xE0, list) || !type(list, 0x847B8FC4u) || !peek(list+8, before) ||
        before.count > 32 || !peek(before.array+8, capacity) || capacity < before.count ||
        capacity > 1024 || !peek(obj+8+0xD4, out.current) || !peek(obj+8+0xD8, out.requested) ||
        !peek(obj+8+0xE8, out.rows) || out.rows > 8192) return false;
    out.rev = before.version;
    out.count = before.count;
    for (unsigned i = 0; i < out.count; ++i) {
        Ptr wrapper{}, item{};
        if (!peek(before.array+0x28+8*i, wrapper) || !type(wrapper, 0x3300F2B0u) ||
            !peek(wrapper+8, item) || !type(item, 0x25D4F78Cu) ||
            !peek(item+8, out.labels[i])) return false;
    }
    // Stock reset, sliding and fixed bed detail panel. A focus change is
    // only a preview. Do not infer payment from this field.
    Ptr panel{}, verify{};
    uint32_t id{}, cost{};
    if (peek(obj+8+0xF0,panel) && type(panel,0x0D7AE62Cu) && peek(panel+8,id) &&
        (id==0x16B8DFF6u || id==0xEF370AB3u || id==0xEF370AB4u || id==0xEF370AB5u) &&
        peek(panel+8+0x38,cost) && peek(obj+8+0xF0,verify) && panel==verify) {
        out.focus=id;
        out.quote=cost;
    }
    Ptr sameList{};
    return peek(list+8, after) && !std::memcmp(&before, &after, sizeof before) &&
           peek(obj+8+0xE0, sameList) && sameList == list;
}
inline bool boundNow() {
    Binding b{};
    return game::image.base_address && game::supportedImage(getGameVersion(),game::image.image_size) &&
           find(game::image.base_address,b);
}
inline void tick(uint64_t now) {
    static uint64_t next{}, report{};
    static bool bound{}, logged{};
    static Snapshot last{};
    if (now < next) return;
    next = now + 300;
    const auto base = game::image.base_address;
    if (!base || !game::supportedImage(getGameVersion(), game::image.image_size)) return;
    Binding b{}, again{};
    if (!find(base, b)) {
        if (bound) logLine("DeckTab: shop UI binding gone.");
        bound = logged = false;
        report = 0;
        return;
    }
    bound = true;
    Snapshot s{};
    s.owner = b.owner;
    const Ptr obj = resolve(base, b.handle);
    if (!obj || !categories(obj, s) || !find(base, again) || again.owner != b.owner ||
        again.handle != b.handle || resolve(base, again.handle) != obj) {
        if (now >= report) {
            logLine(obj ? "DeckTab: CategoryList unavailable or changing." :
                          "DeckTab: shop UI bound, VM handle unavailable.");
            report = now + 10000;
        }
        return;
    }
    if (logged && !std::memcmp(&s, &last, sizeof s)) return;
    if (s.focus && (!logged || s.focus!=last.focus || s.quote!=last.quote)) {
        char detail[110]{};
        snprintf(detail,sizeof detail,"DeckShop: native preview item=%08x panel38=%u.",s.focus,s.quote);
        logLine(detail);
    }
    last = s;
    logged = true;
    char line[512]{};
    int n = snprintf(line, sizeof line, "DeckTab: CategoryList owner=%x rev=%u n=%u current=%d request=%d rows=%u freight=%d bed=%d ids=",
                     s.owner, s.rev, s.count, s.current, s.requested, s.rows,
                     int(s.has(0xEF370AE1u)), int(s.has(0xEF370AE2u)));
    for (unsigned i = 0; i < s.count && n > 0 && n < int(sizeof line)-10; ++i)
        n += snprintf(line+n, sizeof line-n, "%s%08x", i ? "," : "", s.labels[i]);
    logLine(line);
}
} // namespace etshop::observe
