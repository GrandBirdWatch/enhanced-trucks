// Exercise shutdown through the production mission tick with an in-memory host.
#undef NDEBUG
#include "../transport/TransportMission.cpp"
#include <cassert>

namespace mule::carrierAccess {
bool isCarrierModel(uint64_t) { return false; }
bool isTrackedModel(uint64_t) { return false; }
bool hasTransportBed(Entity) { return false; }
bool canAcceptCargo(Entity) { return false; }
DeckState deckState(Entity) { return {}; }
Footprint loadedFootprint(Entity, uint64_t, Footprint body) { return body; }
bool isNativeLoad(Entity, Entity) { return false; }
}
namespace transport::bank {
Booking deposit(uintptr_t, uint64_t, uint32_t, int) noexcept {
    assert(false && "No payment while disabled");
    return {State::Unavailable};
}
}
namespace {
using namespace transport::mission;
constexpr Entity player{1}, mechanicPed{2}, vehicle{3};
bool hasPed = true, hasCar = true, occupied{};
unsigned calls{}, subtitleClears{}, objectiveClears{};
vise_status_t VISE_CALL invoke(void *, uint64_t hash, vise_native_ctx_v1 *call) {
    ++calls;
    const auto arg = call->args[0];
    auto result = [&](auto v) {
        memcpy(call->returns, &v, sizeof v);
        call->return_count = (sizeof v + 7) / 8;
        return VISE_OK;
    };
    switch (hash) {
    case 0x2FAB58182347222Aull: {
        auto *lo = reinterpret_cast<V *>(call->args[1]);
        auto *hi = reinterpret_cast<V *>(call->args[2]);
        assert(lo == &cargoMin && hi == &cargoMax);
        assert((call->args[1] & 15) == 0 && (call->args[2] & 15) == 0);
        *lo = V{-1, -2, 0};
        *hi = V{1, 2, 1};
        break;
    }
    case native::PLAYER::PLAYER_PED_ID: return result(player);
    case native::ENTITY::DOES_ENTITY_EXIST: return result(arg == 1 || (arg == 2 && hasPed) || (arg == 3 && hasCar));
    case native::ENTITY::GET_ENTITY_MODEL: return result(arg == 2 ? Dispatcher::mechanic : defaultCargo);
    case native::ENTITY::IS_ENTITY_A_PED: return result(arg == 2);
    case native::PED::DELETE_PED: hasPed = false; break;
    case native::MAP::REMOVE_BLIP: *reinterpret_cast<int *>(arg) = 0; break;
    case native::VEHICLE::GET_DRIVER_OF_VEHICLE: return result(occupied ? player : Entity{});
    case native::VEHICLE::DELETE_VEHICLE: assert(!occupied); hasCar = false; break;
    case native::ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED: assert(!occupied); break;
    case 0x564953454F424A30ull: ++objectiveClears; break;
    case 0x5649534553554230ull: ++subtitleClears; break;
    }
    return result(0);
}
}

int main() {
    using namespace transport::mission;
    vise_host_api_v1 api{};
    api.invoke_native = invoke;
    api.log = [](void *, vise_log_level_t, vise_str_view_t) {};
    game::host = &api;
    namespace settings = mule::settings;
    assert(settings::master && !settings::showVT && !settings::vt());
    wchar_t dir[MAX_PATH]{}, file[MAX_PATH]{};
    assert(GetFullPathNameW(L"build", MAX_PATH, dir, nullptr) < MAX_PATH && *dir);
    assert(GetTempFileNameW(dir, L"evt", 0, file));
    settings::loadFrom(file);
    assert(settings::master && !settings::showVT && !settings::transport);
    assert(WritePrivateProfileStringW(L"Modules", L"Transport", L"1", file));
    settings::loadFrom(file);
    assert(!settings::showVT && !settings::vt() && !key('T', true, true));
    install();
    assert(!calls);
    assert(WritePrivateProfileStringW(L"Debug", L"ShowVT", L"1", file));
    settings::loadFrom(file);
    assert(settings::showVT && settings::vt());
    assert(DeleteFileW(file));
    puts("PASS VT hidden for fresh and legacy settings until debug opt-in");
    assert(fitsCargo(defaultCargo, cargoMin, cargoMax));
    puts("PASS both preview model dimensions outputs are 16-byte aligned");
    checkPreviousMarker();
    marker.id = 45;
    marker.target = Input::Dispatch;
    activityIndex::offerId = marker.id;
    dispatcher.ped = mechanicPed;
    dispatcher.greeting = true;
    objective = 1;
    objectiveText = "contact";
    dialogue.handle = 2;
    notice = 3;
    route.spawn.model = defaultCargo;
    cargoCar = vehicle;
    mule::settings::transport = false;
    transport::bank::testRequested = true;
    tick(.2f);
    assert(!hasPed && !hasCar && !dispatcher.greeting && !marker.id && !activityIndex::offerId);
    assert(!transport::bank::testRequested && !key('T', true, true));
    assert(objectiveClears == 1 && subtitleClears == 2);
    const auto before = calls;
    for (int i=0; i<120; ++i) tick(.2f);
    assert(calls == before);
    puts("PASS disabled VT clears the live marker, interaction, display car and UI then issues no natives");

    mule::settings::transport = true;
    tick(.01f);
    assert(order.begin());
    carrierTruck = Entity{4};
    cargoCar = vehicle;
    occupied = hasCar = true;
    assert(usesCarrier(carrierTruck));
    mule::settings::master = false;
    assert(!usesCarrier(carrierTruck));
    tick(.2f);
    assert(order.phase == transport::Phase::Cancelled && !order.due && !carrierTruck.valid());
    assert(hasCar && retiringCar == vehicle && !cargoCar.valid());
    puts("PASS master disable cancels the order without payment and preserves an occupied vehicle");
}
