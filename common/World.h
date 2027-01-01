#pragma once

#include "Bindings.h"
#include <cmath>

namespace game::world {
using namespace ENTITY;
using V = Vector3;

inline bool alive(Entity h) {
    return h.valid() && DOES_ENTITY_EXIST(h);
}
// These two model natives use 64-bit model keys despite the generated Hash type.
inline uint64_t model(Entity h) {
    return game::invoke<uint64_t>(0x6DEF2C9A2589560Cull, h);
}
inline bool same(Entity h, uint64_t m) {
    return alive(h) && model(h) == m;
}
inline void bounds(uint64_t m, V &lo, V &hi) {
    game::invoke<void>(0x2FAB58182347222Aull, m, &lo, &hi);
}
inline V point(Entity h, float y = 0, float x = 0, float z = 0) {
    return GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(h, {x, y, z});
}
inline V relative(Entity truck, Entity car) {
    return GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(truck, point(car));
}
inline Entity driven() {
    Ped p = PLAYER::PLAYER_PED_ID();
    if (!alive(p))
        return {};
    Entity h = PED::GET_VEHICLE_PED_IS_USING(p, false);
    return alive(h) && VEHICLE::GET_DRIVER_OF_VEHICLE(h) == p ? h : Entity{};
}
inline bool parked(Entity e) {
    return fabsf(GET_ENTITY_SPEED(e)) < 0.18f;
}
inline float ground(V p) {
    alignas(16) V normal{};
    float z = 0;
    p.z += 2;
    if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(p, (Any)&z, (Any)&normal) && fabsf(z - p.z + 2) < 3)
        return z;
    return NAN;
}
struct Hit {
    float z;
    bool truck;
    Entity entity;
};
inline Hit verticalHit(V at, Entity truck, Entity ignore = {}, bool skipPlayer = true, float above = 4.2f) {
    V a = at, b = a;
    a.z += above;
    b.z -= 2.5f;
    int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
        a, b, 511, ignore.valid() || !skipPlayer ? ignore : PLAYER::PLAYER_PED_ID(), 7);
    alignas(16) V xyz{}, normal{};
    alignas(16) Entity h{};
    alignas(16) int hit[4]{};
    if (ray &&
        SHAPETEST::GET_SHAPE_TEST_RESULT(ray, (Any)hit, (Any)&xyz, (Any)&normal, (Any)&h, false) == 2 &&
        hit[0] && xyz.z >= b.z && xyz.z <= a.z)
        return {xyz.z, h == truck, h};
    return {NAN, false, {}};
}
// True only for a completed probe that touches nothing between both points.
inline bool pathClear(V a, V b, Entity ignore = {}, Entity *touched = nullptr) {
    int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(
        a, b, 511, ignore.valid() ? ignore : PLAYER::PLAYER_PED_ID(), 7);
    alignas(16) V xyz{}, normal{};
    alignas(16) Entity h{};
    alignas(16) int hit[4]{};
    const bool done = ray && SHAPETEST::GET_SHAPE_TEST_RESULT(ray, (Any)hit, (Any)&xyz, (Any)&normal, (Any)&h,
                                                              false) == 2;
    if (touched && done && hit[0])
        *touched = h;
    return done && !hit[0];
}
} // namespace game::world
