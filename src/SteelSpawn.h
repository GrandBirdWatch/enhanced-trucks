#pragma once
#include "../common/Vehicle.h"
#include <intrin.h>

// 1.0.2.1 task layout and lifetime follow VISE 0.8.0 (scarlett_runtime.cpp
// and object_spawn.cpp) and the original spawn.cpp. See THIRD_PARTY.md.
// VODKA shifts the title's TLS array. Native LMB uses the Windows TLS index
// directly. Validate the accessor before any object task can be submitted.
namespace steelSpawn {
using Ptr = uintptr_t;
using HolderFn = void (*)(void *, void *);
constexpr Ptr pinRva = 0x381a110, releaseRva = 0x205d410;
constexpr uint64_t objectTask = 0x5a67ca801eb43ec7ull;
template<typename T> bool read(Ptr addr, T &out) {
    return addr >= 0x10000 && addr <= 0x7fffffffffffULL - sizeof out &&
           memRead(reinterpret_cast<const void *>(addr), &out, sizeof out);
}

// The runner replaces the game's GS:[58h] read with a call to a small
// accessor returning the shifted TLS array. Decode, never execute, that stub.
inline int mappedSlot(const uint8_t (&stub)[17], uint32_t index) {
    constexpr uint8_t prefix[] = {0x65,0x48,0x8b,0x14,0x25,0x58,0,0,0,0x48,0x8d,0x92};
    uint32_t displacement{};
    memcpy(&displacement, stub + 12, 4);
    if (memcmp(stub, prefix, sizeof prefix) || stub[16] != 0xc3 || displacement % 8 ||
        index >= 128 || displacement / 8 >= 128 - index)
        return -1;
    return int(index + displacement / 8);
}
struct Runtime {
    Ptr base{}, size{};
    int slot{-1};
    HolderFn pin{}, release{};
};
inline Runtime runtime{};
inline bool init() {
    auto base = game::image.base_address;
    if (!base || !game::supportedImage(getGameVersion(), game::image.image_size))
        return false;
    uint8_t pin[27]{}, release[19]{};
    uint32_t index{};
    if (!read(base + pinRva, pin) || !read(base + releaseRva, release) ||
        !read(base + 0x6e08b2c, index) ||
        memcmp(pin, "\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x38\x48\x89\xd7\x8b\x05\x06\xea\x5e\x03", 22) ||
        memcmp(release, "\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x28\x83\x39\x00\x48\x89\xce", 19))
        return false;
    int slot = -1;
    const bool shifted = pin[22] == 0xe8;
    if (shifted) {
        int32_t rel{};
        uint8_t stub[17]{};
        memcpy(&rel, pin + 23, 4);
        if (read(base + pinRva + sizeof pin + rel, stub))
            slot = mappedSlot(stub, index);
    } else {
        // LMB 0.9.1 keeps the GS read and the indexed load together.
        // A failed VODKA accessor check never falls back to the raw index.
        uint8_t direct[16]{};
        if (index < 128 && read(base + pinRva + 22, direct) &&
            !memcmp(direct, "\x65\x48\x8b\x14\x25\x58\0\0\0\x48\x89\xce\x48\x8b\x04\xc2", sizeof direct))
            slot = int(index);
    }
    if (slot < 0)
        return false;
    runtime = {base, game::image.image_size, slot, reinterpret_cast<HolderFn>(base + pinRva),
               reinterpret_cast<HolderFn>(base + releaseRva)};
    char msg[96];
    snprintf(msg, sizeof msg, "Enhanced Trucks steel: %s TLS slot %d (PE index %u).",
             game::image.image_size == 0x0B073000u ? (shifted ? "Tequila PC shifted" : "Tequila PC") :
             (shifted ? "Vodka" : "LMB native"), slot, index);
    logLine(msg);
    return true;
}
inline Ptr block() {
    Ptr p{};
    if (runtime.slot < 0 || !read(__readgsqword(0x58) + 8 * runtime.slot, p))
        return 0;
    return p;
}

struct Range { Ptr module, reserved; uint32_t first, end; };
struct Record { uint64_t pad[2], type; uint8_t tail[112]; };
static_assert(sizeof(Range) == 24 && sizeof(Record) == 136);
inline uint32_t tokenFor(Ptr program, uint64_t type = objectTask) {
    uint32_t count{};
    Ptr table{};
    if (!read(program + 0x144, count) || !count || count > 64 || !read(program + 0x148, table))
        return 0;
    // Tokens are relative to the calling program. Include its imported ranges.
    Record batch[64];
    for (uint32_t i = 0; i < count; ++i) {
        Range r{};
        Ptr records{};
        if (!read(table + i * sizeof r, r) || r.end <= r.first || r.end - r.first > 200000 ||
            !read(r.module + 0x30, records) || records < 0x10000 || records > 0x7ffff0000000ULL)
            continue;
        for (uint32_t j = 0; j < r.end - r.first; j += 64) {
            const uint32_t n = r.end - r.first - j < 64 ? r.end - r.first - j : 64;
            if (!memRead(reinterpret_cast<void *>(records + j * sizeof(Record)), batch, n * sizeof(Record)))
                break;
            for (uint32_t k = 0; k < n; ++k)
                if (batch[k].type == type)
                    return r.first + j + k;
        }
    }
    return 0;
}
inline uint32_t currentToken(Ptr tls, uint64_t type = objectTask) {
    Ptr ctx{}, vtable{}, getter{}, frames[2]{};
    auto inImage = [](Ptr p) { return p - runtime.base < runtime.size; };
    if (!read(tls + 0x1478, ctx) || !read(ctx, vtable) || !inImage(vtable) ||
        !read(vtable + 0x20, getter) || !inImage(getter) || !read(ctx + 0x40, frames) ||
        frames[0] < 0x10000 || frames[0] % 8 || frames[1] - frames[0] > 0x40000 ||
        (frames[1] - frames[0]) % 0x38)
        return 0;
    MEMORY_BASIC_INFORMATION region{};
    if (!VirtualQuery(reinterpret_cast<void *>(getter), &region, sizeof region) ||
        !(region.Protect & (PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)) ||
        !VirtualQuery(reinterpret_cast<void *>(frames[0]), &region, sizeof region) ||
        region.State != MEM_COMMIT || (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
        frames[1] + 0x38 > Ptr(region.BaseAddress) + region.RegionSize)
        return 0;
    return tokenFor(reinterpret_cast<Ptr (*)(Ptr)>(getter)(ctx), type);
}

struct Task {
    alignas(16) uint64_t holder[4]{};
    Ptr owner{};
    uint64_t model{};
    bool adopt(Ptr heap, uint64_t key, Ptr ptr) {
        uint64_t first{};
        if (owner || !heap || !key || !read(ptr, first))
            return false;
        runtime.pin(holder, reinterpret_cast<void *>(ptr));
        if (!uint32_t(holder[0]))
            return false;
        owner = heap;
        model = key;
        return true;
    }
    bool start(Ptr heap, uint32_t token, uint64_t key, Vector3 pos) {
        if (owner || !heap || !token || !key)
            return false;
        // Static sheet. Cell 5 is padding. The last cell must be this program's token.
        auto ptr = game::invoke<Ptr>(vise::natives::OBJECT::CREATE_OBJECT_NO_OFFSET,
                                    key, pos, 0, 1, 0, 0, 0, 0, 0, token);
        return adopt(heap, key, ptr);
    }
    // Re-resolve on each frame, since the collector can move the task.
    // A running task must stay pinned even after the ramp request times out.
    bool finish(Ptr heap, Entity &result) {
        result = {};
        Ptr slots{}, tagged{}, data[8]{};
        uint32_t stride{}, count{};
        const uint32_t index = (uint32_t(holder[0]) >> 4) & 0xffffff;
        if (!owner || owner != heap || !read(heap + 0x1610, slots) ||
            !read(heap + 0x1618, count) || index >= count ||
            !read(heap + 0x161c, stride) || stride < 8 || stride > 4096 ||
            !read(slots + Ptr(index) * stride, tagged) ||
            !read(tagged & 0x00ffffffffffffffull, data))
            return false;
        const auto state = uint8_t(data[2] >> 16);
        if (state < 5)
            return false;
        runtime.release(holder, nullptr);
        if (state == 5 && !data[4])
            result = {data[5], data[6]};
        *this = {};
        return true;
    }
};
inline Task pending{};
inline Ptr collector(Ptr tls) {
    Ptr heap{};
    return read(tls + 0x1470, heap) && heap >= 0x10000 ? heap : 0;
}
inline void drain(Task &pending = steelSpawn::pending) {
    if (!pending.owner)
        return;
    Entity late{};
    const auto key = pending.model;
    if (!pending.finish(collector(block()), late))
        return;
    if (late.valid() && ENTITY::DOES_ENTITY_EXIST(late) &&
        game::invoke<uint64_t>(vise::natives::ENTITY::GET_ENTITY_MODEL, late) == key) {
        alignas(16) Entity owned = late;
        OBJECT::DELETE_OBJECT((Any)&owned);
        logLine("Object spawn: removed late object.");
    }
}
} // namespace steelSpawn

inline bool spawnObject(uint64_t model, Vector3 pos, Entity *out,
                        steelSpawn::Task &pending = steelSpawn::pending,
                        const char *success = "Enhanced Trucks steel: received sheet from create task.") {
    using namespace steelSpawn;
    *out = {};
    if (pending.owner || runtime.slot < 0 || !model || !std::isfinite(pos.x) ||
        !std::isfinite(pos.y) || !std::isfinite(pos.z) || fabsf(pos.x) >= 32768 ||
        fabsf(pos.y) >= 32768 || fabsf(pos.z) >= 2700) {
        logLine("Object spawn: unavailable context, pending task or invalid position.");
        return false;
    }
    if (!game::streamModel(model)) {
        logLine("Object spawn: model load timed out.");
        return false;
    }
    for (int i = 0; i < 12; ++i) {
        const Ptr tls = block(), heap = collector(tls);
        const auto token = heap ? currentToken(tls) : 0;
        if (token) {
            if (!pending.start(heap, token, model, pos)) {
                logLine("Object spawn: no task returned or pin failed.");
                return false;
            }
            break;
        }
        scriptWait(0);
    }
    if (!pending.owner) {
        logLine("Object spawn: no object task token in active script.");
        return false;
    }
    for (int i = 0; i < 120; ++i) {
        if (pending.finish(collector(block()), *out)) {
            logLine(out->valid() ? success : "Object spawn: game refused object creation.");
            return out->valid();
        }
        scriptWait(0);
    }
    logLine("Object spawn: timed out, monitoring late result.");
    return false;
}
