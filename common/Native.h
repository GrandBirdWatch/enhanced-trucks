#pragma once
#include <windows.h>
#include <vise.h>
#include <vise_natives.hpp>
#include <cstdint>
#include <cstring>
#include <type_traits>

using Hash = uint32_t;
using Any = uint64_t;

// Preserve the VM's two-cell layout, including for embedded game records.
#pragma pack(push, 1)
struct Entity {
    uint64_t a{}, b{};
    bool valid() const { return a || b; }
    bool operator==(Entity other) const { return a == other.a && b == other.b; }
    bool operator!=(Entity other) const { return !(*this == other); }
};
using Ped = Entity;
struct Vector3 {
    float x{}, y{}, z{}, _w{};
};
#pragma pack(pop)
static_assert(sizeof(Entity) == 16 && sizeof(Vector3) == 16);

namespace game {
inline const vise_host_api_v1 *host{};

// Each invocation owns its cells. A detour can enter a second native while
// the first one is still on the stack.
struct Call {
    vise_native_ctx_v1 ctx{};
    bool overflow{};

    template<class T> void push(T value) {
        static_assert(std::is_trivially_copyable_v<T> && sizeof(T) <= 16);
        constexpr unsigned cells = (sizeof(T) + 7) / 8;
        if (ctx.arg_count + cells > VISE_NATIVE_MAX_ARGS) {
            overflow = true;
            return;
        }
        std::memcpy(ctx.args + ctx.arg_count, &value, sizeof value);
        ctx.arg_count += cells;
    }
    bool submit(uint64_t hash) {
        ctx.size = sizeof ctx;
        return !overflow && host && host->invoke_native(host->ctx, hash, &ctx) == VISE_OK;
    }
    template<class R> R run(uint64_t hash) {
        const bool ok = submit(hash);
        if constexpr (!std::is_void_v<R>) {
            static_assert(sizeof(R) <= sizeof ctx.returns && std::is_trivially_copyable_v<R>);
            if (!ok || ctx.return_count * sizeof(uint64_t) < sizeof(R))
                return {};
            if constexpr (std::is_same_v<R, bool>)
                return (ctx.returns[0] & 255) != 0;
            R result{};
            std::memcpy(&result, ctx.returns, sizeof result);
            return result;
        }
    }
};
template<class R, class... Args> R invoke(uint64_t hash, Args... args) {
    Call call;
    (call.push(args), ...);
    return call.run<R>(hash);
}

// Explicit types keep implicit conversions and braced entity/vector arguments
// consistent at the boundary with the game's script VM.
template<class R, class... Args> struct Native {
    uint64_t hash;
    R operator()(Args... args) const { return invoke<R>(hash, args...); }
};
} // namespace game
