// The MuleRamp script calls this module after updating the carrier state.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../common/Vehicle.h"
#include "../common/World.h"
#include "../src/CarrierAccess.h"
#include "../src/DeckReload.h"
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
    bool variableStops{}, byPhone{};
    bool dropChecked{}, dropFinal{};
    unsigned dropProbe{};
};

// Named GTA VI 1.0.2.1 map anchors from VISE's world_poi_catalog.hpp.
// They identify districts of yards and shops, not precise parking bays.
static constexpr V oldDispatchPoint{-2681.10f, 4032.70f, 25.10f};
// Legacy coordinates for targeted cleanup only.
static constexpr Site dispatchPoint{{-2665.10f, 4032.70f, 25.10f}, 0, 0, 0x9BA1AEFEu};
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


static uint32_t objective{}, fallbackSubtitle{}, notice{};
static char objectiveText[256]{};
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
static std::atomic<bool> phoneRequested{};
static void requestPhoneOrder() { phoneRequested = true; }
// Contact callbacks are polled on this same game script thread.
static bool cancelledByPhone{};
static void requestPhoneCancel(uint64_t serial) {
    if (order.active() && order.id == serial) cancelledByPhone = true;
}
#include "TransportVoice.inc"
#include "TransportPhone.inc"
static void saveCleanup(uint64_t now);
void shutdownPhone() {
    saveCleanup(GetTickCount64());
    voice::pending = {};
    phone::shutdown();
    phoneRequested = false;
}
static std::atomic<bool> resetRequested{};
void requestReset() { resetRequested = true; }
static bool resetting{};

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

static bool dispatcherGround(V &candidate);
#include "TransportDispatcher.inc"

// The surveyed pedestrian floor at Vice belongs to the workshop's interior volume.
static bool dispatcherInteriorAllowed(V anchor, int interior) {
    return !interior || (interior == 402433 && fixedViceSpot(Site{anchor})) ||
           (interior == 634369 && atCoastalMeeting(anchor));
}

static bool dispatcherGround(V &candidate) {
    const V anchor = candidate;
    // Probe from just above head height so an awning doesn't count as the floor.
    return openGround(candidate, .8f, {}, 2.f) && !PATHFIND::IS_POINT_ON_ROAD(candidate, {}) &&
           dispatcherInteriorAllowed(anchor, game::invoke<int>(native::INTERIOR::GET_INTERIOR_AT_COORDS,
                              V{candidate.x, candidate.y, candidate.z + 1.f}));
}

static Dispatcher dispatcher;

#include "TransportForecourt.inc"
static CargoRequest request;
static unsigned cursors[depotCount]{}, hub{}, bayCursor{};
static Site entrance = dispatcherEntrance;
static TransportMarker pins[depotCount];
static bool replacing[depotCount]{};
// A late vehicle belongs to the original shop. Never adopt it at a different
// depot, or queue a second vehicle there on return.
struct WaitingCar { CargoRequest request; Route route; };
static WaitingCar waiting[depotCount];
static DispatchLook sharedLook;
static_assert(std::size(depotTitles) == depotCount);

static Site legacyPinAt(unsigned i) {
    if (!i) return dispatchPoint;
    Site pin = originAt(i);
    pin.pos.x += 9.f;
    return pin;
}

// Outdoor meeting points. Shop POIs can be a floor above the car park.
static constexpr Site meetingPoints[] = {
    dispatcherEntrance,
    {{-3951.2f, 5000.6f, 18.4f}, -.8f},
    viceMeeting,
    {{-6662.0f, -103.1f, 6.67f}, -.27f},
    coastalMeeting
};
static_assert(std::size(meetingPoints) == depotCount);
static Site pinAt(unsigned i) {
    Site pin = meetingPoints[i];
    pin.label = originAt(i).label;
    if (i == hub && dispatcher.ped.valid() && !debugRouteEnabled)
        pin.pos = dispatcher.station;
    return pin;
}

static bool showOffers(bool visible) {
    static bool named[depotCount]{};
    static char titles[depotCount][256]{};
    const auto now = GetTickCount64();
    if (visible) sharedLook.prepare();
#ifdef VISE_GAMEUI_API_VERSION
    static uiText::Locale titleLanguages[depotCount]{};
    static uiText::Locale sectionLanguage = uiText::Locale::Count;
    if (visible && sharedLook.title && sharedLook.api.text_clear &&
        sectionLanguage != uiText::current() &&
        sharedLook.api.text_set(sharedLook.api.ctx, activityIndex::sectionTitle,
                                uiText::get(uiText::Id::Job)) == VISE_OK)
        sectionLanguage = uiText::current();
#endif
    bool clear = true;
    for (unsigned i = 0; i < depotCount; ++i) {
        const Site pin = pinAt(i);
        if (replacing[i]) {
            pins[i].update(Input::None, {}, 0, now, &sharedLook);
            if (pins[i].id) {
                clear = false;
                continue;
            }
            replacing[i] = false;
        }
#ifdef VISE_GAMEUI_API_VERSION
        auto &api = sharedLook.api;
        if (visible && (!named[i] || titleLanguages[i] != uiText::current()) &&
            sharedLook.title && api.text_set && api.text_clear) {
            const unsigned step = cursors[i];
            snprintf(titles[i], sizeof titles[i], uiText::get(uiText::Id::OfferLine), originAt(i).displayName(),
                     destination(i, step).displayName(), shipment(i, step).displayName(), quote(i, step));
            if (api.text_set(api.ctx, depotTitles[i], titles[i]) == VISE_OK) {
                named[i] = true;
                titleLanguages[i] = uiText::current();
            }
        }
#endif
        const int before = pins[i].id;
        pins[i].update(visible ? Input::Dispatch : Input::None, pin.pos,
                       named[i] ? depotTitles[i] : dispatchTitle, now, &sharedLook);
        if (visible && pins[i].id && pins[i].id != before)
            logLine(named[i] ? titles[i] : "Transport: using generic offer title.");
        clear &= !pins[i].id;
    }
    if (!visible && clear && sharedLook.prepared) {
#ifdef VISE_GAMEUI_API_VERSION
        if (sectionLanguage != uiText::Locale::Count) {
            sharedLook.api.text_clear(sharedLook.api.ctx, activityIndex::sectionTitle);
            sectionLanguage = uiText::Locale::Count;
        }
        for (unsigned i = 0; i < depotCount; ++i) {
            if (named[i]) sharedLook.api.text_clear(sharedLook.api.ctx, depotTitles[i]);
            named[i] = false;
        }
#endif
        sharedLook.release();
    }
    return clear;
}

static unsigned readShop(const wchar_t *file, unsigned i = 0) {
    const unsigned index = GetPrivateProfileIntW(L"VehicleTransport", depots[i].setting, 0, file);
    return index < stopCount ? index : 0;
}

static bool advanceShop(const wchar_t *file) {
    auto &nextShop = cursors[hub];
    nextShop = (nextShop + 1) % stopCount;
    wchar_t value[12]{};
    swprintf(value, std::size(value), L"%u", nextShop);
    return file && WritePrivateProfileStringW(L"VehicleTransport", depots[hub].setting, value, file) &&
           readShop(file, hub) == nextShop;
}

static bool clearBodyLine(V a, V b) {
    const int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, 511, {}, 7);
    alignas(16) int hit[4]{-1};
    alignas(16) V pos{}, normal{};
    alignas(16) Entity entity{};
    return ray && SHAPETEST::GET_SHAPE_TEST_RESULT(ray, (Any)hit, (Any)&pos, (Any)&normal,
                                                   (Any)&entity, false) == 2 && hit[0] == 0;
}

#include "TransportDelivery.inc"

static bool occupiedBay(V pos, uint64_t key) {
    return MISC::IS_POSITION_OCCUPIED(pos, 3.25f, false, true, true, false, false, {}, false) ||
           alive(game::invoke<Entity>(native::VEHICLE::GET_CLOSEST_VEHICLE, pos, 4.f, key, 71));
}

static bool clearCarSpace(V &p, float radius) {
    if (!openGround(p, radius, {}, 2.3f) || PATHFIND::IS_POINT_ON_ROAD(p, {}))
        return false;
    // Keep the whole confirmation radius free of same-model cars, while
    // allowing unrelated vehicles safely parked inside the next stall.
    if (radius < 1.f)
        return true;
    game::Call call;
    call.push(V{p.x, p.y, p.z + .35f});
    call.push(4.f);
    call.push(route.spawn.model);
    call.push(71);
    return call.submit(native::VEHICLE::GET_CLOSEST_VEHICLE) && call.ctx.return_count >= 2 &&
           !call.ctx.returns[0] && !call.ctx.returns[1];
}

static Site approachLot() {
    if (hub == mudClub) return route.pickup;
    const auto &first = parking[hub][0];
    return {first.pos, first.heading};
}

// One object pool query per otherwise clear candidate. Physics rays alone
// miss visible props with no solid collision or with a hollow interior.
static bool carVolumeFree(V center, V lo, V hi) {
    if (serviceAreaBlocked(center)) return false;
    const float halfWidth = (hi.x - lo.x) * .5f + .45f;
    const float halfLength = (hi.y - lo.y) * .5f + .55f;
    const float radius = sqrtf(halfWidth*halfWidth + halfLength*halfLength + 1.f);
    game::Call scan;
    scan.push(2); // VISE object pool
    scan.push(center.x);
    scan.push(center.y);
    scan.push(center.z + .65f);
    scan.push(radius);
    scan.push(Entity{});
    // Older VISE versions have only the collision and mapped-area checks.
    if (!scan.submit(0x56495345504C464Eull) || scan.ctx.return_count < 2) return true;
    return !scan.ctx.returns[0] && !scan.ctx.returns[1];
}

static bool chooseCargoBay() {
    const Site lot = route.byPhone ? approachLot() : route.pickup;
    const unsigned painted = paintedCount(hub);
    const unsigned index = bayCursor / 2;
    const bool reverse = (bayCursor & 1) != 0;
    CargoBay bay{};
    const char *source = "paint";
    if (index < painted) {
        bay = parking[hub][index];
        // Some shops have separate lots more than 100 m apart.
        if (route.byPhone && !atCargoLot(bay.pos, lot.pos)) return false;
    } else if (index < painted + 2) {
        Site anchor = lot;
        const Entity parkedCar = game::invoke<Entity>(native::VEHICLE::GET_CLOSEST_VEHICLE,
                                                       anchor.pos, 16.f, uint64_t(0), 71);
        if (!alive(parkedCar) || parkedCar == carrierTruck ||
            !game::invoke<bool>(native::VEHICLE::_GET_IS_VEHICLE_PARKED, parkedCar) ||
            alive(VEHICLE::GET_DRIVER_OF_VEHICLE(parkedCar)) || IS_ENTITY_ATTACHED(parkedCar))
            return false;
        anchor.pos = point(parkedCar);
        anchor.heading = GET_ENTITY_HEADING(parkedCar);
        if (!inYard(anchor.pos, lot) || fabsf(anchor.pos.z - lot.pos.z) > 1.5f)
            return false;
        bay = yardSpace(anchor, index - painted, true);
        source = "parked-neighbour";
    } else {
        bay = yardSpace(lot, index - painted - 2, false);
        source = "unmarked-yard";
    }
    Site candidate = route.spawn;
    if (!findCargoSpace(candidate, cargoMin, cargoMax, clearCarSpace, clearBodyLine, bay, reverse) ||
        !carVolumeFree(bay.pos, cargoMin, cargoMax))
        return false;
    route.spawn = candidate;
    char msg[180];
    snprintf(msg, sizeof msg, "Transport: bay depot=%u source=%s index=%u at %.2f %.2f %.2f heading=%.3f",
             hub, source, index, route.spawn.pos.x, route.spawn.pos.y, route.spawn.pos.z, route.spawn.heading);
    logLine(msg);
    return true;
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
    if (!payment.busy()) return;
    LARGE_INTEGER start{}, end{}, freq{};
    QueryPerformanceCounter(&start);
    const bool changed = payment.tick(dt, bankBalance, [](int amount) {
        return bank::deposit(game::image.base_address, game::image.image_size, game::image.coff_timestamp, amount);
    });
    QueryPerformanceCounter(&end);
    if (QueryPerformanceFrequency(&freq) && freq.QuadPart) {
        const double ms = 1000. * double(end.QuadPart - start.QuadPart) / double(freq.QuadPart);
        if (changed || ms >= 2.) {
            char timing[128];
            snprintf(timing, sizeof timing, "Transport BuckMe: state=%u %.3f ms",
                     unsigned(payment.state), ms);
            logLine(timing);
        }
    }
    if (!changed) return;
    const auto &p = payment;
    char result[256]{}, receipt[384]{};
    switch (p.state) {
    case State::Submitted:
        snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::Settling));
        break;
    case State::Confirmed:
        if (p.submitted < p.due)
            snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::Partial));
        else
            snprintf(result, sizeof result, "%s", uiText::get(uiText::Id::Paid));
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
    // No transaction progress, balance or duplicate success notifications.
    if (p.state == State::Submitted || (p.state == State::Confirmed && p.submitted == p.due))
        return;
    if (p.test)
        snprintf(receipt, sizeof receipt, uiText::get(uiText::Id::TestReceipt), result);
    else
        snprintf(receipt, sizeof receipt, "%s", result);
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

static bool phoneAvailable(unsigned closest, Input cmd) {
    return mule::settings::vt() && !resetting && cmd == Input::None && !debugRouteEnabled &&
           !order.active() && !payment.busy() && !request.previousOrder() &&
           !retiringCar.valid() && closest == hub && route.variableStops &&
           route.spawn.model == shipment(hub, cursors[hub]).model;
}

static const char *cargoName() {
    for (const auto &car : fleet)
        if (car.model == route.spawn.model) return car.displayName();
    return nullptr;
}

static void accept(bool byPhone = false) {
    if (request.previousOrder() || retiringCar.valid())
        return tell(uiText::get(uiText::Id::PreviousJob));
    if (!order.active()) {
        if (debugRouteEnabled) {
            route = debugRoute;
        } else {
            // Preserve the exact parked car (or its in-flight request) across the greeting.
            request.accept();
            route.drop = unloadSite(hub, cursors[hub]);
            route.dropChecked = route.dropFinal = false;
            route.dropProbe = 0;
            if (same(cargoCar, route.spawn.model))
                game::invoke<void>(native::VEHICLE::SET_VEHICLE_DOORS_LOCKED, cargoCar, 1);
        }
        order.begin();
        if (route.variableStops) order.baseFare = quote(hub, cursors[hub]);
        route.byPhone = byPhone;
        if (byPhone) {
            voice::respond(voice::Cue::Accept);
            dispatcher.resetDialogue();
            dialogue = {};
            char details[240];
            snprintf(details, sizeof details, uiText::get(uiText::Id::PhoneAccepted), originAt(hub).displayName(),
                     route.drop.displayName(), shipment(hub, cursors[hub]).displayName(), order.baseFare);
            tell(details);
        } else {
            dialogue.start(route.variableStops ? nullptr : uiText::get(uiText::Id::PickupPoint),
                           route.drop.displayName() ? route.drop.displayName() : uiText::get(uiText::Id::DropPoint),
                           order.baseFare, cargoName());
        }
        carrierTruck = {};
        carrierCheck = 0;
        logLine(byPhone ? "Transport: accepted through outgoing contact call." :
                dispatcher.modelKey == Dispatcher::joey ? "Transport: accepted through Joey Work." :
                          "Transport: accepted through the dispatcher's native greeting response.");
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

// Occupied or attached cars must survive a reset without keeping the
// order book busy. Keep their exact handles for passive release only.
struct DeferredCar {
    Entity car{}, truck{};
    uint64_t model{};
    float missing{};
};
static DeferredCar deferred[8]{};

static void releaseIfSafe(Ped player, float dt, bool shuttingDown, Entity &car,
                          uint64_t key, Entity truck, float &missing) {
    if (!car.valid())
        return;
    if (!same(car, key)) {
        // The handle can temporarily disappear during world streaming.
        // No write is safe when it cannot be resolved.
        if (alive(car) || (missing += dt) >= 8.f)
            car = {};
        return;
    }
    missing = 0;
    if ((!shuttingDown && distance(point(player), point(car)) < 8.f) || IS_ENTITY_ATTACHED(car) ||
        carrier::isNativeLoad(truck, car) || alive(VEHICLE::GET_DRIVER_OF_VEHICLE(car)) ||
        VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(car) > 0)
        return;
    alignas(16) Entity h = car;
    game::Call call;
    call.push(&h);
    if (call.submit(native::ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED))
        car = {};
}

static void releaseCargo(Ped player, float dt, bool shuttingDown = false) {
    for (auto &entry : deferred)
        if (entry.car.valid())
            releaseIfSafe(player, dt, false, entry.car, entry.model, entry.truck, entry.missing);
    releaseIfSafe(player, dt, shuttingDown, retiringCar, retiringModel, carrierTruck, retirementMissing);
    if (!resetting || !retiringCar.valid()) return;
    for (auto &entry : deferred) {
        if (entry.car.valid() && entry.car != retiringCar) continue;
        entry = {retiringCar, carrierTruck, retiringModel, retirementMissing};
        retiringCar = {};
        logLine("Transport: preserved vehicle pending safe release, order slot free.");
        return;
    }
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
                if (withinStall(where, pos)) {
                    const auto result = request.finish(order.active(), preview && nearby);
                    spawnTime = 0;
                    releaseModel();
                    if (result == CargoRequest::Result::Release)
                        return retire(appears, key);
                    const bool display = result == CargoRequest::Result::Display;
                    cargoCar = appears;
                    // Pin the confirmed car, including any offset from the requested stall.
                    if (route.variableStops) route.spawn.pos = where;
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
    if (route.variableStops && !chooseCargoBay()) {
        bayCursor = (bayCursor + 1) % cargoAttempts(hub);
        if (bayCursor) spaceCheck = 0;
        else logLine("Transport: full forecourt sweep blocked, retrying after traffic moves.");
        return;
    }
    const V pos = route.spawn.pos;
    if (!route.variableStops && occupiedBay(pos, key))
        return;
    const int status = game::queueVehicle(key, pos, route.spawn.heading, -1);
    if (status == 1) {
        request.submit(preview);
        bayCursor = 0;
        spawnTime = 0;
    } else if (status < 0) {
        spawnIssue(uiText::get(uiText::Id::CargoSpawnError));
    }
}

static void releasePreview() {
    if (same(cargoCar, route.spawn.model)) {
        game::invoke<void>(native::VEHICLE::SET_VEHICLE_DOORS_LOCKED, cargoCar, 1);
        // Only the unused, empty display car still parked in its own bay.
        if (distance(point(cargoCar), route.spawn.pos) < 2.f && !IS_ENTITY_ATTACHED(cargoCar) &&
            !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(cargoCar)) &&
            VEHICLE::GET_VEHICLE_NUMBER_OF_PASSENGERS(cargoCar) == 0) {
            alignas(16) Entity owned = cargoCar;
            game::invoke<void>(native::VEHICLE::DELETE_VEHICLE, &owned);
        }
        if (same(cargoCar, route.spawn.model))
            retire(cargoCar, route.spawn.model);
    }
    cargoCar = {};
    releaseModel();
    spawnTime = spaceCheck = 0;
}

static void prepareForecourt(Ped player, float dt) {
    if (retiringCar.valid())
        return;
    if (!request.pending() && !requestedModel && !cargoCar.valid()) {
        Site pickup = entrance;
        if (dispatcher.ped.valid()) {
            pickup.pos = dispatcher.station;
            pickup.heading = entrance.heading;
        }
        route = {pinAt(hub), pickup, {{}, 0, shipment(hub, cursors[hub]).model}, {}, {}, true};
    }
    const V here = point(player);
    // Preserve the display car all the way from the door to the bay,
    // including the walk between disjoint 22 m endpoint circles.
    const bool holding = (cargoCar.valid() || request.pending()) &&
                         distance(here, route.spawn.pos) <= distance(route.pickup.pos, route.spawn.pos) + 22.f &&
                         distance(here, route.pickup.pos) <= distance(route.pickup.pos, route.spawn.pos) + 22.f &&
                         fabsf(here.z - route.spawn.pos.z) < 8.f;
    const bool nearby = holding || ((!hub || dispatcher.ped.valid()) &&
                        nearEntrance(here, route.pickup.pos, cargoCar.valid()));
    if (cargoCar.valid()) {
        if (!same(cargoCar, route.spawn.model) || IS_ENTITY_DEAD(cargoCar) || !nearby ||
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
        return delivery::contains(route, pos);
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
    const bool board = target == Input::Dispatch && !debugRouteEnabled;
    showOffers(board);
    marker.update(board ? Input::None : target, pos, label, GetTickCount64());
    if (board) {
        activityIndex::Offers offers;
        static_assert(std::size(offers.ids) == depotCount);
        for (unsigned i = 0; i < depotCount; ++i)
            if (!replacing[i]) offers.ids[i] = pins[i].id;
        activityIndex::publish(offers);
        return;
    }
    activityIndex::publish({}, marker.target == Input::Dispatch && !order.active() ? marker.id : 0);
}

// Take one position sample for both GPS and the truck check. The stall is
// only a spawn request. No other vehicle of the same model can move this target.
static constexpr float pickupRadius = 30.f;
static bool pickupReached(V truck, V car) {
    return finite(truck) && finite(car) && distance(truck, car) <= pickupRadius &&
           fabsf(truck.z - car.z) <= 3.f;
}
static bool locatePickup() {
    if (!same(cargoCar, route.spawn.model)) return false;
    if (order.phase == Phase::Pickup && route.variableStops) {
        const V pos = point(cargoCar);
        if (!finite(pos) || (!pos.x && !pos.y && !pos.z)) return false;
        route.spawn.pos = pos;
    }
    return true;
}
static void findCarrier(Entity driver, bool confirmed, float dt) {
    if (carrierTruck.valid() || (carrierCheck -= dt) > 0) return;
    carrierCheck = .35f;
    // Keep the driver's choice en route. On foot, retry the last truck when
    // the streamed car becomes available, even if the player is at the desk.
    if (driver.valid()) {
        assignCarrier(driver);
        return;
    }
    if (!route.variableStops || !confirmed) return;
    const auto truck = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    if (truck != cargoCar && alive(truck) && pickupReached(point(truck), route.spawn.pos) &&
        !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(truck)))
        assignCarrier(truck);
}

static const char *guidance(const Observation &view, const Site &contact, Ped player) {
    switch (order.phase) {
    case Phase::Pickup:
        if (view.linked) {
            setBlip(Input::None);
            return view.lowered ? uiText::get(uiText::Id::StowLoaded) : nullptr;
        }
        if (route.variableStops) {
            if (!view.cargoPresent) {
                // Outside streaming range the lot is a travel hint only. Never
                // count arrival or reuse this GPS handle for the confirmed car.
                if (route.byPhone) {
                    const V lot = approachLot().pos;
                    setBlip(Input::Approach, lot);
                    return uiText::get(uiText::Id::ApproachLot);
                }
                setBlip(Input::None);
                return uiText::get(uiText::Id::WaitCargo);
            }
            setBlip(Input::Pickup, route.spawn.pos);
        } else if (carrierTruck.valid()) {
            setBlip(Input::Pickup, route.pickup.pos, route.pickup.label);
        } else {
            setBlip(Input::None);
        }
        if (!carrierTruck.valid()) {
            const Entity truck = driven();
            if (route.variableStops && truck.valid() && carrier::hasTransportBed(truck))
                return uiText::get(uiText::Id::DrivePickup);
            return uiText::get(uiText::Id::ParkCarrier);
        }
        if (!view.atPickup)
            return uiText::get(uiText::Id::DrivePickup);
        return uiText::get(uiText::Id::WaitCargo);
    case Phase::Loading:
    case Phase::Reload:
        if (!view.cargoPresent) {
            setBlip(Input::None);
            return uiText::get(uiText::Id::WaitCargo);
        }
        if (view.linked) {
            setBlip(Input::None);
            return view.lowered ? uiText::get(uiText::Id::StowLoaded) : nullptr;
        }
        if (!view.truckPresent) return nullptr;
        setBlip(Input::Cargo, point(cargoCar));
        if (view.lowered)
            return uiText::get(uiText::Id::SecureCargo);
        if (!view.stowed) return nullptr; // Bed in motion.
        return uiText::get(order.phase == Phase::Reload ? uiText::Id::ReloadCargo : uiText::Id::LoadCargo);
    case Phase::Hauling:
        if (route.variableStops && route.dropProbe && !route.dropChecked)
            setBlip(Input::None);
        else
            setBlip(Input::Drop, route.drop.pos, route.drop.label);
        return uiText::get(uiText::Id::Haul);
    case Phase::Unloading:
        if (!order.released) {
            setBlip(Input::Drop, route.drop.pos, route.drop.label);
            if (!view.lowered && !view.stowed) return nullptr;
            return uiText::get(view.lowered ? uiText::Id::UnhookCargo : uiText::Id::Release);
        }
        if (route.variableStops) {
            setBlip(Input::Drop, route.drop.pos, route.drop.label);
            return uiText::get(uiText::Id::ParkDrop);
        }
        setBlip(Input::Bay, route.bay.pos);
        return uiText::get(uiText::Id::ParkBay);
    default:
        setBlip(Input::Dispatch, contact.pos, contact.label);
        if (!dispatcher.canTalk(player))
            return nullptr;
        return dispatcher.calmRemaining > 0.f ? uiText::get(uiText::Id::Calm)
                                             : uiText::get(dispatcher.modelKey == Dispatcher::joey ?
                                                           uiText::Id::JoeyHint : uiText::Id::Greeting);
    }
}

static void showObjective(const char *text, float dt) {
    refreshAt -= dt;
    const char *name = text && order.active() ? cargoName() : nullptr;
    char next[sizeof objectiveText]{};
    if (name)
        snprintf(next, sizeof next, uiText::get(uiText::Id::VehicleObjective), name, text);
    else if (text)
        snprintf(next, sizeof next, "%s", text);
    if (!strcmp(next, objectiveText) && (text ? refreshAt > 0 : !objective && !fallbackSubtitle)) return;
    if (objective)
        game::invoke<BOOL>(0x564953454F424A30ull, objective); // VISE::_CLEAR_OBJECTIVE
    if (fallbackSubtitle) {
        game::invoke<BOOL>(0x5649534553554230ull, fallbackSubtitle);
        fallbackSubtitle = 0;
    }
    memcpy(objectiveText, next, sizeof next);
    text = objectiveText[0] ? objectiveText : nullptr;
    objective = text ? game::invoke<uint32_t>(0x564953454F424A31ull, text, 14000) : 0;
    if (text && !objective)
        fallbackSubtitle = game::invoke<uint32_t>(0x5649534553554231ull, text, 6500);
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

static bool sameTarget(int id, V expected);
#include "TransportSurvey.inc"

void install() {
    wchar_t file[MAX_PATH]{};
    if (mule::settings::path(file))
        for (unsigned i = 0; i < depotCount; ++i) cursors[i] = readShop(file, i);
    if (mule::settings::showVT) {
        char info[120];
        snprintf(info, sizeof info, "Transport: network hubs=%u stops=%u Wyatt next=%u label=%08X GPS slot=2.",
                 depotCount, stopCount, cursors[0], destination(0, cursors[0]).label);
        logLine(info);
        activityIndex::install();
        delivery::install();
        surveyView::install();
    }
}

// At shutdown the host can no longer run cleanup natives. Only carry
// ownership records to the next script, never code, pointers or a payment.
struct RetiredJob {
    static constexpr uint64_t signature = 0x4554565400010001ull;
    uint64_t format{}, when{};
    int blip{}, gps{};
    Input target{};
    V position{}, stall{};
    uint32_t objective{}, fallback{}, notice{}, dialogue{};
    Entity car{}, npc{};
    uint64_t model{}, npcModel{};
    bool preview{};
    DeferredCar pending[std::size(deferred)]{};
};
extern "C" {
__declspec(dllexport) RetiredJob et_vt_cleanup_v1{};
}
static bool inheritedCleanup{};
static void saveCleanup(uint64_t now) {
    surveyView::save(now);
    auto &out = et_vt_cleanup_v1;
    out = {RetiredJob::signature, now, marker.id, marker.gps.owner, marker.target, marker.last, route.spawn.pos,
           objective, fallbackSubtitle, notice, dialogue.handle};
    memcpy(out.pending, deferred, sizeof deferred);
    out.car = cargoCar.valid() ? cargoCar : retiringCar;
    out.model = cargoCar.valid() ? route.spawn.model : retiringModel;
    out.preview = cargoCar.valid() && !order.active();
    if (!dispatcher.borrowed && dispatcher.modelKey == Dispatcher::mechanic) {
        out.npc = dispatcher.ped;
        out.npcModel = dispatcher.modelKey;
    }
}

static bool sameTarget(int id, V expected) {
    if (id <= 0 || !finite(expected)) return false;
    const V actual = game::invoke<V>(native::MAP::GET_BLIP_COORDS, id);
    return (actual.x || actual.y || actual.z) && actual.x == expected.x &&
           actual.y == expected.y && actual.z == expected.z;
}

static void adoptCleanup(const RetiredJob &old, uint64_t now) {
    if (old.format != RetiredJob::signature || !old.when || now < old.when ||
        now - old.when > 30000 || order.active() || marker.id) return;
    memcpy(deferred, old.pending, sizeof deferred);
    if (old.target >= Input::Pickup && old.target <= Input::Approach &&
        old.target != Input::DebugRoute && sameTarget(old.blip, old.position)) {
        marker.id = old.blip;
        marker.target = old.target;
        marker.last = old.position;
        if (old.gps == old.blip) marker.gps.owner = old.gps;
        logLine("Transport: inherited verified task marker for cleanup.");
    }
    if (old.model && same(old.car, old.model) &&
        game::invoke<BOOL>(native::ENTITY::IS_ENTITY_A_MISSION_ENTITY, old.car)) {
        if (old.preview) {
            cargoCar = old.car;
            route.spawn.model = old.model;
            route.spawn.pos = old.stall;
        } else retire(old.car, old.model);
    }
    if (old.npcModel == Dispatcher::mechanic && same(old.npc, old.npcModel) &&
        game::invoke<BOOL>(native::ENTITY::IS_ENTITY_A_MISSION_ENTITY, old.npc))
        dispatcher.ped = old.npc;
    objective = old.objective;
    fallbackSubtitle = old.fallback;
    notice = old.notice;
    dialogue.handle = old.dialogue;
    if (marker.id || cargoCar.valid() || retiringCar.valid() || dispatcher.ped.valid() ||
        objective || fallbackSubtitle || notice || dialogue.handle) {
        inheritedCleanup = !resetting;
        resetting = true;
    }
}

// A foreign script tick may decline REMOVE_BLIP, and GPS shutdown may
// trail the blip by a frame. Do not acknowledge reset while either remains.
static bool clearNavigation() {
    static bool stopping{};
    if (marker.gps.owner && marker.gps.owner == marker.id) {
        if (MissionGps::flag(native::PATH::_HAS_ROUTE_IN_GPS_SLOT) == 1 ||
            MissionGps::flag(native::PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT) == 1)
            stopping = true;
    }
    const int removing = marker.id;
    const V pos = marker.last;
    const Input target = marker.target;
    marker.update(Input::None, {}, 0, GetTickCount64());
    if (!marker.id && removing && sameTarget(removing, pos)) {
        marker.id = removing;
        marker.last = pos;
        marker.target = target;
    }
    if (stopping) {
        stopping = MissionGps::flag(native::PATH::_HAS_ROUTE_IN_GPS_SLOT) != 0 ||
                   MissionGps::flag(native::PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT) != 0;
    }
    return !marker.id && !stopping;
}

static void checkPreviousMarker() {
    static bool checked{};
    if (checked)
        return;
    checked = true;
    RetiredJob old{};
    if (deckReload::readExport("et_vt_cleanup_v1", old))
        adoptCleanup(old, GetTickCount64());
#if defined(ET_VT_SESSION) && defined(ET_VT_RETIRED_APPROACH)
    if (GetCurrentProcessId() == ET_VT_SESSION) {
        for (const auto &lot : parking) {
            if (!lot[0].width || !previousDispatch(lot[0].pos, ET_VT_RETIRED_APPROACH)) continue;
            marker.id = marker.gps.owner = ET_VT_RETIRED_APPROACH;
            marker.target = Input::Approach;
            marker.update(Input::None, {}, 0, GetTickCount64());
            logLine("Transport: retired previous phone approach.");
            break;
        }
    }
#endif
    for (unsigned i = 0; i < depotCount; ++i) {
        auto &pin = pins[i];
        pin.id = previousDispatch(meetingPoints[i].pos, 0, depotTitles[i]);
        if (!pin.id && i == 4)
            pin.id = previousDispatch({-3100.f, -6617.f, 2.38f}, 0, depotTitles[i]);
        if (!pin.id && i == 4)
            pin.id = previousDispatch({-3097.8f, -6609.9f, 2.48f}, 0, depotTitles[i]);
        if (!pin.id && i == 2)
            pin.id = previousDispatch({-1603.6f, 357.7f, 2.35f}, 0, depotTitles[i]);
        if (!pin.id) pin.id = previousDispatch(legacyPinAt(i).pos);
        if (!i && !pin.id) pin.id = previousDispatch(oldDispatchPoint);
        if (pin.id) {
            logLine("Transport: replacing the previous dispatch marker after reload.");
            pin.target = Input::Dispatch;
            replacing[i] = true;
        }
    }
}

// Stop issuing gameplay work immediately. Keep only cleanup for asynchronous
// results that were already requested, without taking over occupied vehicles.
static bool suspendMission(Ped player, float dt) {
    const bool cleared = showOffers(false);
    activityIndex::publish({});
    const bool navigationClear = clearNavigation();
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
        logLine("Transport: active order cancelled during cleanup.");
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
    debugRouteEnabled = false;
    spaceCheck = carrierCheck = 0.f;
    if (!request.pending())
        spawnTime = 0.f;
    return dispatcher.dismiss() && cleared && navigationClear && !request.pending() &&
           (!resetting || !retiringCar.valid());
}

void tick(float dt) {
#ifdef VISE_GAMEUI_API_VERSION
    if (sharedLook.prepared) sharedLook.refreshTitle();
    if (marker.offer.prepared)
        marker.offer.refreshTitle();
#endif
    static bool suspended{};
    Input cmd = input.exchange(Input::None);
    const bool enabled = mule::settings::vt();
    if (resetRequested.exchange(false)) {
        resetting = true;
        inheritedCleanup = false;
        logLine("Transport: debug reset requested.");
    }
    phone::tick(enabled && !resetting, order.active() ? order.id : 0);
    if (cancelledByPhone) resetting = true;
    const bool called = phoneRequested.exchange(false) && enabled && !resetting;
    if (resetting) {
        bank::testRequested = false;
        cmd = Input::None;
        suspended = false;
    }
    if (!enabled) {
        bank::testRequested = false;
        if (suspended)
            return;
    } else {
        suspended = false;
    }
    delivery::update(enabled && !resetting);
    surveyView::project(enabled);
    elapsed += dt;
    // One site probe per frame while iterating. Keep the normal tick budget
    // for streaming, queued spawns, cooldowns and unrelated mission states.
    const bool probing = enabled && !resetting && requestedModel && route.variableStops &&
                         !request.pending() && bayCursor && spaceCheck <= 0;
    if (!resetting && !probing && !dispatcher.work.option && !called && !cancelledByPhone && elapsed < .10f && cmd == Input::None)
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
    // Retire the previous generation on the first valid game tick, even without input focus.
    checkPreviousMarker();
    const bool surveyClear = surveyView::sync(enabled);
    if (!enabled || (resetting && !cancelledByPhone)) voice::pending = {};
    else voice::observe(GetTickCount64(), player);
    if (resetting) {
        // Never repeat a submitted transaction. Finish its balance check.
        if (payment.state == bank::State::Submitted) paymentTick(dt);
        else if (payment.state == bank::State::Waiting) payment = {};
        if (!suspendMission(player, dt) || payment.busy()) return;
        payment = {};
        const auto serial = order.id;
        order = {};
        order.id = serial;
        route = {};
        dispatcher = {};
        bayCursor = 0;
        for (auto &late : waiting)
            if (late.request.pending()) late.request.accept();
        resetting = false;
        logLine("Transport: reset complete, navigation cleared, saved rotations retained.");
        if (!inheritedCleanup)
            tell(uiText::get(cancelledByPhone ? uiText::Id::Cancelled : uiText::Id::ResetDone));
        inheritedCleanup = false;
        cancelledByPhone = false;
        return;
    }
    if (!enabled) {
        // Never submit a payment while off or resubmit one already sent.
        if (payment.busy()) {
            bank::status(payment.state == bank::State::Submitted ? uiText::get(uiText::Id::VerifyBank) : uiText::get(uiText::Id::StopPayment));
            payment = {};
        }
        suspended = suspendMission(player, dt) && surveyClear;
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
    if (cmd >= Input::Dispatch && cmd <= Input::Bay)
        capture(cmd, driven());
    if (cmd == Input::DebugRoute)
        toggleDebugRoute();
    if (!gameInView()) {
        dispatcher.resetDialogue();
        return;
    }
    releaseCargo(player, dt);
    const Entity driver = driven();
    Phase before = order.phase;

    if (!debugRouteEnabled && !order.active() && !retiringCar.valid()) {
        const unsigned closest = nearestDepot(point(player));
        if (closest != hub && dispatcher.dismiss()) {
            if (request.pending()) {
                waiting[hub] = {request, route};
                request = {};
            }
            releasePreview();
            hub = closest;
            if (waiting[hub].request.pending()) {
                request = waiting[hub].request;
                route = waiting[hub].route;
                waiting[hub] = {};
            }
            entrance = meetingPoints[hub];
            bayCursor = 0;
        }
    }
    const Site contact = debugRouteEnabled ? debugRoute.dispatch : pinAt(hub);
    dispatcher.refresh(debugRouteEnabled ? contact : entrance, player, dt, !debugRouteEnabled && hub == 4);
    const bool preparing = !debugRouteEnabled && !order.active() &&
                           !request.previousOrder();
    if (preparing)
        prepareForecourt(player, dt);
    const bool byPhone = called && phoneAvailable(nearestDepot(point(player)), cmd);
    if (called && !byPhone)
        tell(uiText::get(order.active() ? uiText::Id::PhoneActive : uiText::Id::PhoneBusy));
    const bool greeted = dispatcher.listen(player, !called && !order.active() && !payment.busy() &&
                                           (debugRouteEnabled || preparing) &&
                                           dispatcher.canTalk(player));
    if (byPhone || (!called && greeted)) accept(byPhone);

    Observation view{};
    if (order.active() && route.variableStops) {
        // Do not require arrival at the shop to finish a pending spawn.
        if (!preparing && order.phase == Phase::Pickup && !cargoCar.valid())
            spawnCargo(distance(point(player), route.byPhone ? approachLot().pos : route.pickup.pos) <= 100.f, dt);
        view.cargoPresent = locatePickup();
    }
    if (order.active()) findCarrier(driver, view.cargoPresent, dt);
    if (order.active() && carrierTruck.valid()) {
        view.truckPresent = same(carrierTruck, carrierKey);
        if (view.truckPresent) {
            if (route.variableStops) {
                const V pos = point(carrierTruck);
                resolveDrop(pos);
                if (parked(carrierTruck)) {
                    view.atPickup = view.cargoPresent && pickupReached(pos, route.spawn.pos);
                    view.atDrop = delivery::canUnload(route, pos);
                }
            } else {
                view.atPickup = parkedAt(carrierTruck, route.pickup);
                view.atDrop = parkedAt(carrierTruck, route.drop);
            }
            const auto deck = carrier::deckState(carrierTruck);
            view.stowed = deck.stowed;
            view.lowered = deck.lowered;
        }
        if (!route.variableStops) {
            spawnCargo(view.atPickup, dt);
            view.cargoPresent = same(cargoCar, route.spawn.model);
        }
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
    } else if (!preparing && !order.active() && request.pending()) {
        spawnCargo(false, dt);
    }

    if (order.phase != Phase::Hauling && order.phase != Phase::Unloading) delivery::hide();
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
            if (route.variableStops) {
                wchar_t file[MAX_PATH]{};
                if (!advanceShop(mule::settings::path(file) ? file : nullptr))
                    logLine("Transport: next shop retained in memory only.");
            }
            tell(uiText::get(uiText::Id::DeliveryReceipt));
            if (payment.start(order.due, false)) {
                bank::status(uiText::get(uiText::Id::Settling));
                paymentTick(0.f);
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

void requestRouteAction(unsigned index) {
    if (mule::settings::vt() && index < 6)
        input = static_cast<Input>(unsigned(Input::Dispatch) + index);
}
} // namespace transport::mission
