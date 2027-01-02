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
int scoopPassengers{};
uint64_t fn, args[32], out[4], truckModel;
int count, spawns, deletes, attaches, mode;
float yaw, angle, velocity, carSpeed, carYaw, deck, carWidth, carLength;
bool present, collision, attached, refuse, rayHit, misaligned;
bool delayDockRelease{};
int dockReleases{};
bool obstacle, noRoad, original, ignoreCar, parkedTruck;
bool sheetVisible, onSurface, hideMiss, transparent;
bool oldSupport, ignoreSheet;
bool rigid, trackStatic, trackCollisionOff;
bool cargoDriver{};
bool wheelProbe{};
V hubs[4]{}, carV{}, spin{};
int lifts{};
int steerFrames{};
bool playerInCargo{};
float truckTurn{};
int rigidCalls;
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
Entity rightPlate{77};
V rightOrigin{};
bool rightPresent{}, rightCollision{}, failRight{}, missRight{};
bool shapedBed, shopRoof;
alignas(64) unsigned char poses[48 + 96 * 4 + 4 * 4 + 4]{}, alt[sizeof poses]{}, rigHeader[0x1e0]{},
    altHeader[0x1e0]{};
bool alternate{}, reducedBed{}, missingRig{};
constexpr int gearCount = 124;
alignas(64) unsigned char gear[48 + 100*gearCount + 16]{}, gearHeader[0x1e0]{};
bool gearTest{};
bool bindPose(Entity h, unsigned char *&rig, unsigned char *&data, int &total, int &mapped) {
    assert(h == truck || h == car);
    rig = (alternate || h == car) ? altHeader : rigHeader;
    data = (alternate || h == car) ? alt : poses;
    total = mapped = 4;
    if (h == truck && missingRig) return false;
    if (h == truck && reducedBed) mapped = 2;
    if (gearTest && h == car) {
        rig = gearHeader;
        data = gear;
        total = mapped = gearCount;
    }
    memcpy(rig, &data, sizeof data);
    memcpy(rig + 0x1d4, &total, 4);
    memcpy(rig + 0x1d8, &mapped, 4);
    return true;
}
BOOL readPose(const void *p, void *outp, size_t n) {
    if (gearTest) {
        auto inside = [&](auto &a) {
            return uintptr_t(p) >= uintptr_t(a) && uintptr_t(p)+n <= uintptr_t(a)+sizeof a;
        };
        if (inside(gear) || inside(gearHeader)) {
            memcpy(outp,p,n);
            return true;
        }
    }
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
void notify(const char *msg) {
    snprintf(lastMessage, sizeof lastMessage, "%s", msg);
}
BOOL spawn(uint64_t key, V p, Entity *h) {
    assert(key == 0xe402052cd5382ef2ull);
    ++spawns;
    if (present) {
        if (failRight)
            return FALSE;
        assert(!rightPresent);
        *h = rightPlate;
        rightOrigin = p;
        rightPresent = true;
        return TRUE;
    }
    present = true;
    origin = p;
    *h = sheet;
    return TRUE;
}
void reset() {
    shapedBed = false;
    sheetVisible = onSurface = hideMiss = transparent = false;
    oldSupport = ignoreSheet = false;
    rigid = trackStatic = trackCollisionOff = false;
    rigidCalls = 0;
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
bool gpsBusy{}, gpsPending{};
int gpsStarted{}, gpsStopped{};
uint64_t *invoke() {
    Entity h = arg<Entity>(0);
    switch (fn) {
    case vise::natives::PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT: return result(gpsPending);
    case vise::natives::PATH::_HAS_ROUTE_IN_GPS_SLOT:
    case vise::natives::PATH::_GET_RENDER_ROUTE_IN_GPS_SLOT:
        assert(count == 1 && arg<int>(0) == 2);
        return result(gpsBusy);
    case 0x5649534547505332ull:
        assert(count == 4 && arg<int>(0) == 2 && arg<Hash>(1) == 0x0490DEB3u &&
               !args[2] && arg<int>(3) == mapId && !gpsBusy && !gpsPending);
        ++gpsStarted;
        gpsBusy = true;
        return result(1);
    case vise::natives::PATH::_STOP_ROUTE_IN_GPS_SLOT:
        assert(count == 1 && arg<int>(0) == 2 && mapId);
        ++gpsStopped;
        gpsBusy = false;
        return out;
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
    case vise::natives::ENTITY::GET_ENTITY_VELOCITY:
        assert(wheelProbe && count == 3 && arg<int>(2) == -1 && (h == truck || h == car));
        return result(h == truck ? V{0,-velocity,0} : carV);
    case vise::natives::ENTITY::GET_ENTITY_ROTATION_VELOCITY:
        assert(wheelProbe && count == 2 && (h == car || h==truck));
        if (h==truck) return result(V{0,0,truckTurn});
        return result(spin);
    case vise::natives::PED::IS_PED_A_PLAYER:
        return result(h==ped || (h==Entity{83} && playerInCargo));
    case vise::natives::VEHICLE::SET_VEHICLE_STEER_BIAS:
        assert(wheelProbe && h==car && cargoDriver && !playerInCargo && count==3 && arg<float>(2)==0.f);
        ++steerFrames;
        return out;
    case vise::natives::ENTITY::SET_ENTITY_VELOCITY:
        assert(wheelProbe && count == 4 && h == car);
        carV = arg<V>(2);
        ++lifts;
        return out;
    case vise::natives::ENTITY::SET_ENTITY_ANGULAR_VELOCITY:
        assert(wheelProbe && count == 4 && h == car);
        spin = arg<V>(2);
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
        if (h == car && !gearTest) {
            const char *wheels[]{"wheel_lf","wheel_rf","wheel_lr","wheel_rr"};
            for (int i=0; wheelProbe && i<4; ++i)
                if (arg<unsigned>(2)==mule::labelHash(wheels[i],true)) return result(31+i);
            return result(-1);
        }
        if (h == car && gearTest) {
            for (int i=0; i<122; ++i)
                if (mule::excavatorTracks::name(i,true) == arg<unsigned>(2)) return result(i+1);
            return result(-1);
        }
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
        if (wheelProbe && h==car && args[2]>=31 && args[2]<=34)
            return result(hubs[args[2]-31]);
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
        if (h == car && cargoDriver) return result(Entity{83});
        return result(h == driver ? ped : Entity{});
    case 0x8832864DA60C0E9Aull:
        return result(scoopPassengers);
    case 0xD1F0E9882BD42914ull:
        return result(h.valid() && (h != sheet || present) && (h != rightPlate || rightPresent));
    case 0x6DEF2C9A2589560Cull:
        if (h == secondTruck)
            return result(mule::MB210);
        return result(h == truck ? truckModel : (h == sheet || h == rightPlate) ? mule::Steel : carModel);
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
        if (h == car)
            return result(world(carAt, yaw));
        assert(h == sheet || h == rightPlate);
        auto origin = h == sheet ? fake::origin : rightOrigin;
        float x = p.x * cosf(rot.y) + p.z * sinf(rot.y);
        float zr = -p.x * sinf(rot.y) + p.z * cosf(rot.y);
        float y = p.y * cosf(rot.x) - zr * sinf(rot.x), z = p.y * sinf(rot.x) + zr * cosf(rot.x);
        return result(V{origin.x + x * cosf(rot.z) - y * sinf(rot.z),
                        origin.y + x * sinf(rot.z) + y * cosf(rot.z),
                        origin.z + z + (misaligned ? 0.6f : 0)});
    }
    case 0xD3651963B68394E5ull:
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
        if (shopRoof && probeStart.z > 4.6f) {
            *arg<int *>(1) = 1;
            *arg<Entity *>(4) = {};
            arg<V *>(2)->z = .8f + 4.19f;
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
        if (present && collision && mule::deckWidth::parkedView.support.sheet == sheet) {
            *arg<int *>(1) = 1;
            *arg<Entity *>(4) = onSurface && !ignoreCar ? car :
                                rightPresent && rightCollision && probeStart.x > 0 ? rightPlate : sheet;
            arg<V *>(2)->z = origin.z + .045f;
            return result(2);
        }
        if (present && collision && mule::preview.support.sheet == sheet) {
            if (!onSurface && hideMiss && !sheetVisible)
                return result(2);
            float ahead =
                -(probeStart.x - origin.x) * sinf(rot.z) + (probeStart.y - origin.y) * cosf(rot.z);
            const bool outside = ahead / cosf(rot.x) < -3.36f;
            if (outside && !onSurface) return result(2);
            assert(fabsf(ahead / cosf(rot.x)) < (outside ? 4.02f : 3.36f));
            *arg<int *>(1) = 1;
            const bool right = rightPresent && rightCollision && probeStart.x > 0;
            if (right && missRight)
                return result(2);
            *arg<Entity *>(4) = onSurface && !ignoreCar ? car : (right ? rightPlate : sheet);
            arg<V *>(2)->z =
                origin.z + ahead * tanf(rot.x) + .045f / cosf(rot.x) + (onSurface && !ignoreCar ? 1.f : 0.f);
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
        (h == rightPlate ? rightOrigin : origin) = arg<V>(2);
        return out;
    case vise::natives::ENTITY::IS_ENTITY_STATIC:
        assert(h == car && mule::trackedModel(carModel));
        return result(trackStatic);
    case vise::natives::ENTITY::SET_ENTITY_DYNAMIC:
        assert(h == car && mule::trackedModel(carModel) && count == 3);
        trackStatic = !args[2];
        return out;
    case 0xF6BAC47309907DF6ull:
        if (h == car) {
            assert(mule::trackedModel(carModel) && count == 5);
            trackCollisionOff = !args[2];
            return out;
        }
        assert(h == sheet || h == rightPlate);
        (h == sheet ? collision : rightCollision) = args[2];
        return out;
    case 0x37B27ED0E86B4B03ull:
        assert(h == sheet || h == rightPlate);
        sheetVisible = args[2];
        return out;
    case 0xE2618458F20896D4ull:
        assert((h == sheet || h == rightPlate) && !args[2]);
        transparent = true;
        return out;
    case 0xB050D415E44AFE9Dull:
        assert(h == sheet);
        return result(transparent ? 0 : 255);
    case 0x294E68AB82610485ull:
        assert(h == sheet || h == rightPlate);
        return out;
    case 0x7DDC3C721FC840F9ull:
        assert(h == sheet || h == rightPlate || (h == car && rigid && args[4] &&
               (arg<Entity>(2) == truck || arg<Entity>(2) == sheet)));
        return out;
    case 0xF0BA562555D0522Cull:
        return result(h == car ? trackCollisionOff : h == rightPlate ? !rightCollision : !collision);
    case 0x78DD3D9C6CE6EBD9ull:
        if (*arg<Entity *>(0) == rightPlate) {
            assert(rightPresent && !rightCollision);
            rightPresent = false;
            ++deletes;
            return out;
        }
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
        ++dockReleases;
        if (!delayDockRelease)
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
    static int countSeen, forwarded, current, options;
    for (int fail = 1; fail <= 3; ++fail) {
        int calls = 0, outstanding = fail - 1;
        assert(!dock::installTab([&](size_t, auto, auto &, const char *) {
            return ++calls == fail ? 0 : calls;
        }, [&](int token) { assert(token == outstanding--); }));
        assert(calls == fail && !outstanding);
    }
    int hooks = 0;
    dock::enabled = dock::installTab([&](size_t rva, auto, auto &, const char *) {
        return rva == 0x3758ae0 ? 0 : ++hooks;
    }, [](int) { assert(false); });
    assert(dock::enabled && hooks == 3);
    puts("PASS Dock survives shared text conflict and rolls back missing mandatory hooks");
    {
        // A valid VM row still disappears when gamemodes sees an empty
        // physical tow hook. The same native has nine unrelated call sites.
        dock::State s{};
        s.truck = truck;
        s.eligible = s.shown = car;
        s.verified = true;
        s.releaseSlot = 5;
        dock::TowCheck ticket{truck,car,120,0};
        Entity result{};
        auto queryTow = [&](uint32_t pc, Entity vehicle, uint64_t now=102) {
            return dock::supplyLoad(ticket,s,now,pc,vehicle,result);
        };
        assert(!queryTow(0x1ae88c,truck));
        for (auto pc : {0x23e867,0x23eb0d,0x23ecb3}) {
            ticket.source=pc;
            for (auto foreign : {0xa97,0x10b6e,0x1e78f,0x1845d,0x18659,0x74976,0x74ab7,0xc02e,0x2eed})
                assert(!queryTow(foreign,truck) && !result.valid());
            assert(!queryTow(0x1ae88c,secondTruck) && !queryTow(0x1ae88c,truck,121));
            result=secondCar;
            assert(!queryTow(0x1ae88c,truck) && result==secondCar);
            result={};
            s.moving=true;
            assert(!queryTow(0x1ae88c,truck));
            s.moving=false;
            s.eligible=secondCar;
            assert(!queryTow(0x1ae88c,truck));
            s.eligible=car;
            s.pending=dock::unhook;
            assert(!queryTow(0x1ae88c,truck));
            s.pending=-1;
            assert(queryTow(0x1ae88c,truck) && result==car);
            result={};
        }
        puts("PASS Dock post-build Tow Hook predicate, three list paths and nine unrelated script calls");
    }
    dock::list = [](const Entity *, void *out) { dock::makeMenu(&input, out, out, nullptr); };
    dock::build = [](const dock::Menu *m, void *, void *, const void *) {
        countSeen = m->count;
        if (m == &input)
            return;
        assert((m->count==3 || m->count==4) && !memcmp(m->rows, input.rows, 2 * sizeof(dock::Row)));
        auto row = m->rows[2];
        options = m->items - input.items;
        assert(row.key->id == dock::action && row.count == 2 && row.first == 5 &&
               m->items == row.first + options);
        assert((m->count==3 && options==2) || (m->count==4 && options==4));
        if (m->count==4) {
            auto &tile = m->rows[3];
            assert(tile.key->id==0x98da7b25 && tile.key->flags==0x431b3730 && tile.count==2 &&
                   tile.first==7 && tile.current==8);
            const auto *unhook = m->options[tile.first], *keep = m->options[tile.current];
            assert(unhook->id==0x82e01912 && unhook->description==0xc8295ae4 &&
                   unhook->iconLow==0xa42219db && unhook->iconHigh==0x05bd811a);
            assert(keep->id==0x7c28b6fc && keep->description==0xe19ef016 &&
                   keep->iconLow==0xc4bdf551 && keep->iconHigh==0x42f7c548);
        }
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
        int slot = desired==dock::unhook && dock::state.releaseSlot>=0 ? 3 : 2;
        dock::confirm(&truck, slot, slot==3 ? 0 : desired, 1);
        dock::confirm(&truck, slot, slot==3 ? 0 : desired, 1);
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
    auto refresh = [&]() {
        dock::identify(truck);
        dock::readList(&truck, &id);
        return options;
    };
    auto queueRelease = [&]() {
        assert(refresh() == 4 && current == 1);
        assert(dock::state.slot==2 && dock::state.releaseSlot==3);
        dock::confirm(&truck, 2, dock::unhook, 1);
        dock::confirm(&truck, 3, 1, 1);
        assert(dock::state.pending==-1);
        dock::confirm(&truck, 3, 0, 1);
        dock::confirm(&truck, 3, 0, 1);
        dock::confirm(&truck, 2, 0, 1);
        assert(dock::state.pending == dock::unhook);
    };
    assert(refresh() == 2);
    load = {truck, car, carModel, 0, 0, 0, false, truckModel};
    attached = true;
    assert(refresh() == 2);
    load.confirmed = true;
    attached = false;
    assert(refresh() == 2);
    attached = true;
    velocity = 3;
    assert(refresh() == 2);
    velocity = 0;
    preview.closing = true;
    assert(refresh() == 2);
    preview.closing = false;
    r.mode = Lower;
    assert(refresh() == 2);
    r.mode = Idle;
    dock::Copy boundary{};
    input.items = 126;
    assert(boundary.append(input, true, true) && boundary.menu.items == 128 && boundary.menu.rows[2].count == 2);
    input.items = 125;
    assert(boundary.append(input,true,true) && boundary.menu.count==3 && boundary.menu.items==127);
    input.items = 124;
    assert(boundary.append(input, true, true) && boundary.menu.items == 128 &&
           boundary.menu.rows[2].count==2 && boundary.menu.rows[3].count==2);
    input.count = 31;
    assert(boundary.append(input,true,true) && boundary.menu.count==32 && boundary.menu.items==126);
    input.count = 2;
    keys[1].id = TrackUnhook::title;
    assert(boundary.append(input,true,true) && boundary.menu.count==3);
    keys[1].id = dock::towHook;
    assert(boundary.append(input,true,true) && boundary.menu.count==3 && boundary.releaseSlot==-1);
    keys[1].id = 0xacac4f74;
    input.items = 5;
    {
        // Live MB2-10: 4 headlight states and two states per remaining row.
        dock::Menu stock = input;
        stock.rows[0] = {keys,1,0,4,3,0,3};
        for (int j=1; j<7; ++j) stock.rows[j]={keys+1,1,2+2*j,2,2+2*j,0,3};
        for (int n : {6,7}) {
            stock.items=2+2*n;
            stock.count=n;
            assert(boundary.append(stock,true,true));
            assert(boundary.menu.count==n+2 && boundary.menu.items==stock.items+4);
            assert(boundary.bedSlot==6 && boundary.releaseSlot==5);
            auto &release = boundary.menu.rows[boundary.releaseSlot];
            assert(release.key->id==0x98da7b25 && release.count==2 && release.current==release.first+1);
            assert(boundary.menu.options[release.current-1]->id==0x82e01912);
            assert(!memcmp(&boundary.menu.rows[7],&stock.rows[5],(n-5)*sizeof(dock::Row)));
        }
        assert(!memcmp(&boundary.menu.rows[8],&stock.rows[6],sizeof(dock::Row)));
        auto oldState = dock::state;
        auto oldChoose = dock::choose;
        static int nativeIndex = -1;
        dock::choose=[](const Entity *,int which,int,int){ nativeIndex=which; };
        dock::state.slot=6;
        dock::state.releaseSlot=5;
        dock::state.stockCount=7;
        dock::confirm(&truck,7,0,1);
        assert(nativeIndex==5 && dock::state.pending==-1);
        dock::confirm(&truck,8,0,1);
        assert(nativeIndex==6 && dock::state.pending==-1);
        dock::confirm(&car,8,0,1);
        assert(nativeIndex==8);
        dock::state=oldState;
        dock::choose=oldChoose;
        puts("PASS MB2-10 six/seven stock Dock rows, native Tow Hook catalogue and original action routing");
    }
    {
        // PID 8260, 1.0.2.1. The VM refreshes the selected tile three
        // times. An omitted Tow Hook produces 1 % 0 before confirm runs.
        auto clickRead = [&](uint32_t pc) {
            options = 0;
            dock::readListAt(&truck, &id, pc);
            assert(options == 4 && countSeen == 4);
            assert(dock::selection.truck == truck && dock::selection.release == 3);
            assert(!dock::selectorRead && !dock::query.valid() && !dock::check.car.valid());
        };
        assert(refresh() == 4 && preview.active() && !preview.closing);
        clickRead(0x1dfb22);
        velocity = .3f;
        dock::identify(truck);
        clickRead(0x16669b);
        clickRead(0x16669b);
        dock::confirm(&truck,3,0,1);
        assert(dock::state.pending == -1 && !dock::state.shown.valid() && forwarded == 3);
        assert(refresh() == 2); // actual list still hides an unsafe action
        velocity = 0;
        assert(refresh() == 4);
        dock::identify({});
        clickRead(0x1dfb22);
        clickRead(0x16669b);
        dock::confirm(&truck,3,0,1);
        assert(dock::state.pending == -1 && forwarded == 3);
        dock::lastMenuTruck = {}; // new generation, previous tile still cached
        dock::identify(truck);
        clickRead(0x1dfb22);
        clickRead(0x16669b);
        dock::confirm(&truck,3,0,1);
        assert(dock::state.pending == -1 && !dock::state.shown.valid());
        assert(refresh() == 4);
        clickRead(0x1dfb22);
        clickRead(0x16669b);
        clickRead(0x16669b);
        dock::confirm(&truck,3,0,1);
        assert(dock::state.pending == dock::unhook && dock::state.requested == car);
        clickRead(0x1dfb22);
        clickRead(0x16669b);
        dock::confirm(&truck,3,0,1);
        driver = car;
        dock::process();
        assert(!dockReleases && attached && !preview.closing && forwarded == 3);
        driver = truck;
        puts("PASS Dock stale Tow Hook selector retains two options across motion, seat loss, reload and duplicate input");
    }
    queueRelease();
    driver = car;
    dock::process();
    driver = truck;
    queueRelease();
    dock::identify({});
    dock::process();
    queueRelease();
    velocity = 3;
    dock::process();
    velocity = 0;
    queueRelease();
    preview.closing = true;
    dock::process();
    preview.closing = false;
    queueRelease();
    load.car = secondCar;
    load.confirmed = false;
    dock::process();
    load.car = car;
    load.confirmed = true;
    assert(!dockReleases && attached && !preview.closing);
    delayDockRelease = true;
    queueRelease();
    dock::process();
    assert(dockReleases == 1 && load.mount.releasing && !securedForSlide(truck, load));
    assert(refresh() == 2);
    select(dock::unhook);
    monitor(1.1f, preview.lowered, load, true);
    assert(dockReleases == 1 && attached && !load.mount.releasing && securedForSlide(truck, load));
    delayDockRelease = false;
    queueRelease();
    dock::process();
    dock::process();
    assert(dockReleases == 2 && !attached && !load.car.valid() && preview.lowered.blocked == car);
    assert(refresh() == 2 && preview.active() && !preview.closing);
    const auto oldModel = carModel;
    carModel = Excavator;
    rigid = true;
    load = {truck, car, carModel, 0, 0, 0, true, truckModel};
    recoverTrackMount(load);
    assert(trackStatic && load.mount.active);
    queueRelease();
    dock::process();
    dock::process();
    assert(!rigid && !trackStatic && !trackCollisionOff && !load.car.valid() && dockReleases == 2);
    assert(preview.lowered.blocked == car && refresh() == 2 && !preview.closing);
    carModel = oldModel;
    puts("PASS Dock separate bed and unhook tiles, native and tracked release, retry, stale seat, motion and slot limits");
    onSurface = true;
    select(0);
    assert(!preview.closing);
    onSurface = false;
    select(0);
    assert(preview.closing && !turns && forwarded == 3);
    for (int i = 0; i < 70; ++i)
        preview.tick(load, .05f);
    assert(!preview.active());
    load = {truck, car, carModel, 0, 0, 0, true, truckModel};
    attached = delayDockRelease = true;
    assert(refresh() == 4 && !current);
    select(dock::unhook);
    assert(dockReleases == 3 && attached && !preview.active() && refresh() == 2);
    attached = delayDockRelease = false;
    monitor(.2f, r, load);
    assert(!load.car.valid() && r.blocked == car && refresh() == 2);
    r.blocked = {};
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
        assert(!refresh); // no script-heap search, even during repeated readback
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
        if (a == failOnce) { failOnce = 0; return false; }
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
        return write(a, &val, sizeof val);
    }
    unsigned total{21};
    int focus{3};
    void render(unsigned first = 0, bool rotate = false) {
        assert(total == word(0x7118) && total == word(0x7218));
        ++refreshes;
        put(0x514, 18u); put(0x518, Ptr(0x9800)); put(0x534, focus);
        put(0x528, first); put(0x538, total);
        put(0x308, Ptr(0x9600)); put(0x310, 18u); put(0x9608, 18u);
        for (unsigned i = 0; i < 18; ++i) {
            const auto j = i + first;
            assert(j < total && word(0x8028 + 4 * j) == j && word(0x8128 + 4 * j) == j);
            const auto obj = row(j);
            // Tab definitions bound the cache lookup, regardless of how
            // many rows the renderer requests.
            const auto cell = rotate ? j % 18 : i;
            const bool reachable = j < word(0x5510) && word(0x5628 + 20 * j) == word(obj + 8);
            if (reachable) put(0x9628 + 8 * cell, obj);
            put(0x9820 + 0x30 * i, reachable ? word(obj + 12) : 0u);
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
        put(0x918, 0x92918902u); put(0x970, 24u); put(0xA18, 0xF22A9866u);
        put(0x110, Ptr(0x7000)); put(0x218, Ptr(0x7000));
        put(0x7000, Ptr(0x7400)); put(0x7418, 0xE8802125u);
        put(0x7470, 72u); put(0x670, 80u);
        put(0x7038, ~0u); put(0x7040, 3u);
        put(0x7008, Ptr(0x5000)); put(0x5000, Ptr(0x5b00)); put(0x5b18, 0xF9CD4DDFu);
        put(0x5018, Ptr(0x5100)); put(0x5020, Ptr(0x5200));
        put(0x5100, Ptr(0x700)); put(0x5108, 9u); put(0x5134, 0x573A3700u);
        put(0x5200, Ptr(0x700)); put(0x5208, 9u); put(0x5240, Ptr(0x5300));
        put(0x5300, Ptr(0x5900)); put(0x5918, 0x94706673u);
        put(0x5318, 0x573A3700u); put(0x5328, Ptr(0x5500));
        put(0x5500, Ptr(0x5a00)); put(0x5a18, 0xB9AC33BAu); put(0x5508, Ptr(0x5600));
        put(0x5510, total); put(0x5514, total); put(0x138, total - 7);
        put(0x5600, Ptr(0x700)); put(0x5608, 32u); put(0x5610, Ptr(20));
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
            put(r + 8, 1000u + i); put(0x5628 + 20 * i, 1000u + i);
            put(0x5630 + 20 * i, heading ? 1u : i == 0 || i == 17 ? 7u : 3u);
            put(0x8028 + 4 * i, i); put(0x8128 + 4 * i, i);
            put(0x8228 + 24 * i, mule::delivery::activityIndex::Entry{i, ~0u, i, 0, wrapper});
        }
        put(0x514, 18u);
    }
};

static void testTransportActivities() {
    {
        using namespace mule::delivery::activityIndex;
        ActivityFixture live(23);
        const Offers offers{{31,32,33,34,35}};
        auto reset = [&](unsigned n, int focus) {
            live.total = n;
            live.render(focus == -3 ? n - 18 : 0, true);
        };
        auto added = board(live, offers, 0, 23, 2, reset);
        assert(added.total == 29 && added.tailLayout == markerTemplate && live.word(0x138) == 21);
        assert(live.word(live.row(23) + 8) == sectionTitle);
        for (unsigned i=0; i<5; ++i) assert(live.word(live.row(24+i)+32) == 31+i);
        assert(board(live, offers, 0, 29, -3, reset).total == 29);
        live.put(0x7310, 1u);
        unsigned nested = 0;
        board(live, {}, 0, 6, 0, [&](unsigned n, int) { nested = n; });
        assert(nested == 6 && live.word(0x5510) == 29);
        live.put(0x7310, 0u);
        live.put(0x7218, 0u);
        auto reopen = [&](unsigned n, int focus) {
            if (!live.word(0x7218)) {
                assert(n == 23 && live.word(0x5510) == 23);
                live.put(0x7218, n); live.put(0x7118, n); live.put(0x7114, n);
                for (unsigned i = 23; i < 29; ++i) {
                    live.put(0x8128 + 4*i, ~0u);
                    live.put(0x8228 + 24*i, Entry{});
                }
            }
            reset(n, focus);
        };
        assert(board(live, offers, 0, 29, 2, reopen).total == 29);
        assert(board(live, Offers{{0,42}}, 0, 29, 2, reset).total == 25);
        assert(board(live, {}, 0, 25, 2, reset).total == 23);
        live.refuseRow = true;
        assert(board(live, offers, 0, 23, 2, reset).total == 23 && live.word(0x138) == 16);
        puts("PASS Activities transport section, repeat, partial offers, removal and allocation rollback");
    }
    using namespace mule::delivery::activityIndex;
    {
        ActivityFixture live(23);
        constexpr int id = 243230;
        live.put(live.row(22) + 16, 0xD2CF556Eu); // Nightlife
        const auto last = live.row(22);
        assert(live.refresh(id) == Change::Added);
        // Exact 0.9.62 failure: the list ends at Nightlife, the last
        // descriptor is empty and ring slot 5 still shows Animal Crackers.
        live.put(0x5510, 23u);
        live.put(0x5628 + 23 * 20, Definition{});
        live.put(0x138, 16u);
        live.render(6, true);
        assert(live.ptr(0x9628 + 4 * 8) == last && live.ptr(0x9628 + 5 * 8) == live.row(5));
        assert(live.word(0x9820 + 17 * 0x30) == 0);
        Snapshot snap{};
        Hash layout{};
        assert(inspect(live, id, snap) && !checkWindow(live, snap, layout));
        auto reset = [&](unsigned n, int focus) {
            live.focus = focus;
            live.total = live.word(0x7218);
            live.render(focus == -3 ? n - 18 : 0, true);
        };
        const auto repaired = refresh(live, id, 23, 4, reset);
        assert(repaired.total == 24 && repaired.tailLayout == markerTemplate && live.focus == 4);
        assert(live.word(0x5510) == 24 && live.word(0x138) == 17);
        assert(live.word(0x7038) == ~0u && live.word(0x5628 + 23 * 20) == mule::delivery::dispatchTitle);
        live.put(0x7038, 19u);
        live.render(6, true);
        assert(inspect(live, id, snap) && checkWindow(live, snap, layout) && layout == markerTemplate);
        assert(live.ptr(0x9628 + 4 * 8) == last && live.ptr(0x9628 + 5 * 8) == live.row(23));
        assert(live.word(0x9820 + 17 * 0x30) == markerTemplate);
        assert(refresh(live, 0, 24, 23, reset).total == 23 && live.focus == 22);
        assert(live.word(0x5510) == 23 && live.word(0x138) == 16 && live.row(22) == last);
        assert(!live.word(0x5628 + 23 * 20) && live.word(0x7038) == 19u);
        for (unsigned field : {0x5510u, 0x138u, 0x5628u + 23 * 20}) {
            live.failOnce = field;
            assert(live.refresh(id) == Change::Failed && live.word(0x5510) == 23 &&
                   live.word(0x138) == 16 && live.word(0x7218) == 23 && !live.ptr(0x8238 + 24 * 23));
        }
        live.put(0x5628 + 5 * 20, 123u);
        assert(live.refresh(id) == Change::Failed && live.word(0x5510) == 23);
        puts("PASS Nightlife followed by VT in the 18-cell ring, legacy count repair, focus and rollback");
    }
    {
        ActivityFixture live(23);
        assert(live.refresh(77) == Change::Added);
        live.put(0x7118, 0u); live.put(0x7218, 0u); // stock clears its cache on group exit
        live.put(0x8238 + 24 * 23, uintptr_t(0));
        live.put(0x8128 + 4 * 23, ~0u);
        unsigned calls = 0;
        const auto result = refresh(live, 88, 24, 5, [&](unsigned n, int f) {
            if (!calls++) {
                assert(n == 23 && live.word(0x5510) == 23 && !live.word(0x5628 + 20 * 23));
                live.put(0x7114, n); live.put(0x7118, n); live.put(0x7218, n);
            }
            live.total = n;
            live.focus = f;
            live.render(f == -3 ? n - 18 : 0, true);
        });
        assert(calls == 3 && result.tailLayout == markerTemplate && result.total == 24);
        assert(live.word(0x5510) == 24 && live.word(live.row(23) + 32) == 88 && live.focus == 5);
        puts("PASS returning from a group with an empty cache rebuilds exactly one VT definition and wrapper");
    }
    {
        // The game's group lookup is indexed independently of the display
        // cache. Simulate two adjacent race groups and a 24-row native list.
        ActivityFixture live(24);
        live.put(live.row(4) + 16, 0x271EFE56u); // Hit and Run Vice City
        live.put(live.row(5) + 16, 0x15A914E9u); // Animal Crackers
        uintptr_t stock[24]{};
        for (unsigned i = 0; i < 24; ++i) stock[i] = live.row(i);
        live.put(0x138, 17u);
        auto reset = [&](unsigned n, int selection) {
            // A second native refresh still requests 24 even with VT cached.
            live.total = live.word(0x7218);
            live.focus = selection;
            live.put(0x538, n);
            live.render(selection == -3 ? n - 18 : 0);
        };
        for (int selected : {4, 5, -3, 4, 5, -3}) {
            auto result = refresh(live, 330769, 24, selected, reset);
            assert(result.total == 25 && result.slot == 24 && live.focus == selected);
            assert(live.word(0x138) == 18 && live.word(0x5510) == 25 && live.word(0x538) == 25);
            for (unsigned i = 0; i < 24; ++i) assert(live.row(i) == stock[i]);
            if (selected == -3) {
                assert(result.layout == markerTemplate && !strcmp(result.status, "VT bound"));
                assert(live.ptr(0x9628 + 17 * 8) == live.row(24));
                // Simulate a 0.9.61 cache surviving a hot reload.
                const auto vt = live.ptr(0x8238 + 24 * 24);
                for (unsigned i = 24; i > 3; --i)
                    live.put(0x8238 + i * 24, live.ptr(0x8238 + (i - 1) * 24));
                live.put(0x8238 + 3 * 24, vt);
                continue;
            }
            assert(live.word(live.ptr(0x9628 + 8 * selected) + 16) == live.word(stock[selected] + 16));
            live.put(0x7310, 1u);
            const unsigned children = selected == 4 ? 2 : 5;
            auto nested = refresh(live, 330769, children, 0, [&](unsigned n, int f) {
                assert(n == children && !f);
            });
            assert(!strcmp(nested.status, "nested list skipped"));
            live.put(0x7310, 0u);
        }
        const auto gone = refresh(live, 0, 24, 4, reset);
        assert(gone.total == 24 && live.focus == 4);
        for (unsigned i = 0; i < 24; ++i) assert(live.row(i) == stock[i]);
        puts("PASS Hit and Run Vice City and Animal Crackers keep native indexes through scrolling, back and legacy reload");
    }
    for (int fault : {0, 1, 2, 3, 4}) {
        ActivityFixture live(24);
        auto reset = [&](unsigned n, int selection) {
            live.total = n;
            live.focus = selection;
            live.render(n - 18);
            if (n != 25) return;
            if (fault == 0) live.put(0x9628 + 12 * 8, uintptr_t(0));
            if (fault == 1) live.put(0x9820 + 17 * 0x30, 0u);
            if (fault == 2) live.put(0x9628 + 3 * 8, live.row(9));
            if (fault == 3) {
                live.put(0x514, 17u);
                live.put(0x310, 17u);
            }
            if (fault == 4) {
                live.put(0x7114, 24u);
                live.put(0x7118, 24u);
                live.put(0x7218, 24u);
                live.put(0x8238 + 24 * 24, uintptr_t(0));
                live.put(0x8128 + 4 * 24, ~0u);
            }
        };
        const auto result = refresh(live, 330769, 24, -3, reset);
        assert(!strcmp(result.status, fault == 4 ? "tail discarded, restored native count" :
                                                  "invalid window, restored native list"));
        assert(result.total == 24 && live.focus == -3 && live.refreshes == 3);
        assert(live.word(0x5510) == 24 && live.word(0x138) == 17);
        for (unsigned i = 0; i < 18; ++i) assert(live.ptr(0x9628 + i * 8) == live.row(i + 6));
    }
    puts("PASS Activities missing row, empty template, duplicate, short window and discarded tail recover stock rows");
    {
        ActivityFixture race;
        race.put(0x7310, 1u);
        race.put(0x7308, uintptr_t(0x7900));
        race.put(0x7928, 0x35A03F08u); // Animal Crackers group key.
        unsigned calls{};
        for (unsigned n : {2u, 4u, 5u, 17u, 21u}) {
            const auto sub = refresh(race, 306698, n, 0, [&](unsigned rows, int focus) {
                assert(rows == n && focus == 0); ++calls;
            });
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
                assert(selection == (complete && calls == 3 ? -3 : 1) && n == (complete ? 23u : 22u));
                if (complete) live.total = n;
            }
            live.render(selection == -3 ? live.total - 18 : 0);
            live.put(0x538, n);
        };
        auto result = refresh(live, 306698, 22, 1, reset);
        assert(calls == (complete ? 4u : 3u) && live.focus == 1 && live.word(0x514) == 18);
        if (complete) {
            assert(result.slot == 22 && !result.layout && result.total == 23);
            assert(live.row(21) == last && live.word(0x138) == 16 && result.tailLayout == markerTemplate);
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
        auto reset = [&](unsigned n, int selection) {
            if (!live.refreshes) {
                assert(n == 21 && selection == 3 && !live.word(0x7218));
                live.put(0x7118, 21u);
                live.put(0x7218, 21u);
            }
            live.total = n;
            live.focus = selection;
            live.render(selection == -3 ? n - 18 : 0);
        };
        const auto added = refresh(live, 291595, 21, 3, reset);
        assert(added.loaded == 21 && added.total == 22 && added.slot == 21);
        assert(!added.layout && !strcmp(added.status, "VT last page verified"));
        assert(live.focus == 3 && live.refreshes == 3 && live.word(0x514) == 18);
        assert(live.word(0x138) == 15);
        const auto same = refresh(live, 291595, 22, -2, reset);
        assert(!same.layout && live.refreshes == 4 && live.focus == -2);
        const auto gone = refresh(live, 0, 22, 4, reset);
        assert(gone.total == 21 && live.focus == 4 && live.refreshes == 6);
        assert(live.word(0x138) == 14);
        live.put(0x118, 0u);
        assert(!refresh(live, 291595, 21, 3, reset).status && live.refreshes == 7);
        assert(live.total == 21 && live.word(0x138) == 14);
        puts("PASS Activities reset fills empty model before VT insert, rebind, repeat, removal and tab change");
    }
    {
        ActivityFixture blank;
        unsigned calls{};
        auto unchanged = refresh(blank, 291595, 21, -1, [&](unsigned n, int f) {
            assert(n == 21 && f == -1);
            ++calls;
            blank.put(0x7218, 0u);
        });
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
    vm.failOnce = 0x8128 + 21 * 4; // fail while publishing the new hash bucket
    assert(vm.refresh(12) == Change::Failed && vm.total == 21);
    for (unsigned i = 0; i < 21; ++i) assert(vm.row(i) == original[i]);
    vm.put(0x8128 + 21 * 4, 7u);
    assert(vm.refresh(12) == Change::Failed && !vm.refreshes);
    vm.put(0x8128 + 21 * 4, ~0u);
    assert(vm.refresh(12) == Change::Added && vm.total == 22 && vm.focus == 3);
    assert(vm.word(vm.row(21) + 32) == 12 && vm.word(vm.row(21) + 36) == 12);
    Snapshot shown;
    Hash layout{};
    assert(inspect(vm, 12, shown) && shown.headings == 7 && shown.slot == 21);
    assert(checkWindow(vm, shown, layout) && !layout);
    assert(vm.refresh(12) == Change::None && vm.refreshes == 1);
    vm.render(4);
    assert(checkWindow(vm, shown, layout) && layout == markerTemplate && vm.ptr(0x9628 + 16 * 8) == original[20]);
    vm.render(1);
    assert(checkWindow(vm, shown, layout) && !layout);
    for (unsigned i = 0; i < 21; ++i) assert(vm.row(i) == original[i]);
    puts("PASS Activities 21 total, 18 visible, 7 headings, VT at tail and stock positions after scrolling");
    vm.focus = -2;
    assert(vm.refresh(45) == Change::Added && vm.focus == -2 && vm.total == 22);
    vm.render(4);
    assert(inspect(vm, 45, shown) && checkWindow(vm, shown, layout) && layout == markerTemplate);
    assert(shown.existing == 45 && vm.word(vm.row(21) + 36) == 45);
    vm.focus = 4;
    assert(vm.refresh(0) == Change::Removed && vm.total == 21 && vm.focus == 4);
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
            assert(strstr(line, u8"标记的车") && strstr(line, u8"泥地俱乐部汽修场"));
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
    talk.start(nullptr, mule::delivery::deliveryShop(4).displayName(), 2400,
               mule::delivery::fleet[3].displayName());
    assert(strstr(talk.lines[0], u8"哨兵") && strstr(talk.lines[0], u8"海岸汽车养护店"));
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
    previous.style = contactStyle;
    previous.sprite = transport::cargoSprite;
    for (auto key : depotTitles) {
        previous.label = key;
        assert(previous.matches(0x20000, 1085, site));
    }
    previous.label = 0xDEDE6F51u;
    assert(!previous.matches(0x20000, 1085, site));
    previous.label = dispatchTitle;
    previous.pending = 1;
    assert(!previous.matches(0x20000, 1085, site));
    auto dispatch = [&](uint64_t now) { marker.update(Input::Dispatch, site, 0x9BA1AEFEu, now); };
    dispatch(0);
    mapReady = true;
    dispatch(100);
    assert(mapAdds == 1 && !marker.id);
    dispatch(2500);
    assert(mapId == 2 && mapLabel == 0x9BA1AEFEu && mapPos.x == site.x && mapPos.y == site.y);
    assert(mapStyle == 0x3010C163 && mapSprite == labelHash("BLIP_VEHICLE_CARGO", true));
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
    gpsBusy = true;
    marker.update(Input::Drop, site, 0, 8100);
    marker.update(Input::None, {}, 0, 8200);
    assert(!gpsStarted && !gpsStopped && gpsBusy);
    gpsBusy = false;
    gpsPending = true;
    marker.update(Input::Drop, site, 0, 8400);
    assert(!gpsStarted);
    gpsPending = false;
    marker.update(Input::Drop, site, 0, 10500);
    marker.update(Input::Drop, site, 0, 13000);
    assert(gpsStarted == 1 && marker.gps.reported);
    marker.update(Input::None, {}, 0, 13100);
    assert(gpsStopped == 1 && !gpsBusy);
    puts("PASS VT GPS busy and pending slots, route readback and stop before blip removal");
#ifdef VISE_GAMEUI_API_VERSION
    static int titles;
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
    dispatch(8100);
    assert(mapStyle == contactStyle && mapSprite == transport::cargoSprite && mapLabel == dispatchTitle);
    mapId = 0;
    dispatch(11000);
    assert(mapStyle == contactStyle && mapSprite == transport::cargoSprite && mapLabel == dispatchTitle && titles == 1);
    marker.update(Input::Pickup, site, 42, 11100);
    assert(mapStyle == objectiveStyle && mapLabel == 42 && !mapSprite && !titles);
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
           deliveryShop(2).label == 0x4AF2946Eu && &deliveryShop(9) == &deliveryShop(0));
    for (unsigned i = 0; i < depotCount; ++i) {
        assert(nearestDepot(originAt(i).pos) == i);
        unsigned seen = 0;
        for (unsigned j = 0; j < stopCount; ++j) {
            const unsigned index = depots[i].stops[j];
            assert(index < std::size(deliveryShops) && !(seen & (1u << index)));
            seen |= 1u << index;
            assert(destination(i,j).label != originAt(i).label && destination(i,j).displayName());
            const Site yard = unloadSite(i,j);
            assert(yard.label == destination(i,j).label);
            const float separation = distance(yard.pos, destination(i,j).pos);
            assert(separation > 9.f && separation < 65.f);
            assert(shipment(i,j).model && quote(i,j) > 600);
            transport::Order priced;
            priced.begin();
            priced.baseFare = quote(i,j);
            priced.initial = {1,1,true};
            priced.lowest = {.5f,.5f,true};
            priced.settle();
            assert(priced.due == priced.baseFare / 2);
        }
        assert(&destination(i,0) == &destination(i,stopCount));
    }
    const auto stockyard = unloadSite(2,0);
    assert(stockyard.label == 0xF780CAA4u && fabsf(stockyard.pos.x + 267.41f) < .1f);
    puts("PASS VT 40 routes, separate unloading approaches, Stockyard driveway and damage-adjusted quotes");
    const auto door = dispatcherEntrance.pos;
    Vector3 npc{};
    int checks = 0;
    assert(!findDispatcherSpot(dispatcherEntrance, npc, [&](Vector3 p) {
        assert(distance(p, door) < 3.f);
        ++checks;
        return false;
    }));
    assert(checks == 10);
    assert(findDispatcherSpot(dispatcherEntrance, npc, [](Vector3 &) { return true; }));
    assert(distance(door, npc) == 0.f);
    const Vector3 lo{-1.f,-2.4f,-.4f}, hi{1.f,2.4f,1.f};
    Site bay{};
    auto clear = [](V, V) { return true; };
    auto flat = [](Vector3 &, float) { return true; };
    const auto &first = parking[0][0];
    int corners = 0;
    assert(!findCargoSpace(bay, lo, hi, [&](Vector3 &, float radius) {
        return radius > 1.f || ++corners != 6; // exit blocked after all four corners passed
    }, clear, first, false));
    int lines = 0;
    assert(!findCargoSpace(bay, lo, hi, flat, [&](V, V) { return ++lines != 12; }, first, false));
    assert(!findCargoSpace(bay, lo, hi, [](Vector3 &, float) { return false; }, clear, first, false));
    assert(!findCargoSpace(bay, lo, hi, [](Vector3 &p, float r) {
        if (r < 1.f) p.z += 1.f;
        return true;
    }, clear, first, false));
    assert(!findCargoSpace(bay, lo, hi, flat, clear, parking[mudClub][0], false));
    assert(!findCargoSpace(bay, lo, {1.f,4.f,1.f}, flat, clear, first, false));
    unsigned painted = 0;
    for (unsigned i = 0; i < depotCount; ++i) {
        if (i == mudClub) continue;
        for (const auto &slot : parking[i]) {
            assert(distance(originAt(i).pos, slot.pos) < 65.f);
            assert(distance(slot.pos, {-2679.51f,4040.07f,23.78f}) > 3.5f);
            if (&slot == &parking[2][4] || &slot == &parking[2][6]) {
                for (bool reverse : {false,true})
                    assert(!findCargoSpace(bay, lo, hi, flat, clear, slot, reverse));
                continue;
            }
            for (bool reverse : {false,true}) {
                bay.model = shipment(i, 0).model;
                assert(findCargoSpace(bay, lo, {1.f,2.f,1.f}, flat, clear, slot, reverse));
                const float c = cosf(bay.heading), s = sinf(bay.heading);
                assert(distance({bay.pos.x + s*.2f, bay.pos.y - c*.2f, 0}, slot.pos) < .001f);
                assert(bay.model == shipment(i, 0).model && atCargoLot(bay.pos, slot.pos));
                assert((cosf(bay.heading - slot.heading) < 0) == reverse);
            }
            ++painted;
        }
    }
    assert(painted == 30 && !withinStall(parking[4][0].pos,parking[4][1].pos));
    assert(!atCargoLot(door, first.pos) && withinStall(first.pos,first.pos));
    for (unsigned depot = 0; depot < depotCount; ++depot) {
        const auto anchor = originAt(depot);
        assert(paintedCount(depot) == (depot == mudClub ? 0u : 8u));
        assert(cargoAttempts(depot) == 2 * (paintedCount(depot) + 50));
        unsigned available = 0;
        for (unsigned attempt = 0; attempt < cargoAttempts(depot); ++attempt) {
            const unsigned index = attempt / 2;
            const bool marked = index < paintedCount(depot);
            const unsigned extra = marked ? 0 : index - paintedCount(depot);
            const auto slot = marked ? parking[depot][index] :
                              yardSpace(anchor, extra < 2 ? extra : extra - 2, extra < 2);
            const bool reverse = (attempt & 1) != 0;
            if (!marked) {
                assert(findCargoSpace(bay, lo, hi, flat, clear, slot, reverse));
                assert(atCargoLot(bay.pos, anchor.pos));
                int probes = 0;
                assert(!findCargoSpace(bay, lo, hi, flat, [&](V,V) { return ++probes != 14; }, slot, reverse));
            }
            // Every stripe and neighbour occupied, inner yard blocked. Only
            // a reversed car in the outer ring has a clear departure path.
            auto open = [&](V &p, float r) {
                return r < 1.f || (!marked && distance(p, anchor.pos) > 16.f);
            };
            if (findCargoSpace(bay, lo, hi, open, [&](V,V) { return reverse; }, slot, reverse))
                ++available;
        }
        assert(available == 16);
    }
    puts("PASS VT 30 eligible painted stalls, two blocked at Vice and five full lots with blocked inner yard and reversed outer exits");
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
        bool worldReady{}, worldDone{}, hudTap{}, down{}, pressed{}, disabled{};
        int standard{}, masks{};
        V worldOffset{};
        float worldRadius{};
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
        case vise::natives::PAD::IS_CONTROL_PRESSED:
        case vise::natives::PAD::IS_CONTROL_JUST_PRESSED:
            assert(!id && c->args[1]==0x5d1bfa76u);
            c->returns[0]=hash==vise::natives::PAD::IS_CONTROL_PRESSED ? u.down : u.pressed;
            break;
        case vise::natives::PAD::DISABLE_CONTROL_ACTION:
            assert(!id && c->args[1]==0x3e6aacf1u && c->args[2]);
            ++u.masks;
            break;
        case hud::UI_PROMPT_SET_HOLD_MODE: u.holdMs=int(c->args[1]); break;
        case hud::_UI_PROMPT_HAS_HOLD_MODE_COMPLETED: c->returns[0]=u.done; break;
        case hud::UI_PROMPT_SET_TEXT: u.labels[id] = Hash(c->args[1]); break;
        case hud::_UI_PROMPT_END_REGISTRATION: u.valid[id] = true; break;
        case hud::_UI_PROMPT_IS_VALID: c->returns[0]=u.valid[id]; break;
        case hud::_UI_PROMPT_IS_JUST_PRESSED: assert(u.valid[id]); c->returns[0]=u.hudTap; break;
        case hud::_UI_PROMPT_IS_PROMPT_ENABLED: c->returns[0] = u.valid[id] && !u.disabled; break;
        case hud::_UI_PROMPT_SET_VISIBLE: assert(u.valid[id] && c->args[1]); ++u.visible; break;
        case hud::_UI_PROMPT_DELETE: assert(u.valid[id]); u.valid[id] = false; ++u.removed; break;
        case hud::_UI_PROMPT_SET_TYPE:
        case hud::_UI_PROMPT_SET_ENABLED: break;
        case hud::_UI_PROMPT_SET_STANDARD_MODE: ++u.standard; break;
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
    ui = {};
    TrackUnhook release{};
    const Entity carrier{72};
    auto tap=[&](bool digger=true){return release.poll(hingeTruck,{carrier},digger,.016f);};
    ui.down=ui.pressed=true;
    assert(!tap() && ui.standard==1 && ui.masks==1 && !ui.holdMs && !ui.worldCreated);
    assert(ui.keys[1]==0x5d1bfa76u && ui.labels[1]==0xa60aa1fau);
    ui.pressed=false;
    assert(!tap());
    ui.down=false;
    assert(!tap());
    ui.down=ui.pressed=ui.hudTap=true;
    assert(tap() && !release.row.id && ui.removed==1);
    assert(!tap());
    release.clear();
    assert(!tap());
    ui.down=ui.pressed=ui.hudTap=false;
    assert(!tap());
    ui.down=ui.pressed=true;
    assert(tap()); // PAD-only short tap.
    const int masks=ui.masks;
    ui.down=ui.pressed=false;
    assert(!tap(false));
    for (int i=0;i<240;++i) {
        ui.hudTap=true;
        assert(!release.poll(hingeTruck,{carrier,"park jitter",true},false,.016f));
        ui.hudTap=false;
        ui.disabled=i%7==0;
        assert(!tap(false));
        assert(ui.created==4 && ui.removed==3 && release.row.id==4);
    }
    ui.disabled=false;
    assert(!tap(false));
    ui.hudTap=true;
    assert(tap(false) && ui.masks==masks && !ui.worldCreated);
    ui.hudTap=false;
    assert(!tap(false));
    for(int i=0;i<15;++i)
        assert(!release.poll(hingeTruck,{carrier,"moving",true},false,.016f));
    assert(!release.row.id);
    assert(!tap(false));
    assert(!release.poll(hingeTruck,{{},"deck moving"},false,.016f) && !release.row.id);
    assert(!tap(false));
    ui.valid[release.row.id]=false;
    assert(!tap(false) && !release.row.id);
    for(int i=0;i<25;++i) assert(!tap(false) && !release.row.id);
    for(int i=0;i<10;++i) assert(!tap(false));
    assert(release.row.id && ui.created==8);
    release.clear();
    assert(ui.created==ui.removed+1 && !ui.worldCreated);
    puts("PASS tracked cargo short D-pad tap, B3000 conflict, 240 jitter cycles, disabled HUD, stale handle and cleanup");
    puts("PASS basket hinge world action, native HUD fallback and hold across a moving hinge");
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

static void testFreightStraps() {
    namespace rc=mule::reelCargo;
    using S=rc::Status;
    using F=rc::Freight;
    // VISE tracked trailer + _ADD_PROP_SET_FOR_VEHICLE(37124911).
    uint32_t set[0xA0/4]{};
    set[0x94/4]=0x4f040107; set[0x2c/4]=30;
    auto read=[&](unsigned off){return set[off/4];};
    for (uint32_t tag:{0u,0xf225a922u}) {
        set[0x9c/4]=tag;
        assert(rc::ownedCount(0x4f040107,read)==30);
        assert(!rc::ownedCount(0x4f040108,read));
    }
    set[0x2c/4]=257;
    assert(!rc::ownedCount(0x4f040107,read));
    set[0x2c/4]=0;
    assert(!rc::ownedCount(0x4f040107,read));
    F row;
    row.trailer={1}; row.group={2}; row.vehicleKey=rc::Trailer; row.layout=0x37124911;
    constexpr uint64_t tiles=0xaaec1f999f587892ull;
    row.parts={{{3},1,tiles,{-.7f,4.44f,.5f}},{{4},2,tiles,{.7f,4.44f,.5f}}};
    row.bands={{0xae5a8d1b,11,{}},{0x7b622727,11,{}}};
    for (int b=0;b<2;++b) {
        for (int j:{1,0,1,0}) assert(row.link(b,row.find(j+1,tiles)));
        assert(row.bands[b].loads.size()==2 && !row.link(b,row.find(1,rc::Ratchet)));
        for (int side:{-1,1}) {
            V pin{side*1.58f,b?4.08f:4.87f,.13f};
            int i=int(row.parts.size());
            row.parts.push_back({{unsigned(i+3)},uint64_t(i+1),rc::Ratchet,pin});
            row.handles.push_back({b,i,pin});
        }
    }
    row.complete();
    for (int i=0;i<4;++i) assert(row.closest(row.handles[i].pin)==i);
    F shared;
    shared.parts={row.parts[0],row.parts[2],row.parts[3]};
    shared.bands={{1,10,{}},{2,10,{}}};
    shared.handles={{0,1,{-1.54f,4.87f,.13f}},{1,1,{-1.54f,4.26f,.13f}}};
    shared.complete();
    assert(shared.closest({-2,4.26f,0})==1 && shared.closest({-2,4.87f,0})==0);
    assert(shared.bands[0].holds(0) && shared.bands[1].holds(0));
    F spare;
    spare.parts={row.parts[0],row.parts[1],row.parts[2],row.parts[4]};
    spare.bands={{1,10,{}}};
    spare.handles={{0,2,spare.parts[2].home}};
    spare.complete();
    assert(spare.handles.size()==2 && spare.handles[1].part==3 && spare.bands[0].loads.empty());
    static F *load;
    load=&row;
    static unsigned group=2;
    static int refuse=0, grants=0;
    static unsigned fixed[2]={1,1};
    static rc::Strap belts[2]={{S::Present,0},{S::Present,0}};
    row.mock=[](int b,int change) {
        if (change>=0) belts[b].mode=static_cast<unsigned char>(change);
        return belts[b];
    };
    auto previous=game::host;
    vise_host_api_v1 api{};
    api.invoke_native=[](void*,uint64_t hash,vise_native_ctx_v1* c) {
        namespace e=vise::natives::ENTITY;
        c->return_count=2;
        int h=int(c->args[0]);
        switch (hash) {
        case mule::RegisterAction: c->returns[0]=101; break;
        case mule::GrantAction: assert(h==101); ++grants; break;
        case e::DOES_ENTITY_EXIST: c->returns[0]=1; break;
        case 0x6DEF2C9A2589560Cull: c->returns[0]=h==1?rc::Trailer:load->parts[h-3].modelKey; break;
        case rc::props::_GET_VEHICLE_PROP_SET: c->returns[0]=group; break;
        case e::GET_ENTITY_ATTACHED_TO:
        case e::IS_ENTITY_ATTACHED: c->returns[0]=h>4 ? 1 : fixed[h-3]; break;
        case e::DOES_ENTITY_HAVE_PHYSICS: c->returns[0]=1; break;
        case e::DETACH_ENTITY: if (refuse!=h) fixed[h-3]=false; break;
        case e::ATTACH_ENTITY_TO_ENTITY: if (refuse!=h) fixed[h-3]=true; break;
        case e::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS:
        case e::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS: {
            V v{};
            memcpy(&v,c->args+2,sizeof v);
            if (h>=3) {
                auto p=load->parts[h-3].home;
                v={v.x+p.x,v.y+p.y,v.z+p.z};
            }
            memcpy(c->returns,&v,sizeof v);
            break;
        }
        default: break;
        }
        return VISE_OK;
    };
    game::host=&api;
    auto pick=[&](int i){return row.selectAt(row.handles[i].pin);};
    rc::Control ctl{};
    for (int i=0;i<4;++i) {
        ctl.poll(pick(i),Ped{42});
        ctl.delay=0;
        ctl.poll(pick(i),Ped{42});
        assert(grants==i+1 && ctl.world.id==101 && ctl.pending.index<0);
        ctl.clearAction();
    }
    puts("PASS tagged and untagged trailer ownership, both sides grant native prompts without input");
    for (int cycle=0;cycle<10;++cycle) {
        auto a=pick(0),b=pick(2);
        assert(a.release && b.release && row.start(a));
        assert(!row.finish(a,2.f));
        belts[0]={S::Disabled,1};
        assert(row.finish(a,1.f) && fixed[0] && fixed[1]);
        if (!cycle) {
            refuse=3;
            assert(row.start(b));
            belts[1]={S::Disabled,1};
            assert(row.finish(b,1.f) && fixed[0] && fixed[1] && belts[1].mode==0);
            belts[1]={S::Present,0};
            refuse=0;
        }
        assert(row.start(b));
        belts[1]={S::Disabled,1};
        assert(row.finish(b,1.f) && !fixed[0] && !fixed[1]);
        for (int k=0;k<2;++k) {
            auto t=pick(2*k+1);
            assert(!t.release && row.start(t) && fixed[0] && fixed[1]);
            belts[k]={S::Loading,3};
            assert(!row.finish(t,2.f));
            belts[k]={S::Present,3};
            assert(row.finish(t,1.f) && pick(2*k).release);
        }
    }
    // Pipe stacks 7/8 on cargo 62fb20da were detached for one frame,
    // then the bed became the parent again without a secure completion.
    rc::ReleasedLoads watch;
    row.layout=0x62fb20da;
    row.bands[0].key=0x57c33c46;
    row.bands[1].key=0x229ad1f2;
    belts[0]={S::Disabled,1};
    watch.observe(row);
    assert(watch.items.empty() && fixed[0] && fixed[1]);
    belts[1]={S::Absent,0};
    watch.observe(row);
    assert(watch.items.empty());
    belts[1]={S::Loading,1};
    watch.observe(row);
    assert(watch.items.empty());
    belts[1]={S::Disabled,1};
    for (int i=0;i<10;++i) watch.observe(row);
    assert(watch.items.size()==2);
    watch.tick(.016f,{});
    assert(!fixed[0] && !fixed[1]);
    for (int i=0;i<100;++i) watch.tick(.016f,{});
    assert(watch.items[0].verified && watch.items[1].verified);
    fixed[0]=1; fixed[1]=15; // another vehicle took the second stack
    watch.tick(.016f,{});
    assert(!fixed[0] && fixed[1]==15 && watch.items.size()==1);
    fixed[1]=0;
    auto secure=pick(0);
    assert(row.start(secure));
    watch.tick(.25f,secure);
    assert(fixed[0] && fixed[1]);
    belts[0]={S::Loading,3};
    assert(!row.finish(secure,1.f));
    watch.tick(.25f,secure);
    assert(fixed[0] && fixed[1]);
    belts[0]={S::Present,3};
    assert(row.finish(secure,.5f));
    watch.tick(.20f,{});
    assert(watch.items.empty() && fixed[0] && fixed[1]);
    belts[0]={S::Disabled,1};
    watch.observe(row);
    group=8;
    watch.tick(.1f,{});
    assert(watch.items.empty() && fixed[0] && fixed[1]);
    group=2;
    watch.observe(row);
    watch.tick(.1f,{});
    assert(!fixed[0] && !fixed[1]);
    secure=pick(0);
    assert(row.start(secure));
    belts[0]={S::Absent,3};
    assert(row.finish(secure,-.1f));
    assert(!fixed[0] && !fixed[1] && belts[0].mode==1);
    fixed[0]=fixed[1]=1;
    belts[0]=belts[1]={S::Present,3};
    puts("PASS cargo14 and pipe rows, late bed relatch, recovery, other vehicle, secure and timeout");
    auto a=pick(0);
    assert(row.start(a) && row.finish(a,-.1f) && belts[0].mode==3 && fixed[0] && fixed[1]);
    assert(row.start(a));
    group=8;
    assert(row.finish(a,2.f) && fixed[0] && fixed[1] && !row.start(a));
    game::host=previous;
    puts("PASS freight straps, paired roof tiles, shared ratchets, spare handles, rollback and timeout");
}

static void testCableReels() {
    namespace rc=mule::reelCargo;
    using S=rc::Status;
    rc::Rack rack{};
    for (int i=11;i>=0;--i) {
        assert(rack.map({100u+unsigned(i)},rc::Ratchet,rc::pin(i)));
        assert(rc::closest(rc::pin(i))==i);
        assert(!rack.map({7},rc::Ratchet,rc::pin(i)));
    }
    assert(rc::closest({0,1,0})==-1);
    for (int b=4;b>=0;--b) {
        assert(rack.map({10u+unsigned(b)},rc::positions[b].key,rc::positions[b].center));
        for (int j=0;j<b;++j) assert(rc::strapKeys[j]!=rc::strapKeys[b]);
    }
    constexpr unsigned keys[]{0xc957f625,0xa417aba5,0x5bd79b2a,0x665eb038,0x665eb038,0x70a244bf};
    for (int i=0;i<12;++i) {
        rc::Target t{{1},{2},rack.buckles[i],rack.reels[rc::belts[i%6].reel],i};
        assert(rc::strapKeys[t.bay()]==keys[i%6]);
        const auto latched=rc::choose(t,true,{S::Present,0});
        assert(latched.release);
        assert(rc::choose(t,true,{S::Loading,1}).index<0);
        auto open=rc::choose(t,false,{S::Disabled,1});
        assert(open.index==i && !open.release);
        // Regression: the game re-parented the reel without recreating its strap.
        assert(rc::choose(t,true,{S::Disabled,1})==open);
        assert(rc::choose(t,true,{S::Absent,0})==open);
        assert(rc::choose(t,true,{S::Loading,3}).index<0);
        assert(rc::choose(t,true,{S::Absent,3})==open);
        assert(rc::choose(t,true,{S::Present,3})==latched);
        assert(rc::choose(t,true,{}).index<0);
        t.group.b++;
        assert(!(rc::choose(t,true,{S::Present,3})==latched));
    }
    puts("PASS cable reel ratchets, native straps, streaming and automatic reattachment");
    struct Sim {
        bool fixed=true;
        unsigned group=2;
        int detach{},attach{};
        rc::Strap belt{S::Present,0};
    };
    static Sim sim;
    const auto previous=game::host;
    vise_host_api_v1 api{};
    api.invoke_native=[](void*,uint64_t hash,vise_native_ctx_v1* c) {
        namespace e=vise::natives::ENTITY;
        c->return_count=2;
        switch (hash) {
        case e::DOES_ENTITY_EXIST:
        case e::DOES_ENTITY_HAVE_PHYSICS: c->returns[0]=1; break;
        case 0x6DEF2C9A2589560Cull: c->returns[0]=c->args[0]==1?rc::Trailer:rc::Large; break;
        case rc::props::_GET_VEHICLE_PROP_SET: c->returns[0]=sim.group; break;
        case e::GET_ENTITY_ATTACHED_TO:
        case e::IS_ENTITY_ATTACHED: c->returns[0]=sim.fixed; break;
        case e::DETACH_ENTITY: ++sim.detach; sim.fixed=false; break;
        case e::ATTACH_ENTITY_TO_ENTITY: ++sim.attach; sim.fixed=true; break;
        case e::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS:
        case e::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS: {
            V v{};
            memcpy(&v,c->args+2,sizeof v);
            if (hash==e::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS) {
                auto p=rc::positions[3].center;
                v={v.x+p.x,v.y+p.y,v.z+p.z};
            }
            memcpy(c->returns,&v,sizeof v);
            break;
        }
        default: break;
        }
        return VISE_OK;
    };
    game::host=&api;
    rc::mockStrap=[](Entity tr,Entity g,int bay,int change) {
        assert(tr==Entity{1} && g==Entity{2} && bay==3);
        if (change>=0) sim.belt.mode=static_cast<unsigned char>(change);
        return sim.belt;
    };
    rc::Control ctl{};
    rc::Target t{{1},{2},{3},{4},4,true};
    for (int i=0;i<10;++i) {
        ctl.begin(t);
        ctl.feedback(.2f);
        assert(sim.fixed && sim.belt.mode==1 && sim.detach==i+(i+1)/2);
        sim.belt.status=S::Disabled;
        ctl.feedback(.1f);
        assert(!sim.fixed && sim.detach==i+1+(i+1)/2);
        sim.fixed=(i%2==0);
        ctl.loose.tick(1.1f,ctl.pending);
        ctl.feedback(1.1f);
        assert(ctl.pending.index<0 && !sim.fixed && strstr(lastMessage,"release confirmed=1"));
        auto secure=rc::choose(t,sim.fixed,sim.belt);
        assert(!secure.release);
        ctl.begin(secure);
        assert(sim.fixed && sim.belt.mode==3 && sim.attach==i+1);
        sim.belt.status=S::Loading;
        ctl.feedback(1.f);
        assert(ctl.pending.index==4);
        sim.belt.status=S::Present;
        ctl.feedback(.1f);
        assert(ctl.pending.index<0 && strstr(lastMessage,"secure confirmed=1"));
        ctl.loose.tick(.2f,ctl.pending);
        assert(ctl.loose.items.empty() && sim.fixed);
    }
    ctl.begin(t);
    ctl.feedback(3.5f);
    assert(sim.fixed && sim.belt.mode==0 && strstr(lastMessage,"release confirmed=0"));
    sim.belt={S::Absent,0};
    ctl.begin(rc::choose(t,true,sim.belt));
    ctl.feedback(3.5f);
    assert(sim.fixed && sim.belt.mode==1 && strstr(lastMessage,"secure confirmed=0"));
    ctl.begin(rc::choose(t,true,sim.belt));
    sim.group=12;
    ctl.feedback(.1f);
    assert(ctl.pending.index<0 && strstr(lastMessage,"group changed"));
    ctl.reset();
    rc::mockStrap=nullptr;
    game::host=previous;
    puts("PASS 10 native strap cycles, re-seat, delayed restore, timeout and group replacement");
}

#include "npc-payment.inc"
#include "npc-prompt.inc"
#include "npc-release.inc"
int main() {
    testCableReels();
    testFreightStraps();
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
    testNpcPayment();
    testNpcPrompt();
    testNpcRelease();
    testTransportActivities();
    testTransportDialogue();
    testTransportMarker();
    testForecourt();
    testDispatcherInteraction();
    start();
    truckModel = Benson;
    bedId = BensonTransport;
    assert(!settings::externalSteel);
    step(2,Toggle);
    step(2,ForcePlate);
    driver = {};
    carAt = {1.8f,steelControlY,0};
    assert(station(truck) == Station::Outside && !atSteelControl(truck));
    steelCommand(.05f,Lever,truck);
    assert(r.mode == Idle && !present && !spawns);
    carAt = {1.8f,deckControlY(),0};
    assert(station(truck) == Station::Deck);
    settings::externalSteel = true;
    carAt = {1.8f,steelControlY,0};
    assert(station(truck) == Station::SteelLever);
    driver = truck;
    step(80,ForcePlate);
    assert(r.mode == Ready && collision);
    settings::externalSteel = false;
    driver = {};
    assert(station(truck) == Station::SteelLever && atSteelControl(truck));
    step(80,Lever);
    assert(r.mode == Idle && !present && station(truck) == Station::Outside);
    settings::externalSteel = true;
    puts("PASS external steel default off, U/force/lever blocked, slide retained, safe stow after disable");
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
    assert(workshopAccess({}, 4) < 0);
    workshopOnline = true;
    assert(workshopAccess({}, 4) == 1);
    assert(workshopAccess({}, 5) < 0);
    workshopPreviewFree = true;
    assert(workshopAccess({}, 5) == 1);
    workshopPreviewFree = false;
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
    driver = truck;
    onSurface = true;
    velocity = 2;
    driveOntoBed(2.5f);
    runDeck(8);
    auto reverseUnder = [&](float along, float side = 0.f) {
        truckPos.y -= .2f;
        driveOntoBed(along, side);
        runDeck(2);
    };
    reverseUnder(2.5f);
    assert(!preview.lowered.scoop.car.valid());
    reverseUnder(-1.f, 1.f);
    assert(!preview.lowered.scoop.car.valid());
    scoopPassengers = 1;
    cargoDriver = true;
    transport::mission::testAssignment = truck;
    wheelProbe = true;
    auto approachAxle = [&](float y, float gap, bool reverse) {
        driveOntoBed(y);
        auto body = point(car);
        for (int j=0;j<4;++j) {
            float sign = ((j<2) != reverse) ? 1.f : -1.f;
            hubs[j] = {body.x+(j%2 ? .72f : -.72f),body.y+sign*1.25f,.34f};
            if (sign>0 && gap>=0) {
                auto loc = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(sheet,hubs[j]);
                hubs[j].z += (.045f+.34f-gap-loc.z)/cosf(rot.x);
            }
        }
    };
    for (bool reverse : {false,true}) {
        carYaw = reverse ? 3.14159265f : 0;
        carV = {.12f,.02f,0};
        spin = {0,.03f,.04f};
        lifts = 0;
        approachAxle(-2.f,-1,reverse);
        reverseUnder(-2.f);
        auto &candidate = preview.lowered.scoop;
        assert(candidate.supportOnly && candidate.car == car && candidate.wheels.measured);
        assert(lifts == 0 && !attaches);
        // Isolate vertical assistance from seated NPC steering.
        cargoDriver = false;
        approachAxle(-1.1f,.055f,reverse);
        runDeck(1); // first tyre contact, before the next 100 ms latch scan
        assert(lifts == 1 && candidate.wheels.lifted && !attaches);
        assert(carV.x == .12f && carV.y == .02f && carV.z > 0 && carV.z < .4f);
        assert(spin.y == .03f && spin.z == .04f && spin.x > 0);
        assert(fabsf(carV.z-spin.x*1.25f)<.001f); // trailing axle stays on the ground
        approachAxle(-1.1f,0.f,reverse);
        runDeck(1);
        assert(lifts == 1);
        approachAxle(-1.1f,.055f,reverse);
        velocity = 4.f;
        runDeck(1);
        assert(lifts == 1);
        cargoDriver = true;
        const int before = steerFrames;
        if (reverse) {
            runDeck(1); // rear wheels only
            assert(steerFrames==before);
        } else {
            const auto saved = hubs[1];
            hubs[1] = point(sheet,preview.lowered.rear-.1f,.65f,.38f);
            runDeck(1);
            assert(steerFrames==before);
            hubs[1] = saved;
            playerInCargo = true;
            runDeck(1);
            assert(steerFrames==before);
            playerInCargo = false;
            spin = {.1f,.2f,.5f};
            carV = {.25f,.3f,.15f};
            runDeck(1);
            assert(steerFrames==before+1 && spin.z==0 && spin.x==.1f && spin.y==.2f);
            assert(fabsf(carV.x)<.01f && carV.y==.3f && carV.z==.15f && !attaches);
            truckTurn = .12f;
            runDeck(1);
            assert(steerFrames==before+2 && spin.z==truckTurn);
            truckTurn = 0;
            playerInCargo = true;
            runDeck(1);
            assert(steerFrames==before+2 && spin.z==.12f);
            playerInCargo = false;
            approachAxle(-2.f,-1,false);
            runDeck(1);
            assert(steerFrames==before+2 && !candidate.wheels.frontHeld);
            puts("PASS NPC steering only with both front wheels, tail sweep, player takeover and exit");
        }
        velocity = 2;
        wheelProbe = false;
        for (int i=0;i<20;++i) reverseUnder(-1.f + i*.2f);
        assert(!attaches && candidate.supportOnly);
        reverseUnder(-1,1);
        assert(!candidate.car.valid());
        wheelProbe = true;
    }
    wheelProbe = false;
    carYaw = 0;
    transport::mission::testAssignment = {};
    assert(!attaches && !preview.lowered.scoop.car.valid());
    puts("PASS lip supports first axle on intervening frame, both orientations, no yaw/roll or VT auto-latch");
    cargoDriver = false;
    scoopPassengers = 0;
    for (int i = 0; i < 11; ++i)
        reverseUnder(-1.f + i * .2f);
    assert(!attaches && preview.lowered.scoop.car == car);
    onSurface = false;
    for (int i = 11; i < 18; ++i)
        reverseUnder(-1.f + i * .2f);
    assert(!attaches);
    onSurface = true;
    velocity = 4;
    runDeck(6);
    assert(!attaches);
    velocity = 2;
    truckPos.y += .12f;
    driveOntoBed(2.25f);
    runDeck(2);
    assert(!attaches && preview.lowered.scoop.car == car && !preview.lowered.scoop.dwell);
    carYaw = .4f;
    reverseUnder(2.4f,.85f);
    assert(!attaches && preview.lowered.scoop.car == car);
    carYaw = 0;
    wheelProbe = true;
    for (int i=0;i<4;++i)
        hubs[i] = point(sheet,preview.lowered.rear+(i<2 ? 3.7f : 1.1f),-.0625f+(i%2 ? .7f : -.7f),.4f);
    assert(scoopAxles(preview.lowered,sheet));
    onSurface = false;
    assert(!scoopAxles(preview.lowered,sheet));
    onSurface = true;
    hubs[2] = point(sheet,preview.lowered.rear-.05f,-.76f,.4f);
    assert(!scoopAxles(preview.lowered,sheet));
    wheelProbe = false;
    puts("PASS four wheel centres and both axle hits required for body overhang fallback");
    reverseUnder(2.6f);
    assert(!attaches);
    reverseUnder(2.8f);
    runDeck(8);
    assert(attaches == 1 && load.confirmed && connected(load) && !preview.closing);
    puts("PASS reverse entry survives braking rebound and temporary yaw before verified lock");
    attached = false;
    runDeck(15);
    reverseUnder(2.5f);
    assert(!load.car.valid() && attaches == 1);
    for (int seats : {1,2,3}) {
        cargoDriver = (seats & 1) != 0;
        scoopPassengers = (seats & 2) ? 2 : 0;
        int before = attaches;
        for (int i = 0; i < 19; ++i)
            reverseUnder(-1.f + i * .2f);
        runDeck(10);
        assert(attaches == before + 1 && load.car == car && load.confirmed && connected(load));
        assert(!preview.closing && cargoDriver == bool(seats & 1) && scoopPassengers == ((seats & 2) ? 2 : 0));
        attached = false;
        runDeck(15);
        reverseUnder(2.5f);
        assert(!load.car.valid() && attaches == before + 1);
    }
    refuse = true;
    for (int i = 0; i < 19; ++i)
        reverseUnder(-1.f + i * .2f);
    runDeck(45);
    assert(attaches == 5 && !load.car.valid() && !attached && !preview.closing);
    refuse = cargoDriver = false;
    scoopPassengers = 0;
    driver = car;
    onSurface = false;
    velocity = 0;
    truckPos = {};
    attaches = 0;
    runDeck(3);
    puts("PASS reverse scoop empty, driver, passengers, both, mission guard, rear entry, support, release and refusal");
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
    cargoDriver = true;
    load.confirmed = false;
    preview.toggle(truck, r, load);
    assert(!preview.closing);
    load.confirmed = true;
    attached = false;
    preview.toggle(truck, r, load);
    assert(!preview.closing);
    attached = true;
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
    cargoDriver = false;
    puts("PASS occupied native car: outside lever, pending/lost link veto and attached reload");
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
    start();
    truckModel = Benson;
    bedId = bensonBeds[0];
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
    {
        const auto oldAt = carAt;
        carAt = {1.22f,0,1.f};
        assert(!onCarrier(truck,car));
        recoverCabCargo(truck);
        assert(!load.car.valid());
        attached = true;
        assert(!onCarrier(truck,car));
        int before = attaches;
        recoverCabCargo(truck);
        recoverCabCargo(truck);
        assert(connected(load) && load.confirmed && attaches==before);
        assert(cabDock::releaseTarget(truck,&fixture)==car && canRollDeck(truck,r,load));
        attached = false;
        monitor(.25f,r,load);
        assert(!load.car.valid() && !cabDock::releaseTarget(truck,&fixture).valid());
        carAt = oldAt;
        puts("PASS cab recovers only proven native link beyond origin bounds without reattaching");
    }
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
    driver = truck;
    velocity = 1;
    assert(!deckWidth::fit(truck, true));
    velocity = 0;
    transport::mission::testAssignment = truck;
    assert(!deckWidth::fit(truck, true));
    transport::mission::testAssignment = {};
    driver = {};
    assert(!deckWidth::fit(truck, true));
    driver = truck;
    shopRoof = true;
    bedId=MBWideTransport;
    assert(transporter(truck) && isBed(MB210,bedId) && !isBed(Benson,bedId));
    assert(cargoTracker::carrierBed(MB210,bedId) && !cargoTracker::carrierBed(Benson,bedId));
    for(int i=0;i<5;++i) {
        bedId=MBWideTransport;
        deckWidth::followItem(truck);
        assert(deckWidth::wide(truck) && deckWidth::fromItem && !deckWidth::wide(secondTruck));
        bedId=i%2 ? 0x1C20A854u : MBTransport;
        deckWidth::followItem(truck);
        assert(!deckWidth::wide(truck));
    }
    puts("PASS native fitted wide deck, repeat preview, stock and fixed rollback");
    // Low detail retains frame and plate in different slots but drops cargo_bed.
    auto detail = [&](bool low) {
        reducedBed = low;
        if (low) {
            short map[] = {1,0,-1,-1};
            memcpy(poses + 48 + 96 * 2,map,sizeof map);
            memcpy(poses + 48 * 3,&mbBase,48);
        } else {
            memcpy(poses + 48 + 96 * 4,slots,sizeof slots);
            memcpy(poses + 48 * 6,&mbBase,48);
            memcpy(poses + 48 * 7,&mbSlot,48);
        }
    };
    auto checkLowDeck = [&](float at) {
        auto selection = deckDraw::selectionFor(rigHeader,rigHeader);
        assert(selection.count==2 && selection.used==1 && selection.progress==at);
        deckDraw::Scratch scratch{};
        assert(scratch.prepare(selection,ids,1));
        Pose drawn{};
        memcpy(&drawn,scratch.buffer+48*3,48);
        assert(fabsf(2.75f*drawn.scale.x-3.80f)<.001f);
        assert(!memcmp(poses+48*3,&mbBase,48));
    };
    {
        const auto oldAt = carAt;
        driver = {};
        carAt = {40,40,0};
        bedId = MBWideTransport;
        transport::mission::testAssignment = truck;
        deckWidth::followItem(truck);
        assert(deckWidth::wide(truck));
        detail(true);
        deckWidth::maintain(100);
        deckWidth::maintain(3100);
        checkLowDeck(0);
        missingRig = true;
        deckWidth::maintain(3500);
        deckWidth::maintain(7000);
        assert(deckWidth::wide(truck) && !deckDraw::hasSelections.load());
        missingRig = false;
        detail(false);
        deckWidth::maintain(7400);
        assert(deckDraw::selectionFor(rigHeader,rigHeader).count==4 && deckWidth::wide(truck));
        bedId = MBTransport;
        deckWidth::maintain(7800);
        assert(!deckWidth::wide(truck) && !deckDraw::hasSelections.load());
        driver = truck;
        carAt = oldAt;
        transport::mission::testAssignment = {};
        puts("PASS walking away with installed wide bed, reduced palette, missing rig over 2s, return and replacement");
    }
    assert(deckWidth::fit(truck, true) && deckWidth::fit(truck, true));
    shopRoof = false;
    auto &priorView = deckWidth::parkedView;
    auto transfer = deckReload::record(100,truck,priorView.key,uintptr_t(priorView.initial.vehicle),uintptr_t(priorView.initial.rig));
    deckWidth::clear();
    assert(!deckWidth::resume(transfer,truck,99) && !deckWidth::resume(transfer,truck,10101));
    assert(!deckWidth::resume(transfer,secondTruck,200));
    for (int field = 0; field < 4; ++field) {
        auto other = transfer;
        if (!field) ++other.model;
        if (field == 1) ++other.rig;
        if (field == 2) ++other.vehicle;
        if (field == 3) ++other.format;
        assert(!deckWidth::resume(other,truck,200) && !deckWidth::wide(truck));
    }
    velocity = 1;
    assert(!deckWidth::resume(transfer,truck,200));
    velocity = 0;
    assert(deckWidth::resume(transfer,truck,201) && !deckWidth::resume(transfer,truck,202));
    puts("PASS deck reload: exact driver, model, rig, instance, parked, time, schema, duplicate guard");
    {
        wchar_t path[MAX_PATH] = LR"(C:\outside\plugins\.vise-hot\MuleRamp.111.40980.asi)";
        int tried = 0;
        auto loaded = [&](const wchar_t *candidate) {
            ++tried;
            return !wcscmp(candidate,LR"(C:\outside\plugins\.vise-hot\MuleRamp.109.40980.asi)");
        };
        assert(!deckReload::findPrevious(path,40981,loaded) && !tried);
        assert(deckReload::findPrevious(path,40980,loaded) && tried==2);
        wchar_t other[MAX_PATH] = LR"(C:\outside\plugins\.vise-hot\PartnerWait.110.40980.asi)";
        assert(!deckReload::findPrevious(other,40980,loaded) && tried==2);
        assert(transfer.fresh(10100) && !transfer.fresh(10101) && !transfer.fresh(99));
        puts("PASS deck handoff skips unrelated VISE generations and rejects stale snapshots and other PIDs");
    }
    assert(deckWidth::wide(truck) && !deckWidth::wide(secondTruck));
    deckDraw::palette(rigHeader, outPoses, 3, ids);
    assert(fabsf(outPoses[0].scale.x * 2.75f - 3.8f) < .001f);
    assert(outPoses[1].scale.x == 1.f && !memcmp(&mbBase, poses + 48*6, 48));
    driver = {};
    deckWidth::maintain(250);
    assert(present && rightPresent && collision && rightCollision && transparent);
    assert(deckWidth::probeAt == UINT64_MAX && fabsf(rightOrigin.x-origin.x-1.06f)<.001f);
    assert(fabsf(origin.z+.045f-(.8f+mbBase.p.z+largeBed.slotZ-.012f))<.001f);
    assert(!staleSupport(truck,sheet) && canRollDeck(truck,r,load));
    onSurface = true;
    assert(!canRollDeck(truck,r,load));
    onSurface = false;
    int pairSpawns = spawns;
    deckWidth::maintain(270);
    assert(spawns == pairSpawns);
    velocity = 1.f;
    deckWidth::maintain(290);
    assert(!present && !rightPresent && !collision && !rightCollision);
    velocity = 0;
    failRight = true;
    deckWidth::maintain(300);
    assert(!present && !rightPresent && !collision);
    failRight = false;
    deckWidth::maintain(320);
    assert(!present);
    deckWidth::maintain(2900);
    assert(present && rightPresent);
    driver = truck;
    deckWidth::maintain(2910);
    assert(!present && !rightPresent);
    puts("PASS parked wide bed: both edges, obstruction, repeat, movement and partial spawn rollback");
    failRight = true;
    preview.toggle(truck, r, load, true);
    runDeck(2);
    assert(!preview.active() && !present && !rightPresent && !collision);
    failRight = false;
    missRight = true;
    preview.toggle(truck, r, load, true);
    deckWidth::maintain(1000);
    runDeck(15);
    detail(true);
    runDeck(1);
    checkLowDeck(preview.progress);
    assert(preview.progress>0 && preview.progress<1);
    auto frozen = preview.progress;
    missingRig = true;
    runDeck(54);
    assert(preview.active() && preview.progress==frozen && present && rightPresent);
    missingRig = false;
    detail(false);
    runDeck(75);
    assert(preview.active() && preview.support.verified && !preview.rightSupport.verified);
    assert(!deckWidth::fit(truck, false));
    missRight = false;
    onSurface = true;
    for (int i=0; i<80 && !preview.rightSupport.verified; ++i) runDeck(1);
    assert(preview.rightSupport.verified && rightPresent && rightCollision);
    onSurface = false;
    driver = {};
    detail(true);
    runDeck(65);
    checkLowDeck(1);
    assert(preview.lowered.truck==truck && preview.lowered.mode==Ready && present && rightPresent);
    detail(false);
    runDeck(4);
    assert(preview.progress==1 && preview.active() && !preview.closing && preview.initial.count==4);
    driver = truck;
    puts("PASS moving and lowered bed preserve progress and both supports across reduced, missing and full rig");
    auto compressed = mbBase;
    compressed.p.z += .015f;
    memcpy(poses+48*6,&compressed,48);
    preview.recheck = 0;
    assert(preview.publish());
    compressed.p.x += .015f;
    memcpy(poses+48*6,&compressed,48);
    preview.recheck = 0;
    assert(!preview.publish());
    memcpy(poses+48*6,&mbBase,48);
    assert(preview.publish());
    puts("PASS wide deck bumper occlusion, 15 mm suspension travel, competing lateral pose refusal");
    assert(fabsf(rightOrigin.x - origin.x - 1.06f) < .001f);
    assert(fabsf(rightOrigin.z - origin.z) < .001f);
    assert(fabsf(preview.lowered.supportX + .53f) < .001f);
    assert(fabsf(preview.contact.spec.width - 2.07273f) < .001f);
    driver = car;
    carModel = Excavator;
    carLength = 9.08f;
    carWidth = 3.40f;
    // Reproduce the actual failed forward approach. Height 1.06 m,
    // x -0.08 m, fromRear 3.63 m, cos 0.999. The left prop is off-centre.
    carYaw = acosf(.999f);
    driveOntoBed(-1, .52f);
    runDeck(5);
    auto at = point(sheet, preview.lowered.rear + 3.63f, .53f - .08f - .0625f, 1.105f);
    carAt = {at.x, at.y, at.z - .8f};
    carSpeed = .02f;
    runDeck(4);
    assert(!rigid && preview.lowered.settlingExcavator == car);
    driver = {};
    runDeck(22);
    assert(rigid && connected(load) && load.confirmed && !load.mount.reverse);
    assert(fabsf(load.mount.home.y + 3.1067f) < .002f);
    gearTest = true;
    auto map = gear + 48 + 96*gearCount;
    auto posesAt = gear + 48*(1+gearCount);
    for (short j=0; j<gearCount; ++j) {
        short slot = gearCount-1-j;
        memcpy(map+2*j,&slot,2);
        Pose p{};
        p.q._w = 1;
        p.p.y = .01f * j;
        p.scale = {1,1,1};
        memcpy(posesAt+48*slot,&p,48);
    }
    load.mount.treadCheck = 0;
    excavatorTracks::update(load,.05f);
    auto active = deckDraw::selectionFor(load.mount.treadOwner,nullptr);
    assert(active.treads && active.treads->used == 122);
    for (int i=0; i<gearCount; ++i) {
        float delta = 2.5f;
        memcpy(posesAt+48*i+20,&delta,4);
    }
    auto scratch = deckDraw::stage(gearHeader,nullptr,0,true);
    assert(scratch);
    for (int i=0; i<gearCount; ++i) {
        int offset = int(posesAt-gear)+48*(gearCount-1-i)+20;
        float expected = i>0 && i<=122 ? .01f*i : 2.5f;
        assert(deckDraw::field<float>(scratch->buffer+offset)==expected);
        assert(deckDraw::field<float>(gear+offset)==2.5f);
    }
    scratch->busy.clear();
    short duplicate = gearCount-2;
    memcpy(map+4,&duplicate,2);
    PoseView view{};
    deckDraw::Treads invalidTreads{};
    assert(view.bind(car) && !excavatorTracks::sample(car,view,invalidTreads));
    gearTest = false;
    puts("PASS B3000 100 links + 22 wheels frozen only in private palette, remapped slots and duplicate rejection");
    driver = truck;
    onSurface = true;
    cargoDriver = true;
    load.mount.releasing = true;
    preview.toggle(truck, r, load, true);
    assert(!preview.closing && !canRollDeck(truck,r,load));
    load.mount.releasing = false;
    preview.toggle(truck, r, load, true);
    assert(preview.closing);
    onSurface = false;
    runDeck(75);
    assert(!preview.active() && rigid && !present && !rightPresent);
    preview.toggle(truck, r, load, true);
    assert(preview.active());
    cargoDriver = false;
    puts("PASS occupied rigid cargo: cab can stow and lower, releasing still vetoed");
    runDeck(75);
    driver = car;
    trackControl();
    runDeck(50);
    assert(!rigid && !load.car.valid() && preview.lowered.blocked == car);
    driver = truck;
    onSurface = true;
    preview.toggle(truck, r, load, true);
    assert(!preview.closing && preview.active());
    onSurface = false;
    driver = car;
    carSpeed = 0;
    puts("PASS B3000 forward arrival, early exit, verified stow, intentional release and loose load veto");
    carYaw = 3.14159265f;
    driveOntoBed(-1, .53f);
    runDeck(5);
    driveOntoBed(3.46f, .53f);
    runDeck(30);
    assert(rigid && connected(load) && load.confirmed && load.mount.reverse);
    assert(fabsf(load.mount.home.x) < .001f && fabsf(load.mount.home.y + 2.7507f) < .002f);
    driver = truck;
    preview.toggle(truck, r, load, true);
    runDeck(75);
    deckWidth::maintain(2000);
    assert(!preview.active() && !rightPresent && !present && !rightCollision && rigid);
    assert(!deckWidth::fit(truck, false));
    assert(deckDraw::selectionFor(rigHeader, nullptr).spec.lateralScale > 1.37f);
    preview.toggle(truck, r, load, true);
    runDeck(75);
    assert(preview.active() && rightPresent && rigid);
    driver = car;
    trackControl();
    runDeck(50);
    assert(!rigid && !load.car.valid() && !trackStatic && !trackCollisionOff);
    driver = truck;
    preview.toggle(truck, r, load, true);
    runDeck(75);
    assert(!rightPresent && !present && deckWidth::fit(truck, false));
    assert(!deckWidth::wide(truck) && !deckDraw::hasSelections.load());
    assert(deckWidth::fit(truck, true));
    largeBones = false;
    bedId = 0x1c20a854;
    deckWidth::maintain(4000);
    assert(!deckDraw::hasSelections.load());
    largeBones = true;
    bedId = MBTransport;
    deckWidth::maintain(4400);
    assert(deckWidth::wide(truck) && deckDraw::hasSelections.load());
    largeBones = false;
    bedId = 0x1c20a854;
    deckWidth::maintain(4700);
    deckWidth::maintain(6800);
    assert(!deckWidth::wide(truck) && !deckDraw::hasSelections.load());
    largeBones = true;
    bedId = MBTransport;
    puts("PASS wide bed single target, 3.80m render copy, two supports, partial failure, B3000 lock/stow/release and stock restore");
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
    assert(!warning::active && !warning::find(rigHeader));
    assert(warning::steelInMotion(Extend) && warning::steelInMotion(Retract));
    assert(warning::steelInMotion(Lower) && warning::steelInMotion(Raise));
    assert(!warning::steelInMotion(Idle) && !warning::steelInMotion(Checking));
    assert(!warning::steelInMotion(Ready) && !warning::steelInMotion(Down));
    {
        using namespace deckWarning;
        static int starts, stops, releases;
        static bool reversing, available;
        static uint64_t received;
        static float gain;
        resolveVehicle = [](const void *owner) { return static_cast<const unsigned char *>(owner); };
        resolveVoice = [](const void *h) {
            auto voice = static_cast<const unsigned char *>(h);
            return *voice ? voice : nullptr;
        };
        originalUpdate = [](unsigned char *c) {
            if (reversing) c[0x68] = 1;
            else if (c[0x68]) { ++stops; c[0x68] = 0; }
        };
        initParams = [](unsigned char *p) -> void * {
            assert(!(uintptr_t(p) & 15));
            p[0x390] = 0xff;
            p[0x396] = 0x90;
            p[0x37a] = 42;
            return p;
        };
        releaseParams = [](unsigned char *p) { assert(*p == 42); ++releases; };
        play = [](unsigned char *c, uint64_t cue, unsigned char *h, unsigned char *params, bool track) {
            assert(track && c + 0x68 == h && !*h);
            assert(!params[0x390] && params[0x396] == 0x92);
            ++starts;
            memcpy(&gain, params + 0x14c, 4);
            received = cue;
            *h = available;
            return available;
        };
        struct Fixture {
            unsigned char component[0x70]{}, config[0x18]{}, profile[0x14]{};
            Fixture(const unsigned char *owner, uint64_t sound) {
                auto a = config, b = profile;
                memcpy(component + 0x40, &owner, 8);
                memcpy(component + 0x48, &a, 8);
                memcpy(config + 0x10, &b, 8);
                memcpy(profile + 12, &sound, 8);
            }
        } mb(rigHeader, 0x1234000029400d8aull), other(altHeader, 0x3996ae37);
        settings::warningVolume = 100;
        auto opening = begin(rigHeader);
        update(other.component);
        assert(!starts && !opening->matched);
        update(mb.component);
        assert(opening->matched && !opening->bound && starts == 1 && releases == 1);
        available = true;
        for (int i = 0; i < 60; ++i) update(mb.component);
        assert(opening->bound && received == 0x1234000029400d8aull && !gain && starts == 2);
        auto second = begin(altHeader);
        update(other.component);
        assert(second->bound && received == 0x3996ae37 && starts == 3);
        end(opening);
        update(mb.component);
        assert(stops == 1 && other.component[0x68]);
        auto closing = begin(rigHeader);
        update(mb.component);
        assert(closing->bound && received == 0x1234000029400d8aull && !gain && starts == 4);
        reversing = true;
        end(closing);
        update(mb.component);
        assert(stops == 1 && mb.component[0x68]);
        reversing = false;
        update(mb.component);
        settings::warningVolume = 50;
        auto steelAlert = begin(rigHeader);
        update(mb.component);
        assert(starts == 5 && fabsf(gain + 6.0206f) < .001f);
        settings::warningVolume = 0;
        update(mb.component);
        assert(stops == 3 && !mb.component[0x68]);
        reversing = true;
        update(mb.component);
        assert(mb.component[0x68] && starts == releases);
        end(steelAlert);
        end(second);
        settings::warningVolume = 100;
        assert(!warning::active && warning::requests.empty());
        // Parked truck on 1.0.2.1: a configured ReverseWarning with zero
        // owners does not receive an update until requested. Simulate the
        // game's deferred teardown and drive both directions from silence.
        static unsigned char controller[0x50], slot[32], policy[20], definition[20];
        static int acquired, dropped, passes;
        static bool allocated, absent;
        static unsigned char *unit;
        unit = mb.component;
        unit[0x68] = 0;
        reversing = false;
        auto owner = rigHeader + 0;
        auto rules = policy + 0, def = definition + 0;
        memcpy(controller + 0x48, &owner, 8);
        memcpy(slot + 8, &rules, 8);
        memcpy(slot + 16, &def, 8);
        definition[0] = 0x84;
        lookup = [](unsigned char *c, uint32_t key) -> const unsigned char * {
            assert(c == controller && key == 0xa91aa87d);
            return absent ? nullptr : slot;
        };
        requestSlot = [](unsigned char *c, uint32_t key, bool on) {
            assert(c == controller && key == 0xa91aa87d);
            if (on) { assert(!slot[0x1d]); ++slot[0x1d]; ++acquired; }
            else { assert(slot[0x1d] == 1); --slot[0x1d]; ++dropped; }
        };
        originalController = [](unsigned char *c) {
            assert(c == controller);
            ++passes;
            allocated = slot[0x1d] != 0;
            if (!allocated) unit[0x68] = 0;
        };
        for (int motion = 0; motion < 2; ++motion) {
            auto parked = begin(rigHeader);
            for (int f = 0; f < 90; ++f) {
                prepare(controller);
                assert(allocated && acquired == dropped && !slot[0x1d]);
                update(unit);
                assert(parked->bound && starts == 6 + motion);
            }
            end(parked);
            prepare(controller);
            assert(!allocated && !unit[0x68]);
        }
        auto waiting = begin(rigHeader);
        absent = true;
        prepare(controller);
        absent = false;
        settings::warningVolume = 0;
        prepare(controller);
        settings::warningVolume = 100;
        slot[0x1d] = 1;
        prepare(controller);
        assert(allocated && slot[0x1d] == 1 && acquired == 180 && dropped == acquired && passes == 185);
        end(waiting);
        puts("PASS parked ReverseWarning first update, sustained playback, paired release and stock ownership");
        puts("PASS vehicle ReverseWarning on extend/retract, delayed voice, two profiles, stock takeover, mute and cleanup");
    }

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
