// Run the actual plugin state machine against a deterministic mock of the
// VISE native call API. No game process, installed mod or save is touched.
#define MULE_TEST
#ifdef NDEBUG
#undef NDEBUG
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../common/Vehicle.h"
#include "../src/SteelSpawn.h"
#if __has_include(<vise/game_ui.hpp>)
#include <vise/game_ui.hpp>
#endif
#include "../transport/TransportOrder.h"
#include "../transport/BuckMe.h"
#include "../transport/TransportDialogue.h"
#include "../transport/TransportSite.h"
#include "../transport/TransportIcon.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
namespace fake {
using V = Vector3;
Entity ped{1}, truck{2}, car{3}, sheet{4}, secondTruck{5}, secondCar{6}, driver;
uint64_t fn, args[32], out[4], truckModel;
int count, spawns, deletes, attaches, mode;
float yaw, angle, velocity, carSpeed, carYaw, deck, carWidth, carLength;
bool present, collision, attached, refuse, rayHit, misaligned;
bool obstacle, noRoad, original, ignoreCar, parkedTruck;
bool sheetVisible, onSurface, hideMiss, transparent;
bool oldSupport, ignoreSheet;
bool rigid, trackStatic, trackCollisionOff;
int rigidCalls;
bool strapsReady; // Off: the rigid fallback is tested.
uint32_t straps[4];
int strapCalls;
bool strapHeld(uint32_t id) {
    for (uint32_t s : straps)
        if (id && s == id)
            return true;
    return false;
}
uint64_t carModel;
V mountRotation;
float groundBias;
uint32_t factoryTracker{}, secondFactoryTracker{};
bool trackedCarAlarm{};
alignas(16) unsigned char joints[4][256]{};
bool nativePins=false;
bool ropesReady{};
bool simulateSlope{};
V tie[4]{};
int pinChecks{}, ropeChecks{};
V truckPos;
float landingZ, camber;
bool worldProbe;
int roadCalls;
uint32_t bedId;
bool largeBones{};
bool seatedProbeTest{}, ignoreDriver{};
bool levelProbe{}, sideProbe{}, loadBlocked{}, walls{};
float roof{};
BOOL installTracker(Entity h, uint32_t id) {
    assert(h == car || h == secondCar);
    (h == car ? factoryTracker : secondFactoryTracker) = id;
    return TRUE;
}
BOOL stripCargo(Entity h, uint32_t item) {
    if (h == car || h == secondCar) {
        auto &tracker = h == car ? factoryTracker : secondFactoryTracker;
        assert(tracker == item);
        tracker = 0;
    }
    return TRUE;
}
int readParts(Entity h, uint32_t *ids, int cap) {
    assert(h == truck && cap >= 1);
    ids[0] = bedId;
    return 1;
}
char lastMessage[256];
V origin, rot, carAt, probeStart;
bool shapedBed;
alignas(64) unsigned char poses[48 + 96 * 4 + 4 * 4 + 4]{}, alt[sizeof poses]{}, rigHeader[0x1e0]{},
    altHeader[0x1e0]{};
bool alternate{};
bool bindPose(Entity h, unsigned char *&rig, unsigned char *&data, int &total, int &mapped) {
    assert(h == truck || h == car);
    rig = (alternate || h == car) ? altHeader : rigHeader;
    data = (alternate || h == car) ? alt : poses;
    total = mapped = 4;
    memcpy(rig, &data, sizeof data);
    memcpy(rig + 0x1d4, &total, 4);
    memcpy(rig + 0x1d8, &mapped, 4);
    return true;
}
BOOL readPose(const void *p, void *outp, size_t n) {
    auto start = alternate ? alt : poses;
    assert(p >= start && static_cast<const unsigned char *>(p) + n <= start + sizeof poses);
    memcpy(outp, p, n);
    return true;
}
float hoodAngle;
bool acceptHood, broken;
int hoodTasks, hinges;
unsigned leverDict{}, leverClip{};
int plays{}, turns{};
bool loadedAnim{};
void init(uint64_t id) {
    fn = id;
    count = 0;
    memset(out, 0, sizeof out);
}
void push(uint64_t x) {
    assert(count < 32);
    args[count++] = x;
}
template <class T> T arg(int i) {
    T v;
    memcpy(&v, args + i, sizeof v);
    return v;
}
template <class T> uint64_t *result(T t) {
    memcpy(out, &t, sizeof t);
    return out;
}
V world(V p, float z) {
    return {p.x * cosf(z) - p.y * sinf(z), p.x * sinf(z) + p.y * cosf(z), p.z + 0.8f};
}
uint64_t *invoke();
// Tracked cargo always uses the rigid mount, other cars only off the sliding bed.
bool rigidAllowed();
void notify(const char *msg) {
    snprintf(lastMessage, sizeof lastMessage, "%s", msg);
}
BOOL spawn(uint64_t key, V p, Entity *h) {
    assert(key == 0xe402052cd5382ef2ull);
    ++spawns;
    present = true;
    origin = p;
    *h = sheet;
    return TRUE;
}
void reset() {
    levelProbe = loadBlocked = walls = false;
    roof = 0;
    shapedBed = false;
    sheetVisible = onSurface = hideMiss = transparent = false;
    oldSupport = ignoreSheet = false;
    rigid = trackStatic = trackCollisionOff = false;
    rigidCalls = strapCalls = 0;
    strapsReady = false;
    memset(straps, 0, sizeof straps);
    carModel = 99;
    groundBias = 0;
    driver = truck;
    yaw = angle = velocity = carSpeed = carYaw = 0;
    deck = 1.05f;
    carWidth = 1.85f;
    carLength = 4.f;
    present = attached = collision = refuse = misaligned = false;
    truckPos = {};
    landingZ = camber = 0;
    roadCalls = 0;
    parkedTruck = obstacle = noRoad = original = ignoreCar = false;
    bedId = 0xa79ac7f1;
    rayHit = true;
    spawns = deletes = attaches = mode = 0;
    truckModel = 0x2E5F37F8732E594Full;
}
} // namespace fake
#define spawnObject fake::spawn
#define getVehicleParts fake::readParts
#define addVehiclePart fake::installTracker
#define removeVehiclePart fake::stripCargo
#define logLine fake::notify
#define memRead fake::readPose
#include "../src/EnhancedTrucks.cpp"
namespace transport::mission {
static Entity testAssignment{};
bool usesCarrier(Entity truck) { return testAssignment.valid() && truck == testAssignment; }
}
namespace mule {
static VehicleState &fixture = trackVehicle(fake::truck);
static DeckPreview &preview = fixture.deck;
static Ramp &r = fixture.steel;
static Cargo &load = fixture.cargo;
}
namespace mule::delivery {
namespace native = vise::natives;
using transport::Site;
static bool finite(V pos) { return isfinite(pos.x) && isfinite(pos.y) && isfinite(pos.z); }
static float distance(V a, V b) { return hypotf(a.x - b.x, a.y - b.y); }
static bool dispatcherGround(V &) { return false; }
#include "../transport/TransportMarker.inc"
#include "../transport/TransportIndex.inc"
#include "../transport/TransportDispatcher.inc"
#include "../transport/TransportForecourt.inc"
}

namespace fake {
bool rigidAllowed() { return mule::trackedModel(carModel) || bedId != mule::carrierPart(truckModel); }
bool listedInteraction = false, listedTarget = false;
int filterChanges = 0;
float fill = 0.f, nativeProgress = -1.f;
int timings = 0, prompts = 0, closed = 0, grants = 0, labels = 0, blocked = 0, debounced = 0;
Hash promptLanguage = 0x08659ed8;
const char *promptText{};
bool dispatcherResponding{};
Ped dispatcherListener{};
int mapAdds{}, mapMoves{}, mapId{};
Hash mapLabel{}, mapStyle{}, mapSprite{};
V mapPos{};
bool mapOwner{}, mapReady{};
uint64_t *invoke() {
    Entity h = arg<Entity>(0);
    switch (fn) {
    case vise::natives::MAP::BLIP_ADD_FOR_COORDS:
        assert(count == 3 && !mapId);
        mapStyle = arg<Hash>(0);
        ++mapAdds;
        if (!mapReady)
            return result(-1);
        mapPos = arg<V>(1);
        mapLabel = 0;
        mapSprite = 0;
        return result(mapId = mapAdds);
    case vise::natives::MAP::SET_BLIP_SPRITE:
        assert(count == 3 && arg<int>(0) == mapId && !args[2]);
        mapSprite = arg<Hash>(1);
        return out;
    case vise::natives::MAP::_BLIP_SET_TEXT_BY_HASH:
        assert(count == 2 && arg<int>(0) == mapId);
        mapLabel = arg<Hash>(1);
        return out;
    case vise::natives::MAP::GET_BLIP_COORDS:
        assert(count == 1);
        return result(mapId && arg<int>(0) == mapId ? mapPos : V{});
    case vise::natives::MAP::DOES_BLIP_EXIST:
        assert(count == 1);
        return result(mapOwner && arg<int>(0) == mapId);
    case vise::natives::MAP::REMOVE_BLIP:
        assert(count == 1);
        if (mapOwner && *arg<int *>(0) == mapId)
            *arg<int *>(0) = mapId = 0;
        return out;
    case vise::natives::MAP::SET_BLIP_COORDS:
        assert(count == 3 && arg<int>(0) == mapId);
        mapPos = arg<V>(1);
        ++mapMoves;
        return result(true);
    case 0xBADBA0A62170658Bull:
        return result(h == car && trackedCarAlarm);
    case 0x10F7701F2CDFDC59ull:
        assert(h == car && arg<int>(2) == 0);
        return out;
    case 0x2D3301DFFC5A2B99ull:
        assert(h == car && trackedCarAlarm && args[2]);
        trackedCarAlarm = false;
        return out;
    case 0xF280EAF2AC80BB34ull:
        return result(true);
    case 0xCDE06B4B579D5D52ull:
        leverDict = arg<unsigned>(0);
        return out;
    case 0xFF64BF35D8009017ull:
        assert(arg<unsigned>(0) == leverDict);
        return result(loadedAnim);
    case 0xAC5CC2B9B89CEBAFull:
        assert(arg<unsigned>(0) == leverDict);
        leverDict = 0;
        return out;
    case 0xF53C7A8EE2256CF5ull:
        assert(h == ped && count == 5 && args[4] == 250);
        ++turns;
        return out;
    case 0xB818030E885E113Aull: {
        auto action = arg<mule::LeverClip *>(2);
        assert(h == ped && count == 3 && action->dictionary == leverDict && action->duration == 1400);
        leverClip = action->clip;
        ++plays;
        return out;
    }
    case 0x593B6EB7211B62A3ull:
        assert(h == ped && arg<unsigned>(2) == leverDict && arg<unsigned>(3) == leverClip);
        return result(true);
    case 0x0F1DF8CF8EFCEE52ull:
        assert(h == car && (attached || (!rigid && !trackStatic && !trackCollisionOff)));
        return out;
    case 0x668E1BDBC2DA5019ull:
    case 0xFD52CBFD168644A9ull:
    case 0x098A5D55219FEBD4ull:
        assert(h == truck && args[2] == 4);
        if (fn == 0x098A5D55219FEBD4ull)
            return result(hoodAngle);
        return result(fn == 0x668E1BDBC2DA5019ull || broken);
    case 0x36B0DA5231CFE40Bull: {
        auto task = arg<mule::DoorTask *>(2);
        assert(count == 5 && h == ped && task->target == truck && task->targetKind == 2 &&
               !task->action && !task->variant && args[3] == 4 && args[4] == (hoodAngle <= .12f));
        ++hoodTasks;
        return result(acceptHood);
    }
    case 0x5B98DBEDAAF31C6Dull:
    case 0xE02F15F695C3DB46ull:
        assert(h == truck && args[2] == 4 && !args[3]);
        ++hinges;
        hoodAngle = fn == 0x5B98DBEDAAF31C6Dull ? 1.f : 0.f;
        return out;
    case 0x3893EDB145357016ull:
        assert(h == truck);
        if (mule::largeCarrier(truckModel))
            return result(!largeBones ? -1 : arg<unsigned>(2) == 0x2fbe4a6fu ? 0
                                      : arg<unsigned>(2) == 0x21b09112u ? 1
                                      : arg<unsigned>(2) == 0xa4f43033u ? 2 : -1);
        return result(arg<unsigned>(2) == 0x853ffa95u   ? 0
                      : arg<unsigned>(2) == 0x3122409cu ? 1
                      : arg<unsigned>(2) == 0xa4f43033u ? 2
                                                        : -1);
    case 0xCB97E35A7D305AF1ull:
        assert(h == truck && args[2] == 1);
        return result(V{});
    case 0x8BA6C1B45C849525ull:
        return result(args[0] == 0x612277d7u || args[0] == mule::labelHash("INTERACT_CLOSE", true));
    case vise::natives::LOCALIZATION::GET_CURRENT_LANGUAGE:
        return result(promptLanguage);
    case mule::rampText::SetInteractionText:
        assert(count == 2 && args[0] == 73);
        promptText = arg<const char *>(1);
        return out;
    case vise::natives::PED::_GET_IS_PED_SAYING_HELLO_TO_PED:
        assert(count == 4 && h == truck && arg<Ped>(2) == dispatcherListener);
        return result(dispatcherResponding);
    case 0x80354D9FD1E3C19Full: {
        assert(count == 11 && args[0] == 0x86466347 && !args[1] && !args[2] && arg<Entity>(3) == truck);
        V p = arg<V>(5);
        if (prompts < 3)
            assert(p.y == mule::steelControlY && p.z == 0 && p.x == (prompts == 0 ? -1.28f : 1.28f));
        else if(prompts==3)
            assert(p.x == -1.024f && fabsf(p.y - 2.302f) < .0001f && p.z == .523f);
        else
            assert(p.y==mule::deckControlY() && p.x==1.28f);
        assert(args[7] && !args[8] && !args[9] && !args[10]);
        ++prompts;
        return result(73);
    }
    case 0xF634C00BC3BB6355ull:
        assert(count == 2 && args[0] == 73 && args[1] == 800);
        ++timings;
        return out;
    case 0xBF38FE57EEE3BFBEull:
        assert(count == 1 && args[0] == 73);
        return result(nativeProgress);
    case 0x45D685814FA02FECull:
        assert(count == 2 && args[0] == 73);
        fill = arg<float>(1);
        return out;
    case 0x6377BDA09140EF83ull:
        assert(args[0] == 73 &&
               args[1] == mule::labelHash(prompts == 3 ? "INTERACT_CLOSE" : "INTERACT_OPEN", true));
        ++labels;
        return out;
    case 0xCFA33217B89C90E4ull:
        assert(args[0] == 73 && args[1] == mule::labelHash("PRIORITY_HIGH", true));
        return out;
    case 0x1E2183CFA8476A5Bull:
        assert(count == 1 && args[0] == 73 && labels == prompts);
        ++grants;
        return out;
    case 0xBF3072E0CFFAE89Eull:
    case 0x127634E91716C1A1ull:
    case 0xBBCAC00C33D6CC3Cull:
        assert(args[0] == 73);
        return result(true);
    case 0x00F6E2618E1D85F7ull:
        assert(count == 1 && args[0] == 73);
        ++closed;
        return out;
    case 0xF863094301664992ull:
        assert(count == 3 && !args[0] && args[1] == 0xCEFD9220 && !args[2]);
        ++blocked;
        return out;
    case 0xDD8467BEF78551EAull:
        assert(count == 2 && !args[0] && args[1] == 0xCEFD9220);
        ++debounced;
        return out;
    case 0x26A8372BB81C7A4Full:
        return result(4);
    case mule::DeckGuard::HasInteraction:
    case mule::DeckGuard::HasTarget:
        assert(count == 3 && args[0] == 4 && arg<Entity>(1) == car);
        return result(fn == mule::DeckGuard::HasInteraction ? listedInteraction : listedTarget);
    case mule::DeckGuard::SetInteraction:
    case mule::DeckGuard::SetTarget:
        assert(count == 4 && args[0] == 4 && arg<Entity>(1) == car);
        ++filterChanges;
        (fn == mule::DeckGuard::SetInteraction ? listedInteraction : listedTarget) = !!args[3];
        return out;
    case 0x6471F11FF69D8A77ull:
        return result(ped);
    case 0xE5D157829F6B52FEull:
        return result(driver);
    case 0x9C8175D8D69C4A3Eull:
        return result(h == driver ? ped : Entity{});
    case 0xD1F0E9882BD42914ull:
        return result(h.valid() && (h != sheet || present));
    case 0x6DEF2C9A2589560Cull:
        if (h == secondTruck)
            return result(mule::MB210);
        return result(h == truck ? truckModel : h == sheet ? mule::Steel : carModel);
    case 0x75A99B7EA928EC77ull:
        return result(h == car && (attached || rigid) ? truck : Entity{});
    case 0xA03313B33C26950Bull:
        return result(h == car || h == truck);
    case 0xD972C27B2C02FCC7ull:
        assert(h == truck);
        return result(original);
    case 0xC0A55E5736330E13ull:
        assert(original && h == truck);
        return result(car);
    case 0x5ACC207E04945AEFull:
        return result(h == truck ? velocity : carSpeed);
    case 0x91D0AAF83DCF226Aull:
        return result(h == truck || h == ped ? yaw : carYaw);
    case 0x2FAB58182347222Aull: {
        bool isTruck = args[0] == truckModel;
        float w = isTruck ? 2.1f : carWidth,
              l = isTruck ? (truckModel == mule::Benson ? 4.2f : truckModel == mule::MB210 ? 4.03f : 3.1f)
                          : carLength * .5f;
        *arg<V *>(1) = {-w / 2, -l, -0.8f};
        *arg<V *>(2) = {w / 2, l, 2};
        return out;
    }
    case 0x4F1ED7B7E7660CD7ull: {
        V p = arg<V>(2);
        if (h == ped)
            return result(world(p, yaw));
        if (h == truck) {
            auto pt = world(p, yaw);
            pt.x += truckPos.x;
            pt.y += truckPos.y;
            pt.z += truckPos.z;
            return result(pt);
        }
        if (h == car && simulateSlope) {
            mule::Pose at{};
            float c = cosf(carYaw), s = sinf(carYaw);
            at.p = {p.x * c - p.y * s + .25f, p.x * s + p.y * c - 2.7f, p.z + .9f};
            return result(mule::roll(at, {0, -3.46f, -.09f}, 1).p);
        }
        if (h == car && strapsReady) { // Real points on the car, for the strap ends.
            const float sign = cosf(carYaw) < 0 ? -1.f : 1.f;
            return result(V{carAt.x + p.x * sign, carAt.y + p.y * sign, carAt.z + p.z + .8f});
        }
        if (h == car)
            return result(world(carAt, yaw));
        assert(h == sheet);
        float x = p.x * cosf(rot.y) + p.z * sinf(rot.y);
        float zr = -p.x * sinf(rot.y) + p.z * cosf(rot.y);
        float y = p.y * cosf(rot.x) - zr * sinf(rot.x), z = p.y * sinf(rot.x) + zr * cosf(rot.x);
        return result(V{origin.x + x * cosf(rot.z) - y * sinf(rot.z),
                        origin.y + x * sinf(rot.z) + y * cosf(rot.z),
                        origin.z + z + (misaligned ? 0.6f : 0)});
    }
    case 0xD3651963B68394E5ull:
        if (h == truck && strapsReady) {
            const auto p = arg<V>(2);
            return result(V{p.x, p.y, p.z - .8f});
        }
        if (h == truck && oldSupport && arg<V>(2).y == origin.y)
            return result(V{origin.x, origin.y, origin.z - .8f});
        if (h == truck && simulateSlope)
            return result(arg<V>(2));
        if (h == car) {
            auto p = arg<V>(2);
            float sign = cosf(carYaw) < 0 ? -1.f : 1.f;
            return result(V{p.x * sign, (p.y + 2.67f) * sign, p.z - 1.79f});
        }
        if (h == truck && attached && (mule::preview.active() || original) && arg<V>(2).y != 0)
            return result(V{0, -2.67f, .99f});
        if (h == sheet) {
            auto p = arg<V>(2);
            float x = p.x - origin.x, y = p.y - origin.y, z = p.z - origin.z;
            float u = x * cosf(rot.z) + y * sinf(rot.z), v = y * cosf(rot.z) - x * sinf(rot.z);
            assert(fabsf(rot.y) < .001f);
            return result(V{u, v * cosf(rot.x) + z * sinf(rot.x), z * cosf(rot.x) - v * sinf(rot.x)});
        }
        return result(carAt);
    case 0x9CE61954D5D63565ull:
        *arg<float *>(2) = arg<V>(0).y < -8.f ? landingZ : groundBias;
        return result(!noRoad);
    case 0x5CE1AA79C886F927ull:
        worldProbe = arg<int>(4) == 1;
        ignoreDriver = arg<Entity>(5) == ped;
        probeStart = arg<V>(0);
        levelProbe = hypotf(arg<V>(2).x - probeStart.x, arg<V>(2).y - probeStart.y) > .1f;
        sideProbe = fabsf(arg<V>(2).x - probeStart.x) > .1f;
        ignoreCar = arg<Entity>(5) == car;
        ignoreSheet = arg<Entity>(5) == sheet;
        return result(rayHit ? 1 : 0);
    case 0xAEF704E212175383ull:
        if (worldProbe) {
            ++roadCalls;
            *arg<int *>(1) = !noRoad;
            *arg<Entity *>(4) = {};
            arg<V *>(2)->z = landingZ + camber * probeStart.x;
            return result(2);
        }
        if (levelProbe) {
            *arg<int *>(1) = loadBlocked || (walls && sideProbe);
            return result(2);
        }
        if (roof > 0 && probeStart.z > roof) {
            *arg<int *>(1) = 1;
            *arg<Entity *>(4) = truck;
            arg<V *>(2)->z = roof;
            return result(2);
        }
        if (seatedProbeTest && driver == truck && (ignoreDriver || fabsf(probeStart.x) < .15f))
            return result(2);
        if (oldSupport && present && collision && !ignoreSheet && probeStart.y < -3.5f) {
            *arg<int *>(1) = 1;
            *arg<Entity *>(4) = onSurface && probeStart.x > .5f ? car : sheet;
            arg<V *>(2)->z = 1.33f;
            return result(2);
        }
        if (present && collision && mule::preview.support.sheet == sheet) {
            if (!onSurface && hideMiss && !sheetVisible)
                return result(2);
            float ahead =
                -(probeStart.x - origin.x) * sinf(rot.z) + (probeStart.y - origin.y) * cosf(rot.z);
            assert(fabsf(ahead / cosf(rot.x)) < 3.36f);
            *arg<int *>(1) = 1;
            *arg<Entity *>(4) = onSurface && !ignoreCar ? car : sheet;
            arg<V *>(2)->z =
                origin.z + ahead * tanf(rot.x) + .045f / cosf(rot.x) + (onSurface ? 1.f : 0.f);
            return result(2);
        }
        if (!driver.valid() && !parkedTruck && !mule::r.truck.valid()) {
            *arg<int *>(1) = 1;
            arg<V *>(2)->z = obstacle ? 1.4f : 0.f;
            return result(2);
        }
        *arg<int *>(1) = 1;
        if (shapedBed) {
            if (probeStart.y < -5.78f + .02f * probeStart.x) {
                arg<V *>(2)->z = 0;
                return result(2);
            }
            *arg<Entity *>(4) = truck;
            arg<V *>(2)->z = deck + .04f * probeStart.x;
            return result(2);
        }
        if (original && !ignoreCar) {
            *arg<Entity *>(4) = car;
            arg<V *>(2)->z = 2.42f;
            return result(2);
        }
        *arg<Entity *>(4) = truck;
        arg<V *>(2)->z = deck - (mode == 1 ? 3.5f : mode == 2 ? -3.5f : 0) * sinf(angle);
        return result(2);
    case 0xD4D958DC886674C1ull:
        return result(mode ? angle : 3.4e38f);
    case 0xE385B1084ABE6B63ull:
        angle = arg<float>(3);
        return out;
    case 0xE6589CA2122D5D42ull:
    case 0x2EC822AA99C53D68ull:
        return out;
    case 0x0121BBE16337CEB2ull:
        rot = arg<V>(2);
        return out;
    case 0x53E25C7ADC65CCAEull:
        origin = arg<V>(2);
        return out;
    case vise::natives::ENTITY::IS_ENTITY_STATIC:
        assert(h == car && rigidAllowed());
        return result(trackStatic);
    case vise::natives::ENTITY::SET_ENTITY_DYNAMIC:
        assert(h == car && rigidAllowed() && count == 3);
        trackStatic = !args[2];
        return out;
    case 0xF6BAC47309907DF6ull:
        if (h == car) {
            assert(rigidAllowed() && count == 5);
            trackCollisionOff = !args[2];
            return out;
        }
        assert(h == sheet);
        collision = args[2];
        return out;
    case 0x37B27ED0E86B4B03ull:
        assert(h == sheet);
        sheetVisible = args[2];
        return out;
    case 0xE2618458F20896D4ull:
        assert(h == sheet && !args[2]);
        transparent = true;
        return out;
    case 0xB050D415E44AFE9Dull:
        assert(h == sheet);
        return result(transparent ? 0 : 255);
    case 0x294E68AB82610485ull:
        assert(h == sheet);
        return out;
    case 0x7DDC3C721FC840F9ull:
        assert(h == sheet || (h == car && rigid && args[4] &&
               (arg<Entity>(2) == truck || arg<Entity>(2) == sheet)));
        return out;
    case 0xF0BA562555D0522Cull:
        return result(h == car ? trackCollisionOff : !collision);
    case 0x78DD3D9C6CE6EBD9ull:
        assert(*arg<Entity *>(0) == sheet);
        present = false;
        ++deletes;
        return out;
    case 0x40A63F48119529C5ull:
        return result(attached || rigid);
    case 0x54F86920946442C7ull:
        assert(h == car && arg<Entity>(2) == truck && count == 14 && arg<int>(4) == -1);
        assert(!args[9] && !args[10] && !args[11] && !args[12] && args[13] == 2 && !attached);
        ++rigidCalls;
        if (!refuse) {
            rigid = true;
            carAt = arg<V>(5);
            mountRotation = arg<V>(7);
        }
        return out;
    case 0x4071352C9B321629ull:
        assert(h == car && count == 4 && rigid);
        rigid = false;
        return out;
    case 0xC6FD67CD328ED51Cull:
        assert(h == car && count == 2 && attached);
        attached = false;
        return out;
    case 0x239E7047ECACEBD3ull:
        assert(h == car && arg<Entity>(2) == truck && count == 5 && arg<int>(4) == -1);
        ++attaches;
        attached = !refuse;
        return out;
    case 0x4A445400B6B64704ull:
        assert(h == car);
        if (attached)
            *arg<Entity *>(2) = truck;
        return result(attached);
    case 0x1248DF544D54C642ull:
        return result(h == truck && arg<Entity>(2) == car && attached);
    case vise::natives::PHYSICS::_CONSTRAIN_ENTITY_TO_ENTITY: {
        struct Seen {
            const unsigned char *type;
            Entity truck;
            V onTruck, onCar;
            int bones[2];
            float strength, length;
        };
        const auto address = arg<const Seen *>(2);
        Seen s;
        memcpy(&s, address, sizeof s);
        assert(h == car && count == 3 && (uintptr_t(address) & 15) == 8 && s.truck == truck);
        assert(s.type[0x70] == 0x40 && !s.type[0x71] && s.bones[0] == -1 && s.bones[1] == -1);
        assert(s.length < 0 && s.strength > 0);
        // Outward and down on every corner of the car.
        const V from{carAt.x + s.onCar.x * (cosf(carYaw) < 0 ? -1.f : 1.f),
                     carAt.y + s.onCar.y * (cosf(carYaw) < 0 ? -1.f : 1.f), carAt.z + s.onCar.z};
        assert((s.onTruck.x - from.x) * (from.x - carAt.x) > 0 && (s.onTruck.y - from.y) * (from.y - carAt.y) > 0);
        assert(s.onTruck.z < from.z);
        uint32_t id = 0;
        if (!refuse)
            for (uint32_t &slot : straps)
                if (!slot) {
                    id = slot = 0x10000u + uint32_t(++strapCalls);
                    break;
                }
        return result(id);
    }
    case vise::natives::PHYSICS::_REMOVE_CONSTRAINT:
        for (uint32_t &slot : straps)
            if (slot == arg<uint32_t>(0))
                slot = 0;
        return out;
    case 0x6B68FAC1EAB5C3ADull:
        return result(h == car && arg<Entity>(2) == truck && (rigid || attached));
    default:
        printf("Unexpected native %llx\n", (unsigned long long)fn);
        assert(false);
        return out;
    }
}
} // namespace fake
using namespace fake;
using namespace mule;
static void step(int n = 1, Command cmd = None) {
    for (int i = 0; i < n; i++)
        if (i == 0 && cmd != None)
            steelCommand(.05f, cmd, r.truck.valid() ? r.truck : Entity{});
        else
            frame(r, load, .05f, None);
}
static void start() {
    reset();
    fixture.key = truckModel;
    r = {};
    load = {};
    lastBenson = {};
}
static void approach() {
    driver = car;
    carAt = {0, -6, 0};
    step(4);
    carAt = {0, -1.2f, 0.84f};
}
static void testDock() {
    namespace dock = cabDock;
    static dock::Key keys[] = {{0xa395b45a, 0}, {0xacac4f74, 0}};
    static dock::Menu input{};
    input.count = 2;
    input.items = 5;
    input.rows[0] = {keys, 1, 0, 3, 1, 0, 0};
    input.rows[1] = {keys + 1, 2, 3, 2, 4, 0, 1};
    static int countSeen, forwarded, current;
    dock::enabled = true;
    dock::list = [](const Entity *, void *out) { dock::makeMenu(&input, out, out, nullptr); };
    dock::build = [](const dock::Menu *m, void *, void *, const void *) {
        countSeen = m->count;
        if (m == &input)
            return;
        assert(m->count == 3 && !memcmp(m->rows, input.rows, 2 * sizeof(dock::Row)));
        auto row = m->rows[2];
        assert(row.key->id == dock::action && row.count == 2 && row.first == 5 && m->items == 7);
        const auto *up = m->options[row.first], *down = m->options[row.first+1];
        assert(up->iconLow == 0x50ad07cf && up->iconHigh == 0x8f08a364 && !up->texture);
        assert(down->iconLow == 0x0c28fac7 && down->iconHigh == 0x9938b082 && !down->texture);
        current = row.current - row.first;
        assert(m->options[row.current]->id == (current ? dock::lowered : dock::raised));
    };
    dock::choose = [](const Entity *, int, int, int) { ++forwarded; };
    dock::localize = [](void *out, unsigned, unsigned id, void *) {
        *static_cast<unsigned *>(out) = id;
        return out;
    };
    unsigned id{};
    dock::identify(truck);
    dock::readList(&car, &id);
    assert(countSeen == 2);
    dock::readList(&truck, &id);
    dock::textForRow(&id, 0, dock::action, nullptr);
    assert(id == dock::title && countSeen == 3 && !current && input.count == 2);
    dock::textForRow(&id, 0, dock::action, nullptr);
    assert(id == dock::action);
    dock::confirm(&truck, 1, 1, 1);
    dock::confirm(&car, 2, 1, 1);
    dock::confirm(&truck, 2, 1, 2);
    assert(forwarded == 3);
    auto select = [](int desired) {
        dock::confirm(&truck, 2, desired, 1);
        dock::confirm(&truck, 2, desired, 1);
        dock::process();
        dock::process();
    };
    select(1); // no driver
    assert(!preview.active());
    driver = truck;
    velocity = 3;
    select(1);
    assert(!preview.active());
    velocity = 0;
    r.mode = Ready;
    select(1);
    assert(!preview.active());
    r.mode = Idle;
    select(1);
    assert(preview.active() && !turns);
    select(0);
    assert(!preview.closing);
    for (int i = 0; i < 70; ++i)
        preview.tick(load, .05f);
    dock::process();
    dock::readList(&truck, &id);
    assert(current == 1 && preview.support.verified);
    onSurface = true;
    select(0);
    assert(!preview.closing);
    onSurface = false;
    select(0);
    assert(preview.closing && !turns && forwarded == 3);
    for (int i = 0; i < 70; ++i)
        preview.tick(load, .05f);
    assert(!preview.active());
    keys[0].id = 0x12345678;
    dock::readList(&truck, &id);
    assert(countSeen == 2 && dock::state.slot == -1);
    keys[0].id = dock::action;
    dock::readList(&truck, &id);
    assert(countSeen == 2 && dock::state.slot == -1);
    keys[0].id = 0xa395b45a;
    input.items = 127;
    dock::readList(&truck, &id);
    assert(countSeen == 2);
    input.items = 5;
    bedId = 0;
    dock::identify(truck);
    dock::readList(&truck, &id);
    assert(countSeen == 2);
    bedId = 0xe5ad64b7;
    dock::enabled = false;
    driver = {};
    spawns = deletes = 0;
    puts("PASS driver Dock append, stock controls, title, duplicate, motion, occupied bed and stow");
}
static void testBuckMe() {
    using namespace transport::bank;
    Payment tx{};
    int calls = 0;
    int64_t balance = 570;
    auto read = [&](bool refresh) {
        assert(refresh == (tx.state == State::Submitted));
        return balance;
    };
    auto book = [&](int amount) {
        ++calls;
        return Booking{State::Submitted, amount};
    };
    assert(!tx.start(0, false) && !tx.start(-1, false));
    assert(tx.start(testAmount, true) && tx.tick(0.f, read, book));
    assert(!tx.start(testAmount, true) && !tx.tick(1.f, read, book) && calls == 1);
    balance += 100;
    assert(tx.tick(1.f, read, book) && tx.state == State::Confirmed && tx.after == 670);
    assert(!tx.tick(1.f, read, book) && calls == 1);
    puts("PASS BuckMe test deposit +100, double click and delayed balance confirmation");

    transport::Order job;
    job.begin();
    job.initial = {1.f, 1.f, true};
    job.lowest = {.95f, 1.f, true};
    job.settle();
    assert(job.due == 965 && tx.start(job.due, false));
    balance = -1;
    assert(!tx.tick(1.f, read, book) && calls == 1);
    balance = 0;
    assert(!tx.tick(1.f, read, [](int) { return Booking{State::Waiting}; }));
    assert(tx.tick(1.f, read, book) && tx.submitted == 965 && calls == 2);
    balance = 965;
    assert(tx.tick(1.f, read, book) && tx.state == State::Confirmed && !tx.test);
    puts("PASS BuckMe delivery pays 965 after 35 damage, retries only before booking");

    assert(tx.start(1000, false));
    assert(tx.tick(0.f, read, [](int) { return Booking{State::Submitted, 45}; }));
    balance += 45;
    assert(tx.tick(1.f, read, book) && tx.state == State::Confirmed && tx.due - tx.submitted == 955);
    for (auto st : {State::Full, State::Refused, State::Unavailable, State::Unverified}) {
        assert(tx.start(1000, false));
        assert(tx.tick(1.f, read, [=](int) { return Booking{st}; }) && tx.state == st && !tx.busy());
    }
    assert(tx.start(1000, false) && tx.tick(0.f, read, book));
    balance += 999;
    assert(tx.tick(9.f, read, book) && tx.state == State::Unverified);
    assert(!tx.tick(9.f, read, book) && calls == 3);
    puts("PASS BuckMe partial credit, full account, refusal, timeout and no duplicate booking");
}

static void testTransportOrders() {
    using transport::Footprint;
    using transport::Health;
    using transport::Observation;
    using transport::Order;
    using transport::Phase;
    Footprint standard{-1.2f, 1.2f, -4.0f, 3.0f};
    Footprint large{-1.6f, 1.6f, -5.7f, 4.5f};
    const Footprint behind{-1.f, 1.f, -9.5f, -5.f};
    assert(behind.clears(standard, .25f) && !behind.clears(large, .25f));
    standard.include(-1.4f, -7.9f);
    standard.include(1.4f, -7.9f);
    assert(!behind.clears(standard, .25f));
    const Footprint clearBehind{-1.f, 1.f, -12.8f, -8.2f};
    assert(clearBehind.clears(standard, .25f));
    puts("PASS transport clearance follows carrier and deployed ramp dimensions");

    Order order;
    Observation view{};
    view.truckPresent = view.atPickup = true;
    assert(order.begin() && !order.begin());
    order.update(view, .25f);
    assert(order.phase == Phase::Pickup);

    view.cargoPresent = true;
    view.health = {.9f, .8f, true};
    order.update(view, .25f);
    assert(order.phase == Phase::Loading);
    view.stowed = true;
    order.update(view, .25f);
    assert(order.phase == Phase::Loading);
    view.linked = true;
    view.stowed = false;
    order.update(view, .25f);
    assert(order.phase == Phase::Loading);
    view.stowed = true;
    order.update(view, .25f);
    assert(order.phase == Phase::Hauling);

    view.atPickup = view.linked = false;
    view.health = {.8f, .6f, true};
    order.update(view, .25f);
    assert(order.phase == Phase::Reload);
    view.linked = true;
    view.health = {1.f, 1.f, true}; // Repairs preserve the incidental damage.
    order.update(view, .25f);
    assert(order.phase == Phase::Hauling);
    view.atDrop = true;
    order.update(view, .75f);
    assert(order.phase == Phase::Hauling);
    order.update(view, .25f);
    assert(order.phase == Phase::Unloading);

    view.linked = false;
    order.update(view, .25f);
    assert(order.phase == Phase::Reload && !order.due);
    view.linked = true;
    order.update(view, .25f);
    order.update(view, 1.f);
    assert(order.phase == Phase::Unloading);
    view.linked = view.stowed = false;
    view.lowered = view.inDeliveryBay = view.playerDrivingCargo = true;
    order.update(view, 1.f);
    assert(order.phase == Phase::Unloading && order.released && !order.due);

    view.offDeck = true;
    view.health = Health{};
    order.update(view, 1.f);
    assert(order.phase == Phase::Unloading && !order.due);
    view.health = {.75f, .8f, true}; // New body damage on the way down the ramp.
    order.update(view, 1.f);
    assert(order.phase == Phase::Delivered && order.deduction == 165 && order.due == 835);
    order.update(view, 2.f);
    assert(order.due == 835 && order.id == 1);

    assert(order.begin() && order.id == 2 && !order.due);
    view.atPickup = true;
    view.health = {.6f, .7f, true}; // Worn at pickup, delivered in the same condition.
    order.update(view, .25f);
    view.linked = view.stowed = true;
    order.update(view, .25f);
    order.update(view, 1.f);
    view.linked = view.stowed = false;
    order.update(view, 1.f);
    assert(order.phase == Phase::Delivered && order.due == 1000);

    assert(order.begin());
    order.update(view, .25f);
    view.cargoPresent = false;
    order.update(view, 3.f);
    assert(order.phase == Phase::Loading);
    view.cargoPresent = true;
    order.update(view, .25f);
    view.cargoPresent = false;
    order.update(view, 3.f);
    assert(order.phase == Phase::Loading);
    order.update(view, 1.f);
    assert(order.phase == Phase::Failed && !order.due);

    assert(order.begin());
    view.cargoPresent = view.cargoDestroyed = true;
    order.update(view, .25f);
    assert(order.phase == Phase::Failed && !order.due);
    assert(order.begin());
    order.cancel();
    order.update(view, 1.f);
    assert(order.phase == Phase::Cancelled && !order.due);
    puts("PASS transport pickup, secured loading, detachment recovery, guarded unload, damage payout, retry and cancellation");
}

struct ActivityFixture {
    using Ptr = uintptr_t;
    using Row = mule::delivery::activityIndex::Row;
    alignas(8) unsigned char mem[0xA000]{};
    Ptr next{0xb00};
    unsigned refreshes{};
    bool refuse{}, refuseRow{};
    template<class T> bool read(Ptr a, T &value) {
        assert(a + sizeof value <= sizeof mem);
        memcpy(&value, mem + a, sizeof value);
        return true;
    }
    bool write(Ptr a, const void *data, size_t size) {
        assert(a + size <= sizeof mem);
        memcpy(mem + a, data, size);
        return true;
    }
    Ptr ptr(Ptr a) { Ptr val; read(a, val); return val; }
    unsigned word(Ptr a) { unsigned val; read(a, val); return val; }
    Hash kind(Ptr a) { return word(ptr(a) + 24); }
    unsigned owner{7};
    mule::delivery::activityIndex::Lookup stage{};
    Ptr source() {
        return mule::delivery::activityIndex::resolve(*this, 0x2000, 0x3000, owner, 0x400, stage);
    }
    template<class T> void put(Ptr a, T val) { write(a, &val, sizeof val); }
    Ptr row(unsigned i) { return ptr(ptr(0x8200 + 56 + 24 * i) + 8); }
    Ptr makeRow(Ptr type) {
        if (refuse || (refuseRow && type == 0x800)) return 0;
        auto r = next; next += sizeof(Row); put(r, type); return r;
    }
    unsigned failOnce{};
    bool install(Ptr a, Ptr val) {
        if (a == failOnce) { failOnce = 0; return false; }
        put(a, val); return true;
    }
    unsigned total{21};
    int focus{3};
    void render(unsigned first = 0) {
        assert(total == word(0x7118) && total == word(0x7218));
        ++refreshes;
        put(0x514, 18u); put(0x518, Ptr(0x9800)); put(0x534, focus);
        put(0x308, Ptr(0x9600)); put(0x310, 18u); put(0x9608, 18u);
        for (unsigned i = 0; i < 18; ++i) {
            const auto j = i + first;
            assert(j < total && word(0x8028 + 4 * j) == j && word(0x8128 + 4 * j) == j);
            const auto obj = row(j);
            put(0x9628 + 8 * i, obj);
            put(0x9820 + 0x30 * i, word(obj + 12));
        }
    }
    mule::delivery::activityIndex::Change refresh(int wanted) {
        using namespace mule::delivery::activityIndex;
        Snapshot s;
        if (!inspect(*this, wanted, s) || s.count != total) return Change::None;
        auto result = sync(*this, wanted, s, total, focus);
        if (result == Change::Added || result == Change::Removed) render();
        return result;
    }
    explicit ActivityFixture(unsigned rowCount = 21) : total(rowCount) {
        // Registered UI source in group 0, slot 1. The adjacent deleted
        // binding retains the same key and must never be dereferenced.
        put(0x2000, 2u); put(0x2008, Ptr(0x2100));
        put(0x2100, 0x808053feu); put(0x2110, 0x2E7CBED6u);
        put(0x2128, 0x2E7CBED6u); put(0x2130, Ptr(0x2400));
        put(0x28c0, 0xb0003c52u); put(0x28c4, 7u); put(0x28c8, 0x057EC478u);
        put(0x4610, Ptr(0x4800)); put(0x4618, 1024u); put(0x461c, 8u);
        put(0x4800 + 965 * 8, Ptr(0x0100000000000100ull));
        put(0x228, Ptr(0x250)); put(0x278, Ptr(0x100));
        put(0x100, Ptr(0x600)); put(0x618, 0x057EC478u);
        put(0x118, 0x573A3700u); put(0x128, Ptr(0x200));
        put(0x200, Ptr(0x620)); put(0x638, 0x06B581ACu);
        put(0x208, Ptr(0x400)); put(0x210, Ptr(0x300));
        put(0x300, Ptr(0x640)); put(0x658, 0x937D990Fu);
        put(0x400, Ptr(0x660)); put(0x678, 0x4EAF4AFEu);
        put(0x514, 3u); put(0x520, 0x2E7CBED6u); put(0x534, 2u);
        put(0x718, 0xE4BF15E8u); put(0x818, 0x3529322Bu); put(0x870, 40u);
        put(0x918, 0x92918902u); put(0xA18, 0xF22A9866u);
        put(0x110, Ptr(0x7000)); put(0x218, Ptr(0x7000));
        put(0x7000, Ptr(0x7400)); put(0x7418, 0xE8802125u);
        put(0x7030, Ptr(0x7300)); put(0x7300, Ptr(0x7800)); put(0x7818, 0xCED72472u);
        put(0x7020, Ptr(0x7100)); put(0x7028, Ptr(0x7200));
        put(0x7100, Ptr(0x7500)); put(0x7518, 0xCC69351Eu);
        put(0x7200, Ptr(0x7600)); put(0x7618, 0x3B920CF0u);
        put(0x7108, Ptr(0x8000)); put(0x7114, total); put(0x7118, total);
        put(0x7208, Ptr(0x8100)); put(0x7210, Ptr(0x8200)); put(0x7218, total);
        put(0x7220, ~0u); put(0x7718, 0x3300F2B0u); put(0x7770, 16u);
        for (unsigned a : {0x8000u, 0x8100u, 0x8200u}) {
            put(a, Ptr(0x700)); put(a + 8, a == 0x8000 ? 32u : 37u);
            put(a + 16, Ptr(a == 0x8200 ? 24 : 4));
        }
        for (unsigned i = 0; i < 37; ++i) put(0x8128 + 4 * i, ~0u);
        for (unsigned i = 0; i < total; ++i) {
            const bool heading = i == 2 || i == 7 || i == 10 || i == 12 || i == 14 || i == 16 || i == 19;
            const auto r = makeRow(i == 0 || i == 17 ? 0x800 : heading ? 0x900 : 0xA00);
            const auto wrapper = makeRow(0x7700);
            const unsigned layout = i == 0 || i == 17 ? 0xF88D8992u : heading ? 0x7A5C560Du : 0x994B3E98u;
            put(wrapper + 8, r); put(wrapper + 16, layout); put(r + 12, layout);
            put(0x8028 + 4 * i, i); put(0x8128 + 4 * i, i);
            put(0x8228 + 24 * i, mule::delivery::activityIndex::Entry{i, ~0u, i, 0, wrapper});
        }
        put(0x514, 18u);
    }
};

static void testTransportActivities() {
    using namespace mule::delivery::activityIndex;
    {
        ActivityFixture race;
        race.put(0x7310, 1u);
        race.put(0x7308, uintptr_t(0x7900));
        race.put(0x7928, 0x35A03F08u); // Animal Crackers group key.
        unsigned calls{};
        for (unsigned n : {2u, 4u, 5u, 17u, 21u}) {
            const auto sub = refresh(race, 306698, n, 0, [&](unsigned rows, int focus) {
                assert(rows == n && focus == 0); ++calls;
            }, [](uintptr_t) { assert(false); });
            assert(!strcmp(sub.status, "nested list skipped") && sub.total == n);
        }
        assert(calls == 5 && !race.refreshes && race.word(0x7218) == 21);
        race.put(0x7310, 0u);
        race.put(0x918, 0x30E31F2Du);
        assert(race.refresh(306698) == Change::None && !race.refreshes);
        puts("PASS VT excludes race groups, nested headings and same-title submenus regardless of length");
    }
    for (bool complete : {false, true}) {
        ActivityFixture live(22);
        const auto last = live.row(21);
        live.put(0x138, 15u);
        unsigned calls{};
        auto reset = [&](unsigned n, int selection) {
            ++calls;
            live.focus = selection;
            live.put(0x538, n);
            if (calls <= 2) {
                assert(n == 22 && selection == (calls == 1 ? 1 : -3));
                live.total = (calls == 2 && complete) ? 22 : 18;
                live.put(0x7114, live.total); live.put(0x7118, live.total); live.put(0x7218, live.total);
            } else {
                assert(selection == 1 && n == (complete ? 23u : 22u));
                if (complete) live.total = n;
            }
            live.render(selection == -3 ? live.total - 18 : 0);
        };
        auto result = refresh(live, 306698, 22, 1, reset, [](uintptr_t addr) { assert(addr == 0x138); });
        assert(calls == 3 && live.focus == 1 && live.word(0x514) == 18);
        if (complete) {
            assert(result.slot == 2 && result.layout == markerTemplate && result.total == 23);
            assert(live.row(22) == last && live.word(0x138) == 16);
        } else {
            assert(!result.layout && live.row(21) == last && live.word(0x138) == 15);
        }
    }
    puts("PASS VT loads the native tail after 18 rows and restores focus on success or incomplete fill");
    {
        ActivityFixture live;
        // 0.9.34 saw total=21->0, window=18. The model becomes readable
        // during the original call, so exercise the production callback order.
        live.put(0x7118, 0u);
        live.put(0x7218, 0u);
        live.put(0x514, 0u);
        live.put(0x138, 14u);
        unsigned notifications{};
        auto notify = [&](uintptr_t field) { assert(field == 0x138); ++notifications; };
        auto reset = [&](unsigned n, int selection) {
            if (!live.refreshes) {
                assert(n == 21 && selection == 3 && !live.word(0x7218));
                live.put(0x7118, 21u);
                live.put(0x7218, 21u);
            }
            live.total = n;
            live.focus = selection;
            live.render();
        };
        const auto added = refresh(live, 291595, 21, 3, reset, notify);
        assert(added.loaded == 21 && added.total == 22 && added.slot == 2);
        assert(added.layout == markerTemplate && !strcmp(added.status, "VT bound"));
        assert(live.focus == 4 && live.refreshes == 2 && live.word(0x514) == 18);
        assert(live.word(0x138) == 15 && notifications == 1);
        const auto same = refresh(live, 291595, 22, -2, reset, notify);
        assert(same.layout == markerTemplate && live.refreshes == 3 && live.focus == -2);
        const auto gone = refresh(live, 0, 22, 4, reset, notify);
        assert(gone.total == 21 && live.focus == 3 && live.refreshes == 5);
        assert(live.word(0x138) == 14 && notifications == 2);
        live.put(0x118, 0u);
        assert(!refresh(live, 291595, 21, 3, reset, notify).status && live.refreshes == 6);
        assert(live.total == 21 && notifications == 2);
        puts("PASS Activities reset fills empty model before VT insert, rebind, repeat, removal and tab change");
    }
    {
        ActivityFixture blank;
        unsigned calls{};
        auto unchanged = refresh(blank, 291595, 21, -1, [&](unsigned n, int f) {
            assert(n == 21 && f == -1);
            ++calls;
            blank.put(0x7218, 0u);
        }, [](uintptr_t) { assert(false); });
        assert(!strcmp(unchanged.status, "layout mismatch after fill") && calls == 1);
        assert(!unchanged.loaded && !unchanged.layout && blank.word(0x7118) == 21);
        puts("PASS Activities still-empty model after reset stays untouched");
    }
    ActivityFixture vm;
    assert(vm.source() == 0x100 && vm.stage == Lookup::Linked);
    vm.owner = 8;
    assert(vm.refresh(12) == Change::None && vm.stage == Lookup::Owner);
    vm.owner = 7;
    vm.put(0x4618, 16u);
    assert(vm.refresh(12) == Change::None && vm.stage == Lookup::Handle);
    vm.put(0x4618, 1024u);
    vm.put(0x278, uintptr_t(0));
    assert(vm.refresh(12) == Change::None && vm.stage == Lookup::Source);
    vm.put(0x278, uintptr_t(0x100));
    vm.put(0x2100, 0x808080feu);
    assert(vm.refresh(12) == Change::None && vm.stage == Lookup::Binding);
    vm.put(0x2100, 0x808053feu);
    assert(!vm.refreshes);
    puts("PASS Activities live registry, script owner, tagged handle, stale binding and strip identity");
    uintptr_t original[21]{};
    for (unsigned i = 0; i < 21; ++i) original[i] = vm.row(i);
    vm.put(0x118, 0u);
    assert(vm.refresh(12) == Change::None && !vm.refreshes);
    vm.put(0x118, activities);
    vm.refuse = true;
    assert(vm.refresh(12) == Change::Failed && !vm.refreshes);
    vm.refuse = false;
    vm.refuseRow = true;
    assert(vm.refresh(12) == Change::Failed && !vm.ptr(0x8238 + 21 * 24));
    vm.refuseRow = false;
    vm.failOnce = 0x8238 + 9 * 24;
    assert(vm.refresh(12) == Change::Failed && vm.total == 21);
    for (unsigned i = 0; i < 21; ++i) assert(vm.row(i) == original[i]);
    vm.put(0x8128 + 21 * 4, 7u);
    assert(vm.refresh(12) == Change::Failed && !vm.refreshes);
    vm.put(0x8128 + 21 * 4, ~0u);
    assert(vm.refresh(12) == Change::Added && vm.total == 22 && vm.focus == 4);
    assert(vm.word(vm.row(2) + 32) == 12 && vm.word(vm.row(2) + 36) == 12);
    Snapshot shown;
    assert(inspect(vm, 12, shown) && shown.headings == 7 && shown.slot == 2);
    assert(descriptor(vm, shown, 12) == markerTemplate);
    assert(vm.refresh(12) == Change::None && vm.refreshes == 1);
    vm.render(4);
    assert(!descriptor(vm, shown, 12) && vm.ptr(0x9628 + 17 * 8) == original[20]);
    vm.render(1);
    assert(descriptor(vm, shown, 12) == markerTemplate);
    for (unsigned i = 0; i < 21; ++i) assert(vm.row(i + (i >= 2)) == original[i]);
    puts("PASS Activities 21 total, 18 visible, 7 headings, VT before races and original tail after scrolling");
    vm.focus = -2;
    assert(vm.refresh(45) == Change::Added && vm.focus == -2 && vm.total == 22);
    assert(inspect(vm, 45, shown) && descriptor(vm, shown, 45) == markerTemplate);
    assert(!descriptor(vm, shown, 12));
    vm.focus = 4;
    assert(vm.refresh(0) == Change::Removed && vm.total == 21 && vm.focus == 3);
    for (unsigned i = 0; i < 21; ++i) assert(vm.row(i) == original[i]);
    vm.put(original[0] + 32, 45u);
    assert(vm.refresh(45) == Change::None && vm.refresh(0) == Change::None);
    puts("PASS stock Activities list insertion, focus, deduplication, reload, rollback and removal");
}

static void testTransportDialogue() {
    const auto oldLocale = uiText::current();
    uiText::selected = uiText::Locale::ZhCn;
    transport::Dialogue talk;
    unsigned calls = 0;
    auto say = [&](const char *line, int ms) {
        assert(ms >= 2000 && strlen(line) < 192);
        if (!calls)
            assert(strstr(line, u8"门口的车") && strstr(line, u8"泥地俱乐部汽修场"));
        if (calls == 1)
            assert(strstr(line, u8"你："));
        if (calls == 2)
            assert(strstr(line, "$1000") && strstr(line, u8"车损"));
        return ++calls;
    };
    assert(!talk.tick(.1f, false, say));
    talk.start(nullptr, mule::delivery::deliveryShop(0).displayName());
    assert(talk.tick(1.f, true, say) && !calls);
    assert(talk.tick(.1f, false, say) && calls == 1);
    assert(talk.tick(4.f, false, say) && calls == 1);
    assert(talk.tick(.5f, false, say) && calls == 2);
    assert(talk.tick(2.5f, false, say) && calls == 3);
    assert(!talk.tick(5.f, false, say) && !talk.handle && calls == 3);
    for (unsigned i = 0; i < unsigned(uiText::Locale::Count); ++i) {
        uiText::selected = uiText::Locale(i);
        talk.start(nullptr, mule::delivery::deliveryShop(0).displayName());
        assert(talk.lines[0][0] && talk.lines[1][0] && strstr(talk.lines[2], "1000"));
        assert(!strchr(talk.lines[0], '%') && !strchr(talk.lines[2], '%'));
        assert(uiText::resolve(uiText::code(uiText::languages[i].region, false)) == uiText::Locale(i));
    }
    uiText::selected = oldLocale;
    puts("PASS game locale hashes and dispatch formatting in all 13 languages");
    puts("PASS Chinese dispatch dialogue waits for greeting and presents route, fare and damage terms once");
}

static void testTransportMarker() {
    using namespace mule::delivery;
    TransportMarker marker;
    const V site{-2681.1f, 4032.7f, 25.1f};
    MapRecord previous{};
    previous.pos = site;
    previous.self = 0x20000;
    previous.id = 277765;
    previous.slot = 1085;
    previous.refs = 1;
    previous.style = objectiveStyle;
    previous.label = 0x9BA1AEFE;
    previous.sprite = 0xDDFBA6AB;
    assert(previous.matches(0x20000, 1085, site));
    previous.pos.x -= .03f;
    assert(!previous.matches(0x20000, 1085, site));
    previous.pos = site;
    previous.style = 0x493FE1FE; // Stock Wyatt Motors.
    previous.sprite = 0x79B23F08;
    assert(!previous.matches(0x20000, 1085, site));
    previous.style = 0x4D53544C;
    previous.sprite = 0x4D535052;
    previous.label = dispatchTitle;
    assert(previous.matches(0x20000, 1085, site));
    previous.pending = 1;
    assert(!previous.matches(0x20000, 1085, site));
    auto dispatch = [&](uint64_t now) { marker.update(Input::Dispatch, site, 0x9BA1AEFEu, now); };
    dispatch(0);
    mapReady = true;
    dispatch(100);
    assert(mapAdds == 1 && !marker.id);
    dispatch(2500);
    assert(mapId == 2 && mapLabel == 0x9BA1AEFEu && mapPos.x == site.x && mapPos.y == site.y);
    assert(mapStyle == 0x3010C163 && mapSprite == labelHash("BLIP_MISSION_UNKNOWN", true));
    assert(strstr(lastMessage, "dispatch marker id=2"));
    dispatch(5000); // Another script sees the coords even though it does not own the marker.
    assert(mapAdds == 2);
    mapId = 0; // Save load cleared the world.
    dispatch(7500);
    assert(mapId == 3 && mapLabel == 0x9BA1AEFEu);
    marker.update(Input::Cargo, site, 0, 7600);
    assert(mapId == 3 && marker.target == Input::Dispatch);
    mapOwner = true;
    marker.update(Input::Cargo, site, 0, 7700);
    assert(mapId == 4 && !mapLabel);
    assert(mapStyle == 0x1857A152 && !mapSprite);
    marker.update(Input::Cargo, {site.x + .1f, site.y, site.z}, 0, 7800);
    assert(!mapMoves);
    marker.update(Input::Cargo, {site.x + 1.f, site.y, site.z}, 0, 7900);
    assert(mapMoves == 1 && mapPos.x == site.x + 1.f && mapAdds == 4);
    marker.update(Input::None, {}, 0, 8000);
    assert(!mapId && !marker.id);
#ifdef VISE_GAMEUI_API_VERSION
    static int styles, sprites, titles;
    auto &api = marker.offer.api;
    api.version = VISE_GAMEUI_API_VERSION;
    api.size = sizeof api;
    api.text_set = [](void *, Hash key, const char *title) {
        assert(key == labelHash("muleramp_transport_dispatch", true) && !strcmp(title, uiText::get(uiText::Id::Offer)));
        ++titles;
        return VISE_OK;
    };
    api.text_clear = [](void *, Hash key) {
        assert(!mapId && key == dispatchTitle);
        --titles;
        return VISE_OK;
    };
    api.map_sprite_add = [](void *, const vise_gameui_map_sprite_v1 *img, Hash *out) {
        assert(img->width == 128 && img->height == 128 && img->shape == VISE_GAMEUI_MAP_SPRITE_FRAME_NONE);
        assert(img->rgba && !img->rgba[3] && img->rgba[(70 * 128 + 95) * 4 + 3] == 255);
        ++sprites;
        *out = 0x4D535052;
        return VISE_OK;
    };
    api.map_style_add = [](void *, const vise_gameui_map_style_v1 *look, Hash *out) {
        assert(look->parent_style == 0x3010C163 && look->sprite == 0x4D535052 && !look->category);
        assert(look->flags == VISE_GAMEUI_MAP_STYLE_SCALE && look->scale == 1.2f);
        ++styles;
        *out = 0x12345678;
        return VISE_OK;
    };
    api.map_style_remove = [](void *, Hash style) {
        assert(!mapId && style == 0x12345678);
        --styles;
        return VISE_OK;
    };
    api.map_sprite_remove = [](void *, Hash sprite) {
        assert(!styles && sprite == 0x4D535052);
        --sprites;
        return VISE_OK;
    };
    dispatch(8100);
    assert(mapStyle == 0x12345678 && !mapSprite && mapLabel == dispatchTitle);
    mapId = 0;
    dispatch(11000);
    assert(mapStyle == 0x12345678 && mapLabel == dispatchTitle && styles == 1 && sprites == 1 && titles == 1);
    marker.update(Input::Pickup, site, 42, 11100);
    assert(mapStyle == objectiveStyle && mapLabel == 42 && !styles && !sprites && !titles);
    marker.update(Input::None, {}, 0, 11200);
    puts("PASS VT activity icon, title, reload, release and objective transition");
#endif
    puts("PASS transport map creation, retry, save reload, cross-script removal and moving cargo");
}

static void testForecourt() {
    using namespace mule::delivery;
    const Vector3 entry{10, 20, 30};
    assert(nearEntrance({25, 20, 30}, entry, false));
    assert(!nearEntrance({26, 20, 30}, entry, false));
    assert(nearEntrance({32, 20, 30}, entry, true));
    assert(!nearEntrance({33, 20, 30}, entry, true));
    assert(!nearEntrance({10, 20, 35}, entry, true));
    assert(inConversationRange({13, 24, 30}, entry));
    assert(!inConversationRange({13, 24.1f, 30}, entry));
    assert(!inConversationRange({10, 20, 33}, entry));
    puts("PASS VT short activation, exit margin, conversation and floor separation");
    CargoRequest request;
    request.submit(true);
    assert(request.finish(false, true) == CargoRequest::Result::Display);
    request.accept();
    assert(!request.pending()); // The parked car is reused.
    request.submit(true);
    request.accept(); // Greet before VISE returns the parked car.
    assert(request.pending() && request.finish(true, true) == CargoRequest::Result::Load);
    request.submit(true);
    request.accept();
    assert(request.previousOrder() && request.finish(false, true) == CargoRequest::Result::Release);
    request.submit(true);
    assert(request.finish(false, false) == CargoRequest::Result::Release);
    request.submit(false);
    assert(request.finish(true, false) == CargoRequest::Result::Load);
    puts("PASS parked cargo, pending greeting, cancellation, leaving and debug pickup");
    assert(deliveryShop(0).label == 0xDEDE6F51u && deliveryShop(1).label == 0x22818A74u &&
           deliveryShop(2).label == 0x4AF2946Eu && &deliveryShop(3) == &deliveryShop(0));
    const auto door = dispatcherEntrance.pos;
    Vector3 npc{};
    int checks = 0;
    assert(!findDispatcherSpot(dispatcherEntrance, npc, [&](Vector3 p) {
        assert(distance(p, door) < 2.f);
        ++checks;
        return false;
    }));
    assert(checks == 4);
    assert(findDispatcherSpot(dispatcherEntrance, npc, [](Vector3 &) { return true; }));
    assert(distance(door, npc) == 0.f);
    const Vector3 lo{-1.f,-2.4f,-.4f}, hi{1.f,2.4f,1.f};
    Site bay{};
    int centers = 0, corners = 0;
    assert(findCargoSpace(bay, lo, hi, [&](Vector3 p, float radius) {
        if (radius > 1.f) {
            assert(distance(p, npc) < 9.f && distance(p, npc) > 4.f);
            ++centers;
            return true;
        }
        return ++corners != 4; // Last corner of the first bay extends onto the road.
    }));
    assert(centers == 2 && corners == 8 && bay.heading == dispatcherEntrance.heading);
    assert(!findCargoSpace(bay, lo, hi, [](Vector3 &, float) { return false; }));
    assert(!findCargoSpace(bay, lo, hi, [](Vector3 &p, float r) {
        if (r < 1.f) p.z += 1.f;
        return true;
    }));
    puts("PASS Wyatt door, parked car footprint, blocked bays and public shop rotation");
}

static void testDispatcherInteraction() {
    start();
    mule::delivery::Dispatcher contact;
    assert(!contact.listen(ped, true));
    contact.ped = truck; // Fixture handle for the dispatcher.
    dispatcherListener = ped;
    for (Entity seat : {secondTruck, Entity{}}) {
        driver = seat;
        dispatcherResponding = false;
        assert(!contact.listen(ped, true));
        dispatcherResponding = true;
        assert(contact.listen(ped, true));
        assert(!contact.listen(ped, true));
    }

    dispatcherResponding = false;
    assert(!contact.listen(ped, false));
    dispatcherResponding = true;
    assert(!contact.listen(ped, false)); // Greet during an active job.
    assert(!contact.listen(ped, true));
    dispatcherListener = car;
    assert(!contact.listen(car, true)); // Existing response after a character change.
    contact.resetDialogue();
    assert(!contact.listen(car, true)); // Or after leaving gameplay while a greeting plays.
    dispatcherResponding = false;
    assert(!contact.listen(car, true));
    dispatcherResponding = true;
    assert(contact.listen(car, true));
    assert(!contact.recoveryDue(false, false, 10.f));
    assert(!contact.recoveryDue(true, false, 4.f));
    assert(!contact.listen(car, true));
    assert(!contact.recoveryDue(true, true, 2.f));
    assert(!contact.recoveryDue(true, false, 4.f));
    assert(contact.recoveryDue(true, false, 1.f));
    assert(!contact.listen(car, true)); // Ongoing response before recovery cannot accept.
    dispatcherResponding = false;
    assert(!contact.listen(car, true));
    dispatcherResponding = true;
    assert(contact.listen(car, true));
    puts("PASS dispatcher waits five safe seconds after the last threat and requires a fresh greeting");
    assert(!prompts && !grants && !closed);
    dispatcherResponding = false;
    puts("PASS transport accepts a fresh native greeting on foot or seated without registering a prompt");
}

static void testBasketOperator() {
    basket::Recovery rescue{};
    assert(rescue.down({.081f,-.953f,-.698f},false));
    assert(!rescue.down({0,-1,.11f},false));
    assert(!rescue.down({0,-1,-.26f},false));
    assert(!rescue.down({0,-1,-1.3f},true));
    assert(!rescue.down({1,-1,-.68f},true));
    assert(rescue.down({.1f,-1.2f,-.22f},true));
    assert(!rescue.due(true,0));
    assert(!rescue.due(true,4900));
    assert(!rescue.due(false,4999));
    assert(!rescue.due(true,5000));
    assert(!rescue.due(true,9999));
    assert(rescue.due(true,10000));
    assert(!rescue.due(true,10016));
    assert(rescue.due(true,15200));
    puts("PASS basket five continuous seconds down, standing reset, outside and repeat rejection");
    basket::UpperSwitch cab{};
    uint8_t flags = 0xfe;
    cab.enable(flags);
    assert(flags==0xff && cab.owned);
    cab.enable(flags);
    assert(cab.owned);
    flags &= ~0x10u;
    cab.restore(flags);
    assert(flags==0xee && !cab.owned);
    flags=0x35;
    cab.enable(flags);
    assert(flags==0x35 && !cab.owned);
    cab.restore(flags);
    assert(flags==0x35);
    puts("PASS basket and cab upper modifier preserves existing and unrelated vehicle options");
    basket::Switch control{};
    assert(!control.update(true,false,true) && !control.active);
    assert(!control.update(false,false,false) && !control.active);
    assert(control.update(true,true,false) && control.active);
    assert(!control.update(true,true,true) && control.active);
    assert(!control.update(false,false,false) && control.active);
    assert(control.update(true,false,true) && !control.active);
    assert(!control.update(true,true,false) && !control.active);
    assert(!control.update(false,false,false) && !control.active);
    assert(control.update(false,true,false) && control.active);
    assert(!control.update(false,false,false) && control.active);
    assert(control.update(false,true,false) && !control.active);
    puts("PASS basket native hold, release latch, short exit and delayed completion");
    Pose pin{{0,0,.70710678f,.70710678f},{4,8,5},{1,1,1}};
    auto front = basket::localPoint(pin,{4.65f,8,4.164f});
    assert(fabsf(front.y+.65f)<.001f && basket::inside(front));
    auto rear = basket::localPoint(pin,{5.6f,8,4.164f});
    assert(basket::inside(rear));
    Pose raised=pin;
    raised.p.z=14.5f;
    auto deck = basket::floorCentre(raised);
    auto centre = basket::localPoint(raised,deck);
    assert(fabsf(centre.x)<.001f && fabsf(centre.y+1.078f)<.001f && fabsf(centre.z+.836f)<.001f);
    assert(fabsf(deck.z-13.664f)<.001f);
    auto corner=basket::localPoint(raised,{5.856f,7.318f,13.664f});
    assert(basket::inside(corner));
    assert(!basket::inside(basket::localPoint(raised,{5.856f,7.318f,4.164f})));
    assert(basket::inside({.77f,-1.98f,.18f}));
    assert(!basket::inside({0,-2.12f,0}) && !basket::inside({.96f,-.5f,0}));
    assert(!basket::inside({0,0,-2}) && !basket::inside({0,-1.06f,.6f}));
    assert(!basket::inside({0,.3f,0}) && !basket::inside({0,NAN,0}));
    puts("PASS rotating basket pin, entry reach, rear floor and outside rejection");
    using namespace basket;
    unsigned char slots[0x2f20]{}, bank[11][InputView::stride]{};
    uint32_t ids[] = {0x3010,0x3007,0x300c,0x3011,0x3006};
    for (int i=0; i<Channels; ++i) {
        Hash key = i == Brake ? handbrake : bindings[i].control;
        memcpy(bank[i+1]+0x128,&key,4);
        memcpy(bank[i+1]+0x28,&ids[i],4);
        if (i != Brake) {
            uint32_t token = 0x20001+i;
            memcpy(slots+bindings[i].slot,&token,4);
        }
    }
    auto bound = [&](int n, int i, float v) {
        uint32_t tag = (ids[i]<<8)|1;
        memcpy(bank[n]+0x28,&ids[i],4);
        memcpy(bank[n]+0xe0,&tag,4);
        memcpy(bank[n]+0xe4,&v,4);
        bank[n][0x158] = 2;
    };
    // Captured on foot: an earlier action reports the exact inverse of MOVE_UD.
    bound(6,Lift,.94f);
    bound(7,Lift,-.85f);
    bound(8,Turn,.76f);
    memcpy(bank[7]+0x128,&moveUD,4);
    memcpy(bank[8]+0x128,&moveLR,4);
    bound(9,Upper,1);
    bound(10,Brake,1);
    Inputs live{};
    assert(!sample(slots,bank[0],11,3,live));
    assert(!sample(slots,bank[0],4,2,live));
    assert(sample(slots,bank[0],11,2,live));
    assert(live.value[Turn] == .76f && live.value[Lift] == -.85f);
    assert(live.value[Upper] == 1 && live.value[Brake] == 1);
    for (float signedUD : {-.94f,.94f,0.f}) {
        bound(6,Lift,-signedUD);
        bound(7,Lift,signedUD);
        Inputs signedFrame{};
        assert(sample(slots,bank[0],11,2,signedFrame));
        assert(signedFrame.value[Lift] == signedUD);
    }
    puts("PASS basket both directions ignore inverted aliases on the same stick");
    // Reproduce the actual station: both the walking and vehicle axes are
    // masked. Test the signed pairs and then only the directional controls.
    auto axis = [&](int n, int ch, Hash key, float v) {
        bound(n,ch,v);
        memcpy(bank[n]+0x128,&key,4);
    };
    for (float y : {-.94f,.94f,0.f}) {
        for (float x : {-.72f,.72f,0.f}) {
            axis(6,Lift,y<0 ? 0xa5bdcd3c : 0xd27782e3,fabsf(y));
            axis(7,Lift,0xefd855c7,y);
            axis(8,Turn,0x53391c87,x);
            axis(9,Turn,x<0 ? 0x7065027d : 0xb4e465b4,fabsf(x));
            Inputs signedOnly{};
            assert(sample(slots,bank[0],11,2,signedOnly));
            assert(signedOnly.value[Lift]==y && signedOnly.value[Turn]==x);
            bank[7][0x158] = bank[8][0x158] = 0;
            Inputs halves{};
            assert(sample(slots,bank[0],11,2,halves));
            assert(halves.value[Lift]==y && halves.value[Turn]==x);
        }
    }
    axis(6,Lift,0xa5bdcd3c,1);
    axis(7,Lift,0xefd855c7,-1);
    unsigned otherStick=0x3013;
    memcpy(bank[4]+0x28,&otherStick,4);
    Inputs remapped{};
    assert(sample(slots,bank[0],11,2,remapped) && !remapped.value[Lift]);
    puts("PASS basket masked walk and drive axes, all directions, centre and alternate binding");
    live.fallback(-1,1,false,false);
    assert(live.value[Lift] == -.85f);
    puts("PASS basket inactive vehicle controls, shared physical inputs and stale selector rejection");
    InputView view{};
    view.fill(live,2);
    memset(bank,0,sizeof bank);
    auto readAxis = [&](int i) {
        uint32_t token{};
        unsigned char *records{}, *state{};
        memcpy(&token,view.bytes+bindings[i].slot,4);
        memcpy(&records,view.bytes+0x308,sizeof records);
        assert((token>>16)==view.bytes[0x2a45] && (token&65535)==unsigned(i+1));
        auto r = records+(token&65535)*0x160;
        assert((r[0x158]&2) && r[0xd4] && r[0x115] && !r[0x116]);
        memcpy(&state,r+0xd8,sizeof state);
        assert(state==r+0xe0);
        float v{}, gain{};
        memcpy(&v,state+4,4);
        memcpy(&gain,r+0x110,4);
        return v*gain;
    };
    assert(readAxis(Lift)==-.85f && readAxis(Turn)==.76f && readAxis(Upper)==1 && readAxis(Tilt)==0);
    Inputs neutral{};
    memcpy(neutral.physical,ids,sizeof ids);
    view.fill(neutral,3);
    assert(readAxis(Lift)==0 && readAxis(Turn)==0 && readAxis(Upper)==0);
    neutral.fallback(-.95f,.8f,true,false);
    view.fill(neutral,3);
    assert(readAxis(Lift)==.8f && readAxis(Turn)==-.95f && readAxis(Upper)==1 && !neutral.value[Brake]);
    puts("PASS basket isolated driver axes, modifier, device fallback and neutral release");

    struct Ui {
        int created{}, removed{}, visible{};
        Hash keys[10]{}, labels[10]{};
        bool valid[10]{}, done{};
        int holdMs{}, worldCreated{}, worldRemoved{}, worldId{}, worldHoldMs{};
        bool worldReady{}, worldDone{}, tapped{}, pressed{};
        float input{};
        V worldOffset{};
        float worldRadius{};
        bool otherPressed{};
    } ui;
    vise_host_api_v1 api{};
    api.ctx = &ui;
    api.invoke_native = [](void *context, uint64_t hash, vise_native_ctx_v1 *c) {
        auto &u = *static_cast<Ui *>(context);
        const int id = int(c->args[0]);
        c->return_count = 1;
        switch (hash) {
        case 0x8BA6C1B45C849525ull: c->returns[0] = 1; break;
        case hud::_UI_PROMPT_REGISTER_BEGIN: c->returns[0] = ++u.created; break;
        case hud::_UI_PROMPT_SET_CONTROL_ACTION: u.keys[id] = Hash(c->args[1]); break;
        case RegisterAction:
            assert(c->args[0]==0x86466347u && c->args[3]==71 && c->args[7]);
            memcpy(&u.worldOffset,c->args+5,sizeof u.worldOffset);
            c->returns[0] = u.worldId = 100 + ++u.worldCreated;
            break;
        case 0xBF3072E0CFFAE89Eull: c->returns[0] = id==u.worldId; break;
        case vise::natives::PLAYER::_UNREGISTER_STANDALONE_INTERACTION:
            assert(id==u.worldId);
            u.worldId = 0;
            ++u.worldRemoved;
            break;
        case vise::natives::PLAYER::_SET_PLAYER_ACTION_PROMPT_INPUT_WINDOW:
            assert(id==u.worldId);
            u.worldHoldMs = int(c->args[1]);
            break;
        case vise::natives::PLAYER::_SET_PLAYER_ACTION_PROMPT_INTERACT_DISTANCE:
            memcpy(&u.worldRadius,c->args+1,4);
            break;
        case vise::natives::PLAYER::_GET_HAS_INTERACTION_BEEN_COMPLETED: c->returns[0] = u.worldDone; break;
        case vise::natives::PLAYER::_IS_INTERACTION_READY: c->returns[0] = u.worldReady; break;
        case ActionLabel:
        case GrantAction:
        case vise::natives::PLAYER::_REQUEST_INTERACTION_PRIORITY: assert(id==u.worldId); break;
        case hud::UI_PROMPT_SET_HOLD_MODE: u.holdMs=int(c->args[1]); break;
        case hud::_UI_PROMPT_HAS_HOLD_MODE_COMPLETED: c->returns[0]=u.done; break;
        case hud::UI_PROMPT_SET_TEXT: u.labels[id] = Hash(c->args[1]); break;
        case hud::_UI_PROMPT_END_REGISTRATION: u.valid[id] = true; break;
        case hud::_UI_PROMPT_IS_VALID:
        case hud::_UI_PROMPT_IS_PROMPT_ENABLED: c->returns[0] = u.valid[id]; break;
        case hud::_UI_PROMPT_SET_VISIBLE: assert(u.valid[id] && c->args[1]); ++u.visible; break;
        case hud::_UI_PROMPT_DELETE: assert(u.valid[id]); u.valid[id] = false; ++u.removed; break;
        case hud::_UI_PROMPT_IS_JUST_PRESSED: assert(u.valid[id]); c->returns[0] = u.tapped; break;
        case vise::natives::PAD::IS_CONTROL_JUST_PRESSED:
            c->returns[0] = Hash(c->args[1])==UnhookPrompt::control ? u.pressed : u.otherPressed;
            break;
        case vise::natives::PAD::GET_CONTROL_UNBOUND_NORMAL: memcpy(c->returns,&u.input,4); break;
        case hud::_UI_PROMPT_SET_TYPE:
        case hud::_UI_PROMPT_SET_ENABLED:
        case hud::_UI_PROMPT_SET_STANDARD_MODE: break;
        default: assert(false);
        }
        return VISE_OK;
    };
    auto saved = game::host;
    game::host = &api;
    DriverHud rows{};
    assert(rows.update(false,false)==15 && ui.created==4 && ui.visible==4);
    assert(ui.keys[1]==0x231477f0 && ui.keys[2]==0xeadf6a33 && ui.keys[3]==handbrake && ui.keys[4]==use);
    assert(ui.labels[1]==0x7bb14569 && rows.update(true,false)==15 && ui.labels[1]==0x0f3dddc7);
    assert(ui.created==4 && rows.update(false,true)==15 && ui.removed==1);
    assert(ui.keys[5]==0xf1e2852c && ui.labels[5]==0x92a8d0d0);
    assert(rows.update(false,false)==15 && ui.keys[6]==handbrake);
    rows.hide();
    rows.hide();
    assert(ui.created==6 && ui.removed==6);
    basket::Interaction entry{};
    const Entity hingeTruck{71};
    assert(!entry.poll(hingeTruck,pin.p,false,.02f) && ui.created==7 && ui.holdMs==800);
    assert(ui.worldCreated==1 && ui.worldHoldMs==800 && ui.worldRadius==2.5f);
    V settling{pin.p.x,pin.p.y,pin.p.z+.01f};
    assert(!entry.poll(hingeTruck,settling,true,.1f) && ui.worldCreated==1);
    assert(!entry.poll(hingeTruck,raised.p,true,.1f) && ui.created==7 && ui.worldRemoved==1);
    assert(ui.worldOffset.z==14.5f && ui.worldOffset.x==4 && ui.worldOffset.y==8 && ui.keys[7]==use);
    ui.worldReady=ui.worldDone=true;
    assert(entry.poll(hingeTruck,raised.p,true,.1f) && ui.removed==7);
    entry.hide();
    ui.worldReady=ui.worldDone=false;
    assert(!entry.poll(hingeTruck,raised.p,true,.1f));
    assert(!entry.poll(hingeTruck,raised.p,false,.1f));
    for (int i=0; i<7; ++i)
        assert(!entry.poll(hingeTruck,i<4 ? pin.p : raised.p,true,.1f));
    assert(entry.poll(hingeTruck,raised.p,true,.1f));
    entry.hide();
    assert(ui.created==8 && ui.removed==8 && ui.worldCreated==ui.worldRemoved);
    puts("PASS basket hinge world action, native HUD fallback and hold across a moving hinge");
    UnhookPrompt unhook{};
    struct Canvas { int rects{}, texts{}; float right{}, bottom{}; } canvas;
    vise_draw_api_v1 pen{};
    pen.size = sizeof pen;
    pen.ctx = &canvas;
    pen.viewport_width = 1920;
    pen.viewport_height = 1080;
    pen.draw_rect = [](void *to, float x, float y, float w, float h, float, float, float, float, float) {
        auto &c = *static_cast<Canvas *>(to);
        assert(x>960 && y>540 && w>0 && h>0 && x+w<1920 && y+h<1080); // Bottom right, on screen.
        ++c.rects;
        if (x+w>c.right) c.right = x+w;
    };
    pen.measure_text_px = [](void *, vise_str_view_t text, float size, int32_t, float *w, float *h) {
        *w = text.len*size*.5f;
        *h = size;
    };
    pen.draw_text_px = [](void *to, float x, float, vise_str_view_t text, float size, int32_t, float, float, float,
                          float, int32_t) {
        auto &c = *static_cast<Canvas *>(to);
        assert(text.len && x+text.len*size*.5f<c.right);
        ++c.texts;
    };
    unhookHint::draw(nullptr,&pen);
    assert(!canvas.rects && !canvas.texts);
    ui.input = 1;
    for (int i=0; i<60; ++i)
        assert(!unhook.poll(.05f)); // Held since before the hint.
    unhookHint::draw(nullptr,&pen);
    assert(canvas.rects==4 && canvas.texts==1 && ui.created==8);
    ui.input = 0;
    ui.otherPressed = true; // Such as the button for getting out.
    for (int i=0; i<200; ++i)
        assert(!unhook.poll(.05f));
    ui.otherPressed = false;
    unhookHint::draw(nullptr,&pen);
    assert(canvas.texts==2); // Stays up for as long as the car can be released.
    unhookHint::shownAt = GetTickCount64() - unhookHint::StaleMs - 50;
    unhookHint::draw(nullptr,&pen);
    assert(canvas.texts==2); // Gone when the script stops renewing it.
    ui.pressed = true;
    assert(unhook.poll(.05f));
    ui.pressed = false;
    assert(!unhook.poll(.05f));
    ui.input = 1;
    for (int i=0; i<15; ++i)
        assert(!unhook.poll(.05f));
    assert(unhook.poll(.05f) || unhook.poll(.05f));
    unhook.hide();
    unhookHint::draw(nullptr,&pen);
    assert(canvas.texts==2);
    puts("PASS unhook hint off the sliding bed stays up at the bottom right, takes only its own press or hold, ignores a stale button");
    game::host = saved;
    puts("PASS basket native HUD registration, modifier labels, rotation and cleanup");
    struct Restore { int stage{}; V floor{}; } recovery{0,deck};
    api.ctx=&recovery;
    api.invoke_native=[](void *context, uint64_t hash, vise_native_ctx_v1 *c) {
        namespace n=vise::natives;
        auto &state=*static_cast<Restore *>(context);
        assert(c->args[0]==42);
        switch(state.stage++) {
        case 0: assert(hash==n::PED::SET_PED_CAN_RAGDOLL && !c->args[2]); break;
        case 1: assert(hash==n::TASK::CLEAR_PED_TASKS_IMMEDIATELY && c->arg_count==4); break;
        case 2: {
            assert(hash==n::ENTITY::SET_ENTITY_COORDS_NO_OFFSET);
            V p{};
            memcpy(&p,c->args+2,sizeof p);
            assert(p.x==state.floor.x && p.y==state.floor.y && fabsf(p.z-state.floor.z-1.02f)<.001f);
            break;
        }
        case 3: assert(hash==n::ENTITY::SET_ENTITY_VELOCITY && !c->args[2] && !c->args[3]); break;
        case 4: assert(hash==n::PED::FORCE_PED_MOTION_STATE && c->args[2]==0x9072a713); break;
        case 5: assert(hash==n::TASK::TASK_STAND_STILL && c->args[2]==600); break;
        case 6: assert(hash==n::PED::SET_PED_CAN_RAGDOLL && c->args[2]); break;
        default: assert(false);
        }
        return VISE_OK;
    };
    game::host=&api;
    basket::standPlayer(Ped{42},deck,true);
    assert(recovery.stage==7);
    recovery.stage=1;
    basket::standPlayer(Ped{42},deck,false);
    assert(recovery.stage==6);
    game::host=saved;
    puts("PASS basket standing recovery uses rotated elevated floor and releases ragdoll restriction");
}

int main() {
    testBasketOperator();
    testBuckMe();
    testTransportOrders();
    static vise_host_api_v1 api{};
    api.invoke_native = [](void *, uint64_t hash, vise_native_ctx_v1 *call) {
        fake::init(hash);
        for (unsigned i = 0; i < call->arg_count; ++i)
            fake::push(call->args[i]);
        memcpy(call->returns, fake::invoke(), sizeof call->returns);
        call->return_count = VISE_NATIVE_MAX_RETURNS;
        return VISE_OK;
    };
    game::host = &api;
    testTransportActivities();
    testTransportDialogue();
    testTransportMarker();
    testForecourt();
    testDispatcherInteraction();
    start();
    truckModel = Benson;
    assert(!workshopBlocked(truck));
    assert(!strcmp(rampStatus(truck,false),uiText::get(uiText::Id::Stowed)));
    preview.truck = truck;
    assert(!strcmp(rampStatus(truck,false),uiText::get(uiText::Id::Moving)));
    assert(workshopBlocked(truck) && !workshopBlocked(secondTruck));
    preview.truck = {};
    preview.support.sheet = sheet;
    assert(workshopBlocked(truck));
    preview.support.sheet = {};
    r.mode = Extend;
    assert(workshopBlocked(truck));
    r.mode = Idle;
    r.plate = sheet;
    assert(workshopBlocked(truck));
    r.plate = {};
    load.car = car;
    assert(workshopBlocked(truck));
    load.car = {};
    transport::mission::testAssignment = truck;
    assert(!strcmp(rampStatus(truck,false),uiText::get(uiText::Id::BusyJob)));
    assert(workshopBlocked(truck) && !workshopBlocked(secondTruck));
    transport::mission::testAssignment = {};
    fixture.objectCargo.object = sheet;
    assert(workshopBlocked(truck));
    fixture.objectCargo = {};
    assert(!workshopBlocked(truck));
    bedId = BensonTransport;
    assert(workshopAccess({}, 3) < 0 && workshopAccess(truck, 1) < 0);
    workshopOnline = true;
    assert(workshopAccess({}, 3) == 1 && workshopAccess(truck, 1) == 1);
    assert(workshopAccess(secondTruck, 0) == 1);
    assert(!workshopAccess(secondTruck, 1));
    assert(workshopAccess(secondTruck, 2) && workshopTruck == truck);
    assert(!carrier(truck) && !transporter(truck));
    assert(workshopAccess(truck, 2) && !workshopTruck.valid());
    workshopOnline = false;
    puts("PASS SprayGate reservation, wrong vehicle release, deck, steel, object, vehicle and VT guards");
    start();
    truckModel = Benson;
    assert(labelHash("INPUT_ENTER", true) == EnterVehicle);
    entryGuard.update(false, false, true);
    assert(!blocked);
    entryGuard.update(true, false, true);
    assert(blocked == 1);
    entryGuard.update(true, true, true);
    entryGuard.update(false, true, true);
    entryGuard.update(false, false, true);
    entryGuard.update(false, false, true);
    entryGuard.update(true, true, false);
    assert(blocked == 4 && debounced == 1);
    prompt.show(true, truck, true, .05f);
    prompt.show(true, truck, true, .05f);
    assert(prompt.id == 73 && prompt.ready && prompt.pressed && prompts == 1 && closed == 0);
    assert(promptText && !strcmp(promptText, "Deploy steel ramp"));
    prompt.updateFill(.4f, false);
    assert(fill == 0.f);
    prompt.updateFill(.4f, true);
    assert(fill == .5f);
    nativeProgress = .72f;
    prompt.updateFill(.65f, false);
    assert(fill == .5f && prompt.peak == .72f);
    nativeProgress = -1;
    prompt.updateFill(0, true);
    assert(fill == 0);
    prompt.show(true, truck, false, .05f);
    prompt.show(false, truck, false, .05f);
    assert(!strcmp(promptText, "Stow steel ramp"));
    prompt.hide();
    prompt.hide();
    assert(prompts == 3 && closed == 3 && grants == 3 && timings == 3);
    puts("PASS Benson entry guard and interaction lifecycle");
    prompt.show(true, truck, true, .05f, Station::Hood);
    promptLanguage = labelHash("zh-CN", false);
    prompt.show(true, truck, false, .05f, Station::Deck);
    assert(!strcmp(promptText, "放下滑动载车板"));
    promptLanguage = labelHash("ja-jp", true);
    prompt.show(true, truck, false, .05f, Station::Deck);
    assert(prompt.id == 73 && !strcmp(promptText, "スライド荷台を下ろす"));
    prompt.hide();
    assert(prompts == 5 && closed == 5 && timings == 4);
    for (const auto &translation : rampText::translations) {
        auto language = labelHash(translation.locale, true);
        assert(rampText::find(labelHash(translation.regional,true)) == &translation);
        assert(rampText::find(labelHash(translation.archive,true)) == &translation);
        for (auto station : {Station::Deck, Station::SteelLever})
            for (bool lower : {true, false})
                assert(rampText::label(station, lower, language));
    }
    assert(!rampText::label(Station::Deck, false, labelHash("unknown", true)));
    puts("PASS ramp prompts distinguish equipment, cover game languages and follow a language switch");
    driver = {};
    carAt = {-1.6f, 1.5f, 0};
    assert(station(truck) == Station::Outside);
    carAt = {-2.35f, 2.302f, 0};
    assert(station(truck) == Station::Outside);
    carAt = {-1.6f, 2.302f, 0};
    assert(station(truck) == Station::Hood);
    acceptHood = true;
    hoodMotion.start(truck, true);
    hoodMotion.start(truck, true);
    assert(hoodTasks == 1 && !hinges);
    hoodAngle = 1;
    hoodMotion.tick(4);
    assert(!hinges);
    acceptHood = false;
    hoodMotion.start(truck, false);
    assert(hoodTasks == 2 && hinges == 1 && hoodAngle == 0);
    hoodMotion.tick(2);
    broken = true;
    hoodMotion.start(truck, true);
    assert(hoodTasks == 2);
    broken = false;
    acceptHood = true;
    hoodMotion.start(truck, true);
    hoodMotion.tick(4);
    assert(hoodTasks == 3 && hinges == 2 && hoodAngle == 1);
    hoodMotion.tick(2);
    carAt = {1.6f, 1.8f, 0};
    assert(station(truck) == Station::Outside);
    puts("PASS hood station, actor task, broken hinge, fallback and duplicate suppression");
    parkedTruck = true;
    carAt = {1.8f, steelControlY, 0};
    assert(station(truck) == Station::SteelLever);
    carAt.y = deckControlY();
    assert(station(truck) == Station::Deck);
    operateDeck(truck);
    assert(!preview.active() && !turns && !plays);
    bedId = 0xe5ad64b7;
    original = true;
    preview.toggle(truck, r, load);
    assert(!preview.active());
    original = false;
    short slots[] = {0, 1, 2, 3};
    memcpy(poses + 48 + 96 * 4, slots, sizeof slots);
    Pose base{{0, 0, 0, 1}, {0, -3.46f, -.09f}, {1, 1, 1}};
    Pose child = base;
    child.p.y += .782f;
    child.p.z += .536f;
    memcpy(poses + 48 * 6, &base, 48);
    memcpy(poses + 48 * 7, &child, 48);
    testDock();
    operateDeck(truck);
    assert(leverDict && turns == 1 && !plays);
    leverMotion.tick(.30f);
    assert(!plays);
    loadedAnim = true;
    leverMotion.tick(.05f);
    assert(plays == 1 && leverClip == 0x2c6c0ff5);
    leverMotion.tick(.3f);
    leverMotion.tick(1.6f);
    assert(!leverDict);
    assert(preview.active() && preview.used == 2);
    deckDraw::originalPalette = [](unsigned char *rig, void *out, unsigned n, const uint16_t *ids) {
        auto data = deckDraw::field<unsigned char *>(rig);
        for (unsigned i = 0; i < n; ++i)
            memcpy(static_cast<Pose *>(out) + i, data + 48 * (5 + ids[i]), 48);
    };
    deckDraw::originalBatch = [](void *out, unsigned char *rig, const uint16_t *ids, unsigned n,
                                 bool dual) {
        if (dual)
            deckDraw::originalPalette(rig, out, n, ids);
        else
            deckDraw::palette(rig, out, n, ids);
    };
    const uint16_t ids[] = {1, 2, 0};
    Pose outPoses[3]{};
    for (int i = 0; i < 70; ++i) {
        alternate = (i % 7 == 1);
        auto buf = alternate ? alt : poses;
        if (alternate)
            memcpy(buf, poses, sizeof poses); // stock animation rebuild
        preview.tick(load, .05f);
        assert(present && collision && sheetVisible && transparent);
        assert(deckDraw::isMoving(rigHeader) == preview.busy());
        auto current = alternate ? altHeader : rigHeader;
        deckDraw::batch(outPoses, current, ids, 3, i % 2 == 0);
        auto expected = roll(base, base.p, fminf(1.f, (i + 1) * .05f / 3.2f), preview.contact.tilt);
        assert(preview.active() && fabsf(outPoses[0].p.y - expected.p.y) < .0001f &&
               fabsf(outPoses[0].p.z - expected.p.z) < .0001f);
        assert(!memcmp(buf + 48 * 6, &base, 48) && !memcmp(buf + 48 * 7, &child, 48));
        assert(!memcmp(buf + 48 * 5, &outPoses[2], 48));
    }
    Pose moved = outPoses[0];
    assert(preview.progress == 1 && moved.p.y < -7.2f && moved.p.z < -.62f &&
           fabsf(moved.q.x - sinf(preview.contact.tilt / 2)) < .001f && moved.scale.y == 1);
    assert(deckDraw::drawn == 70 && deckDraw::panels == 70 && preview.swaps >= 12);
    assert(preview.support.verified && present && collision && sheetVisible && transparent &&
           !r.plate.valid());
    assert(!deckDraw::hasMovingDeck.load());
    for (float x : {-.78f, .78f}) {
        V toe = DeckContact::toe(base.p, preview.contact.tilt);
        V foot = point(sheet, DeckSurface::toeY, x - .0625f, 0);
        assert(DeckContact::separation(foot, point(truck, toe.y, x, toe.z)) < .001f);
        assert(fabsf(foot.z - DeckContact::pad) < .001f);
        auto previous = DeckSurface::surfacePoint(sheet, -4.013f, x);
        for (int j = -40; j <= 13; j++) {
            auto at = DeckSurface::surfacePoint(sheet, j * .1f, x);
            assert(at.z > previous.z && at.z - previous.z < .04f && fabsf(at.x - x) < .001f);
            if (j == 0) {
                Pose track = base;
                track.p.z += standardBed.slotZ;
                auto tread = roll(track, base.p, 1, preview.contact.tilt).p;
                float visibleAtSeam = tread.z + .8f + (-5.36f - tread.y) * tanf(preview.contact.tilt);
                float hiddenAtSeam = at.z + (-5.36f - at.y) * tanf(rot.x);
                assert(fabsf(hiddenAtSeam - visibleAtSeam - .008f) < .004f);
            }
            previous = at;
        }
    }
    for (float level : {-.27f, .23f}) {
        landingZ = level;
        camber = .09f;
        DeckContact c{};
        c.update(truck, base.p, .05f);
        V tip = DeckContact::toe(base.p, c.tilt);
        V edge = point(truck, tip.y, 1.37f, tip.z);
        assert(fabsf(edge.z - level - camber * 1.37f - DeckContact::pad) < .001f);
        float angleBefore = c.tilt;
        noRoad = true;
        c.update(truck, base.p, 2);
        assert(c.tilt == angleBefore);
        noRoad = false;
    }
    landingZ = camber = 0;
    DeckContact curb{};
    curb.update(truck, base.p, .05f);
    landingZ = .21f;
    curb.update(truck, base.p, .05f, .94f);
    V edgeAtCurb = DeckContact::toe(base.p, curb.tilt, .94f);
    assert(curb.tilt < curb.landing && point(truck, edgeAtCurb.y, 0, edgeAtCurb.z).z >= landingZ);
    noRoad = true;
    DeckContact missing{};
    missing.update(truck, base.p, .05f);
    assert(missing.tilt == 0);
    noRoad = false;
    landingZ = 0;
    puts("PASS hidden collider, both wheel tracks, road entry and rear deck seam");
    puts("PASS raised and lowered terrain, cross slope, mid-slide curb and lost ground");
    // Sweep the bottom of the deck along the fixed frame, then verify
    // the tapered tip still ends near the road on level ground.
    Pose tip = base;
    tip.p.y -= 1.914f;
    tip.p.z += .515f;
    for (int i = 0; i <= 200; i++) {
        float t = i / 200.f;
        auto p = roll(tip, base.p, t);
        float pitch = 2 * asinf(p.q.x);
        float height = p.p.z + (base.p.y - 1.48f - p.p.y) * tanf(pitch);
        assert(height - base.p.z > .50f);
        if (i == 200) {
            assert(p.p.y < -9.1f && p.p.y > -9.4f);
            assert(p.p.z + .76f > 0 && p.p.z + .76f < .12f);
        }
    }
    puts("PASS clearance over rear frame, 4 m travel and tapered tip height");
    deckDraw::palette(altHeader, outPoses, 3, ids);
    assert(!memcmp(outPoses, &base, 48));
    short bad = -1;
    memcpy(poses + 48 + 96 * 4 + 2, &bad, 2);
    deckDraw::palette(rigHeader, outPoses, 3, ids);
    assert(!memcmp(outPoses, &base, 48) && deckDraw::rejected == 1);
    memcpy(poses + 48 + 96 * 4, slots, sizeof slots);
    puts("PASS stock pose rebuild, changing buffers, both render paths, unmodified originals and "
         "unrelated rigs");
    deckDraw::originalJob = [](const deckDraw::SkinPacket *job) {
        assert(job->mode == 1 && job->relative == 1 && job->leading == 0);
        auto data = deckDraw::field<unsigned char *>(job->rig);
        const auto n = job->ids ? job->count : deckDraw::field<int>(job->rig + 0x1d4);
        for (int i = 0; i < n; ++i) {
            int b = job->ids ? job->ids[i] : i;
            auto bitset = data + 48 + 96 * 4 + 4 * 4;
            if (bitset[b / 8] & (1 << (b % 8)))
                b = 0;
            memcpy(static_cast<Pose *>(job->output) + i, data + 48 * (5 + b), 48);
        }
    };
    deckDraw::originalVehicle = [](void *data, unsigned char *, unsigned frame, unsigned flags,
                                   unsigned mode, bool alternateRig, bool attachments) {
        assert(frame == 12 && flags == 2 && mode == 1 && alternateRig && attachments);
        deckDraw::skinJob(static_cast<deckDraw::SkinPacket *>(data));
    };
    Pose rendered[4]{};
    deckDraw::SkinPacket packet{altHeader, rendered, 1, 0, nullptr, 0, 1, 0};
    alt[48 + 96 * 4 + 4 * 4] = 2;
    deckDraw::vehicleDraw(&packet, altHeader, 12, 2, 1, true, true);
    assert(rendered[1].p.y == 0 && !deckDraw::packets);
    deckDraw::vehicleDraw(&packet, rigHeader, 12, 2, 1, true, true);
    assert(!memcmp(&moved, &rendered[1], 48) && rendered[2].p.y < -4.9f);
    assert(alt[48 + 96 * 4 + 4 * 4] == 2 && !memcmp(alt + 48 * 6, &base, 48));
    assert(deckDraw::vehicles == 1 && deckDraw::full == 1 && deckDraw::copies == 1 &&
           !deckDraw::drawingVehicle && packet.rig == altHeader);
    alt[48 + 96 * 4 + 4 * 4] = 0;
    packet.ids = ids;
    packet.count = 3;
    packet.rig = rigHeader;
    deckDraw::skinJob(&packet);
    assert(deckDraw::packets == 2 && !memcmp(&moved, &rendered[0], 48));
    puts("PASS vehicle draw, complete and indexed skin packets, alternate rig, parent fallback and "
         "vehicle isolation");
    onSurface = true;
    operateDeck(truck);
    assert(!preview.closing && collision && present && turns == 1);
    onSurface = false;
    carAt.x = -1.8f;
    operateDeck(truck);
    assert(leverDict == 0xea3c0ed2 && turns == 2);
    leverMotion.tick(.30f);
    assert(plays == 2 && leverClip == 0x8e7742ee);
    leverMotion.clear();
    puts("PASS rear rollback, left/right stock lever clips, no animation on rejected action");
    assert(preview.closing && collision && present);
    for (int i = 0; i < 32; i++)
        preview.tick(load, .05f);
    assert(preview.closing && collision && present && deckDraw::isMoving(rigHeader));
    for (int i = 0; i < 38; i++)
        preview.tick(load, .05f);
    assert(!preview.active() && !collision && !present && !memcmp(poses + 48 * 6, &base, 48) &&
           !memcmp(poses + 48 * 7, &child, 48));
    preview.toggle(truck, r, load);
    preview.tick(load, .1f);
    hideMiss = true;
    velocity = 2;
    driver = truck;
    for (int i = 0; i < 400; i++)
        preview.tick(load, .05f);
    assert(preview.active() && preview.progress == 1 && !preview.closing);
    assert(preview.support.verified && sheetVisible && transparent && collision);
    hideMiss = false;
    yaw = 1.2f;
    truckPos = {3.f, 4.f, .05f};
    preview.tick(load, .05f);
    V tipAtTurn = DeckContact::toe(base.p, preview.contact.tilt);
    V seam = point(sheet, DeckSurface::toeY, .78f - .0625f, 0);
    V target = point(truck, tipAtTurn.y, .78f, tipAtTurn.z);
    assert(hypotf(seam.x - target.x, seam.y - target.y) < .001f && fabsf(seam.z - target.z) < .001f);
    yaw = 0;
    truckPos = {};
    puts("PASS occupied bed stow guard, transparent collider, turning and moving truck");
    driver = {};
    velocity = 0;
    carAt = {12, -16, 0};
    for (int i = 0; i < 1200; i++)
        preview.tick(load, .05f);
    assert(preview.active() && preview.progress == 1 && !preview.closing);
    carAt = {-1.8f, deckControlY(), 0};
    preview.toggle(truck, r, load);
    assert(preview.closing);
    for (int i = 0; i < 70; i++)
        preview.tick(load, .05f);
    assert(!preview.active() && !memcmp(poses + 48 * 6, &base, 48));
    preview.toggle(truck, r, load);
    preview.tick(load, .1f);
    child.p.x = .01f;
    memcpy(poses + 48 * 7, &child, 48);
    preview.tick(load, .05f);
    assert(!preview.active() && !memcmp(poses + 48 * 7, &child, 48) &&
           !memcmp(poses + 48 * 6, &base, 48));
    assert(spawns == 3 && deletes == 3 && !present && !collision && !attaches &&
           !deckDraw::hasSelections.load());
    deckDraw::palette(rigHeader, outPoses, 3, ids);
    assert(!memcmp(outPoses, &base, 48));
    puts("PASS carrier pose, empty bed guard, manual close from other side, driving, walk-away and "
         "competing animation");
    preview.toggle(truck, r, load);
    misaligned = true;
    for (int i = 0; i < 70; i++)
        preview.tick(load, .05f);
    assert(!preview.active() && !present && !collision && deletes == 4);
    misaligned = false;
    preview.toggle(truck, r, load);
    onSurface = true;
    for (int i = 0; i < 120; i++)
        preview.tick(load, .05f);
    assert(preview.active() && present && collision && !preview.support.verified && sheetVisible && transparent);
    onSurface = false;
    for (int i = 0; i < 25; i++)
        preview.tick(load, .05f);
    assert(preview.support.verified);
    preview.stop(load);
    preview.stop(load);
    assert(spawns == 5 && deletes == 5 && !present && !collision && !deckDraw::hasSelections.load());
    puts("PASS bad alignment cleanup, vehicle occlusion, verification after clearing and unload");
    preview.toggle(truck, r, load);
    auto runDeck = [](int frames) {
        for (int i = 0; i < frames; i++)
            preview.tick(load, .05f);
    };
    runDeck(70);
    assert(preview.support.verified);
    driver = car;
    auto driveOntoBed = [](float fromRear, float side = 0.f) {
        auto loc = point(sheet, preview.lowered.rear + fromRear, side - .0625f, .735f);
        carAt = {loc.x, loc.y, loc.z - .8f};
    };
    driveOntoBed(-1);
    runDeck(5);
    assert(preview.lowered.approaching == car);
    onSurface = true;
    driveOntoBed(2.5f, .86f);
    runDeck(20);
    driveOntoBed(2.5f);
    carSpeed = 1.f;
    runDeck(20);
    assert(!attaches);
    carSpeed = 0;
    runDeck(25);
    assert(attaches == 1 && load.confirmed && connected(load) && preview.active() && !preview.closing &&
           collision);
    carrierSlot::original = [](unsigned char *, unsigned char *, int, void *dest) {
        memset(dest, 0, 64);
        return true;
    };
    unsigned char other[128]{}, sample[128]{}, targetPose[64]{};
    sample[64] = 73;
    carrierSlot::set({truck, other, sample});
    assert(carrierSlot::placement(other, sample, 1, targetPose) && targetPose[0] == 0);
    assert(carrierSlot::placement(sample, other, 0, targetPose) && targetPose[0] == 0);
    assert(carrierSlot::placement(other, sample, 0, targetPose) && targetPose[0] == 73);
    carrierSlot::originalFrames = [](unsigned char *, unsigned char *, int, void *, void *dest) {
        memset(dest, 0, 64);
        return true;
    };
    assert(carrierSlot::matchingFrames(other, sample, 0, sample + 64, targetPose) &&
           targetPose[0] == 73);
    assert(carrierSlot::matchingFrames(other, sample, 1, sample + 64, targetPose) && !targetPose[0]);
    carrierSlot::clear(truck);
    puts("PASS native initial placement limited to the selected pair and slot zero");
    attached = false;
    runDeck(60);
    assert(!load.car.valid() && attaches == 1 && collision);
    assert(!preview.pins.car.valid());
    driveOntoBed(-1);
    runDeck(6);
    carYaw = 3.14159f;
    driveOntoBed(2.8f);
    refuse = true;
    runDeck(80);
    assert(!load.car.valid() && !attached && attaches == 2 && collision);
    refuse = false;
    driveOntoBed(-1);
    runDeck(6);
    driveOntoBed(2.8f);
    runDeck(25);
    assert(load.confirmed && attached && attaches == 3 && !preview.closing);
    driver = {};
    carAt = {1.8f, deckControlY(), 0};
    preview.toggle(truck, r, load);
    assert(preview.closing && present && collision && connected(load));
    runDeck(32);
    assert(preview.closing && present && collision && connected(load));
    runDeck(38);
    assert(!preview.active() && !present && connected(load) && r.mode == Idle && load.bed > .4f);
    original = true;
    assert(canRollDeck(truck, r, load));
    load = {}; // reload with the game still holding its attachment
    assert(canRollDeck(truck, r, load));
    nativePins = true;
    for (const auto &spec : {standardBed, largeBed})
        for (float length : {3.5f, 4.63f, 6.01f}) {
            V pivot{0, spec.originY, -.09f};
            V center{.32f, -3.4f, .8f};
            auto delta = CarrierPins::correction(center, length * .5f, pivot, spec);
            assert(fabsf(center.x + delta.x) < .001f);
            float rear = pivot.y + spec.lip, front = pivot.y + spec.hook + .20f;
            float frontGap = front - (center.y + delta.y + length * .5f);
            float rearGap = center.y + delta.y - length * .5f - rear;
            float expectedTrim = fminf(.30f, (front - rear - length) * .5f);
            assert(fabsf((rearGap - frontGap) * .5f - expectedTrim) < .001f);
            assert(frontGap >= -.001f);
            CarrierPins motion{};
            motion.shift = delta;
            motion.duration = 1.5f;
            while (motion.aligning()) {
                auto old = motion.rest.anchor;
                motion.advanceCenter(.05f);
                assert(hypotf(old.x - motion.rest.anchor.x, old.y - motion.rest.anchor.y) < .08f);
            }
            auto level = CarrierPins::unroll(motion.landing);
            assert(fabsf(motion.rest.anchor.y - delta.y) < .001f &&
                   fabsf(level.anchor.y - CarrierPins::unroll({}).anchor.y - delta.y) < .001f);
        }
    puts("PASS both deck centers biased 30 cm forward with a winch clearance limit");
    for (int j : {0, 1}) {
        CarrierStraps straps{};
        CarrierStraps::Ends ends[4]{};
        V points[4][2]{}, initial[4][2]{};
        for (int i = 0; i < 4; ++i) {
            auto &e = ends[i];
            e.id = 10 + i;
            e.body[j] = 100;
            e.body[1-j] = 200;
            e.pos[j] = {i % 2 ? 1.f : -1.f, i < 2 ? -.65f : -4.8f, .45f, 42};
            e.pos[1-j] = {.8f, 1.4f, -.2f, 7};
            for (int k : {0, 1}) {
                initial[i][k] = points[i][k] = e.pos[k];
                e.point[k] = reinterpret_cast<unsigned char *>(&points[i][k]);
            }
        }
        V pivot{0, -3.464f, -.093f};
        for (float t : {1.f, .5f, 0.f, .5f, 1.f, 0.f}) {
            for (int i = 0; i < 4; ++i)
                ends[i].pos[j] = points[i][j];
            assert(straps.update(ends, pivot, t));
            for (int i = 0; i < 4; ++i) {
                assert(!memcmp(&points[i][1-j], &initial[i][1-j], sizeof(V)));
                assert(points[i][j]._w == 42);
                if (t == 1)
                    assert(points[i][j].y < initial[i][j].y - 3.7f);
            }
            if (!t)
                assert(!memcmp(initial, points, sizeof points));
        }
        for (int i = 0; i < 4; ++i)
            ends[i].pos[j] = points[i][j];
        ++ends[3].id;
        assert(!straps.update(ends, pivot, 1) && !memcmp(initial, points, sizeof points));
    }
    puts("PASS four native strap anchors, wheel ends untouched, exact stow and changed ID");
    CarrierPins::Values neutral{};
    neutral.anchor = {0, .0463f, .486f, .0463f};
    for (int i = 0; i < 6; ++i)
        neutral.axes[i] = i % 2 ? V{0, 0, 1} : V{0, 1, 0};
    CarrierPins::Group testPins{};
    assert(testPins.resolve(nullptr, nullptr));
    testPins.apply(neutral);
    preview.toggle(truck, r, load);
    assert(connected(load) && load.confirmed && attaches == 3);
    runDeck(70);
    assert(preview.active() && !preview.closing && connected(load) && attaches == 3);
    auto down = testPins.read();
    auto returned = CarrierPins::unroll(down, preview.contact.tilt);
    assert(fabsf(returned.anchor.y - neutral.anchor.y) < .001f &&
           fabsf(returned.anchor.z - neutral.anchor.z) < .001f);
    assert(fabsf(returned.axes[0].z) < .0001f);
    assert(down.anchor.y < -3.9f && fabsf(down.anchor.z - CarrierPins::rotated(neutral,base.p,1,preview.contact.tilt).anchor.z) < .01f &&
           fabsf(down.axes[0].z - sinf(preview.contact.tilt)) < .001f);
    // The ropes arrive after the native carrier constraints.
    for (int i = 0; i < 4; ++i)
        tie[i] = {i % 2 ? .997f : -.997f, i < 2 ? -.618f : -4.748f, .442f};
    ropesReady = true;
    runDeck(8);
    assert(preview.pins.straps.side == 0 && tie[0].y < -4);
    float ropeZ = tie[3].z;
    landingZ = .22f;
    runDeck(80);
    assert(tie[3].z > ropeZ && testPins.read().anchor.z > down.anchor.z);
    assert(fabsf(point(sheet, DeckSurface::toeY, -.0625f, 0).z - .229f) < .002f);
    landingZ = 0;
    runDeck(80);
    int callsBefore = roadCalls;
    int pinsBefore = pinChecks, ropesBefore = ropeChecks;
    runDeck(1200);
    assert(roadCalls - callsBefore <= 440);
    assert(pinChecks == pinsBefore && ropeChecks == ropesBefore && connected(load));
    preview.toggle(truck, r, load);
    runDeck(70);
    assert(pinChecks > pinsBefore && ropeChecks > ropesBefore && tie[0].y == -.618f);
    ropesReady = false;
    puts("PASS late native straps, zero pin/rope scans over 1200 parked frames, fresh checks on stow");
    assert(!preview.active() && connected(load) && !present && attaches == 3);
    auto stowed = testPins.read();
    assert(stowed.anchor.y == neutral.anchor.y && stowed.anchor.z == neutral.anchor.z &&
           stowed.axes[0].z == 0);
    // A new native latch while the bed is already down. Unlike the recovery
    // above, this must recenter once and preserve the result through stow.
    simulateSlope = true;
    carLength = 4.63f;
    load.onSlope = {.25f, -6.8f, .4f};
    V pivot{0, -3.46f, -.09f};
    for (float heading : {0.f, .11f, -.07f, 3.14159265f, 3.14159265f + .12f}) {
        carYaw = heading;
        down = CarrierPins::rotated(neutral, pivot, 1);
        down.anchor.x = .25f;
        testPins.apply(down);
        CarrierPins fresh{};
        fresh.move(load, truck, rigHeader, pivot, 1, .016f);
        assert(fresh.aligning() && testPins.read().anchor.x > .245f);
        for (int i = 0; i < 130; ++i)
            fresh.move(load, truck, rigHeader, pivot, 1, .016f);
        assert(!fresh.aligning());
        fresh.restore(load, truck, rigHeader);
        auto finalPin = testPins.read().anchor;
        float front = pivot.y + standardBed.hook + .20f;
        float targetY = fminf(pivot.y + (standardBed.lip + standardBed.hook + .20f) * .5f + .30f,
                              front - carLength * .5f);
        float offsetY = pivot.y + standardBed.slotY + neutral.anchor.y + 2.70f;
        float yaw = heading > 3.f ? heading - 3.14159265f : heading;
        V finalAxis = testPins.read().axes[0];
        assert(fabsf(finalAxis.x - sinf(yaw)) < .001f &&
               fabsf(finalAxis.y - cosf(yaw)) < .001f && fabsf(finalAxis.z) < .001f);
        float remainingYaw = yaw + atan2f(-finalAxis.x, finalAxis.y);
        float bodyX = finalPin.x - offsetY * finalAxis.x;
        float bodyY = pivot.y + standardBed.slotY + finalPin.y - offsetY * finalAxis.y;
        assert(fabsf(bodyY - targetY) < .001f);
        for (float end : {-1.f, 1.f}) {
            float alignedX = bodyX - end * carLength * .5f * sinf(remainingYaw);
            assert(fabsf(alignedX) < .001f);
        }
    }
    carYaw = 0;
    simulateSlope = false;
    puts("PASS native slope latch centers and straightens both ends forward and backward through stow");
    nativePins = false;
    original = false;
    puts("PASS native load recovery, manual re-open, second stow, no second hook");
    attached = false;
    step(8);
    assert(!load.car.valid());
    puts("PASS lowered deck native latch, release lockout, refusal, reverse, loaded manual stow and "
         "release");
    start();
    truckModel = Benson;
    driver = {};
    parkedTruck = true;
    original = true;
    carAt = {0, -2.2f, .6f};
    deckGuard.update(truck, .016f);
    assert(listedInteraction && listedTarget && filterChanges == 2);
    deckGuard.update(truck, .3f);
    assert(filterChanges == 2);
    deckGuard.update({}, .016f);
    assert(!listedInteraction && !listedTarget && filterChanges == 4);
    listedTarget = true;
    deckGuard.update(truck, .016f);
    assert(listedInteraction && listedTarget && filterChanges == 5);
    deckGuard.release();
    assert(!listedInteraction && listedTarget && filterChanges == 6);
    listedTarget = false;
    original = false;
    deckGuard.update(truck, .016f);
    assert(filterChanges == 6);
    load.truck = truck;
    load.car = car;
    deckGuard.update(truck, .3f);
    assert(listedInteraction && listedTarget && filterChanges == 8);
    carAt.y = -8;
    deckGuard.update(truck, .3f);
    assert(!listedInteraction && !listedTarget && filterChanges == 10);
    deckGuard.release();
    puts("PASS deck car interaction exclusion, factory cargo, empty deck, existing blocks and cleanup");
    auto press = [](bool pad, bool e = false, bool inside = true, bool moving = false) {
        return hold.update(.05f, inside, moving, pad, e);
    };
    press(true);
    press(true);
    assert(press(false) == LeverResult::None);
    for (int i = 0; i < 15; ++i)
        assert(press(true) == LeverResult::None);
    assert(hold.update(.05f, true, false, true, false, true) == LeverResult::Run);
    for (int i = 0; i < 40; ++i)
        assert(press(true) == LeverResult::None);
    assert(press(false) == LeverResult::None);
    press(true);
    press(true, false, false);
    for (int i = 0; i < 18; ++i)
        assert(press(true) == LeverResult::None);
    press(false);
    for (int i = 0; i < 15; ++i)
        assert(press(false, true) == LeverResult::None);
    assert(press(false, true) == LeverResult::Run);
    press(false);
    // An incomplete native hold never falls through to a local deadline.
    for (int i = 0; i < 60; ++i)
        assert(hold.update(.05f, true, false, true, false, false) == LeverResult::None);
    assert(hold.update(.03f, true, false, true, false, true) == LeverResult::Run);
    press(false);
    for (int i = 0; i < 16; ++i)
        assert(hold.update(.05f, true, false, true, false, false) == LeverResult::None);
    assert(press(false) == LeverResult::None);
    assert(hold.update(.05f, true, false, true, false, true) == LeverResult::Run);
    press(false);
    // The game can complete a DualSense interaction after the bound
    // input has gone up, or when gameplay input reports no physical key.
    assert(hold.update(.05f, true, false, false, false, true) == LeverResult::Run);
    assert(hold.update(.05f, true, false, false, false, true) == LeverResult::None);
    assert(hold.update(.05f, false, false, false, false, true) == LeverResult::None);
    assert(hold.update(.05f, true, true, false, false, true) == LeverResult::None);
    puts("PASS native completion without a raw button, short press, repeat and exit guards, legacy E");
    for (float x : {-1.29f, 1.29f, -2.7f, 2.7f}) {
        start();
        truckModel = Benson;
        driver = {};
        original = true;
        parkedTruck = true;
        carAt = {x, -4.38f, .2f};
        assert(findCarrier(ped) == truck && ignoreCar);
        assert(station(truck) == Station::Deck && !atSteelControl(truck));
        carAt.y = steelControlY;
        assert(station(truck) == Station::SteelLever && atSteelControl(truck));
        carAt.y = -2.87f;
        assert(station(truck) == Station::Outside);
        carAt.y = 0;
        assert(!findCarrier(ped).valid());
    }
    puts("PASS control boxes on either side under a loaded car, no prior cab registration");
    start();
    truckModel = Benson;
    shapedBed = true;
    deck = 1.22f;
    step(1, Toggle);
    assert(fabsf(r.rear + lipOffset(r) + 5.77f) < .012f);
    auto checkPins = [] {
        for (float x : {-1.3695f, 1.3695f}) {
            V want = hingePoint(r, x), p = point(sheet, 3.353f, x - .0625f, .045f);
            assert(fabsf(p.z - want.z) < .001f && hypotf(p.x - want.x, p.y - want.y) < .001f);
        }
    };
    for (int i = 0; i < 62; i++) {
        step();
        checkPins();
    }
    assert(r.mode == Ready);
    truckPos.z = -.09f;
    step();
    checkPins();
    step(18, Toggle);
    checkPins();
    step(50);
    assert(!present);
    puts("PASS both pin positions while lowering, raising, banked and under suspension travel");
    for (float height : {1.05f, 1.23f, 1.63f}) {
        for (float heading : {0.f, 1.4f, -2.8f}) {
            start();
            truckModel = Benson;
            deck = height;
            yaw = heading;
            step(80, Toggle);
            assert(r.mode == Ready);
            V top = point(sheet, 3.353f, -.0625f, .045f);
            V foot = point(sheet, -3.345f, -.0625f, .045f);
            float reach = (top.x - r.anchor.x) * r.forward.x + (top.y - r.anchor.y) * r.forward.y;
            assert(fabsf(reach + .65f) < .001f && fabsf(foot.z - .012f) < .001f);
            assert(fabsf(top.z - height - .012f) < .001f);
            truckPos.z = -.07f;
            step(2);
            assert(fabsf(point(sheet, 3.353f, -.0625f, .045f).z - top.z + .07f) < .002f &&
                   fabsf(point(sheet, -3.345f, -.0625f, .045f).z - .012f) < .002f);
            truckPos.z = 0;
            step(2);
            step(2, LipUp);
            V higher = point(sheet, 3.353f, -.0625f, .045f);
            assert(fabsf(higher.z - top.z - .02f) < .001f &&
                   fabsf(point(sheet, -3.345f, -.0625f, .045f).z - .012f) < .001f);
            step(2, LipDown);
            assert(r.heightCm == 0);
            step(2, Rearward);
            V movedTop = point(sheet, 3.353f, -.0625f, .045f);
            float shift = (movedTop.x - top.x) * r.forward.x + (movedTop.y - top.y) * r.forward.y;
            assert(fabsf(shift + .10f) < .001f && collision && r.mode == Ready && spawns == 1);
            noRoad = true;
            step(2, Rearward);
            assert(r.lipCm == -85 && collision && r.mode == Ready && isfinite(r.pitch));
            noRoad = false;
            step(2, Forward);
            step(2, Forward);
            assert(r.lipCm == -65 && collision && r.mode == Ready);
            for (int j = 0; j < 13; j++)
                step(2, Forward);
            assert(r.lipCm == 45 && collision && r.mode == Ready && spawns == 1);
            step(70, Toggle);
            step(80, Toggle);
            assert(r.lipCm == 45 && r.mode == Ready && spawns == 2);
        }
    }
    for (float groundAtFoot : {-1.4f, -.6f, .7f, 1.5f, -6.f}) {
        start();
        truckModel = Benson;
        deck = 1.23f;
        landingZ = groundAtFoot;
        step(80, Toggle);
        assert(r.mode == Ready && collision && isfinite(r.pitch));
        if (groundAtFoot > -4)
            assert(fabsf(point(sheet, -3.345f, -.0625f, .045f).z - landingZ - .012f) < .002f);
        step(70, Toggle);
        assert(!present && r.mode == Idle);
    }
    start();
    truckModel = Benson;
    noRoad = true;
    step(80, Toggle);
    assert(r.mode == Ready && collision && isfinite(r.pitch));
    puts("PASS ramp deploys on uphill/downhill and missing terrain readings");
    puts("PASS Benson 65 cm rear lip, 2 cm vertical trim, horizontal trim, limits, fallback, stow and "
         "ground contact");
    for (int seat = 0; seat < 3; seat++) {
        start();
        original = true;
        attached = seat != 2;
        truckModel = Benson;
        bedId = BensonTransport;
        driver = seat == 0 ? truck : car;
        carAt = {0, -1.8f, 1.05f};
        deck = 1.22f;
        mode = 1;
        step(80, Toggle);
        assert(r.mode == Ready && r.originalCar == car && !angle && !load.car.valid());
        driver = car;
        step(5);
        assert(attached == (seat != 2));
        attached = false;
        step(30);
        assert(!attaches);
        carAt.y = -4.48f;
        step(6);
        assert(!attaches && r.approaching == car);
        carAt.y = -1.8f;
        carAt.x = .51f;
        carYaw = seat == 2 ? 3.14159265f : 0;
        carSpeed = .9f;
        step(16);
        assert(!attaches);
        carSpeed = 0;
        step(22);
        assert(attaches == 1 && load.confirmed);
        attached = false; // the game handled its release prompt
        step(30);
        assert(!load.car.valid());
        assert(!attached && attaches == 1);
    }
    puts("PASS factory cargo, no premature latch, short reverse, both orientations, release lockout");
    start();
    truckModel = Benson;
    deck = 2.42f;
    bedId = bensonBeds[9];
    step(1, Toggle);
    assert(!spawns && bedId == bensonBeds[9] && strstr(lastMessage, "occupied"));
    puts("PASS occupied Benson preserved");
    for (uint64_t key : {Benson, MB210}) {
        for (float top : {0.f, 3.45f}) {
            start();
            truckModel = key;
            bedId = bensonBeds[0];
            deck = 1.25f;
            roof = top;
            assert(steelAvailable(truck));
            loadBlocked = true;
            assert(!steelAvailable(truck));
            step(5, Toggle);
            assert(!spawns && r.mode == Idle && strstr(lastMessage, "occupied"));
            loadBlocked = false;
            step(80, Toggle);
            assert(r.mode == Ready && r.boxed == (top > 0) && collision);
            assert(fabsf(lip(r).z - deck - .012f) < .002f);
            loadBlocked = true; // A deployed ramp can always be stowed.
            assert(steelAvailable(truck));
            step(80, Toggle);
            assert(!present && r.mode == Idle);
        }
    }
    puts("PASS steel ramp needs an empty flat bed or box, measured below the roof");
    start();
    truckModel = Benson;
    bedId = BensonTransport;
    deck = 1.25f;
    deckDraw::enabled = true;
    assert(slidingBed(truck) && !steelAvailable(truck));
    step(5, Toggle);
    assert(!spawns && r.mode == Idle && strstr(lastMessage, "sliding bed"));
    bedId = bensonBeds[0];
    assert(!slidingBed(truck) && steelAvailable(truck));
    deckDraw::enabled = false;
    bedId = BensonTransport;
    assert(!slidingBed(truck) && steelAvailable(truck));
    puts("PASS sliding beds use their own controls, steel stays as fallback without them");
    for (Command cmd : {Toggle, ForcePlate}) {
        start();
        truckModel = MB210;
        bedId = bensonBeds[0];
        deck = 1.25f;
        walls = true;
        assert(!steelAvailable(truck));
        step(5, cmd);
        assert(!spawns && r.mode == Idle && strstr(lastMessage, "only flat beds"));
        roof = 3.45f; // The same side walls are fine below a roof.
        assert(steelAvailable(truck));
    }
    puts("PASS open bodies with high walls take no steel ramp, boxes do");
    for (float top : {0.f, 3.45f}) {
        start();
        truckModel = Benson;
        bedId = bensonBeds[0];
        roof = top;
        step(80, Toggle);
        assert(r.mode == Ready);
        approach();
        step(40);
        assert(rigid && !attaches && load.confirmed && load.mount.active);
        step(80, Toggle);
        assert(!present && rigid && connected(load));
        driver = truck;
        velocity = 4;
        step(10);
        assert(rigid && trackCollisionOff && trackReleaseTruck(car) != truck);
        velocity = 0;
        step(80, Toggle);
        assert(r.mode == Ready && rigid);
        driver = car;
        assert(trackReleaseTruck(car) == truck);
        trackControl();
        step(60);
        assert(!rigid && !load.car.valid() && !trackStatic && !trackCollisionOff && rigidCalls == 1);
        approach();
        step(40);
        assert(rigid && load.confirmed && rigidCalls == 2);
        trackControl();
        step(10);
    }
    puts("PASS cars on flat beds and in boxes are held, carried, released and held again");
    for (uint32_t body : {FoldingRampBed, 0x894bee2bu}) { // With or without a known ID.
        start();
        truckModel = MB210;
        bedId = body;
        deck = 1.25f;
        assert(foldingRampBed(truck) == (body == FoldingRampBed));
        assert(steelAvailable(truck) != foldingRampBed(truck));
        if (foldingRampBed(truck)) for (Command cmd : {Toggle, ForcePlate}) {
            step(5, cmd);
            assert(!spawns && r.mode == Idle && strstr(lastMessage, "own ramps"));
        }
        shapedBed = true;
        driver = car;
        auto drive = [](int n) {
            for (int i = 0; i < n; ++i) {
                frame(r, load, .05f, None);
                fixedBodyArrival.tick(driver, .05f);
            }
        };
        const V parkedAt{0, -1.2f, .84f};
        carAt = parkedAt;
        drive(60);
        assert(!rigid); // Entering a car that already stands there changes nothing.
        carAt = {0, -9.f, 0};
        drive(6);
        carAt = parkedAt;
        carSpeed = 2;
        drive(30);
        assert(!rigid);
        carSpeed = 0;
        drive(40);
        assert(rigid && load.confirmed && !attaches && rigidCalls == 1);
        trackControl();
        drive(60);
        assert(!rigid && !load.car.valid() && rigidCalls == 1);
        carAt = {0, -9.f, 0};
        drive(6);
        carAt = parkedAt;
        drive(40);
        assert(rigid && load.confirmed && rigidCalls == 2 && !spawns);
        trackControl();
        drive(40);
        assert(!rigid);
        carAt = {0, carrierRear(truck, MB210) + .9f, .84f}; // Backed up, still on the bed.
        drive(40);
        assert(!rigid);
        carAt = parkedAt;
        drive(40);
        assert(rigid && load.confirmed && rigidCalls == 3);
        trackControl();
        drive(10);
        // Both axles on the deck are enough, well short of the front wall.
        const float tail = carrierRear(truck, MB210);
        carAt = {0, tail + .9f, .84f};
        drive(6);
        carAt = {0, tail + 1.1f, .84f};
        drive(40);
        assert(!rigid);
        carAt = {0, tail + 1.3f, .84f};
        drive(12);
        assert(rigid && rigidCalls == 4);
        drive(10);
        trackControl();
        drive(40);
        assert(!rigid && rigidCalls == 4); // Not taken again on the way out.
        fixedBodyArrival = {};
    }
    for (bool reverse : {false, true}) {
        start();
        truckModel = MB210;
        bedId = FoldingRampBed;
        strapsReady = true;
        driver = car;
        auto drive = [](int n) {
            for (int i = 0; i < n; ++i) {
                frame(r, load, .05f, None);
                fixedBodyArrival.tick(driver, .05f);
            }
        };
        auto tied = [] { return straps[0] && straps[1] && straps[2] && straps[3]; };
        shapedBed = true;
        deck = 1.25f;
        carYaw = reverse ? 3.14159265f : 0.f;
        const V home{0, -1.2f, .84f};
        carAt = {0, -9.f, 0};
        drive(6);
        carAt = home;
        drive(40);
        assert(tied() && strapCalls == 4 && load.confirmed && connected(load));
        // The car keeps its own physics, so springs and doors go on working.
        assert(!rigid && !rigidCalls && !attached && !trackStatic && !trackCollisionOff);
        driver = truck;
        velocity = 15;
        carAt.z -= .06f;
        drive(40);
        assert(tied() && strapCalls == 4 && !trackStatic && !trackCollisionOff);
        straps[2] = 0; // The game dropped one.
        drive(40);
        assert(tied() && strapCalls == 8);
        driver = car;
        assert(trackReleaseTruck(car) != truck);
        velocity = 0;
        assert(trackReleaseTruck(car) == truck);
        trackControl();
        drive(40);
        assert(!straps[0] && !straps[1] && !straps[2] && !straps[3] && !load.car.valid() && strapCalls == 8);
        carAt = {0, -9.f, 0};
        drive(6);
        carAt = home;
        drive(40);
        assert(tied() && strapCalls == 12);
        carAt = {3.f, -9.f, 0}; // Torn off.
        straps[0] = 0;
        drive(10);
        assert(!load.car.valid() && !straps[1] && !straps[2] && !straps[3]);
        fixedBodyArrival = {};
    }
    puts("PASS straps hold a car with its own physics, are replaced when lost and cut on release");
    puts("PASS the MB2-10 bed with folding ramps gets no steel ramp, a car driven onto any fixed body is held once per arrival and again after backing up");
    start();
    truckModel = Benson;
    bedId = BensonTransport;
    deck = 1.25f;
    step(1, Inspect);
    assert(lastBenson == truck && !spawns && strstr(lastMessage, "Benson"));
    driver = {};
    carAt = {1.8f, 0, 0};
    step(1, Toggle);
    assert(!spawns);
    carAt = {0, -4.5f, 0};
    step(1, Toggle);
    assert(!spawns);
    step(2, Lever);
    assert(!spawns);
    carAt = {-1.8f, steelControlY, 0};
    velocity = 2;
    step(1, Toggle);
    assert(!spawns);
    velocity = 0;
    step(80, Lever);
    assert(r.key == Benson && r.mode == Ready && collision);
    step(2, LipDown);
    assert(r.heightCm == -2 && r.mode == Ready && collision);
    step(2, LipUp);
    assert(r.heightCm == 0 && r.mode == Ready);
    carAt = {0, -5, 0};
    step(2, Lever);
    assert(r.mode == Ready);
    carAt = {1.8f, steelControlY, 0};
    step(70, Lever);
    assert(!present && r.mode == Idle);
    step(80, Lever);
    assert(r.mode == Ready);
    approach();
    step(30);
    assert(load.confirmed && attached && load.truckKey == Benson);
    step(70, Toggle);
    assert(!present && attached && connected(load));
    driver = truck;
    step(80, Toggle);
    assert(r.mode == Ready);
    driver = car;
    attached = false; // the game handled its release prompt
    step(30);
    assert(!load.car.valid());
    assert(!attached && attaches == 1);
    start();
    truckModel = Benson;
    mode = 1;
    step(180, Toggle);
    assert(r.mode == Down && !spawns);
    step(80, Toggle);
    assert(r.mode == Idle && !angle);
    puts("PASS Benson bed inspection, cab and rear-side interlocks, ramp, transport, release and joint");
    start();
    truckModel = 9;
    step(5, Toggle);
    assert(!spawns && r.mode == Idle);
    start();
    velocity = 2;
    step(5, Toggle);
    assert(!spawns && r.mode == Idle);
    start();
    deck = 3.3f;
    step(5, ForcePlate);
    assert(!spawns && r.mode == Idle);
    start();
    step(5, Inspect);
    assert(!spawns && r.mode == Idle);
    start();
    rayHit = false;
    step(5, Toggle);
    assert(!spawns);
    step(80, ForcePlate);
    assert(r.mode == Ready);
    puts("PASS model, stopped, box, inspect, missing ray and manual override");
    for (float heading : {0.f, 1.57f, -2.7f, 3.14f}) {
        start();
        yaw = heading;
        step(80, Toggle);
        assert(r.mode == Ready && present && collision);
        step(70, Toggle);
        assert(r.mode == Idle && !present && deletes == 1);
    }
    start();
    step(16, Toggle);
    step(30, Toggle);
    assert(!present && deletes == 1);
    start();
    misaligned = true;
    step(80, Toggle);
    assert(!present && !collision);
    puts("PASS steel ramp headings, stow, cancellation and misalignment");
    for (auto key : {Benson, Mule}) {
        start();
        truckModel = key;
        step(12, Toggle);
        velocity = 8;
        for (int j = 0; j < 70; j++) {
            truckPos.x += .12f;
            truckPos.y -= .16f;
            yaw += .015f;
            step();
            assert(present && spawns == 1 && deletes == 0);
            if (key == Benson)
                checkPins();
        }
        assert(r.mode == Ready && collision);
        for (int j = 0; j < 30; ++j) {
            velocity = j < 10 ? 16 : -3;
            yaw -= .02f;
            truckPos.y += .2f;
            truckPos.z = landingZ = .04f * j;
            noRoad = j == 14;
            step();
            assert(present && collision && r.mode == Ready && !deletes && spawns == 1);
            V top = point(sheet, 3.353f, -.0625f, .045f), expected = lip(r);
            assert(hypotf(top.x - expected.x, top.y - expected.y) < .002f);
            assert(fabsf(top.z - expected.z) < .002f);
            assert(fabsf(point(sheet, -3.345f, -.0625f, .045f).z - landingZ - .012f) < .002f);
            if (key == Benson)
                checkPins();
        }
        velocity = 0;
        step(30);
        assert(present && collision && !deletes);
        step(70, Toggle);
        assert(!present && r.mode == Idle && deletes == 1);
        start();
        truckModel = key;
        step(80, Toggle);
        truckModel = 9;
        step();
        assert(!present && r.mode == Idle && deletes == 1);
    }
    puts("PASS both trucks keep one plate through motion, turns, terrain changes and reverse; manual stow "
         "and lost truck cleanup");
    for (int sign = 1; sign <= 2; ++sign) {
        start();
        mode = sign;
        step(180, Toggle);
        assert(r.mode == Down && !spawns);
        step(80, Toggle);
        assert(r.mode == Idle && !angle);
    }
    start();
    mode = 3;
    step(200, Toggle);
    assert(r.mode == Ready && !angle && spawns == 1);
    puts("PASS positive, reverse and unresponsive joint");
    start();
    step(80, Toggle);
    driver = car;
    carAt = {0, -1.2f, 0.85f};
    step(25);
    assert(!attaches);
    approach();
    carSpeed = 2;
    step(25);
    assert(!attaches);
    carSpeed = 0;
    carYaw = 1;
    step(25);
    assert(!attaches);
    carYaw = 0;
    carAt.x = 1;
    step(25);
    assert(!attaches);
    carAt.x = 0;
    carAt.z = -0.15f;
    step(25);
    assert(!attaches);
    carAt.z = 0.84f;
    step(8);
    assert(!attaches);
    step(24);
    assert(attached && load.confirmed && attaches == 1);
    step(70, Toggle);
    assert(!present && attached);
    driver = truck;
    velocity = 4;
    step(10);
    assert(attached);
    velocity = 0;
    step(80, Toggle);
    assert(attached && r.mode == Ready);
    driver = car;
    attached = false; // the game handled its release prompt
    step(30);
    assert(!load.car.valid());
    assert(!attached && attaches == 1);
    puts("PASS rear approach, speed, direction, lateral and vertical limits, latch, haul and unload");
    start();
    step(80, Toggle);
    approach();
    refuse = true;
    step(70);
    assert(!load.car.valid() && !load.confirmed && !attached && attaches == 1);
    start();
    step(80, Toggle);
    approach();
    carWidth = 3.1f;
    step(40);
    assert(!attaches);
    puts("PASS Mule refused attachment and oversize vehicle");
    for (int scenario = 0; scenario < 4; ++scenario) {
        start();
        truckModel = Benson;
        bedId = BensonTransport;
        step(80, Toggle);
        assert(r.mode == Ready);
        approach();
        if (scenario == 0)
            carWidth = 2.55f;
        else if (scenario == 1)
            carLength = 5.7f;
        else if (scenario == 2)
            carWidth = carLength = 0;
        else {
            carWidth = 3.1f;
            refuse = true;
        }
        step(70);
        assert(attaches == 1 && attached == !refuse && load.confirmed == !refuse);
        if (refuse) {
            assert(!load.car.valid() && strstr(lastMessage, "not confirmed"));
            step(60);
            assert(attaches == 1);
            refuse = false;
            approach();
            step(30);
            assert(attaches == 2 && load.confirmed);
        }
    }
    puts("PASS Benson wide, long and unknown sizes, native refusal and re-approach");
    start();
    truckModel = MB210;
    bedId = 0x1c20a854;
    driver = {};
    parkedTruck = true;
    assert(!transporter(truck) && bedId == 0x1c20a854);
    // Simulate an existing MB2-10 already equipped with a carrier bed.
    bedId = MBTransport;
    largeBones = true;
    assert(transporter(truck) && bedId == MBTransport);
    puts("PASS MB2-10 recognizes the existing carrier bed and leaves other beds alone");
    alternate = false;
    Pose mbBase{{0,0,0,1}, {0,-4.256f,-.448f}, {1,1,1}};
    Pose mbSlot = mbBase;
    mbSlot.p.y += 1.7118f;
    mbSlot.p.z += .6698f;
    memcpy(poses + 48 + 96 * 4, slots, sizeof slots);
    memcpy(poses + 48 * 6, &mbBase, 48);
    memcpy(poses + 48 * 7, &mbSlot, 48);
    carAt = {-1.85f, 3.684f, 0};
    assert(station(truck) == Station::Hood);
    carAt = {1.85f, -2.78f, 0};
    assert(station(truck) == Station::SteelLever);
    carAt = {-1.85f, -5.20f, 0};
    assert(station(truck) == Station::Deck);
    preview.toggle(truck, r, load);
    runDeck(75);
    assert(preview.active() && preview.lowered.key == MB210 && preview.support.verified);
    assert(fabsf(point(sheet, DeckSurface::toeY, -.0625f, 0).z - DeckContact::pad) < .002f);
    auto angled = CarrierPins::rotated(neutral, mbBase.p, 1, preview.contact.tilt, largeBed);
    auto levelMB = CarrierPins::unroll(angled, preview.contact.tilt, largeBed);
    assert(fabsf(levelMB.anchor.y - neutral.anchor.y) < .001f &&
           fabsf(levelMB.anchor.z - neutral.anchor.z) < .001f);
    driver = truck;
    preview.toggle(truck, r, load, true);
    runDeck(75);
    assert(!preview.active() && !present);
    puts("PASS MB2-10 hood, side, lever, large deck ground contact, carrier slot and cab stow");
    original = true;
    preview.toggle(truck, r, load, true);
    assert(!preview.active());
    original = false;
    seatedProbeTest = true;
    preview.toggle(truck, r, load, true);
    assert(preview.active() && preview.key == MB210);
    seatedProbeTest = false;
    runDeck(75);
    preview.toggle(truck, r, load, true);
    runDeck(75);
    assert(!preview.active() && !present);
    puts("PASS MB2-10 cab self-filter, two-lane check and unsecured car veto");

    // A reload with the large deck down strands its transparent wheel support.
    origin = {.0625f, -6.8f, .65f};
    rot = {};
    oldSupport = present = collision = true;
    transparent = false;
    assert(!canRollDeck(truck, r, load) && present);
    transparent = true;
    assert(canRollDeck(truck, r, load) && present);
    preview.support.sheet = sheet;
    assert(!staleSupport(truck, sheet));
    preview.support.sheet = {};
    onSurface = true;
    preview.toggle(truck, r, load, true);
    assert(!preview.active() && present && collision);
    onSurface = false;
    preview.toggle(truck, r, load, true);
    assert(preview.active() && !present);
    oldSupport = false;
    runDeck(75);
    assert(preview.support.verified);
    preview.toggle(truck, r, load, true);
    runDeck(75);
    assert(!preview.active() && !present);
    groundBias = deck - .41f;
    step(80, Toggle);
    assert(r.mode == Ready && fabsf(r.road) < .001f && collision);
    step(80, Toggle);
    assert(r.mode == Idle && !present);
    puts("PASS MB2-10 reload, occupied and visible sheet guards, 41 cm false road reading and steel stow");

    groundBias = 0;
    carModel = Bulldozer;
    carWidth = 3.81f;
    carLength = 6.61f;
    for (bool reverse : {false, true}) {
        driver = truck;
        preview.toggle(truck, r, load, true);
        runDeck(75);
        assert(preview.support.verified);
        driver = car;
        carYaw = reverse ? 3.14159265f : 0.f;
        driveOntoBed(-1);
        runDeck(5);
        driveOntoBed(3.78f, -.11f);
        int beforePins = pinChecks;
        runDeck(30);
        assert(rigid && connected(load) && load.confirmed && !attaches && pinChecks == beforePins);
        assert(trackStatic && trackCollisionOff);
        assert(fabsf(mountRotation.x - (reverse ? -1.f : 1.f) * preview.contact.tilt) < .001f);
        assert((mountRotation.z > 3.f) == reverse);
        V lowered = carAt;
        int calls = rigidCalls;
        runDeck(20);
        assert(rigidCalls == calls);
        driver = truck;
        preview.toggle(truck, r, load, true);
        runDeck(80);
        assert(!preview.active() && rigid && connected(load) && mountRotation.x == 0);
        step(); // After stow the main loop switches from preview.tick to frame.
        assert(trackStatic && !trackCollisionOff);
        assert(DeckContact::separation(carAt, load.mount.home) < .001f && carAt.y > lowered.y + 3.5f);
        carAt.x += .40f;
        velocity = 10.f;
        calls = rigidCalls;
        step(45);
        assert(rigid && trackStatic && trackCollisionOff && rigidCalls == calls);
        velocity = 0;
        step(12);
        assert(rigid && fabsf(carAt.x) < .001f);
        preview.toggle(truck, r, load, true);
        runDeck(80);
        assert(DeckContact::separation(carAt, lowered) < .001f && !attaches);
        driver = car;
        velocity = 2;
        trackControl();
        assert(rigid);
        velocity = 0;
        trackControl();
        runDeck(50);
        assert(!rigid && !load.car.valid() && preview.lowered.blocked == car);
        assert(!trackStatic && !trackCollisionOff);
        driver = truck;
        preview.toggle(truck, r, load, true);
        runDeck(75);
    }
    original = rigid = true;
    carAt = {0, -2.7f, .9f};
    load = {}; // A stowed direct attachment survives a VISE reload.
    preview.toggle(truck, r, load, true);
    assert(load.mount.active && load.confirmed && preview.active());
    runDeck(75);
    original = false;
    preview.toggle(truck, r, load, true);
    runDeck(75);
    assert(rigid && !preview.active());
    driver = car;
    trackControl();
    step(10);
    assert(!load.car.valid() && !rigid);
    puts("PASS tracked rigid mounting, reverse, stow, drift repair, re-open, driver unlock and recovery");

    driver = truck;
    step(80, Toggle);
    assert(r.mode == Ready);
    refuse = true;
    approach();
    step(60);
    assert(!load.car.valid() && r.blocked == car && !rigid && !attaches);
    refuse = false;
    approach();
    step(40);
    assert(rigid && connected(load) && load.confirmed && !attaches);
    trackControl();
    step(20);
    assert(!rigid && !load.car.valid() && r.blocked == car);
    driver = truck;
    step(80, Toggle);
    assert(!present && r.mode == Idle);
    puts("PASS tracked external ramp, refusal, re-approach and release lockout");

    for (uint64_t key : {Biff, Rubble, D7700, Yankee, Mule}) {
        start();
        truckModel = key;
        largeBones = true;
        const DeckSpec &shape = largeCarrier(key) ? largeBed : standardBed;
        Pose fitted = largeCarrier(key) ? mbBase : base;
        fitted.p.y = shape.originY - .70f;
        Pose fitSlot = fitted;
        fitSlot.p.y += shape.slotY;
        fitSlot.p.z += shape.slotZ;
        memcpy(poses + 48 * 6, &fitted, 48);
        memcpy(poses + 48 * 7, &fitSlot, 48);
        bedId = largeCarrier(key) ? BensonTransport : MBTransport;
        assert(!carrier(truck) && !cargoTracker::carrierBed(key, bedId));
        bedId = carrierPart(key);
        assert(carrier(truck) && cargoTracker::carrierBed(key, bedId));
        assert(fabsf(carrierDeckShift(truck, key) + .70f) < .001f);
        deck = .8f + fitSlot.p.z;
        driver = {};
        parkedTruck = true;
        const V hood = hoodPoint(key);
        carAt = {hood.x - .5f, hood.y, 0};
        assert(station(truck) == Station::Hood);
        carAt = {-1.8f, deckControlY(truck, key), 0};
        assert(station(truck) == Station::Deck && canRollDeck(truck, r, load));
        Entity existing{};
        driver = truck;
        assert(canRollDeck(truck, Ramp{}, Cargo{}, &existing, true) && !existing.valid());
        driver = {};
        preview.toggle(truck, r, load);
        runDeck(75);
        assert(preview.active() && preview.support.verified && carrierRamp(preview.lowered));
        assert(preview.spec.bone == shape.bone && preview.parts[0].rest.p.y == fitted.p.y);
        const bool tracks = key == Rubble || key == Mule;
        if (tracks) {
            carModel = Bulldozer;
            carWidth = 3.81f;
            carLength = 6.61f;
        }
        driver = car;
        driveOntoBed(-1);
        runDeck(5);
        driveOntoBed(2.8f);
        runDeck(30);
        assert(connected(load) && load.confirmed);
        assert(tracks ? rigid && !attaches : !rigid && attaches == 1);
        driver = truck;
        preview.toggle(truck, r, load, true);
        runDeck(75);
        assert(!preview.active() && !present && connected(load));
        preview.toggle(truck, r, load, true);
        runDeck(75);
        assert(preview.active() && connected(load));
        if (tracks) {
            driver = car;
            trackControl();
            driver = truck;
        } else {
            attached = false;
        }
        runDeck(10);
        assert(!load.car.valid());
        preview.toggle(truck, r, load, true);
        runDeck(75);
        assert(!preview.active());
        step(80, Toggle);
        assert(r.mode == Ready && carrierRamp(r));
        step(80, Toggle);
        assert(r.mode == Idle && !present);
        fitSlot.p.y += .35f;
        memcpy(poses + 48 * 7, &fitSlot, 48);
        assert(!canRollDeck(truck, r, load, nullptr, true));
    }
    puts("PASS five factory carriers, fitted bed guard, shifted rigs, hood, native and tracked loading, steel ramp");


    assert(carrierSizeFits(Benson, 2.61f, 6.01f));
    assert(carrierSizeFits(MB210, 2.61f, 6.01f));
    assert(carrierSizeFits(MB210, 3.81f, 6.61f));
    assert(!carrierSizeFits(Benson, 3.81f, 6.01f));
    assert(!carrierSizeFits(Benson, 3.36f, 9.51f));
    assert(!carrierSizeFits(MB210, 3.36f, 9.51f));
    assert(carrierSizeFits(Mule, 2.61f, 6.01f));

    start();
    truckModel = Benson;
    bedId = BensonTransport;
    carWidth = 2.61f;
    carLength = 6.01f;
    driver = car;
    r.mode = Ready;
    r.truck = truck;
    r.key = Benson;
    r.rear = -5.35f;
    r.bed = .45f;
    r.approaching = car;
    carAt = {0, -3.05f, r.bed + 2.1f};
    for (int i = 0; i < 12; ++i)
        latch(.10f, r, load);
    assert(!attaches);
    carAt.z = r.bed + 1.75f;
    for (int i = 0; i < 12; ++i)
        latch(.10f, r, load);
    assert(attaches == 1 && load.truck == truck && load.car == car);
    clearCarrierSlot(truck);
    puts("PASS raised carrier height takes the original native attachment path");

    // The native compatibility rejection can only be reconsidered during the
    // synchronous request for the carrier and selected vehicle.
    static unsigned char ownerCar[16]{}, riderCar[16]{}, unrelatedCar[16]{};
    static int filterData;
    carrierSlot::originalAccept = [](unsigned char *, const void *, void *) { return false; };
    carrierSlot::originalAttach = [](unsigned char *, unsigned char *candidate, int fixed, int slot,
                                     bool remote) -> unsigned {
        assert(fixed == 1 && slot == -1 && !remote);
        return carrierSlot::acceptsLoad(candidate, &filterData, nullptr) ? 0u : 6u;
    };
    assert(carrierSlot::attachLoad(ownerCar, riderCar, 1, -1, false) == 6);
    carrierSlot::Attempt request{ownerCar, riderCar, false};
    carrierSlot::attempt = &request;
    assert(carrierSlot::attachLoad(ownerCar, riderCar, 1, -1, false) == 6 && request.result == 6);
    request.fitsCarrier = true;
    assert(carrierSlot::attachLoad(ownerCar, unrelatedCar, 1, -1, false) == 6 && !request.usedFit);
    assert(carrierSlot::attachLoad(ownerCar, riderCar, 1, -1, false) == 0 && request.usedFit);
    assert(!carrierSlot::acceptsLoad(riderCar, &filterData, nullptr));
    assert(!request.checking);
    carrierSlot::attempt = nullptr;
    carrierSlot::originalAttach = nullptr;
    puts("PASS native carrier compatibility fallback limited to the load area and one selected pair");

    start();
    truckModel = Benson;
    auto &second = trackVehicle(secondTruck);
    assert(findVehicle(truck) == &fixture && findVehicle(secondTruck) == &second);
    preview.truck = truck;
    preview.key = Benson;
    preview.initial = {rigHeader, poses, rigHeader};
    second.deck.truck = secondTruck;
    second.deck.key = MB210;
    second.deck.initial = {altHeader, alt, altHeader};
    second.deck.progress = .70f;
    second.cargo.truck = secondTruck;
    second.cargo.car = secondCar;
    second.steel.lipCm = 55;
    r.lipCm = 65;
    load.truck = truck;
    load.car = car;
    assert(cargoOwner(car) == truck && cargoOwner(secondCar) == secondTruck);
    assert(slideActive(truck) && slideActive(secondTruck) && r.lipCm != second.steel.lipCm);
    deckDraw::Selection firstSelection{rigHeader, 4, 4, 1}, secondSelection{altHeader, 4, 4, 1};
    firstSelection.vehicle = rigHeader;
    firstSelection.progress = .40f;
    secondSelection.vehicle = altHeader;
    secondSelection.progress = second.deck.progress;
    deckDraw::publish(firstSelection);
    deckDraw::publish(secondSelection);
    carrierSlot::set({truck, ownerCar, riderCar});
    carrierSlot::set({secondTruck, rigHeader, altHeader});
    assert(deckDraw::isMoving(rigHeader) && deckDraw::isMoving(altHeader));
    eraseVehicle(fixture);
    assert(!slideActive(truck) && slideActive(secondTruck) && second.deck.progress == .70f);
    assert(!deckDraw::selectionFor(rigHeader, nullptr).rig);
    assert(deckDraw::selectionFor(altHeader, nullptr).progress == .70f);
    assert(!deckDraw::isMoving(rigHeader) && deckDraw::isMoving(altHeader));
    assert(carrierSlot::matching(rigHeader, altHeader, 0) && !carrierSlot::matching(ownerCar, riderCar, 0));
    eraseVehicle(second);
    assert(!deckDraw::hasSelections.load() && !deckDraw::hasMovingDeck.load());
    assert(!carrierSlot::matching(rigHeader, altHeader, 0));
    puts("PASS independent carrier state, render selections, motion and native slots");

    namespace warning = deckWarning;
    assert(!warning::needsWarning(rigHeader));
    assert(warning::steelInMotion(Extend) && warning::steelInMotion(Retract));
    assert(warning::steelInMotion(Lower) && warning::steelInMotion(Raise));
    assert(!warning::steelInMotion(Idle) && !warning::steelInMotion(Checking));
    assert(!warning::steelInMotion(Ready) && !warning::steelInMotion(Down));
    warning::setSteelMotion(rigHeader, true);
    assert(warning::needsWarning(rigHeader) && !warning::needsWarning(altHeader));
    warning::setSteelMotion(altHeader, true);
    warning::setSteelMotion(rigHeader, false);
    assert(!warning::needsWarning(rigHeader) && warning::needsWarning(altHeader));
    warning::setSteelMotion(altHeader, false);
    assert(!warning::hasMovingSteel.load() && !warning::needsWarning(altHeader));
    static int plays{}, levels{}, stops{};
    static bool shifting{};
    unsigned char engine[warning::reverseState + 1]{};
    warning::originalUpdate = [](unsigned char *audio) {
        auto &active = audio[warning::reverseState];
        if (shifting)
            active = 1;
        else if (active == 1) {
            ++stops;
            active = 0;
        }
    };
    warning::play = [](unsigned char *, uint32_t cue) {
        assert(cue == warning::reverseCue);
        ++plays;
    };
    warning::setLevel = [](unsigned char *, uint32_t cue, float value) {
        assert(cue == warning::reverseCue && value > 0 && value < 1);
        ++levels;
    };
    for (int i = 0; i < 30; ++i)
        warning::keepReversing(engine);
    assert(plays == 1 && levels == 30 && stops == 0 && warning::requestedSound.load());
    warning::originalUpdate(engine);
    assert(stops == 1 && engine[warning::reverseState] == 0);
    shifting = true;
    warning::keepReversing(engine);
    assert(plays == 1 && levels == 30 && engine[warning::reverseState] == 1);
    warning::originalUpdate(engine);
    assert(stops == 1 && engine[warning::reverseState] == 1);
    shifting = false;
    warning::originalUpdate(engine);
    assert(stops == 2);
    puts("PASS factory cue starts once, stops with movement and preserves real reversing");

    namespace tracker = cargoTracker;
    static uint32_t attachedToBenson = 51, attachedToMB = 52;
    static int linkQueries{};
    tracker::hasCarrier = [](uint32_t index) {
        ++linkQueries;
        return (index == attachedToBenson && tracker::carrierBed(Benson, BensonTransport)) ||
               (index == attachedToMB && tracker::carrierBed(MB210, MBTransport));
    };
    tracker::original = [](uint32_t *item, uint32_t index, uint32_t slot) {
        *item = slot != tracker::trackerSlot ? BensonTransport
                : index == 51 ? 0x6cfddd3eu
                : index == 52 || index == 53 ? 0xbcd8a25fu : 0u;
    };
    uint32_t item{};
    tracker::read(&item, 51, tracker::bedSlot);
    assert(item == BensonTransport && linkQueries == 0);
    tracker::read(&item, 54, tracker::trackerSlot);
    assert(item == 0 && linkQueries == 0);
    tracker::read(&item, 51, tracker::trackerSlot);
    assert(item == 0 && tracker::masked.load());
    tracker::read(&item, 52, tracker::trackerSlot);
    assert(item == 0);
    tracker::read(&item, 53, tracker::trackerSlot);
    assert(item == 0xbcd8a25fu);
    attachedToBenson = 0;
    tracker::read(&item, 51, tracker::trackerSlot);
    assert(item == 0x6cfddd3eu);
    tracker::read(&item, 52, tracker::trackerSlot);
    assert(item == 0);
    assert(!tracker::carrierBed(Benson, MBTransport) && !tracker::carrierBed(MB210, 0));
    uint32_t selectedComponent{}, otherComponent{};
    uint32_t query[5]{};
    tracker::originalNext = [](const void *, void *) { return true; };
    tracker::statusComponent = &selectedComponent;
    query[4] = tracker::trackerComponent;
    assert(!tracker::nextAccessory(&selectedComponent, query) && tracker::maskedStatus.load());
    assert(tracker::nextAccessory(&otherComponent, query));
    ++query[4];
    assert(tracker::nextAccessory(&selectedComponent, query));
    tracker::statusComponent = nullptr;
    --query[4];
    assert(tracker::nextAccessory(&selectedComponent, query));
    puts("PASS tracker slot and status filtering for independently attached loads and native release");

    attachedToBenson = 51;
    attachedToMB = 52;
    factoryTracker = 0x6cfddd3e;
    secondFactoryTracker = 0xbcd8a25f;
    trackedCarAlarm = true;
    tracker::liveLookup = [](uint32_t *out, uint32_t index, uint32_t slot) {
        assert(tracker::readPhysical && slot == tracker::trackerSlot);
        *out = index == 51 ? factoryTracker : secondFactoryTracker;
    };
    tracker::TrackerLease firstLease{car, {}, model(car), 0, 51, factoryTracker};
    tracker::TrackerLease secondLease{secondCar, {}, model(secondCar), 0, 52, secondFactoryTracker};
    assert(firstLease.tick(0) && secondLease.tick(0));
    assert(!factoryTracker && !secondFactoryTracker && !trackedCarAlarm);
    assert(firstLease.tick(250) && firstLease.settled && secondLease.tick(250) && secondLease.settled);
    attachedToBenson = 0;
    assert(firstLease.tick(500) && factoryTracker == firstLease.item);
    assert(secondLease.tick(500) && !secondFactoryTracker);
    assert(!firstLease.tick(750));
    attachedToMB = 0;
    secondFactoryTracker = 0x3a402c7f;
    assert(!secondLease.tick(750) && secondFactoryTracker == 0x3a402c7f);
    puts("PASS native tracker removal, alarm stop, independent restoration and changed part preservation");
}
