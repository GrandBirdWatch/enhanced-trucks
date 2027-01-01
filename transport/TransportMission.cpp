// The MuleRamp script calls this module after updating the carrier state.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../common/Vehicle.h"
#include "../common/World.h"
#include "../src/CarrierAccess.h"
#include "../src/MuleSettings.h"
#include "../src/SteelSpawn.h"
#include "TransportMission.h"
#include "TransportSite.h"
#include "TransportOrder.h"
#include "TransportDialogue.h"
#include "BuckMe.h"
#include "TransportIcon.h"
#if __has_include(<vise/game_ui.hpp>)
#include <vise/game_ui.hpp>
#endif
#include <atomic>
#include <cwchar>
#include <iterator>

namespace transport::mission {
using namespace ENTITY;
using namespace game::world;
using transport::Footprint;
using transport::Observation;
using transport::Phase;
namespace native = vise::natives;
namespace carrier = mule::carrierAccess;

static constexpr const wchar_t *keys[] = {L"Dispatch", L"Pickup", L"Cargo", L"Drop", L"Bay"};

struct Route {
    Site dispatch, pickup, spawn, drop, bay;
    bool variableStops{};
};

// Named GTA VI 1.0.2.1 map anchors from VISE's world_poi_catalog.hpp.
// They identify districts of yards and shops, not precise parking bays.
static constexpr V oldDispatchPoint{-2681.10f, 4032.70f, 25.10f};
// Offset only the map pin to keep it clear of Wyatt Motors' own map icon.
static constexpr Site dispatchPoint{{-2665.10f, 4032.70f, 25.10f}, 0, 0, 0x9BA1AEFEu};
static constexpr uint64_t defaultCargo = 0x17E47FD641C94862ull; // Emperor Sultan
static constexpr float yardRadius = 25.f;
static Route route;
static Route debugRoute;
static bool debugRouteEnabled{};
static transport::Order order;
static transport::Dialogue dialogue;
static bank::Payment payment;
static Entity carrierTruck, cargoCar, retiringCar;
static uint64_t carrierKey{}, retiringModel{};

bool usesCarrier(Entity truck) {
    return mule::settings::vt() && order.active() && carrierTruck.valid() && carrierTruck == truck;
}
static Footprint carrierBody;
static float retirementMissing{};
// GET_MODEL_DIMENSIONS writes both packed vectors with aligned SIMD stores.
alignas(16) static V cargoMin, cargoMax;
static bool requestedModel{};
static float spawnTime{}, carrierCheck{}, spaceCheck{};
static bool needsMoreSpace{};

static uint32_t objective{}, fallbackSubtitle{}, notice{};
static const char *objectiveText{};
static float refreshAt{}, elapsed{};

static bool finite(V v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

static bool routePath(wchar_t (&path)[MAX_PATH]) {
    HMODULE self{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&routePath), &self))
        return false;
    DWORD n = GetModuleFileNameW(self, path, MAX_PATH);
    if (!n || n >= MAX_PATH)
        return false;
    auto *file = wcsrchr(path, L'\\');
    constexpr wchar_t filename[] = L"MuleRamp.transport.ini";
    if (!file || file - path + 1 + std::size(filename) > MAX_PATH)
        return false;
    memcpy(file + 1, filename, sizeof filename);
    return true;
}

static bool readSite(const wchar_t *path, const wchar_t *key, Site &site) {
    wchar_t value[160]{}, trailing{};
    unsigned long long hash{};
    float x{}, y{}, z{}, heading{};
    DWORD n = GetPrivateProfileStringW(L"Route", key, L"", value, std::size(value), path);
    if (!n || n >= std::size(value) - 1 ||
        swscanf(value, L"%f %f %f %f %llx %lc", &x, &y, &z, &heading, &hash, &trailing) != 5)
        return false;
    site = {{x, y, z}, heading, hash};
    return finite(site.pos) && fabsf(x) < 50000 && fabsf(y) < 50000 && fabsf(z) < 5000 &&
           std::isfinite(heading) && fabsf(heading) <= 6.284f;
}

static float distance(V a, V b) {
    return hypotf(a.x - b.x, a.y - b.y);
}

static const char *loadRoute(Route &out) {
    wchar_t path[MAX_PATH]{};
    if (!routePath(path))
        return uiText::get(uiText::Id::RouteFileError);
    Site *sites[] = {&out.dispatch, &out.pickup, &out.spawn, &out.drop, &out.bay};
    for (size_t i = 0; i < std::size(sites); ++i) {
        if (!readSite(path, keys[i], *sites[i]))
            return uiText::get(uiText::Id::RecordAll);
    }
    float pickupToCargo = distance(out.pickup.pos, out.spawn.pos);
    float dropToBay = distance(out.drop.pos, out.bay.pos);
    if (distance(out.pickup.pos, out.drop.pos) < 30.f)
        return uiText::get(uiText::Id::RouteSeparation);
    if (pickupToCargo < 9.f || pickupToCargo > 40.f || fabsf(out.pickup.pos.z - out.spawn.pos.z) > 3.f)
        return uiText::get(uiText::Id::RouteSpawnRange);
    if (dropToBay < 10.f || dropToBay > 45.f || fabsf(out.drop.pos.z - out.bay.pos.z) > 3.f)
        return uiText::get(uiText::Id::RouteBayRange);
    if (!out.spawn.model || carrier::isCarrierModel(out.spawn.model) || carrier::isTrackedModel(out.spawn.model))
        return uiText::get(uiText::Id::RouteSmallCar);
    return nullptr;
}

static bool inside(V pos, const Site &site, float halfWidth, float halfLength, float halfHeight) {
    float x = pos.x - site.pos.x, y = pos.y - site.pos.y;
    float c = cosf(site.heading), s = sinf(site.heading);
    return finite(pos) && fabsf(x * c + y * s) <= halfWidth &&
           fabsf(y * c - x * s) <= halfLength && fabsf(pos.z - site.pos.z) <= halfHeight;
}

#include "TransportMarker.inc"
#include "TransportIndex.inc"
#include "TransportIndexVM.inc"
static std::atomic<Input> input{Input::None};
static TransportMarker marker;

static bool parkedAt(Entity h, const Site &site) {
    float heading = GET_ENTITY_HEADING(h);
    return parked(h) && inside(point(h), site, 4.f, 7.f, 2.f) && cosf(heading - site.heading) >= .866f;
}

static bool inYard(V pos, const Site &site) {
    return finite(pos) && distance(pos, site.pos) <= yardRadius && fabsf(pos.z - site.pos.z) <= 5.f;
}

static bool openGround(V &pos, float radius, Entity ignore = {}, float above = 4.2f) {
    const float z = ground(pos);
    if (!std::isfinite(z))
        return false;
    pos.z = z + .16f;
    Hit surface = verticalHit(pos, {}, ignore, true, above);
    if (!std::isfinite(surface.z) || fabsf(surface.z - z) > .55f || alive(surface.entity))
        return false;
    V clearance = pos;
    clearance.z += .85f;
    return !MISC::IS_POSITION_OCCUPIED(clearance, radius, false, true, true, false, false, ignore, false);
}

static bool dispatcherGround(V &candidate) {
    // Probe from just above head height so an awning doesn't count as the floor.
    return openGround(candidate, .8f, {}, 2.f) && !PATHFIND::IS_POINT_ON_ROAD(candidate, {});
}

#include "TransportDispatcher.inc"
static Dispatcher dispatcher;

#include "TransportForecourt.inc"
static CargoRequest request;

static bool occupiedBay(V pos, uint64_t key) {
    return MISC::IS_POSITION_OCCUPIED(pos, 3.25f, false, true, true, false, false, {}, false) ||
           alive(game::invoke<Entity>(native::VEHICLE::GET_CLOSEST_VEHICLE, pos, 4.f, key, 71));
}

static bool clearCarSpace(V &p, float radius) {
    if (!openGround(p, radius, {}, 2.3f) || PATHFIND::IS_POINT_ON_ROAD(p, {}))
        return false;
    return radius < 1.f || !occupiedBay({p.x, p.y, p.z + .35f}, defaultCargo);
}

static bool fitsCargo(uint64_t key, V &lo, V &hi) {
    bounds(key, lo, hi);
    const float width = hi.x - lo.x, length = hi.y - lo.y;
    return finite(lo) && finite(hi) && lo.z < hi.z &&
           width > 1.f && width <= 2.35f && length > 2.f && length <= 5.6f;
}

static void tell(const char *text) {
    char line[260];
    snprintf(line, sizeof line, "Transport #%llu: %s", static_cast<unsigned long long>(order.id), text);
    logLine(line);
    notice = game::invoke<uint32_t>(0x5649534553554231ull, text, 5500); // VISE::_SHOW_SUBTITLE
}

static int64_t bankBalance(bool refresh) {
    game::Call call;
    call.push(uint32_t(refresh));
    if (!call.submit(0x5649534542414E4Bull) || !call.ctx.return_count) // VISE::_GET_BANK_BALANCE
        return -1;
    return static_cast<int64_t>(call.ctx.returns[0]);
}

static void paymentTick(float dt) {
    using bank::State;
    if (!payment.tick(dt, bankBalance, [](int amount) {
        return bank::deposit(game::image.base_address, game::image.image_size, game::image.coff_timestamp, amount);
    }))
        return;
    const auto &p = payment;
    char result[256]{}, receipt[384]{};
    switch (p.state) {
    case State::Submitted:
        snprintf(result, sizeof result, uiText::get(uiText::Id::Submitted), p.submitted);
        break;
    case State::Confirmed:
        if (p.submitted < p.due)
            snprintf(result, sizeof result, uiText::get(uiText::Id::Partial), p.submitted, p.due - p.submitted);
        else
            snprintf(result, sizeof result, uiText::get(uiText::Id::Paid), p.submitted, p.before, p.after);
        break;
    case State::Full: snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::Full)); break;
    case State::Refused: snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::Refused)); break;
    case State::Unavailable: snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::Unavailable)); break;
    default: snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::VerifyBank)); break;
    }
    bank::status(result);
    char log[240];
    snprintf(log, sizeof log, "Transport BuckMe: %s order=%llu due=%d submitted=%lld before=%lld after=%lld %s",
             p.test ? "test" : "delivery", p.test ? 0ull : order.id, p.due, p.submitted, p.before, p.after, result);
    logLine(log);
    if (p.test)
        snprintf(receipt, sizeof receipt, uiText::get(uiText::Id::TestReceipt), result);
    else
        snprintf(receipt, sizeof receipt, uiText::get(uiText::Id::DeliveryReceipt),
                 transport::fare, order.deduction, result);
    tell(receipt);
}

static void capture(Input cmd, Entity driver) {
    if (request.pending() && !order.active())
        return tell(uiText::get(uiText::Id::RoutePending));
    if (order.active())
        return tell(uiText::get(uiText::Id::RouteBusy));
    if (!alive(driver) || !parked(driver))
        return tell(uiText::get(uiText::Id::RoutePark));
    const auto key = model(driver);
    if (cmd == Input::Dispatch || cmd == Input::Pickup || cmd == Input::Drop) {
        if (!carrier::hasTransportBed(driver))
            return tell(uiText::get(uiText::Id::RouteCarrier));
    } else {
        alignas(16) V lo{}, hi{};
        if (carrier::isCarrierModel(key) || carrier::isTrackedModel(key) || !fitsCargo(key, lo, hi))
            return tell(uiText::get(uiText::Id::RouteSmallCar));
    }
    V pos = point(driver);
    float heading = GET_ENTITY_HEADING(driver);
    wchar_t path[MAX_PATH]{}, value[160]{};
    unsigned i = static_cast<unsigned>(cmd) - static_cast<unsigned>(Input::Dispatch);
    if (!finite(pos) || !std::isfinite(heading) || !routePath(path))
        return tell(uiText::get(uiText::Id::RouteFailed));
    swprintf(value, std::size(value), L"%.3f %.3f %.3f %.6f %016llx",
             pos.x, pos.y, pos.z, heading, static_cast<unsigned long long>(key));
    if (!WritePrivateProfileStringW(L"Route", keys[i], value, path))
        return tell(uiText::get(uiText::Id::RouteFileError));
    char line[180];
    snprintf(line, sizeof line, uiText::get(uiText::Id::RouteSaved), int(i + 1), pos.x, pos.y, pos.z);
    tell(line);
}

static void accept() {
    if (request.previousOrder() || retiringCar.valid())
        return tell(uiText::get(uiText::Id::PreviousJob));
    if (!order.active()) {
        if (debugRouteEnabled) {
            route = debugRoute;
        } else {
            // Preserve the exact parked car (or its in-flight request) across the greeting.
            request.accept();
            route.drop = deliveryShop(order.id);
            if (same(cargoCar, defaultCargo))
                game::invoke<void>(native::VEHICLE::SET_VEHICLE_DOORS_LOCKED, cargoCar, 1);
        }
        order.begin();
        dialogue.start(route.variableStops ? nullptr : uiText::get(uiText::Id::PickupPoint),
                       route.drop.displayName() ? route.drop.displayName() : uiText::get(uiText::Id::DropPoint));
        carrierTruck = {};
        carrierCheck = 0;
        logLine("Transport: accepted through the dispatcher's native greeting response.");
    }
}

static bool assignCarrier(Entity driver) {
    if (!carrier::canAcceptCargo(driver))
        return false;
    const auto key = model(driver);
    alignas(16) V lo{}, hi{};
    bounds(key, lo, hi);
    if (!finite(lo) || !finite(hi) || lo.x >= hi.x || lo.y >= hi.y)
        return false;
    carrierTruck = driver;
    carrierKey = key;
    carrierBody = {lo.x, hi.x, lo.y, hi.y};
    logLine("Transport: carrier assigned.");
    return true;
}

static void releaseModel() {
    if (requestedModel)
        game::invoke<void>(native::STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED, route.spawn.model);
    requestedModel = false;
}

static void retire(Entity h, uint64_t key) {
    retiringCar = h;
    retiringModel = key;
    retirementMissing = 0;
}

static void releaseCargo(Ped player, float dt, bool shuttingDown = false) {
    if (!retiringCar.valid())
        return;
    if (!same(retiringCar, retiringModel)) {
        // The handle can temporarily disappear during world streaming.
        // No write is safe when it cannot be resolved.
        if (alive(retiringCar) || (retirementMissing += dt) >= 8.f)
            retiringCar = {};
        return;
    }
    retirementMissing = 0;
    if ((!shuttingDown && distance(point(player), point(retiringCar)) < 8.f) || IS_ENTITY_ATTACHED(retiringCar) ||
        carrier::isNativeLoad(carrierTruck, retiringCar) || alive(VEHICLE::GET_DRIVER_OF_VEHICLE(retiringCar)) ||
        VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(retiringCar) > 0)
        return;
    alignas(16) Entity h = retiringCar;
    game::Call call;
    call.push(&h);
    if (call.submit(native::ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED))
        retiringCar = {};
}

static void spawnIssue(const char *reason) {
    if (order.active())
        return order.fail(reason);
    logLine(reason);
    releaseModel();
    spawnTime = 0;
    spaceCheck = 5.f;
}

static void spawnCargo(bool nearby, float dt, bool preview = false) {
    const auto key = route.spawn.model;
    const bool needed = (preview || order.phase == Phase::Pickup) && !cargoCar.valid() && nearby;
    if (request.pending()) {
        const V pos = route.spawn.pos;
        if (nearby || distance(point(PLAYER::PLAYER_PED_ID()), pos) <= 75.f) {
            Entity appears = game::invoke<Entity>(native::VEHICLE::GET_CLOSEST_VEHICLE, pos, 4.f, key, 71);
            if (same(appears, key) && !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(appears)) &&
                VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(appears) == 0) {
                V where = point(appears);
                if (finite(where) && distance(where, pos) <= 4.f && fabsf(where.z - pos.z) <= 2.f) {
                    const auto result = request.finish(order.active(), preview && nearby);
                    spawnTime = 0;
                    releaseModel();
                    if (result == CargoRequest::Result::Release)
                        return retire(appears, key);
                    const bool display = result == CargoRequest::Result::Display;
                    cargoCar = appears;
                    game::invoke<void>(native::ENTITY::SET_ENTITY_AS_MISSION_ENTITY, cargoCar, true, true);
                    game::invoke<void>(native::VEHICLE::SET_VEHICLE_DOORS_LOCKED, cargoCar, display ? 2 : 1);
                    char line[140];
                    snprintf(line, sizeof line, "Transport: cargo instance confirmed at %.2f %.2f %.2f preview=%d.",
                             where.x, where.y, where.z, int(display));
                    logLine(line);
                    return;
                }
            }
        }
        if (order.active() && (spawnTime += dt) > 8.f)
            order.fail(uiText::get(uiText::Id::CargoReturn));
        return;
    }
    if (!needed) {
        releaseModel();
        spawnTime = spaceCheck = 0;
        needsMoreSpace = false;
        return;
    }
    if (!requestedModel && (spaceCheck -= dt) > 0)
        return;
    if (!requestedModel) {
        game::invoke<void>(native::STREAMING::REQUEST_MODEL, key);
        requestedModel = true;
    }
    spawnTime += dt;
    if (!game::invoke<BOOL>(native::STREAMING::HAS_MODEL_LOADED, key)) {
        if (spawnTime > 12.f)
            spawnIssue(uiText::get(uiText::Id::CargoLoadError));
        return;
    }
    if (!fitsCargo(key, cargoMin, cargoMax))
        return spawnIssue(uiText::get(uiText::Id::CargoSize));
    if ((spaceCheck -= dt) > 0)
        return;
    spaceCheck = .65f;
    if (route.variableStops && !findCargoSpace(route.spawn, cargoMin, cargoMax, clearCarSpace)) {
        needsMoreSpace = true;
        return;
    }
    const V pos = route.spawn.pos;
    if (!route.variableStops && occupiedBay(pos, key)) {
        needsMoreSpace = true;
        return;
    }
    needsMoreSpace = false;
    const int status = game::queueVehicle(key, pos, route.spawn.heading, -1);
    if (status == 1) {
        request.submit(preview);
        spawnTime = 0;
    } else if (status < 0) {
        spawnIssue(uiText::get(uiText::Id::CargoSpawnError));
    }
}

static void releasePreview() {
    if (same(cargoCar, defaultCargo)) {
        game::invoke<void>(native::VEHICLE::SET_VEHICLE_DOORS_LOCKED, cargoCar, 1);
        // Only the unused, empty display car still parked in its own bay.
        if (distance(point(cargoCar), route.spawn.pos) < 2.f && !IS_ENTITY_ATTACHED(cargoCar) &&
            !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(cargoCar)) &&
            VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(cargoCar) == 0) {
            alignas(16) Entity owned = cargoCar;
            game::invoke<void>(native::VEHICLE::DELETE_VEHICLE, &owned);
        }
        if (same(cargoCar, defaultCargo))
            retire(cargoCar, defaultCargo);
    }
    cargoCar = {};
    releaseModel();
    needsMoreSpace = false;
    spawnTime = spaceCheck = 0;
}

static void prepareForecourt(Ped player, float dt) {
    if (retiringCar.valid())
        return;
    if (!request.pending() && !requestedModel && !cargoCar.valid())
        route = {dispatchPoint, dispatcherEntrance, {{}, 0, defaultCargo}, {}, {}, true};
    const V here = point(player);
    const bool nearby = nearEntrance(here, dispatcherEntrance.pos, cargoCar.valid());
    if (cargoCar.valid()) {
        if (!same(cargoCar, defaultCargo) || IS_ENTITY_DEAD(cargoCar) || !nearby ||
            distance(point(cargoCar), route.spawn.pos) > 5.f)
            releasePreview();
        return;
    }
    spawnCargo(nearby, dt, true);
}

static bool healthValue(uint64_t hash, Entity h, float &value) {
    game::Call call;
    call.push(h);
    if (!call.submit(hash) || !call.ctx.return_count)
        return false;
    memcpy(&value, call.ctx.returns, sizeof value);
    return std::isfinite(value) && value >= 0.f && value <= 1.f;
}

static Footprint carrierFootprint() {
    const auto area = carrier::loadedFootprint(carrierTruck, carrierKey,
        {carrierBody.left, carrierBody.right, carrierBody.rear, carrierBody.front});
    return {area.left, area.right, area.rear, area.front};
}

static void deliveryPosition(Observation &view) {
    auto inDeliveryArea = [](V pos) {
        return route.variableStops ? inYard(pos, route.drop) : inside(pos, route.bay, 2.4f, 3.8f, 2.4f);
    };
    if (IS_ENTITY_ATTACHED(cargoCar) || !parked(cargoCar) ||
        !inDeliveryArea(point(cargoCar)))
        return;
    view.inDeliveryBay = true;
    Footprint car;
    for (float x : {cargoMin.x, cargoMax.x}) {
        for (float y : {cargoMin.y, cargoMax.y}) {
            V corner = point(cargoCar, y, x);
            if (!inDeliveryArea(corner)) {
                view.inDeliveryBay = false;
                return;
            }
            V local = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(carrierTruck, corner);
            if (!finite(local))
                return;
            car.include(local.x, local.y);
        }
    }
    view.offDeck = car.clears(carrierFootprint(), .25f);
}

static void setBlip(Input target, V pos = {}, Hash label = 0) {
    marker.update(target, pos, label, GetTickCount64());
    activityIndex::offerId.store(marker.target == Input::Dispatch && !order.active() ? marker.id : 0);
}

static const char *guidance(const Observation &view, const Site &contact, Ped player) {
    switch (order.phase) {
    case Phase::Pickup:
        if (!carrierTruck.valid()) {
            setBlip(Input::None);
            return uiText::get(uiText::Id::ParkCarrier);
        }
        setBlip(Input::Pickup, route.pickup.pos, route.pickup.label);
        if (!view.atPickup)
            return uiText::get(uiText::Id::DrivePickup);
        return needsMoreSpace ? uiText::get(uiText::Id::ClearBay) : uiText::get(uiText::Id::WaitCargo);
    case Phase::Loading:
        if (!view.cargoPresent)
            return uiText::get(uiText::Id::WaitCargo);
        if (!view.linked) {
            setBlip(Input::Cargo, point(cargoCar));
            return uiText::get(uiText::Id::LoadCargo);
        }
        setBlip(Input::Pickup, route.pickup.pos, route.pickup.label);
        return uiText::get(uiText::Id::StowPickup);
    case Phase::Hauling:
        setBlip(Input::Drop, route.drop.pos, route.drop.label);
        return uiText::get(uiText::Id::Haul);
    case Phase::Unloading:
        if (!order.released) {
            setBlip(Input::Drop, route.drop.pos, route.drop.label);
            return uiText::get(uiText::Id::Release);
        }
        if (route.variableStops) {
            setBlip(Input::Drop, route.drop.pos, route.drop.label);
            return uiText::get(uiText::Id::ParkDrop);
        }
        setBlip(Input::Bay, route.bay.pos);
        return uiText::get(uiText::Id::ParkBay);
    case Phase::Reload:
        if (!view.cargoPresent)
            return uiText::get(uiText::Id::WaitCargo);
        setBlip(Input::Cargo, point(cargoCar));
        return uiText::get(uiText::Id::ReloadCargo);
    default:
        setBlip(Input::Dispatch, contact.pos, contact.label);
        if (!dispatcher.canTalk(player))
            return nullptr;
        return dispatcher.calmRemaining > 0.f ? uiText::get(uiText::Id::Calm)
                                             : uiText::get(uiText::Id::Greeting);
    }
}

static void showObjective(const char *text, float dt) {
    refreshAt -= dt;
    if (text == objectiveText && (!text || refreshAt > 0))
        return;
    if (objective)
        game::invoke<BOOL>(0x564953454F424A30ull, objective); // VISE::_CLEAR_OBJECTIVE
    if (fallbackSubtitle) {
        game::invoke<BOOL>(0x5649534553554230ull, fallbackSubtitle);
        fallbackSubtitle = 0;
    }
    objective = text ? game::invoke<uint32_t>(0x564953454F424A31ull, text, 14000) : 0;
    if (text && !objective)
        fallbackSubtitle = game::invoke<uint32_t>(0x5649534553554231ull, text, 6500);
    objectiveText = text;
    refreshAt = objective ? 12.f : 6.f;
}

static void toggleDebugRoute() {
    if (order.active() || request.pending())
        return tell(uiText::get(uiText::Id::RouteBusy));
    if (!debugRouteEnabled) {
        if (auto *reason = loadRoute(debugRoute))
            return tell(reason);
        releasePreview();
    }
    debugRouteEnabled = !debugRouteEnabled;
    setBlip(Input::None);
    tell(debugRouteEnabled ? uiText::get(uiText::Id::RouteDebug)
                           : uiText::get(uiText::Id::RouteNormal));
}

void install() {
    if (mule::settings::showVT)
        activityIndex::install();
}

static void checkPreviousMarker() {
    static bool checked{};
    if (checked)
        return;
    checked = true;
    marker.id = previousDispatch(dispatchPoint.pos);
    if (!marker.id)
        marker.id = previousDispatch(oldDispatchPoint);
    if (marker.id) {
        logLine("Transport: replacing the previous dispatch marker after reload.");
        if (!mule::settings::vt())
            marker.target = Input::Dispatch;
    }
}

// Stop issuing gameplay work immediately. Keep only cleanup for asynchronous
// results that were already requested, without taking over occupied vehicles.
static bool suspendMission(Ped player, float dt) {
    activityIndex::offerId = 0;
    marker.update(Input::None, {}, 0, GetTickCount64());
    showObjective(nullptr, dt);
    if (notice) {
        game::invoke<BOOL>(0x5649534553554230ull, notice);
        notice = 0;
    }
    if (dialogue.handle)
        game::invoke<BOOL>(0x5649534553554230ull, dialogue.handle);
    dialogue = {};
    if (order.active()) {
        order.cancel();
        if (cargoCar.valid())
            retire(cargoCar, route.spawn.model);
        cargoCar = {};
        logLine("Transport: VT disabled, active order cancelled.");
    } else if (cargoCar.valid()) {
        releasePreview();
    }
    if (request.pending()) {
        request.accept(); // A late preview must also be retired, never offered on re-enable.
        spawnCargo(false, dt);
        if (request.pending() && (spawnTime += dt) > 8.f) {
            request = {};
            releaseModel();
            logLine("Transport: stopped waiting for unconfirmed car after VT shutdown.");
        }
    } else {
        releaseModel();
    }
    releaseCargo(player, dt, true);
    carrierTruck = {};
    carrierKey = 0;
    debugRouteEnabled = needsMoreSpace = false;
    spaceCheck = carrierCheck = 0.f;
    if (!request.pending())
        spawnTime = 0.f;
    // The game still owns any occupied or attached load. Resume tracking its
    // release only if the player enables VT again.
    return dispatcher.dismiss() && !marker.id && !request.pending();
}

void tick(float dt) {
#ifdef VISE_GAMEUI_API_VERSION
    if (marker.offer.prepared)
        marker.offer.refreshTitle();
#endif
    static bool suspended{};
    Input cmd = input.exchange(Input::None);
    const bool enabled = mule::settings::vt();
    if (!enabled) {
        bank::testRequested = false;
        if (suspended)
            return;
    } else {
        suspended = false;
    }
    elapsed += dt;
    if (elapsed < .10f && cmd == Input::None)
        return;
    dt = elapsed;
    elapsed = 0;

    Ped player = PLAYER::PLAYER_PED_ID();
    if (!alive(player) || DLC::GET_IS_LOADING_SCREEN_ACTIVE() ||
        STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) {
        if (bank::testRequested.exchange(false))
            bank::status(uiText::get(uiText::Id::WaitCharacter));
        if (payment.busy()) {
            payment.state = bank::State::Unverified;
            bank::status(uiText::get(uiText::Id::VerifyBank));
            logLine("Transport BuckMe: verification interrupted by player change or load.");
        }
        dispatcher.resetDialogue();
        return;
    }
    if (!enabled) {
        checkPreviousMarker();
        // Never submit a payment while off or resubmit one already sent.
        if (payment.busy()) {
            bank::status(payment.state == bank::State::Submitted ? uiText::get(uiText::Id::VerifyBank) : uiText::get(uiText::Id::StopPayment));
            payment = {};
        }
        suspended = suspendMission(player, dt);
        return;
    }
    // Run from the game script even with F4 open. The menu only signals a request.
    static uint64_t nextTest{};
    if (bank::testRequested.exchange(false) && !payment.busy() && GetTickCount64() >= nextTest) {
        if (order.active()) {
            bank::status(uiText::get(uiText::Id::EndJobTest));
        } else {
            payment.start(bank::testAmount, true);
            bank::status(uiText::get(uiText::Id::LoadingBank));
            nextTest = GetTickCount64() + 1500;
        }
    }
    paymentTick(dt);
    if (!gameInView()) {
        dispatcher.resetDialogue();
        return;
    }
    releaseCargo(player, dt);
    const Entity driver = driven();
    Phase before = order.phase;
    if (cmd >= Input::Dispatch && cmd <= Input::Bay)
        capture(cmd, driver);
    if (cmd == Input::Cancel)
        order.cancel();
    if (cmd == Input::DebugRoute)
        toggleDebugRoute();

    const Site &contact = debugRouteEnabled ? debugRoute.dispatch : dispatchPoint;
    checkPreviousMarker();
    dispatcher.refresh(debugRouteEnabled ? contact : dispatcherEntrance, player, dt);
    const bool preparing = !debugRouteEnabled && !order.active() && order.phase == before &&
                           !request.previousOrder();
    if (preparing)
        prepareForecourt(player, dt);
    const bool accepted = dispatcher.listen(player, !order.active() && !payment.busy() &&
                                           cmd != Input::Cancel && dispatcher.canTalk(player));
    if (accepted) {
        accept();
        if (order.active()) {
            Entity parkedTruck = driver.valid() ? driver : PLAYER::GET_PLAYERS_LAST_VEHICLE();
            if (alive(parkedTruck) && distance(point(parkedTruck), point(player)) < 20.f)
                assignCarrier(parkedTruck);
        }
    }
    if (order.active() && !carrierTruck.valid() && (carrierCheck -= dt) <= 0) {
        carrierCheck = .55f;
        assignCarrier(driver);
    }

    Observation view{};
    if (order.active() && carrierTruck.valid()) {
        view.truckPresent = same(carrierTruck, carrierKey);
        if (view.truckPresent) {
            if (route.variableStops) {
                const V pos = point(carrierTruck);
                if (parked(carrierTruck)) {
                    view.atPickup = inYard(pos, route.pickup) && distance(pos, point(player)) < 75.f;
                    view.atDrop = inYard(pos, route.drop);
                }
            } else {
                view.atPickup = parkedAt(carrierTruck, route.pickup);
                view.atDrop = parkedAt(carrierTruck, route.drop);
            }
            const auto deck = carrier::deckState(carrierTruck);
            view.stowed = deck.stowed;
            view.lowered = deck.lowered;
        }
        if (!preparing)
            spawnCargo(view.atPickup, dt);
        view.cargoPresent = same(cargoCar, route.spawn.model);
        if (view.cargoPresent) {
            view.cargoDestroyed = IS_ENTITY_DEAD(cargoCar);
            view.health.valid = healthValue(native::VEHICLE::GET_VEHICLE_BODY_HEALTH, cargoCar, view.health.body) &&
                                healthValue(native::VEHICLE::GET_VEHICLE_ENGINE_HEALTH, cargoCar, view.health.engine);
            view.cargoDestroyed |= view.health.valid && view.health.engine == 0.f;
            if (view.truckPresent) {
                view.linked = carrier::isNativeLoad(carrierTruck, cargoCar);
                view.playerDrivingCargo = driver == cargoCar;
                if (order.phase == Phase::Unloading && view.playerDrivingCargo && !view.linked)
                    deliveryPosition(view);
            }
        }
        order.update(view, dt);
    } else if (!preparing && order.active() && route.variableStops) {
        spawnCargo(inYard(point(player), route.pickup), dt);
    } else if (!preparing && request.pending()) {
        spawnCargo(false, dt);
    }

    if (order.phase != before) {
        static const char *phaseNames[] = {"idle", "pickup", "loading", "hauling", "unloading",
                                           "reload", "delivered", "failed", "cancelled"};
        char line[120];
        snprintf(line, sizeof line, "Transport #%llu: %s -> %s", static_cast<unsigned long long>(order.id),
                 phaseNames[static_cast<unsigned>(before)], phaseNames[static_cast<unsigned>(order.phase)]);
        logLine(line);
    }
    if (order.phase != before && !order.active()) {
        if (dialogue.handle)
            game::invoke<BOOL>(0x5649534553554230ull, dialogue.handle);
        dialogue = {};
        if (cargoCar.valid())
            retire(cargoCar, route.spawn.model);
        cargoCar = {};
        if (!request.pending())
            releaseModel();
        if (order.phase == Phase::Delivered) {
            if (order.due == 0)
                tell(uiText::get(uiText::Id::ZeroDelivery));
            else if (payment.start(order.due, false)) {
                bank::status(uiText::get(uiText::Id::Settling));
                paymentTick(0.f);
                if (payment.state == bank::State::Waiting)
                    tell(uiText::get(uiText::Id::WaitingPayment));
            }
        } else {
            tell(order.failure ? order.failure : uiText::get(uiText::Id::Cancelled));
        }
    }
    const auto *hint = guidance(view, contact, player);
    const bool speaking = dialogue.next < 3 &&
        (dispatcher.greeting || game::invoke<BOOL>(native::AUDIO::IS_ANY_SPEECH_PLAYING, player) ||
         (dispatcher.ped.valid() && game::invoke<BOOL>(native::AUDIO::IS_ANY_SPEECH_PLAYING, dispatcher.ped)));
    const bool inDialogue = dialogue.tick(dt, speaking, [](const char *line, int duration) {
        logLine(line);
        return game::invoke<uint32_t>(0x5649534553554231ull, line, duration);
    });
    showObjective(inDialogue ? nullptr : hint, dt);
}

bool key(uint32_t key, bool ctrl, bool shift) {
    if (!mule::settings::vt() || !ctrl || !shift)
        return false;
    if (key >= '1' && key <= '5')
        input = static_cast<Input>(static_cast<unsigned>(Input::Dispatch) + key - '1');
    else if (key == 'T')
        input = Input::DebugRoute;
    else if (key == 'X')
        input = Input::Cancel;
    else
        return false;
    return true;
}
} // namespace transport::mission
