// Stock car carriers and flatbeds, story mode, Xbox Series 1.0.2.1.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../common/Vehicle.h"
#include "../transport/BuckMe.h"
#include "../common/World.h"
#include "../common/GameText.h"
#include "CarrierAccess.h"
#include "DeckReload.h"
#include "MuleSettings.h"
#include "../transport/TransportMission.h"
#ifndef MULE_TEST
#include "SteelSpawn.h"
#include <vise/game_ui.hpp>
#endif
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <algorithm>
#include <atomic>
#include <list>
#include <vector>
#include <memory>

namespace mule {
using namespace ENTITY;
using namespace game::world;
using V = Vector3;
constexpr uint64_t Mule = 0x2E5F37F8732E594Full;
constexpr uint64_t Benson = 0xB1AABBE379E6C06Bull;
constexpr uint64_t MB210 = 0x449A8943A9DA8B26ull;
constexpr uint64_t Biff = 0xDDEF8843112B2F92ull, Rubble = 0xA8E5B3B75595F855ull;
constexpr uint64_t D7700 = 0x81641535832FBD74ull, Yankee = 0x3F0D910B190DB6FCull;
constexpr uint32_t MBWideTransport = 0xFFFFF3D8u;
constexpr uint32_t BensonTransport = 0xe5ad64b7, MBTransport = 0x09c65b81;
struct CarrierModel {
    uint64_t key;
    uint32_t bed;
    const char *name;
};
constexpr CarrierModel carriers[] = {
    {Benson, BensonTransport, "Benson '97"}, {MB210, MBTransport, "JoBuilt MB2-10"},
    {Biff, MBTransport, "Cartright Biff"}, {Rubble, MBTransport, "JoBuilt Rubble"},
    {D7700, BensonTransport, "Declasse D7700"}, {Yankee, BensonTransport, "Interstate Yankee"},
    {Mule, BensonTransport, "Maibatsu Mule"},
};
static uint32_t carrierPart(uint64_t key) {
    for (const auto &carrier : carriers)
        if (carrier.key == key)
            return carrier.bed;
    return 0;
}
static bool carrierModel(uint64_t key) { return carrierPart(key) != 0; }
static bool largeCarrier(uint64_t key) { return carrierPart(key) == MBTransport; }
static bool originalCarrier(uint64_t key) { return key == Benson || key == MB210; }
constexpr uint64_t Steel = 0xE402052CD5382EF2ull; // prop_am_steel_sheet_01a
constexpr float length = 6.698f;
enum Mode { Idle, Lower, Down, Raise, Extend, Checking, Ready, Retract };
enum Command { None, Toggle, ForcePlate, Inspect, Lever, Rearward, Forward, LipUp, LipDown };
struct Ramp {
    Mode mode;
    Entity truck, plate, approaching, blocked, originalCar;
    uint64_t key;
    V anchor, forward;
    V lastTop, lastLanding;
    float pivotZ, bank, footZ, edgeAdjust, edgeSlope, edgeSkew;
    V hingeAxis, lastAxis;
    float rear, road, bed, probe, pitch, progress, rest, travel, best;
    float since, scan, still, direction, latchLog;
    bool joint, fallback, retryReverse, muleCarrier;
    int lipCm = -65, heightCm = 0;
    float supportX{};
    Entity settlingExcavator{};
    struct Scoop {
        Entity car{};
        V lastTruck{};
        uint64_t model{};
        float entry{}, reversed{}, dwell{};
        bool sampled{}, supportOnly{};
        struct Wheels {
            float radius[4]{};
            bool measured{}, lifted{}, frontHeld{};
        } wheels{};
        float correction{}, logWait{};
    } scoop{};
};
static bool carrierRamp(const Ramp &r) {
    return r.key == Mule ? r.muleCarrier : carrierModel(r.key);
}
constexpr uint64_t Bulldozer = 0xdb4399e43a1c19deull;
constexpr uint64_t Excavator = 0xc5d7b9cd1ca9d5deull;
static bool trackedModel(uint64_t key) {
    return key == Bulldozer || key == Excavator || // B3000 excavator
           key == 0x833f7939ecb6a4e3ull; // Rhino
}
struct TrackMount {
    bool active{}, reverse{}, releasing{};
    V home{}, offset{};
    float pitch{};
    bool isolated{}, restoreDynamics{}, restoreCollision{}, collisionOff{};
    float repairDelay{}, treadCheck{};
    unsigned char *treadOwner{};
    bool measured{}, warned{};
};
struct Cargo {
    Entity truck, car;
    uint64_t model;
    float bed, wait, timeout;
    bool confirmed;
    uint64_t truckKey;
    V onSlope{};
    TrackMount mount{};
    Entity scoopDriver{};
    bool offerSeen{};
};
namespace npcRelease { static bool busy(Entity truck); }
struct VehicleState;
static VehicleState *findVehicle(Entity h);
static VehicleState &trackVehicle(Entity h);
static Entity cargoOwner(Entity car);
static const Cargo *cargoFor(Entity h);
static const Ramp *steelFor(Entity h);
static bool slideActive(Entity h);
namespace deckWidth { static bool wide(Entity h); static void removeSurfaces(); }
static bool transporter(Entity h);
static float carrierDeckShift(Entity h, uint64_t key);
static float carrierRear(Entity h, uint64_t key);
static bool staleSupport(Entity truck, Entity sheet);
static bool clearStaleSupport(Entity truck);
static float staticRoadAtTail(Entity truck, float rear);
static Entity workshopTruck{};
static bool hasDeckObject(Entity truck);
#ifndef MULE_TEST
namespace cargoTracker {
static void trackLoad(const Cargo &load);
}
#endif
// Mule's truckbed slot (1c9dd6fe), not vehicle extras. The public catalogue
// lists compatible IDs, not which body has usable flat collision.
constexpr uint32_t beds[] = {0x68a0f7a2, 0xe5ad64b7, 0x3ac0d668, 0x39ef9a40, 0x4c3e3edd,
                             0x553a8b5b, 0x61f0a4c7, 0x8e1c7d1e, 0x9c44196d, 0xad05baf0,
                             0xa79ac7f1, 0x61538069, 0x6fbd4060, 0xb85216d0};
constexpr uint32_t cargoParts[] = {0x43184d36, 0x5c50a2d6, 0x62f34e86, 0xaddd60a4, 0xf4f7732b,
                                   0xff58074d, 0x24900285, 0x819abd21, 0x8fd55996, 0xd4330172};
constexpr uint32_t bensonBeds[] = {0x7f7c1558, 0xcd7864fa, 0x68a0f7a2, 0x39ef9a40, 0x3ac0d668,
                                   0x09849bbd, 0x1b363f20, 0x251952e6, 0xb2d32587, 0xb85216d0,
                                   0xbfb96be7, 0xcd1586a3, 0xe5ad64b7, 0xeecc1b58, 0xfd01667a};
// The stock vehicle presets omit shared beds and cargo actually used on the road.
#include "SlotIds.inc"
template <unsigned N> static bool knownSlot(const uint32_t (&ids)[N], uint32_t id) {
    unsigned lo = 0, hi = N;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        if (ids[mid] < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < N && ids[lo] == id;
}
static Entity lastBenson{};
struct Parts {
    const uint32_t *ids;
    unsigned count;
    const uint32_t *begin() const { return ids; }
    const uint32_t *end() const { return ids + count; }
};
template <unsigned N> static Parts list(const uint32_t (&v)[N]) {
    return {v, N};
}
static Parts bedList(uint64_t key) {
    return key != Mule && carrierModel(key) ? list(bensonBeds) : list(beds);
}
static bool isBed(uint64_t key, uint32_t id) {
    if (id==MBWideTransport && largeCarrier(key)) return true;
    if (key != Mule && carrierModel(key) && knownSlot(truckbedIds, id))
        return true;
    for (auto part : bedList(key))
        if (id == part)
            return true;
    return false;
}
static bool isCargo(uint64_t key, uint32_t id) {
    if (key != Mule && carrierModel(key))
        return knownSlot(cargoIds, id);
    for (auto part : cargoParts)
        if (id == part)
            return true;
    return false;
}
static const char *name(uint64_t key) {
    for (const auto &carrier : carriers)
        if (carrier.key == key)
            return carrier.name;
    return "Unknown";
}
std::atomic<Command> command{None};
static bool carrier(Entity h) {
    if (!alive(h))
        return false;
    uint64_t key = model(h);
    if (key == Benson) {
        if (workshopTruck == h)
            return false;
        uint32_t parts[512];
        int count = getVehicleParts(h, parts, 512);
        if (count > 0 && count <= 512 && std::find(parts, parts + count, 0xb2d32587u) != parts + count)
            return false;
    }
    return originalCarrier(key) || (carrierModel(key) && transporter(h));
}
static Hit trace(const Ramp &r, float y) {
    return verticalHit(point(r.truck, y), r.truck);
}
static float rearOffset(uint64_t key) {
    alignas(16) V lo{}, hi{};
    bounds(key, lo, hi);
    return (lo.y < -2 && lo.y > -7) ? lo.y : (carrierModel(key) && key != Mule ? -4.1f : -3.10f);
}
// The ground native can report the truck's own deck from inside the cab.
static float roadAtTail(Entity h, bool carrierBed, float rear) {
    float z = ground(point(h, rear));
    if (!carrierBed)
        return z;
    float behind = ground(point(h, rear - 3.15f));
    if (isfinite(behind) && (!isfinite(z) || (z - behind > .5f && z - behind < 1.9f))) {
        logLine("Benson: using road behind the bed for ground height.");
        return behind;
    }
    return z;
}
// The SDK still labels the axis reader GET_VEHICLE_ACCELERATION. Its meaning
// is provisional. Require a measured lowering of the deck before continuing.
static float axis(const Ramp &r, int index = 0) {
    return game::invoke<float>(0xD4D958DC886674C1ull, r.truck, index);
}
static void target(const Ramp &r, float travel) {
    game::invoke<void>(vise::natives::VEHICLE::_SET_VEHICLE_ARTICULATED_JOINT_ANGLE, r.truck, 0, r.rest + r.direction * travel);
}
static void control(Ramp &r, bool on) {
    if (on)
        game::invoke<void>(vise::natives::VEHICLE::_SET_VEHICLE_ARTICULATED_JOINT_CONTROL_ENABLED, r.truck, true);
    game::invoke<void>(vise::natives::VEHICLE::_SET_VEHICLE_ARTICULATED_JOINT_USE_TARGET, r.truck, 0, on);
    if (!on)
        game::invoke<void>(vise::natives::VEHICLE::_SET_VEHICLE_ARTICULATED_JOINT_CONTROL_ENABLED, r.truck, false);
    r.joint = on;
}
static void closeRamp(Ramp &r) {
    if (r.joint && same(r.truck, r.key)) {
        target(r, 0);
        control(r, false);
    }
    if (same(r.plate, Steel)) {
        SET_ENTITY_COLLISION(r.plate, false, false, false);
        SET_ENTITY_VISIBLE(r.plate, false);
        alignas(16) Entity owned = r.plate;
        OBJECT::DELETE_OBJECT((Any)&owned);
        if (alive(r.plate))
            logLine("Ramp: plate deletion still pending.");
    }
    const int lip = r.lipCm, height = r.heightCm;
    r = {};
    r.lipCm = lip;
    r.heightCm = height;
}
static void abortRamp(Ramp &r, const char *why) {
    closeRamp(r);
    logLine(why);
}
static bool jointMoved(const Ramp &r) {
    V p = point(r.truck, r.rear);
    return fabsf(GET_ENTITY_SPEED(r.truck)) > 0.55f || hypotf(p.x - r.anchor.x, p.y - r.anchor.y) > 0.30f ||
           fabsf(p.z - r.anchor.z) > 0.40f;
}
static float smooth(float a) {
    a = fminf(1, fmaxf(0, a));
    return a * a * (3 - 2 * a);
}
// Signed position along the truck. Negative goes past the rear toward the road.
static float lipOffset(const Ramp &r) {
    return carrierRamp(r) ? r.edgeAdjust + .01f * r.lipCm : .085f;
}
// Sample the bed near the hinge in truck space. Avoid the centre cutout,
// the raised side rails, the cargo and the height of the cab roof.
struct EdgePoint {
    float y, z;
    bool found;
};
static EdgePoint findEdge(const Ramp &r, float x, Entity ignore) {
    // Trace outward in each wheel lane. Once the flat collision ends, refine
    // the edge to < 1 cm, rejecting the bumper and rear lights below it.
    auto surface = [&](float y, float &z) {
        V at = point(r.truck, r.rear + y, x, r.pivotZ);
        Hit hit = verticalHit(at, r.truck, ignore);
        z = r.pivotZ + hit.z - at.z;
        return hit.truck && fabsf(z - r.pivotZ) < .11f;
    };
    float in = .26f, z = r.pivotZ;
    if (!surface(in, z))
        return {};
    float out = in;
    for (int i = 0; i < 14; i++) {
        out -= .225f;
        float h = 0;
        if (surface(out, h)) {
            in = out;
            z = h;
            continue;
        }
        for (int j = 0; j < 5; ++j) {
            float mid = .5f * (in + out);
            if (surface(mid, h)) {
                in = mid;
                z = h;
            } else
                out = mid;
        }
        return {in, z, true};
    }
    return {};
}
static void findPivot(Ramp &r, const Cargo &load) {
    r.pivotZ = r.bed;
    if (!carrierRamp(r))
        return;
    Entity ignore = load.car.valid() ? load.car : r.originalCar;
    for (float inset : {.12f, .38f, .80f, 1.1f}) {
        float y = r.rear + lipOffset(r) + inset;
        float sum = 0;
        int n = 0;
        for (float x : {-.74f, .74f}) {
            V sample = point(r.truck, y, x);
            Hit hit = verticalHit(sample, r.truck, ignore);
            float local = hit.z - sample.z;
            if (hit.truck && fabsf(local - r.bed) < .22f) {
                sum += local;
                ++n;
            }
        }
        if (n == 2) {
            r.pivotZ = sum * .5f;
            break;
        }
    }
    constexpr float lane = .89f;
    EdgePoint left = findEdge(r, -lane, ignore), right = findEdge(r, lane, ignore);
    bool pair =
        left.found && right.found && fabsf(left.y - right.y) < .15f && fabsf(left.z - right.z) < .1f;
    if (pair) {
        // The two inboard hits define one straight axis. Keep only a 1 cm
        // running overlap and use the same local coordinates while loaded.
        r.edgeAdjust = .65f + (left.y + right.y) * .5f + .01f;
        r.pivotZ = (left.z + right.z) * .5f;
        r.edgeSlope = (right.z - left.z) / (2 * lane);
        r.edgeSkew = (right.y - left.y) / (2 * lane);
    }
    char msg[172];
    snprintf(msg, sizeof msg,
             "Benson hinge %s: left %.3f / %.3f right %.3f / %.3f offset %.3f local Z %.3f",
             pair ? "measured" : "fallback", left.y, left.z, right.y, right.z, lipOffset(r), r.pivotZ);
    logLine(msg);
}
static V hingePoint(const Ramp &r, float x) {
    float span = sqrtf(1 + r.edgeSkew * r.edgeSkew + r.edgeSlope * r.edgeSlope);
    x /= span;
    return point(r.truck, r.rear + lipOffset(r) + x * r.edgeSkew, x,
                 r.pivotZ + .012f + .01f * r.heightCm + x * r.edgeSlope);
}
static V lip(const Ramp &r) {
    if (carrierRamp(r))
        return hingePoint(r, 0);
    return {r.anchor.x + lipOffset(r) * r.forward.x, r.anchor.y + lipOffset(r) * r.forward.y,
            r.anchor.z + r.bed + .035f};
}
static void hingeAngles(Ramp &r, V top) {
    if (carrierRamp(r)) {
        V left = hingePoint(r, -1.3695f), right = hingePoint(r, 1.3695f);
        r.hingeAxis = {(right.x - left.x) / 2.739f, (right.y - left.y) / 2.739f,
                       (right.z - left.z) / 2.739f};
    }
    r.pitch = asinf(fmaxf(-.48f, fminf(.48f, (top.z - r.footZ) / length)));
}
static void pose(Ramp &r, const Cargo &load) {
    V p = lip(r);
    hingeAngles(r, p);
    float a = r.pitch * smooth(carrierRamp(r) ? r.progress : (r.progress - .55f) / .45f);
    float slide = carrierRamp(r) || r.originalCar.valid() || load.car.valid()
                      ? 0.f
                      : 2.75f * (1 - smooth(r.progress / .55f));
    if (carrierRamp(r)) {
        // ZXY Euler solution: the plate's X axis always equals the line
        // between the two truck corners, even mid-swing on a banked road.
        V axis = r.hingeAxis;
        r.bank = -asinf(fmaxf(-.28f, fminf(.28f, axis.z / cosf(a))));
        float heading = atan2f(axis.y, axis.x) - atan2f(sinf(a) * sinf(r.bank), cosf(r.bank));
        r.forward = {-sinf(heading), cosf(heading), 0};
    }
    float dx = .0625f * cosf(r.bank) - .045f * sinf(r.bank);
    float dz = -.0625f * sinf(r.bank) - .045f * cosf(r.bank);
    float dy = slide - 3.353f * cosf(a) - dz * sinf(a);
    V f = r.forward;
    r.lastTop = p;
    r.lastAxis = carrierRamp(r) ? r.hingeAxis : f;
    p.x += f.x * dy + f.y * dx;
    p.y += f.y * dy - f.x * dx;
    p.z += dz * cosf(a) - 3.353f * sinf(a);
    SET_ENTITY_ROTATION(r.plate, {a, r.bank, atan2f(-f.x, f.y)}, 2, false);
    SET_ENTITY_COORDS_NO_OFFSET(r.plate, p, false, false, false, 0);
}
static void solvePitch(Ramp &r, bool tracking = false) {
    const V top = lip(r);
    // The end moves inward as the slope increases. Re-sample the projected
    // endpoint, retaining the last usable ground height on a ray miss.
    float g = (tracking || r.mode == Ready) && isfinite(r.footZ) ? r.footZ - .012f : r.road;
    if (tracking)
        g += top.z - r.lastLanding.z;
    float reach = 6.58f;
    for (int i = 0; i < 4; i++) {
        V p = top;
        // Probe just beyond the moving plate so its collision cannot lift the foot.
        float probe = reach + (tracking ? .10f : 0.f);
        p.x -= probe * r.forward.x;
        p.y -= probe * r.forward.y;
        float surface = ground(p);
        if (!isfinite(surface)) {
            // A lower landing can be beyond the ground native's vertical range.
            p.z = tracking ? g : r.road;
            surface = ground(p);
        }
        if (!isfinite(surface)) {
            if (!tracking)
                logLine("Ramp: using last ground estimate for the ramp foot.");
            break;
        }
        g = surface;
        float drop = fmaxf(-.48f, fminf(.48f, (top.z - g - .012f) / length));
        float next = length * sqrtf(1 - drop * drop);
        if (fabsf(reach - next) < .005f)
            break;
        reach = next;
    }
    r.footZ = g + .012f;
    r.lastLanding = {top.x - length * r.forward.x, top.y - length * r.forward.y, top.z};
    r.pitch = asinf(fmaxf(-.48f, fminf(.48f, (top.z - r.footZ) / length)));
    if (carrierRamp(r)) {
        hingeAngles(r, lip(r));
        if (tracking)
            return;
        char message[140];
        snprintf(message, sizeof message,
                 "Benson ramp: lip offset %d cm (+cab, -rear), rise %.3f m, pitch %.2f deg",
                 (int)roundf(100 * lipOffset(r)), lip(r).z - r.anchor.z - r.bed, r.pitch * 57.29578f);
        logLine(message);
    }
}
// Keep the same object throughout a manoeuvre. The hinge is truck-local,
// while the ground under the free end changes as the truck drives or turns.
static bool followTruck(Ramp &r, const Cargo &load) {
    r.anchor = point(r.truck, r.rear);
    V front = point(r.truck, r.rear + 1.f);
    float dx = front.x - r.anchor.x, dy = front.y - r.anchor.y;
    float n = hypotf(dx, dy);
    if (!isfinite(n) || n < .001f || !isfinite(r.anchor.z))
        return false;
    r.forward = {dx / n, dy / n, 0};
    V top = lip(r);
    hingeAngles(r, top);
    V axis = carrierRamp(r) ? r.hingeAxis : r.forward;
    if (carrierRamp(r)) {
        float width = hypotf(axis.x, axis.y);
        if (width > .001f)
            r.forward = {-axis.y / width, axis.x / width, 0};
    }
    float x = top.x - length * r.forward.x, y = top.y - length * r.forward.y;
    bool resample =
        hypotf(x - r.lastLanding.x, y - r.lastLanding.y) > .06f || fabsf(top.z - r.lastLanding.z) > .20f;
    if (resample)
        solvePitch(r, true);
    if (r.mode != Ready && r.mode != Checking)
        return true; // The animation applies the pose below.
    if (resample || fabsf(top.z - r.lastTop.z) > .004f ||
        hypotf(top.x - r.lastTop.x, top.y - r.lastTop.y) > .006f || fabsf(r.lastAxis.z - axis.z) > .002f ||
        hypotf(r.lastAxis.x - axis.x, r.lastAxis.y - axis.y) > .002f)
        pose(r, load);
    return true;
}
static bool atSteelControl(Entity h);
static void adjustRamp(Ramp &r, const Cargo &load, Command cmd) {
    if (!carrierRamp(r) || r.mode != Ready || !same(r.plate, Steel) || !parked(r.truck))
        return;
    if (driven() != r.truck && !atSteelControl(r.truck))
        return logLine("Benson: adjust from cab or beside the side controls.");
    int prev = r.lipCm, prevHeight = r.heightCm;
    if (cmd == LipUp || cmd == LipDown)
        r.heightCm += cmd == LipUp ? 2 : -2;
    else
        r.lipCm += cmd == Rearward ? -10 : 10;
    if (r.lipCm < -95 || r.lipCm > 45 || r.heightCm < -30 || r.heightCm > 30) {
        r.lipCm = prev;
        r.heightCm = prevHeight;
        return logLine("Benson: ramp travel limit.");
    }
    solvePitch(r);
    SET_ENTITY_COLLISION(r.plate, false, true, false);
    pose(r, load);
    r.mode = Checking;
    char message[104];
    snprintf(message, sizeof message, "Benson: %d cm toward %s. Height trim %+d cm.", abs(r.lipCm),
             r.lipCm < 0 ? "rear" : "cab", r.heightCm);
    logLine(message);
}
static void extend(Ramp &r, const Cargo &load) {
    if (!settings::externalSteel)
        return abortRamp(r, "External steel: deployment disabled.");
    findPivot(r, load);
    solvePitch(r);
    V p = lip(r);
    p.x -= 3.33f * r.forward.x;
    p.y -= 3.33f * r.forward.y;
    p.z += 1.5f;
    // Only the returned object belongs to this plugin. Never claim a nearby prop.
    if (!spawnObject(Steel, p, &r.plate) || !same(r.plate, Steel))
        return abortRamp(r, "Ramp: steel plate spawn failed.");
    if (!settings::externalSteel)
        return abortRamp(r, "External steel: disabled during spawn.");
    if (!same(r.truck, r.key))
        return abortRamp(r, "Ramp: truck lost during spawn.");
    SET_ENTITY_VISIBLE(r.plate, true);
    SET_ENTITY_COLLISION(r.plate, false, true, false);
    FREEZE_ENTITY_POSITION(r.plate, true);
    r.mode = Extend;
    r.progress = 0;
    pose(r, load);
    logLine("Ramp: extending steel ramp. Keep clear.");
}
static void plateFrame(Ramp &r, const Cargo &load, float dt) {
    if (!same(r.plate, Steel))
        return abortRamp(r, "Ramp: ramp lost.");
    if (!followTruck(r, load) || r.mode == Ready)
        return;
    if (r.mode == Checking) {
        V p = lip(r), hi = point(r.plate, 3.353f, -0.0625f, 0.045f),
          lo = point(r.plate, -3.345f, -0.0625f, 0.045f);
        if (!(hypotf(hi.x - p.x, hi.y - p.y) < 0.15f && fabsf(hi.z - p.z) < 0.10f &&
              fabsf(lo.z - p.z + length * sinf(r.pitch)) < 0.12f))
            return abortRamp(r, "Ramp: ramp alignment failed.");
        if (carrierRamp(r)) {
            float error = 0;
            for (float x : {-1.3695f, 1.3695f}) {
                V want = hingePoint(r, x), actual = point(r.plate, 3.353f, x - .0625f, .045f);
                error =
                    fmaxf(error, hypotf(hypotf(actual.x - want.x, actual.y - want.y), actual.z - want.z));
            }
            char msg[110];
            snprintf(msg, sizeof msg, "Benson hinge: max corner error %.3f m", error);
            logLine(msg);
            if (error > .095f)
                return abortRamp(r, "Ramp: hinge misaligned.");
        }
        SET_ENTITY_NO_COLLISION_ENTITY(r.plate, r.truck, false);
        SET_ENTITY_COLLISION(r.plate, true, true, false);
        FREEZE_ENTITY_POSITION(r.plate, true);
        if (GET_ENTITY_COLLISION_DISABLED(r.plate))
            return abortRamp(r, "Ramp: ramp collision disabled.");
        r.mode = Ready;
        return logLine("Ramp: ramp deployed. U to stow.");
    }
    r.progress = fminf(1, fmaxf(0, r.progress + (r.mode == Extend ? dt : -dt) / 2.8f));
    pose(r, load);
    if (r.progress == 1 && r.mode == Extend)
        r.mode = Checking;
    if (r.progress == 0 && r.mode == Retract)
        abortRamp(r, "Ramp: ramp stowed.");
}
static void raiseBed(Ramp &r, bool fallback, bool reverse = false) {
    r.mode = Raise;
    r.since = 0;
    r.fallback = fallback;
    r.retryReverse = reverse;
}
static void jointFrame(Ramp &r, const Cargo &load, float dt) {
    if (r.mode == Down)
        return;
    r.since += dt;
    if (r.mode == Raise) {
        r.travel = fmaxf(0, r.travel - 0.18f * dt);
        target(r, r.travel);
        if (r.travel > 0) {
            r.since = 0;
            return;
        }
        if (r.since < 0.55f)
            return;
        Hit sample = trace(r, r.probe);
        if ((sample.truck && fabsf(sample.z - r.anchor.z - r.bed) < 0.13f) ||
            (load.confirmed && fabsf(axis(r) - r.rest) < 0.03f)) {
            if (r.retryReverse) {
                r.direction = -1;
                r.mode = Lower;
                r.best = sample.z;
                r.since = 0;
            } else if (r.fallback) {
                control(r, false);
                extend(r, load);
            } else
                abortRamp(r, "Ramp: bed stowed.");
        } else if (r.since > 2)
            abortRamp(r, "Ramp: check bed before driving.");
        return;
    }
    r.scan += dt;
    if (r.scan >= 0.1f) {
        r.scan = 0;
        Hit h = trace(r, r.probe);
        float start = r.anchor.z + r.bed;
        if (!h.truck || h.z < r.road - 0.04f)
            return raiseBed(r, true);
        if (h.z > start + 0.05f)
            return raiseBed(r, true, r.direction > 0);
        if (h.z - r.road <= 0.14f) {
            float t = (axis(r) - r.rest) * r.direction;
            if (!(t > 0.02f && t < 0.47f))
                return raiseBed(r, true);
            r.travel = t;
            target(r, t);
            r.mode = Down;
            return logLine("Ramp: bed lowered. U to raise.");
        }
        if (h.z < r.best - 0.012f) {
            r.best = h.z;
            r.since = 0;
        }
        if (r.since > 0.85f)
            return raiseBed(r, true, r.direction > 0 && start - r.best < 0.045f);
    }
    float limit = r.anchor.z + r.bed - r.best > 0.045f ? 0.44f : 0.055f;
    r.travel = fminf(limit, r.travel + dt * 0.105f);
    target(r, r.travel);
}
static float deckControlY(Entity h = {}, uint64_t key = Benson) {
    if (originalCarrier(key))
        return key == MB210 ? -5.20f : rearOffset(key) - .18f;
    return (largeCarrier(key) ? -5.20f : -4.38f) + carrierDeckShift(h, key);
}
constexpr float steelControlY = -1.95f;
static float sideControlY(uint64_t key) { return largeCarrier(key) ? -2.78f : steelControlY; }
static float sideControlY(Entity h, uint64_t key) { return sideControlY(key) + carrierDeckShift(h, key); }
static float leverX(uint64_t key) { return largeCarrier(key) ? 1.52f : 1.28f; }
static bool steelAvailable(Entity truck) {
    const auto *r = steelFor(truck);
    return settings::externalSteel || (r && r->mode != Idle);
}
static bool atSteelControl(Entity h) {
    if (!steelAvailable(h))
        return false;
    Ped ped = PLAYER::PLAYER_PED_ID();
    if (!alive(ped) || alive(PED::GET_VEHICLE_PED_IS_USING(ped, false)) || !carrier(h) ||
        alive(VEHICLE::GET_DRIVER_OF_VEHICLE(h)))
        return false;
    V p = relative(h, ped);
    return fabsf(p.x) > 1.16f && fabsf(p.x) < 2.85f && fabsf(p.y - sideControlY(h, model(h))) < .85f &&
           fabsf(p.z) < 1.3f;
}
enum class Station { Outside, SteelLever, Hood, Deck, Forklift };
constexpr V hoodLock{-1.024f, 1.822f, .523f};
static V hoodPoint(uint64_t key) {
    if (key == MB210)
        return {-1.122f, 3.684f, .236f};
    if (key == Benson)
        return {hoodLock.x, hoodLock.y + .48f, hoodLock.z};
    // Chassis bounds keep the prompt at the front corner when the hood opens.
    alignas(16) V lo{}, hi{};
    bounds(key, lo, hi);
    return {lo.x, hi.y - .17f, .35f};
}
static Station station(Entity h) {
    if (!carrier(h) || !parked(h))
        return Station::Outside;
    Ped ped = PLAYER::PLAYER_PED_ID();
    if (!alive(ped) || alive(PED::GET_VEHICLE_PED_IS_USING(ped, false)) ||
        alive(VEHICLE::GET_DRIVER_OF_VEHICLE(h)))
        return Station::Outside;
    V p = relative(h, ped);
    if (fabsf(p.z) >= 1.3f)
        return Station::Outside;
    uint64_t key = model(h);
    if (p.x < 0 && p.y > 0 && fabsf(p.z) < 1.05f) {
        const V hood = hoodPoint(key);
        if (hood.y > .6f && p.x < hood.x + .18f && p.x > hood.x - 1.10f && fabsf(p.y - hood.y) < .62f)
            return Station::Hood;
    }
    const float shift = carrierDeckShift(h, key);
    if (steelAvailable(h) && fabsf(p.x) > 1.16f && fabsf(p.x) < 2.85f && fabsf(p.y - sideControlY(key) - shift) < .85f)
        return Station::SteelLever;
    const float deckY = originalCarrier(key) ? deckControlY(h, key)
                      : (largeCarrier(key) ? -5.20f : -4.38f) + shift;
    if (fabsf(p.x) > 1.13f && fabsf(p.x) < 3.f && fabsf(p.y - deckY) < 1.20f)
        return Station::Deck;
    return Station::Outside;
}
// Find the carrier directly from either side after a reload. A loaded
// vehicle can be the nearest vehicle and can hide the bed from above.
static Entity findCarrier(Ped ped) {
    static unsigned phase = 0;
    V center = point(ped);
    float phaseAngle = (phase++ % 3) * .52359878f;
    for (int i = 0; i < 4; ++i) {
        float angle = phaseAngle + i * 1.57079633f;
        V loc = {center.x + 2.1f * cosf(angle), center.y + 2.1f * sinf(angle), center.z};
        Hit top = verticalHit(loc, {});
        Entity h = top.entity;
        if (!alive(h) || !IS_ENTITY_A_VEHICLE(h))
            continue;
        if (!carrier(h))
            h = verticalHit(loc, {}, h).entity;
        if (station(h) != Station::Outside)
            return h;
    }
    return {};
}
static bool onCarrier(Entity h, Entity car) {
    if (!carrier(h) || h == car || !alive(car) || !IS_ENTITY_A_VEHICLE(car))
        return false;
    V p = relative(h, car);
    float y = p.y - carrierRear(h, model(h));
    return fabsf(p.x) < 1.2f && y > .4f && y < 4.9f && p.z > 0.10f && p.z < 2.8f;
}
// Native cargo belongs to the game. Probe through the car and along both
// edges of the deck, never detach the car or move the bed under it.
static bool nativeLink(Entity truck, Entity car) {
    if (!alive(car) || !alive(truck))
        return false;
    alignas(16) Entity parent{};
    bool hasParent = game::invoke<BOOL>(0x4A445400B6B64704ull, car, (Any)&parent);
    return (hasParent && parent == truck) || game::invoke<BOOL>(0x1248DF544D54C642ull, truck, car);
}
static bool loadedDeck(Ramp &r, Entity car) {
    logLine(nativeLink(r.truck, car) ? "Benson: factory attachment present"
                                     : "Benson: no factory attachment reported");
    float best = NAN;
    int votes = 0;
    float zs[9]{};
    int i = 0;
    for (float x : {0.f, -1.04f, 1.04f}) {
        for (float y : {.45f, 1.05f, 1.85f}) {
            Hit d = verticalHit(point(r.truck, r.rear + y, x), r.truck, car);
            float height = d.z - r.road;
            zs[i++] = (d.truck && height > .50f && height < 1.85f) ? height : NAN;
        }
    }
    for (float value : zs) {
        float sum = 0;
        int n = 0;
        unsigned rows = 0;
        for (int j = 0; j < 9; ++j)
            if (fabsf(zs[j] - value) < .13f) {
                sum += zs[j];
                rows |= 1u << (j % 3);
                ++n;
            }
        if (n >= 2 && n > votes && (rows & (rows - 1)) != 0 && (rows & 3)) {
            best = sum / n;
            votes = n;
        }
    }
    char msg[220];
    snprintf(msg, sizeof msg,
             "Benson under car: center %.2f %.2f %.2f left %.2f %.2f %.2f right %.2f %.2f %.2f deck %.2f, "
             "linked=%d",
             zs[0], zs[1], zs[2], zs[3], zs[4], zs[5], zs[6], zs[7], zs[8], best,
             (int)IS_ENTITY_ATTACHED_TO_ENTITY(car, r.truck));
    logLine(msg);
    if (!isfinite(best))
        return false;
    r.bed = r.road + best - r.anchor.z;
    r.originalCar = car;
    r.blocked = car;
    return true;
}
static Entity steelTarget(Entity &aboard, bool &onFoot) {
    Entity h = driven();
    onFoot = !h.valid();
    if (onFoot) {
        if (!atSteelControl(lastBenson))
            return {};
        h = lastBenson;
    }
    uint64_t key = model(h);
    if (key != Mule && !carrier(h)) {
        Entity truck = cargoOwner(h);
        if (!truck.valid())
            truck = GET_ENTITY_ATTACHED_TO(h);
        if (!onCarrier(truck, h))
            truck = lastBenson;
        if (!onCarrier(truck, h))
            truck = verticalHit(point(h), {}, h).entity;
        if (onCarrier(truck, h) && !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(truck)) && parked(h)) {
            aboard = h;
            h = truck;
        }
    }
    return h;
}
static void begin(Ramp &r, const Cargo &load, Command cmd, Entity h, Entity aboard, bool onFoot) {
    if (cmd != Inspect && !settings::externalSteel)
        return;
    uint64_t key = model(h);
    if (key != Mule && !carrier(h)) {
        char msg[128];
        snprintf(msg, sizeof msg, "Ramp: expected a supported carrier or Mule. Current model %016llx.",
                 (unsigned long long)key);
        return logLine(msg);
    }
    if (!parked(h))
        return logLine("Ramp: stop first.");
    r.muleCarrier = key == Mule && transporter(h);
    const bool carrierBed = key == Mule ? r.muleCarrier : carrierModel(key);
    if (cmd != Inspect && deckWidth::wide(h))
        deckWidth::removeSurfaces();
    if (carrierBed && cmd != Inspect && !clearStaleSupport(h))
        return;
    if (carrierBed)
        lastBenson = h;
    r.truck = h;
    r.key = key;
    r.rear = carrierBed ? carrierRear(h, key) : rearOffset(key);
    r.anchor = point(h, r.rear);
    V p = point(h, r.rear + 1);
    float dx = p.x - r.anchor.x, dy = p.y - r.anchor.y, n = hypotf(dx, dy);
    r.road = roadAtTail(h, carrierBed, r.rear);
    if (!isfinite(n) || n < .001f || !isfinite(r.anchor.z))
        return abortRamp(r, "Ramp: vehicle transform unavailable.");
    if (!isfinite(r.road)) {
        r.road = r.anchor.z - .8f;
        logLine("Ramp: no ground reading, using chassis height.");
    }
    r.forward = {dx / n, dy / n, 0};
    if (load.car.valid()) {
        if (cmd == Inspect)
            return abortRamp(r, "Ramp: U to deploy. Use the in-game release in the loaded car.");
        r.bed = load.bed;
        return extend(r, load);
    }
    r.probe = r.rear + 0.32f;
    Hit tail = trace(r, r.probe), inner = trace(r, r.rear + 1.55f), mid = trace(r, r.rear + 2.45f);
    auto tall = [&r](Hit a) { return a.z - r.road > 1.85f; };
    if (!tall(tail) && (!tail.truck || fabsf(tail.z - inner.z) > 0.22f)) {
        r.probe = r.rear + 0.70f;
        tail = trace(r, r.probe);
    }
    if (carrierBed && tail.truck && inner.truck && tail.z - r.road <= .48f) {
        float road = staticRoadAtTail(h, r.rear);
        if (isfinite(road) && tail.z - road > .48f && tail.z - road < 1.85f) {
            r.road = road;
            logLine("Ramp: measured road below the carrier using static geometry.");
        }
    }
    r.rest = axis(r);
    char line[192];
    snprintf(line, sizeof line, "%s %s rear %.2f | deck above road %.2f / %.2f / %.2f | axis %.4g",
             name(key),
             onFoot           ? "rear control"
             : aboard.valid() ? "onboard car"
                              : "cab",
             r.rear, tail.z - r.road, inner.z - r.road, mid.z - r.road, r.rest);
    bool blocked = tall(tail) || tall(inner) || tall(mid);
    uint32_t bed = 0;
    if (cmd == Inspect || carrierBed) {
        uint32_t parts[512]{}, cargo = 0;
        int count = getVehicleParts(h, parts, 512);
        if (count > 0 && count <= 512) {
            for (int j = 0; j < count; ++j) {
                if (isBed(key, parts[j]))
                    bed = parts[j];
                if (isCargo(key, parts[j]))
                    cargo = parts[j];
            }
        }
        char details[150];
        snprintf(details, sizeof details, "%s bed=%08x cargo=%08x axes 0/1/2 = %.4g / %.4g / %.4g",
                 name(key), bed, cargo, r.rest, axis(r, 1), axis(r, 2));
        logLine(details);
        if (carrierBed) {
            bool tow = game::invoke<BOOL>(0xD972C27B2C02FCC7ull, h);
            logLine(!tow ? "Benson: tow truck flag=0"
                    : alive(VEHICLE::GET_ENTITY_ATTACHED_TO_TOW_TRUCK(h))
                        ? "Benson: tow truck flag=1, towed entity present"
                        : "Benson: tow truck flag=1, no towed entity");
        }
    }
    logLine(line);
    if (carrierBed) {
        for (auto hit : {inner, mid, tail}) {
            if (!aboard.valid() && hit.entity != h && onCarrier(h, hit.entity))
                aboard = hit.entity;
        }
        if (aboard.valid()) {
            if (!loadedDeck(r, aboard))
                return abortRamp(r, "Benson: car detected, could not measure the deck.");
            if (cmd == Inspect)
                return abortRamp(r, "Benson: loaded deck detected. U to deploy for unloading.");
            return extend(r, load);
        }
    }
    if (cmd == Inspect)
        return abortRamp(r, line);
    if (blocked && carrierBed)
        return abortRamp(r, "Benson: occupied. Press U in the car on the bed.");
    if (blocked)
        return abortRamp(r, "Ramp: box or cargo detected.");
    bool flat = tail.truck && inner.truck && fabsf(tail.z - inner.z) < 0.23f && tail.z - r.road > 0.48f;
    if (!flat && cmd != ForcePlate)
        return abortRamp(r, "Ramp: unconfirmed deck. Shift+U only on empty flatbed.");
    if (tail.truck && inner.truck && !flat)
        return abortRamp(r, "Ramp: uneven or blocked deck.");
    r.bed = (flat ? tail.z : r.road + (carrierBed ? 1.25f : 1.05f)) - r.anchor.z;
    if (largeCarrier(key) || cmd == ForcePlate || !(fabsf(r.rest) < 3.2f))
        return extend(r, load);
    r.mode = Lower;
    r.direction = 1;
    r.best = tail.z;
    control(r, true);
    target(r, 0);
    logLine("Ramp: checking original bed movement.");
}
// The load outlives the ramp. Native confirmation is shared by drive-on
// loading and the driver backing the fully lowered slide under another car.
static bool connected(const Cargo &load) {
    return same(load.truck, load.truckKey) && same(load.car, load.model) &&
           (load.mount.active ? IS_ENTITY_ATTACHED_TO_ENTITY(load.car, load.truck)
                              : nativeLink(load.truck, load.car));
}
static void monitorTracks(float dt, Ramp &ramp, Cargo &load);
static void restoreTrackPhysics(Cargo &load);
static void lockTracks(Ramp &ramp, Cargo &load, Entity car, float height, bool reverse, bool sliding);
static bool armCarrierSlot(Entity truck, Entity car);
static void clearCarrierSlot(Entity truck);
static void attachAtCarrier(Entity truck, Entity car, bool captureSlot, bool fitsCarrier);
static bool carrierSizeFits(uint64_t truckKey, float width, float length) {
    if (largeCarrier(truckKey))
        return width > 1.f && length > 2.f && length <= 7.8f;
    if (carrierPart(truckKey) == BensonTransport)
        return width > 1.f && width <= 2.95f && length > 2.f && length <= 6.5f;
    return false;
}
static void requestLoad(Cargo &load, Entity truck, Entity car, uint64_t key, float bed, uint64_t truckKey,
                        V onSlope, bool captureSlot, bool fitsCarrier) {
    // The trailer component owns positioning, restraint and the in-car release.
    load = {truck, car, key, bed, .20f, 1.8f, false, truckKey, onSlope};
    attachAtCarrier(truck, car, captureSlot, fitsCarrier);
}
static void monitor(float dt, Ramp &ramp, Cargo &load, bool sliding = false) {
    if (!load.car.valid())
        return;
    if (load.mount.active)
        return monitorTracks(dt, ramp, load);
    load.timeout -= dt;
    load.wait -= dt;
    if (load.wait > 0)
        return;
    load.wait = .15f;
    if (!connected(load)) {
        if (!load.confirmed && load.timeout > 0)
            return;
        bool released = load.confirmed;
        ramp.approaching = {};
        ramp.blocked = load.car;
        ramp.still = 0;
        clearCarrierSlot(load.truck);
        load = {};
        return logLine(released ? "Ramp: game released the car."
                             : "Ramp: native load not confirmed. Check before driving.");
    }
    if (load.mount.releasing && load.timeout <= 0) {
        load.mount.releasing = false;
        logLine("Benson dock: native release not confirmed. Retry when stopped.");
    }
    if (!load.confirmed) {
        load.confirmed = true;
#ifndef MULE_TEST
        cargoTracker::trackLoad(load);
#endif
        if (!sliding)
            clearCarrierSlot(load.truck);
        if (ramp.mode == Down)
            raiseBed(ramp, false);
        logLine("Ramp: car secured by game. Use the original release in the car.");
    }
}
static void supportScoop(Ramp &ramp, Entity slope, float dt);
static bool scoopAxles(const Ramp &ramp, Entity sheet);
// Track the exact vehicle entering at the lip, regardless of occupants.
// A side swipe or a car already above the deck is not a rear approach.
static Entity reverseScoop(Ramp &ramp, Entity slope, float elapsed) {
    auto &s = ramp.scoop;
    const auto truck = ramp.truck;
    V now = point(truck), front = point(truck, 1);
    float back = (s.lastTruck.x - now.x) * (front.x - now.x) +
                 (s.lastTruck.y - now.y) * (front.y - now.y);
    auto reset = [&]() {
        s = {};
        s.lastTruck = now;
        s.sampled = true;
        return Entity{};
    };
    if (!s.sampled || !(fabsf(back) <= elapsed * 12.f))
        return reset();
    s.lastTruck = now;
    auto probe = [&](float along, float x) {
        auto at = point(slope, ramp.rear + along, x - .0625f - ramp.supportX, .045f);
        return verticalHit(at, truck, truck).entity;
    };
    const bool first = !s.car.valid();
    if (first) {
        if (back < .008f)
            return {};
        // Catch the bumper before the first axle reaches the moving sheet.
        s.car = probe(-.65f, 0);
        if (!alive(s.car) || !IS_ENTITY_A_VEHICLE(s.car))
            s.car = probe(-.12f, 0);
        if (!alive(s.car) || !IS_ENTITY_A_VEHICLE(s.car))
            s.car = probe(.12f, 0);
        if (!alive(s.car) || s.car == truck || !IS_ENTITY_A_VEHICLE(s.car))
            return reset();
        s.model = model(s.car);
    }
    if (!same(s.car, s.model) || trackedModel(s.model) || cargoOwner(s.car).valid() ||
        IS_ENTITY_ATTACHED(s.car))
        return reset();
    V p = relative(slope, s.car);
    p.x += .0625f + ramp.supportX;
    float along = p.y - ramp.rear;
    float alignment = fabsf(cosf(GET_ENTITY_HEADING(s.car) - GET_ENTITY_HEADING(truck)));
    if (!(fabsf(p.x) < (first || along < 0 ? .80f : 1.1f) &&
          alignment > (first ? .94f : .86f) && along > -4.f && along < 5.75f))
        return reset();
    if (first) {
        if (along > .55f || (s.car == ramp.blocked && along >= -.10f))
            return reset();
        s.entry = along;
        logLine("Benson scoop: car at lip while reversing.");
    }
    s.reversed += back;
    // Preserve a confirmed rear entry while braking or straightening.
    // A fresh approach is still required after pulling off the vehicle.
    s.correction = fmaxf(0.f,s.correction-back);
    if (s.correction > 1.2f || (s.correction > .2f && along < -.1f))
        return reset();
    s.logWait -= elapsed;
    auto waitFor = [&](const char *why) {
        s.dwell = 0;
        if (s.logWait <= 0 && along > .55f) {
            char msg[192];
            snprintf(msg,sizeof msg,"Benson scoop: waiting %s x=%.2f along=%.2f cos=%.3f back=%.2f speed=%.2f/%.2f",
                     why,p.x,along,alignment,s.reversed,GET_ENTITY_SPEED(truck),GET_ENTITY_SPEED(s.car));
            logLine(msg);
            s.logWait = 2.f;
        }
        return Entity{};
    };
    // Job ownership affects latch permission, never physical support.
    s.supportOnly |= transport::mission::usesCarrier(truck);
    if (s.supportOnly) return waitFor("job");
    if (s.reversed < .70f || along - s.entry < 1.20f || along < 1.65f) return waitFor("entry");
    if (back < -.045f || alignment <= .94f) return waitFor("correction");
    alignas(16) V lo{}, hi{};
    bounds(s.model, lo, hi);
    const float width = hi.x - lo.x, len = hi.y - lo.y;
    const float half = ramp.supportX ? 1.9f : 1.375f;
    // Approximate the axle span from the model length. Require body hits
    // above the sheet near both ends, allowing a little bumper overhang.
    float span = .31f * len;
    if (!carrierSizeFits(ramp.key, width, len)) return waitFor("size");
    if (!(fabsf(p.z-.045f+lo.z)<.55f)) return waitFor("height");
    if (!(fabsf(GET_ENTITY_SPEED(truck)) < 2.5f && fabsf(GET_ENTITY_SPEED(s.car)) < 2.5f))
        return waitFor("speed");
    const bool centered = fabsf(p.x)+width*.5f < half+.12f;
    const bool within = along-span > .15f && along+span < 6.55f;
    if (!centered || !within || probe(along-span,p.x)!=s.car || probe(along+span,p.x)!=s.car) {
        // Mirrors and long overhangs are outside the actual wheelbase.
        if (!scoopAxles(ramp,slope)) return waitFor(!centered ? "side" : !within ? "span" : "body");
    }
    s.dwell += fminf(.10f, elapsed);
    return s.dwell >= .20f ? s.car : Entity{};
}
static void latch(float dt, Ramp &ramp, Cargo &load, Entity slope = {}, bool verified = false) {
    if (load.car.valid() || (ramp.mode != Down && ramp.mode != Ready) ||
        npcRelease::busy(ramp.truck) || hasDeckObject(ramp.truck)) {
        ramp.scoop = {};
        return;
    }
    ramp.scan += dt;
    // The latch is polled at ~10 Hz. Wheel contact must follow the sheet
    // every frame, including the interval before the car can be latched.
    if (verified && slope.valid() && ramp.scoop.car.valid()) {
        if (driven() != ramp.truck)
            ramp.scoop = {};
        else
            supportScoop(ramp, slope, dt);
    }
    if (ramp.scan < 0.09f)
        return;
    float elapsed = ramp.scan;
    ramp.scan = 0;
    Entity car = driven();
    const bool scooping = verified && slope.valid() && carrierRamp(ramp) && car == ramp.truck;
    if (scooping) {
        ramp.still = 0;
        car = reverseScoop(ramp, slope, elapsed);
        if (ramp.scoop.car.valid() && !ramp.scoop.wheels.measured)
            supportScoop(ramp, slope, dt);
    } else {
        ramp.scoop = {};
    }
    // Finish only the player's own pending B3000 latch if they dismount
    // during the stationary dwell. Never re-arm an explicit unhook.
    const Entity pending = ramp.settlingExcavator;
    ramp.settlingExcavator = {};
    if (!scooping && !car.valid() && pending.valid() && ramp.supportX && slope.valid() &&
        pending == ramp.approaching && pending != ramp.blocked && same(pending, Excavator) &&
        !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(pending)))
        car = pending;
    if (!car.valid() || car == ramp.truck || cargoOwner(car).valid()) {
        ramp.still = 0;
        return;
    }
    // Express the car in the lowered bed's frame; all parking checks and
    // the native trailer transaction below are shared with the fixed bed.
    V p = relative(slope.valid() ? slope : ramp.truck, car);
    if (slope.valid())
        p.x += .0625f + ramp.supportX;
    float along = p.y - ramp.rear;
    bool longBed = carrierRamp(ramp);
    ramp.latchLog = fmaxf(0, ramp.latchLog - elapsed);
    if (along < (longBed ? -.10f : -.25f) && along > -10 && fabsf(p.x) < 1.3f) {
        if (car == ramp.originalCar)
            ramp.originalCar = {};
        if (car != ramp.approaching || car == ramp.blocked) {
            logLine("Ramp: rear approach detected. Auto latch armed.");
            ramp.latchLog = 0;
        }
        ramp.approaching = car;
        ramp.blocked = {};
    }
    float ref = slope.valid() ? .045f : ramp.bed;
    if (ramp.joint)
        ref -= fmaxf(0, (longBed ? 5.3f : 3.6f) - along) * sinf(ramp.travel);
    if (fabsf(p.x) > 2.0f || along < -.30f || along > 5.5f) {
        ramp.still = 0;
        return;
    }
    float speed = fabsf(GET_ENTITY_SPEED(car));
    float heading = cosf(GET_ENTITY_HEADING(car) - GET_ENTITY_HEADING(ramp.truck));
    float z = p.z - ref;
    bool armed = scooping || (car == ramp.approaching && car != ramp.blocked && car != ramp.originalCar);
    bool aligned = (longBed ? fabsf(heading) > .94f : heading > .966f);
    bool hook = IS_ENTITY_ATTACHED(car) || (armed && nativeLink(ramp.truck, car));
    bool stopped = parked(ramp.truck);
    const bool movingDeck = longBed && slope.valid();
    const float maxHeight = longBed ? 2.05f : 1.25f;
    bool fits = armed && fabsf(p.x) < (scooping && ramp.supportX ? .80f : longBed ? .65f : .48f) && along > (longBed ? 1.50f : 1.3f) &&
                along < (largeCarrier(ramp.key) ? 5.25f : longBed ? 4.10f : 2.65f) &&
                z > (longBed ? .04f : .15f) && z < maxHeight &&
                aligned && (scooping || (speed < .30f && stopped)) && !hook;
    if (longBed && ramp.latchLog <= 0 && speed < .55f) {
        char line[220];
        snprintf(line, sizeof line,
                 "Benson latch: armed=%d x=%.2f fromRear=%.2f height=%.2f cos=%.3f speed=%.2f parked=%d "
                 "linked=%d eligible=%d",
                 armed, p.x, along, z, heading, speed, stopped, hook, fits);
        logLine(line);
        ramp.latchLog = 3.f;
    }
    if (!fits) {
        ramp.scoop.dwell = 0;
        ramp.still = 0;
        return;
    }
    ramp.still += elapsed;
    if (!scooping && ramp.still < (longBed ? .55f : .80f)) {
        if (movingDeck && ramp.supportX && same(car, Excavator))
            ramp.settlingExcavator = car;
        return;
    }
    ramp.still = 0;
    if (scooping) {
        ramp.scoop = {};
        ramp.approaching = {};
    }
    uint64_t key = model(car);
    if (longBed && trackedModel(key) && (movingDeck || transporter(ramp.truck)))
        return lockTracks(ramp, load, car, z, heading < 0, movingDeck);
    alignas(16) V lo{}, hi{};
    bounds(key, lo, hi);
    float width = hi.x - lo.x, len = hi.y - lo.y;
    // Continue with the stock carrier when the stopped car is in its load
    // area and its model bounds fit. This also covers a raised front axle.
    const bool fitsCarrier = longBed && carrierSizeFits(ramp.key, width, len) &&
                             (movingDeck || (ramp.mode == Ready && transporter(ramp.truck)));
    if (z >= 1.25f && !fitsCarrier)
        return;
    // The short Mule deck uses a conservative size filter. Benson's load
    // slot decides compatibility, including models with unavailable bounds.
    if (longBed) {
        char msg[144];
        snprintf(msg, sizeof msg,
                 "Benson latch: model=%016llx width=%.2f length=%.2f. Requesting native slot.",
                 static_cast<unsigned long long>(key), width, len);
        logLine(msg);
    } else if (!(width > 1.1f && width < 2.45f && len > 2 && len < 5.3f)) {
        ramp.blocked = car;
        return logLine("Ramp: vehicle too large or dimensions unknown.");
    }
    const bool captureSlot = (movingDeck || fitsCarrier) && armCarrierSlot(ramp.truck, car);
    if (movingDeck && !captureSlot) {
        ramp.blocked = car;
        return logLine("Benson: lowered slot unavailable. Car left free.");
    }
    if (scooping) {
        char line[112];
        snprintf(line, sizeof line, "Benson scoop: supported on deck, requesting native latch. driver=%d passengers=%d",
                 int(alive(VEHICLE::GET_DRIVER_OF_VEHICLE(car))), int(VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(car)));
        logLine(line);
    }
    requestLoad(load, ramp.truck, car, key, ramp.bed, ramp.key, movingDeck ? relative(ramp.truck, car) : V{},
                captureSlot, fitsCarrier && captureSlot);
    if (scooping && load.car == car)
        load.scoopDriver = VEHICLE::GET_DRIVER_OF_VEHICLE(car);
}
static void frame(Ramp &r, Cargo &load, float dt, Command cmd,
                  Entity selected = {}, Entity aboard = {}, bool onFoot = false) {
    monitor(dt, r, load);
    if (cmd == Lever) {
        Entity truck = selected;
        bool available = r.mode == Idle || r.mode == Ready || r.mode == Down;
        cmd = available && atSteelControl(truck) && parked(truck) ? Toggle : None;
        if (cmd == Toggle) {
            lastBenson = truck;
            logLine(r.mode == Idle ? "Benson: side steel lower." : "Benson: side steel raise.");
        }
    }
    if (r.mode == Idle) {
        if (cmd == Toggle || cmd == ForcePlate || cmd == Inspect)
            begin(r, load, cmd, selected, aboard, onFoot);
        return;
    }
    if (!same(r.truck, r.key))
        return abortRamp(r, "Ramp: truck lost.");
    if (r.joint && jointMoved(r))
        return abortRamp(r, "Ramp: original bed control ended on movement.");
    if (cmd == Rearward || cmd == Forward || cmd == LipUp || cmd == LipDown)
        return adjustRamp(r, load, cmd);
    if (cmd == Inspect) {
        if (r.mode == Ready) {
            Hit center = trace(r, r.rear - 3.15f);
            logLine(r.plate.valid() && center.entity == r.plate ? "Ramp: center ray hit steel. Test wheels at low speed."
                              : "Ramp: no steel ray confirmation. Check collision.");
        } else if (r.joint) {
            char line[120];
            snprintf(line, sizeof line, "%s axis %.3f | tail above road %.2f m", name(r.key), axis(r),
                     trace(r, r.probe).z - r.road);
            logLine(line);
        }
        return;
    }
    if (cmd == Toggle || cmd == ForcePlate) {
        if (load.car.valid() && !load.confirmed)
            return;
        if (r.joint)
            raiseBed(r, false);
        else if (same(r.plate, Steel)) {
            SET_ENTITY_COLLISION(r.plate, false, true, false);
            r.mode = Retract;
        }
    }
    if (r.joint)
        jointFrame(r, load, dt);
    else
        plateFrame(r, load, dt);
    latch(dt, r, load);
}
constexpr uint32_t EnterVehicle = 0xCEFD9220u;
constexpr int HoldMs = 800;
enum class LeverResult { None, Run };
struct LeverHold {
    float elapsed = 0;
    bool consumed = false, down = false, fromPad = false;
    LeverResult update(float dt, bool inside, bool moving, bool nativeHeld, bool key,
                       bool completed = false) {
        if (!inside) {
            *this = {};
            consumed = nativeHeld || key;
            return LeverResult::None;
        }
        // The completion belongs to the registered world action. The game
        // can report it after the button was released or without a raw pad.
        if (completed && !moving && !consumed) {
            down = fromPad = consumed = true;
            elapsed += dt;
            return LeverResult::Run;
        }
        if (!nativeHeld && !key) {
            *this = {};
            return LeverResult::None;
        }
        if (moving)
            consumed = true;
        if (consumed)
            return LeverResult::None;
        if (!down) {
            down = true;
            fromPad = nativeHeld;
        }
        if ((fromPad && !nativeHeld) || (!fromPad && !key)) {
            consumed = true;
            return LeverResult::None;
        }
        elapsed += dt;
        // Only the legacy E shortcut has a local timer. For Y/Triangle/F the game
        // is authoritative, even if accessibility settings change the duration.
        if (fromPad || elapsed + .00001f < HoldMs * .001f)
            return LeverResult::None;
        consumed = true;
        return LeverResult::Run;
    }
} hold;
static uint32_t labelHash(const char *name, bool lower) {
    uint32_t h = 0;
    for (; *name; name++) {
        unsigned char c = *name;
        if (lower && c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        h += c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}
static uint32_t leverLabel(bool lower, bool hood = false) {
    if (hood) {
        for (const char *name : {lower ? "INTERACT_OPEN_HOOD" : "INTERACT_CLOSE_HOOD",
                                 lower ? "INTERACT_OPEN_BONNET" : "INTERACT_CLOSE_BONNET",
                                 lower ? "INTERACT_OPEN" : "INTERACT_CLOSE"})
            for (bool fold : {true, false}) {
                auto hash = labelHash(name, fold);
                if (game::invoke<BOOL>(0x8BA6C1B45C849525ull, hash))
                    return hash;
            }
        return 0;
    }
    const char *candidates[][2] = {{"INTERACT_LOWER_RAMP", "INTERACT_RAISE_RAMP"},
                                   {"LOWER_RAMP", "RAISE_RAMP"},
                                   {"INTERACT_LOWER", "INTERACT_RAISE"},
                                   {"INTERACT_DEPLOY", "INTERACT_RETRACT"},
                                   {"INTERACT_OPEN", "INTERACT_CLOSE"},
                                   {"INTERACT_USE", "INTERACT_USE"},
                                   {"INTERACT", "INTERACT"}};
    for (auto &pair : candidates) {
        const char *name = pair[lower ? 0 : 1];
        for (bool fold : {true, false}) {
            auto hash = labelHash(name, fold);
            if (game::invoke<BOOL>(0x8BA6C1B45C849525ull, hash)) {
                logLine(name);
                return hash;
            }
        }
    }
    logLine("Benson: no localized ramp action label found.");
    return 0;
}
constexpr uint64_t RegisterAction = 0x80354D9FD1E3C19Full, ActionLabel = 0x6377BDA09140EF83ull,
                   GrantAction = 0x1E2183CFA8476A5Bull;
#include "RampText.inc"
struct NativePrompt {
    Station site = Station::Outside;
    int id = 0;
    bool lower = false, left = false, ready = false, pressed = false;
    Entity truck{};
    float retry = 0, peak = -1;
    void updateFill(float seconds, bool shortcut) {
        if (!id || !valid())
            return;
        float native = game::invoke<float>(0xBF38FE57EEE3BFBEull, id);
        if (isfinite(native) && native >= 0 && native <= 1)
            peak = fmaxf(peak, native);
        // Keep the original keyboard shortcut usable even if the game only
        // knows about F. Use the action's built-in fill if no hold is advancing.
        if (shortcut && !(native > 0))
            game::invoke<void>(0x45D685814FA02FECull, id, fminf(1.f, seconds * 1000.f / HoldMs));
    }
    uint32_t labels[5]{};
    Hash language{};
    void localizeRamp(uint32_t fallback) {
        if (site != Station::Deck && site != Station::SteelLever)
            return;
        const auto current = game::invoke<Hash>(vise::natives::LOCALIZATION::GET_CURRENT_LANGUAGE);
        if (current == language)
            return;
        language = current;
        if (fallback)
            game::invoke<void>(ActionLabel, id, fallback);
        if (const char *text = rampText::label(site, lower, current))
            game::invoke<void>(rampText::SetInteractionText, id, text);
    }
    bool valid() const { return id && game::invoke<BOOL>(0xBF3072E0CFFAE89Eull, id); }
    void hide() {
        if (valid())
            game::invoke<void>(0x00F6E2618E1D85F7ull, id);
        id = 0;
        truck = {};
        ready = pressed = false;
        language = 0;
        retry = 0;
    }
    void show(bool wantLower, Entity vehicle, bool onLeft, float dt, Station where = Station::SteelLever) {
        if (truck != vehicle || lower != wantLower || left != onLeft || site != where) {
            hide();
            site = where;
            truck = vehicle;
            lower = wantLower;
            left = onLeft;
        }
        if (id && valid()) {
            if (site == Station::Deck || site == Station::SteelLever)
                localizeRamp(labels[lower ? 0 : 1]);
            if (!ready && game::invoke<BOOL>(0x127634E91716C1A1ull, id, false)) {
                ready = true;
                logLine("Benson: world interaction ready.");
            }
            if (!pressed && game::invoke<BOOL>(0xBBCAC00C33D6CC3Cull, id)) {
                pressed = true;
                logLine("Benson: game received interaction.");
            }
            return;
        }
        id = 0;
        ready = pressed = false;
        if ((retry -= dt) > 0)
            return;
        retry = 1.f;
        ready = pressed = false;
        const bool hood = site == Station::Hood, forklift = site == Station::Forklift;
        uint32_t &text = labels[forklift ? 4 : (hood ? 2 : 0) + (lower ? 0 : 1)];
        if (forklift && !text) {
            for (const char *name : {"INTERACT_RELEASE", "INTERACT_UNLOAD", "INTERACT_USE", "INTERACT"}) {
                const auto hash = labelHash(name, true);
                if (game::invoke<BOOL>(0x8BA6C1B45C849525ull, hash)) {
                    text = hash;
                    break;
                }
            }
        } else if (!text)
            text = leverLabel(lower, hood);
        auto key = model(truck);
        V offset = forklift ? relative(truck, PLAYER::PLAYER_PED_ID())
                   : hood ? hoodPoint(key) : V{(left ? -1 : 1) * (site == Station::Deck && deckWidth::wide(truck) ? 2.10f : leverX(key)),
                                  site == Station::Deck ? deckControlY(truck, key) : sideControlY(truck, key), 0.f};
        // Standalone world action, local to a vehicle. The game owns the button glyph.
        int action =
            game::invoke<int>(RegisterAction, 0x86466347u, V{}, truck, offset, true, false, 0, false);
        if (!action || action == -1) {
            logLine("Benson: world interaction refused.");
            return;
        }
        id = action;
        language = 0;
        peak = -1;
        if (!hood && !forklift)
            game::invoke<void>(vise::natives::PLAYER::_SET_PLAYER_ACTION_PROMPT_INPUT_WINDOW, id, HoldMs);
        if (text)
            game::invoke<void>(ActionLabel, id, text);
        localizeRamp(0);
        game::invoke<void>(0xCFA33217B89C90E4ull, id, labelHash("PRIORITY_HIGH", true));
        game::invoke<void>(GrantAction, id);
        char msg[160];
        snprintf(msg, sizeof msg, "Benson: granted world action %d at %.2f %.2f, label=%08x", id, offset.x,
                 offset.y, text);
        logLine(msg);
    }
} prompt;

// Build 1.0.2.1 maps INPUT_ENTER to the case-folded hash. Reserve it before the
// press, including the release frame. Never inject a second enter event.
struct EntryGuard {
    bool captured = false;
    void update(bool inside, bool y, bool onFoot) {
        if (!onFoot) {
            captured = false;
            return;
        }
        if (inside || captured)
            PAD::DISABLE_CONTROL_ACTION(0, EnterVehicle, false);
        if (captured && !y)
            game::invoke<void>(0xDD8467BEF78551EAull, 0, EnterVehicle);
        captured = (inside || captured) && y;
    }
} entryGuard;
// The car on a loaded Benson has its own entry interaction. Scope both
// game exclusions to this player and car, and remove only our additions.
struct DeckGuard {
    Entity truck{}, car{};
    int player = -1;
    bool interaction = false, targeting = false;
    float scan = 0;
    static constexpr uint64_t HasInteraction = 0xD77E69A98E3441C5ull,
                              SetInteraction = 0xB75562FC1AFDD722ull, HasTarget = 0x17E941E849DD4541ull,
                              SetTarget = 0x4FBF328F0E1881D9ull;
    bool listed(uint64_t fn) const { return game::invoke<BOOL>(fn, player, car); }
    void release() {
        if (alive(car)) {
            if (interaction && listed(HasInteraction))
                game::invoke<void>(SetInteraction, player, car, false);
            if (targeting && listed(HasTarget))
                game::invoke<void>(SetTarget, player, car, false);
            logLine("Benson: restored deck car interaction filters.");
        }
        *this = {};
    }
    Entity find() const {
        if (auto *load = cargoFor(truck))
            if (onCarrier(truck, load->car) || (load->confirmed && connected(*load)))
                return load->car;
        if (auto *steel = steelFor(truck))
            if (onCarrier(truck, steel->originalCar))
                return steel->originalCar;
        // Includes factory cargo and cars secured before a plugin reload.
        float rear = carrierRear(truck, model(truck));
        for (float y : {1.55f, 2.45f, .7f}) {
            Entity hit = verticalHit(point(truck, rear + y), truck).entity;
            if (onCarrier(truck, hit))
                return hit;
        }
        return {};
    }
    void update(Entity active, float dt) {
        if (!active.valid()) {
            if (truck.valid())
                release();
            return;
        }
        if (active != truck || (car.valid() && !alive(car)))
            release();
        truck = active;
        if ((scan -= dt) > 0)
            return;
        int current = PLAYER::GET_PLAYER_INDEX();
        const Cargo *load = cargoFor(truck);
        bool secured = load && load->car == car && load->confirmed && connected(*load);
        if (car.valid() && (current != player || (!onCarrier(truck, car) && !secured))) {
            release();
            truck = active;
        }
        scan = .2f;
        if (current == -1)
            return;
        player = current;
        bool first = !car.valid();
        if (first)
            car = find();
        if (!car.valid())
            return;
        if (!listed(HasInteraction)) {
            game::invoke<void>(SetInteraction, player, car, true);
            interaction = listed(HasInteraction);
        }
        if (!listed(HasTarget)) {
            game::invoke<void>(SetTarget, player, car, true);
            targeting = listed(HasTarget);
        }
        if (first) {
            char msg[128];
            snprintf(msg, sizeof msg, "Benson: deck car excluded interaction=%d target=%d",
                     listed(HasInteraction), listed(HasTarget));
            logLine(msg);
        }
    }
} deckGuard;

#include "BensonMotion.inc"
#include "ObjectCargo.inc"
#include "ForkliftCargo.inc"
#include "ReelCargo.inc"
#include "BasketControl.inc"
#include "TrackedCargo.inc"
#include "CargoTracker.inc"
#include "BensonLever.inc"
#include "BensonDock.inc"

namespace carrierAccess {
bool isCarrierModel(uint64_t key) { return carrierModel(key); }
bool isTrackedModel(uint64_t key) { return trackedModel(key); }
bool hasTransportBed(Entity truck) { return transporter(truck); }
bool isNativeLoad(Entity truck, Entity cargo) { return nativeLink(truck, cargo); }

DeckState deckState(Entity truck) {
    const auto *state = findVehicle(truck);
    if (!state)
        return {true, false};
    return {!state->deck.active() && state->steel.mode == Idle,
            (state->deck.active() && !state->deck.busy()) ||
                state->steel.mode == Ready || state->steel.mode == Down};
}

bool canAcceptCargo(Entity truck) {
    if (!alive(truck) || !parked(truck) || !deckState(truck).stowed || hasDeckObject(truck))
        return false;
    const auto *known = cargoFor(truck);
    Entity existing{};
    return !(known && known->car.valid()) && canRollDeck(truck, {}, {}, &existing, true) && !existing.valid();
}

Footprint loadedFootprint(Entity truck, uint64_t truckModel, Footprint body) {
    if (deckWidth::wide(truck)) {
        body.left = std::min(body.left, -2.10f);
        body.right = std::max(body.right, 2.10f);
    }
    const auto *state = findVehicle(truck);
    if (!state || (!state->deck.active() && state->steel.mode == Idle))
        return body;
    auto include = [](Footprint &area, float x, float y) {
        area.left = std::min(area.left, x);
        area.right = std::max(area.right, x);
        area.rear = std::min(area.rear, y);
        area.front = std::max(area.front, y);
    };
    const Entity sheet = state->deck.active() ? state->deck.support.sheet : state->steel.plate;
    if (same(sheet, Steel)) {
        alignas(16) V lo{}, hi{};
        bounds(Steel, lo, hi);
        auto finite = [](V p) { return isfinite(p.x) && isfinite(p.y) && isfinite(p.z); };
        if (finite(lo) && finite(hi) && lo.x < hi.x && lo.y < hi.y) {
            Footprint measured = body;
            bool complete = true;
            for (float x : {lo.x, hi.x}) {
                for (float y : {lo.y, hi.y}) {
                    V local = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(truck, point(sheet, y, x, hi.z));
                    complete &= finite(local);
                    if (finite(local))
                        include(measured, local.x, local.y);
                }
            }
            if (complete)
                return measured;
        }
    }
    const float rear = state->deck.active() ? carrierRear(truck, truckModel) : state->steel.rear;
    include(body, -1.5f, rear - length - 1.4f);
    include(body, 1.5f, rear - length - 1.4f);
    return body;
}
} // namespace carrierAccess

const char *rampStatus(Entity truck, bool report) {
    if (!truck.valid() || !carrierModel(model(truck)))
        return uiText::get(uiText::Id::NoCarrier);
    const auto *state = findVehicle(truck);
    if (report) {
        Ramp probe{};
        probe.truck = truck;
        char line[180];
        snprintf(line, sizeof line, "Enhanced Trucks debug: model=%016llx deck=%d steel=%d cargo=%d axes=%.4g/%.4g/%.4g",
                 (unsigned long long)model(truck), state && state->deck.active(),
                 state ? int(state->steel.mode) : 0, state && state->cargo.car.valid(),
                 axis(probe, 0), axis(probe, 1), axis(probe, 2));
        logLine(line);
    }
    if (transport::mission::usesCarrier(truck))
        return uiText::get(uiText::Id::BusyJob);
    if (hasDeckObject(truck))
        return uiText::get(uiText::Id::LooseCargo);
    if (state && state->cargo.car.valid())
        return uiText::get(uiText::Id::Loaded);
    if (state && state->deck.active())
        return state->deck.busy() ? uiText::get(uiText::Id::Moving) : uiText::get(uiText::Id::Lowered);
    if (state && (state->steel.mode != Idle || state->steel.plate.valid()))
        return uiText::get(uiText::Id::Steel);
    if (state && state->deck.support.sheet.valid())
        return uiText::get(uiText::Id::Support);
    return uiText::get(uiText::Id::Stowed);
}

bool workshopBlocked(Entity truck) {
    if (transport::mission::usesCarrier(truck) || hasDeckObject(truck))
        return true;
    const auto *state = findVehicle(truck);
    return state && (state->deck.active() || state->deck.support.sheet.valid() ||
                     state->steel.mode != Idle || state->steel.plate.valid() || state->cargo.car.valid());
}

// VISE serializes both scripts on the game thread. The shop holds the
// reservation across part verification waits. Never call natives on release.
static std::atomic<bool> workshopOnline{}, workshopPreviewFree{};
static int workshopAccess(Entity h, unsigned op) {
    // 0 checks availability, 1 reserves, 2 releases, 3 probes the provider.
    if (op == 3) return workshopOnline ? 1 : -1;
    // Capability probe. A legacy integrated shop never claims this operation.
    if (op == 4) return workshopOnline ? 1 : -1;
    // Delegate static preview only once our renderer is fully stopped.
    if (op == 5) return workshopOnline && workshopPreviewFree ? 1 : -1;
    if (!workshopOnline || !h.valid())
        return -1;
    if (op == 2) {
        if (workshopTruck == h)
            workshopTruck = {};
        return 1;
    }
    if (op > 1 || (op == 1 && workshopTruck.valid() && workshopTruck != h) || workshopBlocked(h))
        return 0;
    if (op == 1)
        workshopTruck = h;
    return 1;
}

#include "DeckWidth.inc"
#include "NpcPayment.inc"
#include "NpcPrompt.inc"
#include "NpcRelease.inc"
#ifndef MULE_TEST
// Only transfer the identity of an unanswered offer. Never transfer an
// input, a bank transaction, or a command to release a vehicle.
namespace offerSwitch {
struct Snapshot {
    uint64_t signature{}, when{};
    Entity truck{}, car{}, npc{}, player{};
    uint64_t truckKey{}, carKey{};
    int amount{};
};
static_assert(sizeof(Snapshot) == 104);
constexpr uint64_t format = 0x45544f4600010001ull;
extern "C" {
__declspec(dllexport) Snapshot et_unpaid_offer_v1{};
}
static void retire() {
    const auto &d = npcRelease::deal;
    if (d.phase == npcRelease::Phase::Offer && npcPayment::payment.state == npcPayment::State::Idle)
        et_unpaid_offer_v1 = {format,GetTickCount64(),d.truck,d.car,d.npc,d.player,d.truckKey,d.carKey,d.amount};
}
static void resume() {
    static bool checked{};
    if (checked) return;
    checked = true;
    Snapshot old{};
    if (!deckReload::readExport("et_unpaid_offer_v1",old)) {
        // Before the offer export existed, the development switch could
        // supply a transient, read-only record for the same wide carrier.
        deckReload::Surfaces prior{};
        if (!deckReload::readExport("et_wide_surfaces_v1",prior) ||
            !prior.owner.fresh(GetTickCount64())) return;
        wchar_t name[80]{};
        swprintf(name,80,L"Local\\ET-UnpaidOffer-%lu",GetCurrentProcessId());
        auto map = OpenFileMappingW(FILE_MAP_READ,FALSE,name);
        if (!map) return;
        if (auto ptr = MapViewOfFile(map,FILE_MAP_READ,0,0,sizeof old)) {
            memcpy(&old,ptr,sizeof old);
            UnmapViewOfFile(ptr);
        }
        CloseHandle(map);
        if (old.truck != prior.owner.truck || old.truckKey != prior.owner.model ||
            old.when > prior.owner.time || prior.owner.time-old.when > 5000) return;
        old.player = PLAYER::PLAYER_PED_ID();
    }
    const auto now = GetTickCount64();
    if (old.signature != format || !old.when || now < old.when || now-old.when > 10000 ||
        DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) return;
    logLine(npcRelease::restoreUnpaid(old.truck,old.car,old.npc,old.player,old.truckKey,old.carKey,old.amount)
          ? "NPC release: unpaid driver verified, requoting." : "NPC release: previous offer unavailable.");
}
}
#endif

static void operateDeck(Entity truck) {
    if (npcRelease::busy(truck))
        return;
    auto &state = trackVehicle(truck);
    auto &deck = state.deck;
    if (deck.busy())
        return;
    bool wasOpen = deck.active();
    deck.toggle(truck, state.steel, state.cargo);
    if (wasOpen ? deck.closing : deck.active())
        leverMotion.start(truck);
}

#ifndef MULE_TEST
static std::atomic<bool> eHeld{};
static Station nearby = Station::Outside;
static Entity nearbyTruck{};
static void VISE_CALL keyboard(void *, uint32_t key, int32_t down, uint32_t mods) {
    if (!settings::master)
        return;
    const bool alt = mods & VISE_KEY_MOD_ALT, held = mods & VISE_KEY_MOD_REPEAT, up = !down;
    const bool ctrl = mods & VISE_KEY_MOD_CTRL, shift = mods & VISE_KEY_MOD_SHIFT;
    if (key == 'E')
        eHeld = !up && !alt;
    if (up || held || alt)
        return;
    if (ctrl)
        return;
    if (key == VK_OEM_4)
        command = Rearward;
    if (key == VK_OEM_6)
        command = Forward;
    if (key == VK_OEM_MINUS || key == VK_SUBTRACT)
        command = LipDown;
    if (key == VK_OEM_PLUS || key == VK_ADD)
        command = LipUp;
    if (key == 'U')
        command = shift ? ForcePlate : Toggle;
}
static void nearbyLever() {
    Entity vehicle = driven();
    if (carrier(vehicle)) {
        static Entity lastScan{};
        static uint64_t nextScan{};
        auto now = GetTickCount64();
        if (vehicle != lastScan || now >= nextScan) {
            lastScan = vehicle;
            nextScan = now + 1000;
            recoverCabCargo(vehicle);
        }
        lastBenson = vehicle;
    }
    cabDock::identify(vehicle);
    Entity truck{};
    Station site = Station::Outside;
    if (!vehicle.valid()) {
        Ped ped = PLAYER::PLAYER_PED_ID();
        if (alive(ped) && !alive(PED::GET_VEHICLE_PED_IS_USING(ped, false))) {
            float best = INFINITY;
            auto consider = [&](Entity h) {
                if (h == truck)
                    return;
                Station candidate = station(h);
                if (candidate == Station::Outside)
                    return;
                V p = relative(h, ped);
                uint64_t key = model(h);
                float y = candidate == Station::Deck ? deckControlY(h, key)
                          : candidate == Station::Hood ? hoodPoint(key).y : sideControlY(h, key);
                float score = hypotf(fabsf(p.x) - leverX(key), p.y - y);
                if (score < best) {
                    best = score;
                    truck = h;
                    site = candidate;
                }
            };
            for (const auto &state : vehicleStates)
                consider(state.entity);
            consider(lastBenson);
            consider(PLAYER::GET_PLAYERS_LAST_VEHICLE());
            V here = point(ped);
            for (const auto &type : carriers)
                consider(game::invoke<Entity>(0xC9BAE7E4AD0BA2FCull, here, 9.f, type.key, 70));
            if (!truck.valid())
                consider(findCarrier(ped));
        }
    }
    if (site == Station::Deck && !deckDraw::enabled)
        site = Station::Outside;
    auto *state = findVehicle(truck);
    if (site == Station::Deck && (!state || !state->deck.active())) {
        static Entity checked{};
        static uint64_t nextCheck{};
        static bool allowed{};
        uint64_t now = GetTickCount64();
        if (checked != truck || now >= nextCheck) {
            allowed = state ? canRollDeck(truck, state->steel, state->cargo) : canRollDeck(truck, {}, {});
            checked = truck;
            nextCheck = now + 500;
        }
        if (!allowed || (state && state->steel.mode != Idle))
            site = Station::Outside;
    }
    if (site != Station::Outside && (site != nearby || truck != nearbyTruck)) {
        V side = relative(truck, PLAYER::PLAYER_PED_ID());
        char msg[128];
        snprintf(msg, sizeof msg, "Benson %s station %d: x %.2f y %.2f z %.2f",
                 side.x < 0 ? "left" : "right", int(site), side.x, side.y, side.z);
        logLine(msg);
        if (site == Station::Hood && HoodMotion::ratio(truck) < 0)
            logLine("Benson hood: door 4 missing, broken or ratio unavailable.");
    }
    nearby = site;
    nearbyTruck = truck;
}
static void leverPrompt(float dt) {
    Entity truck = nearbyTruck;
    auto *state = findVehicle(truck);
    Mode mode = state ? state->steel.mode : Idle;
    bool deckOpen = state && state->deck.active();
    bool visible = gameInView();
    if (!visible)
        eHeld = false;
    const auto &offer = npcRelease::deal;
    const bool negotiating = offer.truck == truck &&
        (offer.phase == npcRelease::Phase::Waiting || offer.phase == npcRelease::Phase::Offer);
    bool inside = visible && nearby != Station::Outside && !npcRelease::ownsFocus() &&
                  !npcRelease::busy(truck) && station(truck) == nearby;
    bool steel = nearby == Station::SteelLever, hood = nearby == Station::Hood;
    bool moving = mode != Idle && mode != Down && mode != Ready;
    bool open = mode == Idle;
    if (inside && hood) {
        float ratio = HoodMotion::ratio(truck);
        inside = ratio >= 0;
        open = ratio <= .12f;
        moving = hoodMotion.wait > 0;
    } else if (inside && !steel) {
        inside = mode == Idle && (!state || !state->cargo.car.valid() || state->cargo.confirmed);
        open = !deckOpen;
        moving = state && state->deck.busy();
    } else if (deckOpen)
        inside = false;
    // The gameplay action tracks the current binding and device. This
    // reading only keeps the entry exclusion until release.
    bool nativeHeld = visible && (inside || entryGuard.captured) &&
                      game::invoke<float>(0x13ADF63AA47B2F63ull, 0, EnterVehicle) > .5f;
    Ped ped = PLAYER::PLAYER_PED_ID();
    bool onFoot = inside || (entryGuard.captured && visible && alive(ped) &&
                             !alive(PED::GET_VEHICLE_PED_IS_USING(ped, false)));
    bool available = inside && !moving && !hold.consumed;
    // Reserve entry before registering. Keep the same car excluded through
    // the press and release, even when the action disappears on completion.
    bool reserve = (available && (steel || nearby == Station::Deck)) ||
                   (entryGuard.captured && onFoot && deckGuard.truck.valid());
    bool legacy = steel && eHeld;
    entryGuard.update(available, nativeHeld || legacy, onFoot);
    // The normal anti-entry filter also prevents acquiring an occupant as
    // the lock-on target. Leave this specific occupied car focusable.
    deckGuard.update(reserve && !negotiating ? (available ? truck : deckGuard.truck) : Entity{}, dt);
    if (!available)
        prompt.hide();
    else
        prompt.show(open, truck, relative(truck, ped).x < 0, dt, nearby);
    if (available && !hood)
        prompt.updateFill(hold.elapsed + dt, legacy && !nativeHeld);
    auto result = hold.update(dt, inside, moving, nativeHeld, legacy, prompt.pressed);
    if (result == LeverResult::Run) {
        char msg[168];
        if (!hood) {
            snprintf(msg, sizeof msg,
                     "Benson: %s hold %.0f ms, holdPeak=%.3f ready=%d interaction=%d entering=%d jacking=%d",
                     hold.fromPad ? "native" : "E", hold.elapsed * 1000, prompt.peak, prompt.ready,
                     prompt.pressed, !!PED::IS_PED_GETTING_INTO_A_VEHICLE(ped), !!PED::IS_PED_JACKING(ped));
            logLine(msg);
        }
        prompt.hide();
        if (hood)
            hoodMotion.start(truck, open);
        else if (nearby == Station::Deck)
            operateDeck(truck);
        else
            steelCommand(0.f, Lever, truck);
    }
}
#include "DebugMenu.inc"
static void cleanup();
static void startModules() {
    if (!steelSpawn::init())
        logLine("Enhanced Trucks steel: unsupported runner TLS or task helpers.");
    deckDraw::install();
    carrierSlot::install();
    cabDock::install();
    logLine("NPC release: scoop offers and BuckMe enabled.");
    cargoTracker::install();
    deckWarning::install();
    transport::mission::install();
}

static void stopModules() {
    command = None;
    eHeld = false;
    hold = {};
    entryGuard = {};
    hoodMotion = {};
    nearby = Station::Outside;
    nearbyTruck = {};
    cleanup();
    AcquireSRWLockExclusive(&cargoTracker::queueLock);
    cargoTracker::queued = 0;
    ReleaseSRWLockExclusive(&cargoTracker::queueLock);
}

static bool removeHooks() {
    bool removed = true;
    for (int i = int(std::size(game::hooks)); i > 0; --i) {
        hookRemove(i);
        if (vise_handle_valid(game::hooks[i - 1]))
            removed = false;
    }
    return removed;
}

static void run() {
    float checkIn = 0;
    bool running = settings::master.load(), removing = false;
    if (running)
        startModules();
    logLine("Enhanced Trucks 0.9.68-cargo.6.1 ready.");
    logLine("DeckWidth debug 12 ready. Large carrier 2.75 / 3.80 m.");
    logLine("Enhanced Trucks: deck LOD recovery, scoop correction and Dock unhook v1.");
    logLine("Enhanced Trucks: split Dock tiles and NPC front axle guide ready.");
    workshopPreviewFree = !running;
    workshopOnline = true;
    logLine("Enhanced Trucks: SprayGate workshop bridge v1 ready. External catalogue.");
    uint64_t last = GetTickCount64();
    uint64_t retryDraw = last + 1000;
    unsigned retries = 0;
    for (;;) {
        scriptWait(running ? 0 : 120);
        uint64_t now = GetTickCount64();
        float dt = fminf(0.12f, (now - last) * 0.001f);
        last = now;
        uiText::refresh(now);
        if (settings::volumeDirty.exchange(false)) {
            wchar_t file[MAX_PATH]{};
            const int percent = settings::warningVolume.load();
            const bool saved = settings::path(file) && settings::writeVolume(file, percent);
            char line[112];
            snprintf(line, sizeof line, "Enhanced Trucks warning: volume=%d%%, %s.", percent,
                     saved ? "saved" : "could not save MuleRamp.ini");
            logLine(line);
        }
        if (settings::dirty.exchange(false)) {
            logLine(settings::externalSteel ? "External steel: on." : "External steel: off.");
            if (!settings::save())
                logLine("Enhanced Trucks: could not save module settings.");
            if (settings::showVT)
                logLine(settings::vt() ? "Enhanced Trucks: VT enabled." : "Enhanced Trucks: VT disabled.");
        }
        if (running && !settings::master) {
            stopModules();
            running = false;
            removing = true;
        }
        if (removing) {
            removing = !removeHooks();
            if (!removing) {
                workshopPreviewFree = true;
                logLine("Enhanced Trucks: modules off, all hooks removed.");
            }
        }
        if (!running && settings::master && !removing) {
            workshopPreviewFree = false;
            startModules();
            retries = 0;
            retryDraw = now + 1000;
            running = true;
            checkIn = 0;
            logLine("Enhanced Trucks: modules enabled.");
        }
        // A standalone SprayGate preview releases its hooks after the live probe.
        if (running && !deckDraw::enabled && retries < 4 && now >= retryDraw) {
            retryDraw = now + (1000ull << ++retries);
            deckDraw::install();
        }
        deckWidth::tick(running, now);
        debugMenu::tick();
        steelSpawn::drain();
        if (!running) {
            if (!settings::master)
                transport::mission::tick(dt);
            continue;
        }
        cargoTracker::tick();
        cargoTracker::report();
        checkIn -= dt;
        if (checkIn <= 0) {
            checkIn = nearby != Station::Outside ? .08f : .20f;
            nearbyLever();
        }
        hoodMotion.tick(dt);
        leverMotion.tick(dt);
        cabDock::process();
        for (auto it = vehicleStates.begin(); it != vehicleStates.end();) {
            auto &state = *it;
            if (!same(state.entity, state.key)) {
                eraseVehicle(state);
                it = vehicleStates.erase(it);
                continue;
            }
            if (state.deck.active())
                state.deck.tick(state.cargo, dt);
            else if (state.steel.mode != Idle || state.cargo.car.valid())
                frame(state.steel, state.cargo, dt, None);
            state.objectCargo.monitor(state.entity, dt);
            ++it;
        }
        const bool visible = gameInView();
        const Entity driver = visible ? driven() : Entity{};
        offerSwitch::resume();
        npcRelease::tick(dt, driver, visible);
        leverPrompt(dt);
        basket::station.tick(dt, now);
        basket::partnerStation.tick(now);
        Command cmd = command.exchange(None);
        if (cmd != None)
            steelCommand(0.f, cmd);
        const int volume = settings::warningVolume.load();
        for (auto &state : vehicleStates)
            state.syncWarning(visible && volume > 0);
        basket::cabUpper.tick(driver,dt);
        trackUnhook.update(driver, dt);
        forkliftCargo::handling.tick(driver, dt);
        reelCargo::control.tick(dt,visible && nearby==Station::Outside && !entryGuard.captured);
        transport::mission::tick(dt);
    }
}
static void cleanup() {
    npcRelease::stop();
    deckWidth::clear();
    basket::cabUpper.clear();
    basket::station.reset();
    basket::partnerStation.release();
    cargoTracker::restoreAll();
    cabDock::identify({});
    leverMotion.clear();
    prompt.hide();
    trackUnhook.clear();
    forkliftCargo::handling.reset();
    reelCargo::control.reset();
    deckGuard.release();
    for (auto &state : vehicleStates) {
        eraseVehicle(state);
        // Unlike the game's own trailer hitch, these direct attachments have
        // no native unhook action once Enhanced Trucks has stopped.
        if (!game::host || !same(state.entity, state.key))
            continue;
        const auto &load = state.cargo;
        if (load.mount.active && same(load.car, load.model) && IS_ENTITY_ATTACHED_TO_ENTITY(load.car, state.entity))
            game::invoke<void>(vise::natives::ENTITY::DETACH_ENTITY, load.car, true, true);
        if (state.objectCargo.linked(state.entity)) {
            alignas(16) Entity object = state.objectCargo.object;
            game::invoke<void>(vise::natives::ENTITY::DETACH_ENTITY, object, true, true);
            if (!IS_ENTITY_ATTACHED(object)) {
                SET_ENTITY_COLLISION(object, true, true, false);
                game::invoke<void>(vise::natives::ENTITY::SET_OBJECT_AS_NO_LONGER_NEEDED, &object);
            }
        }
    }
    vehicleStates.clear();
}
#endif
} // namespace mule

#ifndef MULE_TEST
extern "C" __declspec(dllexport) int gbw_benson_workshop_v1(uint64_t a, uint64_t b, unsigned op) {
    return mule::workshopAccess({a, b}, op);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host, vise_plugin_info_v1 *info) {
    mule::settings::load();
    return game::start(host, info, "Enhanced Trucks", "0.9.68-cargo.6.1", {game::script<mule::run>}, mule::keyboard);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *) {
    mule::offerSwitch::retire();
    mule::deckWidth::retire();
    mule::workshopOnline = false;
    transport::mission::shutdownPhone();
    mule::debugMenu::detach();
    game::host = nullptr; // VISE no longer permits native calls.
    mule::cleanup();
}
#endif
