#pragma once
#include "Runtime.h"
#include <cmath>

// VISE 0.8.0 queues vehicles without returning an entity. Check for an existing
// match before submitting, then accept only a new match at the requested point.
namespace game {
inline bool streamModel(uint64_t model) {
    if (invoke<bool>(vise::natives::STREAMING::HAS_MODEL_LOADED, model))
        return true;
    invoke<void>(vise::natives::STREAMING::REQUEST_MODEL, model);
    auto deadline = GetTickCount64() + 2000;
    for (int i = 0; i < 200 && GetTickCount64() < deadline; ++i) {
        scriptWait(0);
        if (invoke<bool>(vise::natives::STREAMING::HAS_MODEL_LOADED, model))
            return true;
    }
    return false;
}

// VISE: 1 accepted, 0 busy, -1 refused. Heading is in radians.
inline int queueVehicle(uint64_t model, Vector3 pos, float heading, int unavailable = 0) {
    Call call;
    call.push(model);
    call.push(pos);
    call.push(heading);
    constexpr uint64_t createCar = 0x5649534543525631ull;
    if (!call.submit(createCar) || !call.ctx.return_count)
        return unavailable;
    return static_cast<int32_t>(call.ctx.returns[0]);
}

inline bool spawnCar(uint64_t model, Vector3 pos, float heading, Entity *out) {
    *out = {};
    if (!model || !std::isfinite(pos.x) || !std::isfinite(pos.y) || !std::isfinite(pos.z) ||
        !std::isfinite(heading) || !streamModel(model))
        return false;
    auto closest = [&]() {
        return invoke<Entity>(vise::natives::VEHICLE::GET_CLOSEST_VEHICLE, pos, 4.f, model, 71);
    };
    const Entity previous = closest();
    int status = 0;
    for (int i = 0; i < 10; ++i) {
        status = queueVehicle(model, pos, heading);
        if (status)
            break;
        scriptWait(0);
    }
    if (status != 1)
        return false;
    for (int i = 0; i < 40; ++i) {
        scriptWait(0);
        auto current = closest();
        if (current.valid() && current != previous &&
            invoke<uint64_t>(vise::natives::ENTITY::GET_ENTITY_MODEL, current) == model) {
            *out = current;
            return true;
        }
    }
    logLine("VISE: no new entity confirmed after spawn request.");
    return false;
}
inline bool changePart(Entity car, uint32_t part, bool add) {
    namespace v = vise::natives::VEHICLE;
    if (!part || !ENTITY::IS_ENTITY_A_VEHICLE(car))
        return false;
    auto slot = invoke<uint32_t>(v::_GET_VEHICLE_MOD_ITEM_SLOT, part);
    if (!slot || slot == UINT32_MAX)
        return false;
    Call call;
    call.push(car);
    call.push(part);
    if (add)
        call.push(0);
    return call.submit(add ? v::_ADD_MOD_ITEM_TO_VEHICLE : v::_REMOVE_MOD_ITEM_FROM_VEHICLE);
}
} // namespace game

inline bool spawnVehicle(uint64_t model, Vector3 pos, float heading, Entity *out) {
    return game::spawnCar(model, pos, heading, out);
}
inline bool addVehiclePart(Entity car, uint32_t part) { return game::changePart(car, part, true); }
inline bool removeVehiclePart(Entity car, uint32_t part) { return game::changePart(car, part, false); }

// 1.0.2.1 installed-part table layout documented by VISE (live_vehicle_parts).
// Read the actual fitted list, independent of any filtered slot queries.
inline int getVehicleParts(Entity car, uint32_t *out, int capacity) {
    size_t size{};
    auto base = static_cast<unsigned char *>(getGameImage(&size));
    if (!base || size < 0x4e68158 || getGameVersion() != 1794606036u || !car.valid() ||
        !ENTITY::IS_ENTITY_A_VEHICLE(car) ||
        memcmp(base + 0x4e68150, "\x89\xc8\x25\0\0\x3e\0\x3d", 8) ||
        memcmp(base + 0xd35050, "\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff", 10))
        return -1;
    alignas(16) Entity handle = car;
    auto resolve = reinterpret_cast<unsigned char *(*)(const Entity *)>(base + 0xd35050);
    auto component = reinterpret_cast<unsigned char *(*)(uint32_t)>(base + 0x4e68150);
    auto vehicle = resolve(&handle);
    uint32_t id{}, count{};
    if (!vehicle || !memRead(vehicle + 0x9c, &id, sizeof id))
        return -1;
    auto mods = component(id);
    const unsigned char **table{}, *items[512]{};
    if (!mods || !memRead(mods + 0x304, &count, sizeof count) || count > 512 ||
        !memRead(mods + 0x308, &table, sizeof table) ||
        (count && !memRead(table, items, count * sizeof *items)))
        return -1;
    int n = 0;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t part{};
        if (items[i] && !memRead(items[i] + 0x20, &part, sizeof part))
            return -1;
        if (part) {
            if (n < capacity)
                out[n] = part;
            ++n;
        }
    }
    return n;
}
