// Exercise shutdown through the production mission tick with an in-memory host.
#undef NDEBUG
#include "../transport/TransportMission.cpp"
#include <cassert>

namespace mule::carrierAccess {
bool isCarrierModel(uint64_t) { return false; }
bool isTrackedModel(uint64_t) { return false; }
bool hasTransportBed(Entity) { return false; }
bool canAcceptCargo(Entity h) { return h == Entity{4}; }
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
Entity nearestProp{};
V currentCar{}, currentTruck{}, oldTarget{};
bool gpsBusy{}, declineRemove{}, onFoot{};
unsigned stoppedGPS{}, movedPin{};
unsigned objectivesShown{}, workRows{}, workRemoved{};
bool workHeld{}, slotBusy{};
unsigned workRow[0x710 / 4]{};
const unsigned char *resolveWork(int id) {
    assert(id == 516);
    return reinterpret_cast<const unsigned char *>(workRow);
}
bool lookingAtJoey{}, selectedWork{}, joeyAbsent{};
Hash story{}, speaking{};
unsigned responses{};
voice::Request heard{};
int nextMarker = 100, removed{}, nativeIcons{};
bool recordSurvey{};
V mapCoords[2048]{};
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
        if (!onFoot) assert(lo == &cargoMin && hi == &cargoMax);
        assert((call->args[1] & 15) == 0 && (call->args[2] & 15) == 0);
        *lo = V{-1, -2, 0};
        *hi = V{1, 2, 1};
        break;
    }
    case native::MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD:
        *reinterpret_cast<float *>(call->args[2]) = 2.35f;
        return result(1);
    case native::SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE:
        return result(27);
    case native::SHAPETEST::GET_SHAPE_TEST_RESULT:
        *reinterpret_cast<int *>(call->args[1]) = 1;
        *reinterpret_cast<V *>(call->args[2]) = {-1604.9f,355.7f,8.60f};
        return result(2);
    case native::PLAYER::_GET_PLAYER_CHARACTER_HASH: return result(story);
    case native::AUDIO::IS_ANY_SPEECH_PLAYING: return result(int(speaking != 0));
    case native::AUDIO::_GET_PLAYING_SPEECH_CONTEXT: return result(speaking);
    case native::AUDIO::PLAY_PED_AMBIENT_SPEECH_NATIVE:
        assert(arg == 1 && call->args[2] && !(call->args[2] & 15));
        heard = *reinterpret_cast<voice::Request *>(call->args[2]);
        ++responses;
        return result(1);
    case 0x56495345504C534Eull: return result(2);
    case 0x56495345504C5341ull: return result(call->args[1] == 0 || joeyAbsent ? Entity{10} : Entity{9});
    case native::ENTITY::IS_ENTITY_A_MISSION_ENTITY: return result(arg == 10);
    case native::STREAMING::REQUEST_MODEL:
        assert(arg != Dispatcher::joey);
        break;
    case native::PLAYER::GET_PLAYERS_LAST_VEHICLE: return result(onFoot ? Entity{4} : Entity{});
    case native::ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS:
        if (arg == 3) return result(currentCar);
        if (arg == 4) return result(currentTruck);
        if (arg == 9 || arg == 10 || (arg == 1 && joeyAbsent)) return result(coastalMeeting.pos);
        break;
    case native::PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY:
        *reinterpret_cast<Entity *>(call->args[1]) = lookingAtJoey ? Entity{9} : vehicle;
        return result(1);
    case native::PLAYER::_GET_LOCAL_PLAYER_INTERACTION_ACTIVE:
        assert(arg == JoeyWork::verb);
        return result(slotBusy);
    case native::PLAYER::_REGISTER_STANDALONE_INTERACTION:
        assert(call->arg_count == 11 && call->args[3] == 9 && arg == 0x83B97C89u);
        ++workRows;
        workRow[0x24/4] = JoeyWork::verb;
        workRow[0x98/4] = 0x09A92B8Bu;
        workRow[0x6a0/4] = workRow[0x2e8/4] = 0x201d5;
        return result(516);
    case native::PLAYER::_GRANT_INTERACTION: assert(arg == 516); break;
    case native::PLAYER::_UNREGISTER_STANDALONE_INTERACTION: assert(arg == 516); ++workRemoved; break;
    case native::PAD::IS_CONTROL_PRESSED:
        assert(call->args[1] == JoeyWork::control);
        return result(workHeld);
    case native::PLAYER::_GET_HAS_INTERACTION_BEEN_COMPLETED:
        return result(arg == 516 && selectedWork);
    case 0x5649534549505431ull:
        assert(arg == 516 && !strcmp(reinterpret_cast<const char*>(call->args[1]),uiText::get(uiText::Id::JoeyWork)));
        break;
    case native::PLAYER::PLAYER_PED_ID: return result(player);
    case native::ENTITY::DOES_ENTITY_EXIST: return result(arg == 1 || (arg == 4 && onFoot) || arg == 9 || arg == 10 || (arg == 2 && hasPed) || (arg == 3 && hasCar));
    case native::ENTITY::GET_ENTITY_MODEL: return result((arg == 9 || arg == 10) ? Dispatcher::joey : arg == 2 ? Dispatcher::mechanic : fleet[0].model);
    case native::ENTITY::IS_ENTITY_A_PED: return result(arg == 2);
    case native::PED::DELETE_PED: hasPed = false; break;
    case native::MAP::SET_BLIP_SPRITE:
        assert(arg == unsigned(nextMarker) && call->args[1] == transport::cargoSprite && !call->args[2]);
        ++nativeIcons;
        break;
    case native::MAP::BLIP_ADD_FOR_COORDS:
        if (recordSurvey) {
            assert(nextMarker+1<2048);
            memcpy(&mapCoords[nextMarker+1],&call->args[1],sizeof(V));
        }
        return result(++nextMarker);
    case native::MAP::SET_BLIP_COORDS: ++movedPin; return result(true);
    case native::PATH::_HAS_ROUTE_IN_GPS_SLOT: return result(int(gpsBusy));
    case native::PATH::_STOP_ROUTE_IN_GPS_SLOT: assert(arg == 2); ++stoppedGPS; break;
    case native::MAP::GET_BLIP_COORDS:
        return result(arg == 384302 ? oldTarget : recordSurvey && arg<2048 ? mapCoords[arg] : V{});
    case native::MAP::REMOVE_BLIP:
        if (declineRemove) break;
        if (*reinterpret_cast<int *>(arg) == 384302) oldTarget = {};
        if (recordSurvey) mapCoords[*reinterpret_cast<int *>(arg)]={};
        ++removed;
        *reinterpret_cast<int *>(arg) = 0;
        break;
    case native::VEHICLE::GET_DRIVER_OF_VEHICLE: return result(occupied ? player : Entity{});
    case native::VEHICLE::DELETE_VEHICLE: assert(!occupied); hasCar = false; break;
    case native::ENTITY::SET_VEHICLE_AS_NO_LONGER_NEEDED: assert(!occupied); break;
    case 0x56495345504C464Eull:
        assert(arg == 2 && call->arg_count == 7 && !call->args[5] && !call->args[6]);
        return result(nearestProp);
    case 0x564953454F424A31ull:
        ++objectivesShown;
        assert(strlen(reinterpret_cast<const char *>(arg)) < 256);
        return result(77u);
    case 0x564953454F424A30ull: ++objectiveClears; break;
    case 0x5649534553554230ull: ++subtitleClears; break;
    }
    return result(0);
}
}

int main() {
    using namespace transport::mission;
    {
        // Tequila 1.0.2.1, VISE 1.2.2: ViceGarage owns the optional notifier.
        auto saved = game::image;
        game::image.coff_timestamp = 0x6AF783D4;
        game::image.image_size = 0x0B06D000;
        auto *base = static_cast<char *>(VirtualAlloc(nullptr, 0x2310000, MEM_RESERVE, PAGE_NOACCESS));
        assert(base);
        for (auto offset : {0x1517F10, 0x7CD470, 0x230E4C0})
            assert(VirtualAlloc(base + offset, 32, MEM_COMMIT, PAGE_READWRITE));
        activityIndex::Live vm;
        vm.base = uintptr_t(base);
        memcpy(base + 0x1517F10, "\x56\x57\x53\x48\x83\xec\x30\x48\x89\xce\xe8", 11);
        memcpy(base + 0x7CD470, base + 0x1517F10, 8);
        memcpy(base + 0x230E4C0, "\x41\x57\x41\x56\x56\x57\x55\x53", 8);
        assert(vm.supported() && vm.canNotify());
        memcpy(base + 0x1517F10, "\xe9\xeb\x80\x46\xfd", 5);
        assert(vm.supported() && !vm.canNotify());
        base[0x7CD470] = 0;
        assert(!vm.supported());
        base[0x7CD470] = 0x56;
        base[0x230E4C0] = 0;
        assert(!vm.supported());
        assert(VirtualFree(base, 0, MEM_RELEASE));
        game::image = saved;
        puts("PASS VT shared notifier and required Activities helpers");
    }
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
    assert(settings::master && !settings::showVT && !settings::transport && !settings::externalSteel);
    assert(WritePrivateProfileStringW(L"Debug", L"ExternalSteel", L"1", file));
    settings::loadFrom(file);
    assert(settings::externalSteel && !settings::vt());
    assert(settings::warningVolume == 100 && !settings::volumeDirty);
    settings::setWarningVolume(-1);
    settings::setWarningVolume(101);
    assert(settings::warningVolume == 100 && !settings::volumeDirty);
    for (int level : {55, 0, 100}) {
        settings::setWarningVolume(level);
        assert(settings::volumeDirty.exchange(false) && !settings::dirty);
        assert(settings::writeVolume(file, settings::warningVolume));
        settings::warningVolume = 7;
        settings::loadFrom(file);
        assert(settings::warningVolume == level && settings::externalSteel);
    }
    assert(WritePrivateProfileStringW(L"Debug", L"RampWarningVolume", L"invalid", file));
    settings::loadFrom(file);
    assert(settings::warningVolume == 100);
    puts("PASS ramp volume default, separate save, reload, mute and invalid settings");
    assert(WritePrivateProfileStringW(L"Debug", L"ExternalSteel", L"0", file));
    assert(WritePrivateProfileStringW(L"Modules", L"Transport", L"1", file));
    settings::loadFrom(file);
    assert(!settings::showVT && !settings::vt() && !settings::externalSteel);
    install();
    assert(!calls);
    for (auto id : {0x072B3FF4u, 0xD058819Fu}) {
        story = id;
        for (auto cue : {voice::Cue::Accept, voice::Cue::Keep, voice::Cue::Cancel}) {
            const auto before = responses;
            voice::respond(cue);
            assert(responses == before + 1 && heard.context == Hash(cue) && heard.variation == -1);
            assert(heard.speaker == (id == 0x072B3FF4u ? 0x257E5BACu : 0x2FE5AF54u));
            speaking = heard.context;
            voice::respond(cue);
            assert(responses == before + 1 && voice::pending.context);
            voice::observe(GetTickCount64(), player);
            assert(!voice::pending.context);
            speaking = 0;
        }
    }
    story = 0;
    voice::respond(voice::Cue::Keep);
    assert(responses == 6);
    puts("PASS VT phone replies for both protagonists, playback readback and busy guard");

    assert(WritePrivateProfileStringW(L"Debug", L"ShowVT", L"1", file));
    settings::loadFrom(file);
    assert(settings::showVT && settings::vt());
    cursors[0] = readShop(file);
    assert(cursors[0] == 0);
    for (unsigned expected : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 0u}) {
        assert(advanceShop(file));
        assert(readShop(file) == expected);
    }
    assert(WritePrivateProfileStringW(L"VehicleTransport", L"NextShop", L"99", file));
    assert(readShop(file) == 0);
    puts("PASS VT completed stop persists across plugin switches and wraps");
    hub = 3;
    assert(advanceShop(file) && readShop(file, 3) == 1 && readShop(file, 0) == 0);
    hub = 0;
    assert(DeleteFileW(file));
    puts("PASS VT hidden for fresh and legacy settings until debug opt-in");
    assert(fitsCargo(fleet[0].model, cargoMin, cargoMax));
    puts("PASS both preview model dimensions outputs are 16-byte aligned");
    checkPreviousMarker();
    pins[1].id = 28;
    pins[1].target = Input::Dispatch;
    replacing[1] = true;
    for (unsigned round = 0; round < 3; ++round) {
        hub = round;
        setBlip(Input::Dispatch);
        const int last = nextMarker;
        for (unsigned i = 0; i < depotCount; ++i)
            assert(pins[i].id == last - int(depotCount) + 1 + int(i));
        for (unsigned i = 0; i < depotCount; ++i) assert(activityIndex::published[i] == pins[i].id);
        setBlip(Input::Dispatch);
        assert(last == nextMarker && nativeIcons == int((round + 1) * depotCount));
        setBlip(Input::None);
        assert(removed == 1 + int((round + 1) * depotCount) && !activityIndex::offerId);
    }
    hub = 0;
    puts("PASS VT five simultaneous offers, activity list, cleanup and repeat");
    {
        Dispatcher contact;
        contact.modelKey = Dispatcher::joey;
        joeyAbsent = true;
        assert(!Dispatcher::findJoey().valid());
        for (int i=0; i<10; ++i) {
            contact.nextLookup = 0;
            contact.refresh(coastalMeeting, player, 2.f, true);
            assert(!contact.ped.valid() && !contact.creation.owner && !contact.modelRequested);
        }
        assert(!contact.useExisting(Entity{10}));
        joeyAbsent = false;
        auto localJoey = Dispatcher::findJoey();
        assert(localJoey == Entity{9});
        puts("PASS Coastal never spawns Joey or adopts a mission clone while the original is absent");
        assert(contact.useExisting(localJoey) && contact.borrowed);
        assert(contact.dismiss() && !contact.ped.valid() && !contact.borrowed && hasPed);
        puts("PASS Coastal borrows only local cs_joey and leaves the original ped alone");
        assert(contact.useExisting(localJoey));
        JoeyWork::lookup = resolveWork;
        assert(dispatcherInteriorAllowed(coastalMeeting.pos, 634369));
        assert(!dispatcherInteriorAllowed(viceMeeting.pos, 634369));
        assert(!contact.listen(player, true) && !workRows);
        lookingAtJoey = slotBusy = true;
        assert(!contact.listen(player,true) && !workRows);
        slotBusy = false;
        contact.resetDialogue();
        workRow[0x70/4] = workRow[0x74/4] = 17;
        selectedWork = true;
        assert(!contact.listen(player,true) && workRows == 1);
        assert(!contact.listen(player,true) && !contact.work.ready);
        workRow[0x70/4] = workRow[0x74/4] = 1;
        workHeld = true;
        selectedWork = false;
        assert(!contact.listen(player,true) && contact.work.ready && !contact.work.armed);
        selectedWork = true;
        assert(!contact.listen(player,true) && workRows == 1);
        workHeld = selectedWork = false;
        assert(!contact.listen(player,true) && contact.work.armed);
        lookingAtJoey = false;
        selectedWork = true;
        assert(!contact.listen(player,true) && workRemoved == 1);
        lookingAtJoey = true;
        selectedWork = false;
        assert(!contact.listen(player,true) && workRows == 2);
        selectedWork = true;
        workRow[0x70/4] = 17; // completion consumes ready
        assert(contact.listen(player,true) && workRemoved == 2);
        assert(!contact.listen(player,false) && workRows == 2);
        selectedWork = false;
        assert(!contact.listen(player,true));
        contact.resetDialogue();
        assert(workRemoved == 3 && !contact.work.option);
        assert(!contact.listen(player,true));
        workRow[0x24/4] = 0x3770D4D9u; // recycled into Greet
        contact.resetDialogue();
        assert(workRemoved == 3);
        lookingAtJoey = false;
        puts("PASS Joey Work native option, focus isolation, completion, no duplicate and cleanup");
    }
    marker.id = 45;
    marker.target = Input::Dispatch;
    activityIndex::offerId = marker.id;
    dispatcher.ped = mechanicPed;
    dispatcher.greeting = true;
    objective = 1;
    strcpy(objectiveText, "contact");
    dialogue.handle = 2;
    notice = 3;
    route.spawn.model = fleet[0].model;
    cargoCar = vehicle;
    mule::settings::transport = false;
    transport::bank::testRequested = true;
    tick(.2f);
    assert(!hasPed && !hasCar && !dispatcher.greeting && !marker.id && !activityIndex::offerId);
    assert(!transport::bank::testRequested);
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
    mule::settings::master = true;
    assert(order.begin());
    const auto serial = order.id;
    cursors[0] = 4;
    carrierTruck = Entity{4};
    route.spawn.model = fleet[0].model;
    cargoCar = vehicle;
    payment.start(100, false);
    transport::bank::testRequested = true;
    requestRouteAction(5);
    assert(input == Input::DebugRoute);
    requestReset(); requestReset();
    tick(.2f);
    assert(input == Input::None && !debugRouteEnabled);
    assert(!resetting && !order.active() && order.phase == transport::Phase::Idle && order.id == serial);
    assert(!carrierTruck.valid() && !cargoCar.valid() && hasCar && !retiringCar.valid());
    assert(deferred[0].car == vehicle);
    occupied = false;
    currentCar = coastalMeeting.pos;
    releaseCargo(player, .1f);
    assert(!deferred[0].car.valid());
    assert(!payment.busy() && !transport::bank::testRequested && cursors[0] == 4);
    puts("PASS VT debug reset coalesces requests and preserves occupied cargo and progress");

    // A hot switch used to forget marker 384302. Debug reset said
    // "cleared" twice while the original pickup and route were still live.
    retiringCar = {};
    marker.target = Input::Pickup;
    marker.id = marker.gps.owner = 384302;
    marker.last = oldTarget = {-3046.984375f, -6623.212402f, 2.518062f};
    objective = 37;
    saveCleanup(10);
    const auto old = et_vt_cleanup_v1;
    marker = {};
    objective = 0;
    const unsigned clears = objectiveClears;
    auto unrelated = old;
    unrelated.position.x += 2.f;
    unrelated.objective = 0;
    adoptCleanup(unrelated, 11);
    adoptCleanup(old, 40000);
    assert(!marker.id && !resetting && !stoppedGPS);
    adoptCleanup(old, 12);
    assert(marker.id == 384302 && resetting && inheritedCleanup);
    declineRemove = gpsBusy = true;
    requestReset();
    tick(.01f);
    assert(resetting && marker.id && stoppedGPS == 1 && objectiveClears == clears + 1);
    declineRemove = false;
    tick(.01f);
    assert(resetting && !marker.id && stoppedGPS == 1);
    gpsBusy = false;
    tick(.01f);
    assert(!resetting && !marker.id && !marker.gps.owner && !objective);
    requestReset();
    tick(.01f);
    assert(!resetting && stoppedGPS == 1 && objectiveClears == clears + 1);
    mule::settings::transport = false;
    tick(.2f);
    requestReset();
    tick(.01f);
    assert(!resetting && !order.active() && !marker.id);
    mule::settings::transport = true;
    puts("PASS VT debug reset across switch, stale owner, delayed removal, delayed GPS, repeat and disabled");

    // The player may still be talking to Joey 36 m away, or the
    // dispatched vehicle may already have moved away from the shop.
    onFoot = true;
    occupied = false;
    route.variableStops = true;
    route.spawn.model = fleet[0].model;
    route.pickup.pos = coastalMeeting.pos;
    currentCar = old.position;
    currentTruck = {currentCar.x + 12.f, currentCar.y, currentCar.z};
    assert(order.begin());
    assert(!locatePickup());
    findCarrier({}, false, 1.f);
    assert(!carrierTruck.valid());
    cargoCar = vehicle;
    assert(locatePickup() && !pickupReached(coastalMeeting.pos, route.spawn.pos));
    findCarrier({}, true, 1.f);
    assert(carrierTruck == Entity{4});
    setBlip(Input::Pickup, route.spawn.pos);
    const int pickupPin = marker.id;
    const unsigned moves = movedPin;
    currentCar.x += 125.f;
    assert(locatePickup() && !pickupReached(currentTruck, route.spawn.pos));
    setBlip(Input::Pickup, route.spawn.pos);
    assert(marker.id == pickupPin && movedPin == moves + 1 && withinStall(marker.last, currentCar));
    for (V delta : {V{30,0},V{-30,0},V{0,30},V{0,-30},V{18,24,3}})
        assert(pickupReached({currentCar.x+delta.x,currentCar.y+delta.y,currentCar.z+delta.z},currentCar));
    assert(!pickupReached({currentCar.x+30.1f,currentCar.y,currentCar.z},currentCar));
    assert(!pickupReached({currentCar.x,currentCar.y,currentCar.z+4},currentCar));
    assert(!pickupReached(currentCar,{NAN,0,0}));
    order.cancel();
    setBlip(Input::None);
    carrierTruck = cargoCar = {};
    onFoot = false;
    puts("PASS Coastal truck by actual car, walking back to Joey, moving pickup GPS, radial and height boundaries");

    {
        // Coastal to Vice: the old destination reports interior=0, but
        // the downward ray finds the canopy at 8.60 m over a 2.35 m floor.
        using namespace delivery;
        const transport::Site vice = unloadSite(4,0);
        const transport::Site oldVice{{-1604.9f,355.7f,2.35f},.43f};
        assert(distance(vice.pos,oldVice.pos)>25.f);
        float z{};
        assert(!outdoor(oldVice.pos,z) && z==2.35f);
        const auto savedRoute = route;
        const auto savedOrder = order;
        route.variableStops=true;
        route.drop=vice;
        route.dropProbe=1;
        order.phase=Phase::Hauling;
        resolveDrop(vice.pos);
        assert(route.dropProbe==2 && !route.dropChecked && !canUnload(route,vice.pos));
        route=savedRoute;
        order=savedOrder;
        auto flat = [](V p,float &z) { z=p.z; return true; };
        auto free = [](V,V) { return true; };
        Surface plane;
        auto s = vice;
        assert(survey(s,plane,flat,free));
        const V corner = offset(s,-widthLimit,-lengthLimit);
        assert(!survey(s,plane,[&](V p,float &z) {
            z=p.z; return distance(p,corner)>.1f;
        },free));
        assert(!survey(s,plane,flat,[](V a,V b) {return distance(a,b)<10.f;}));
        assert(!survey(s,plane,flat,[](V a,V b) {return distance(a,b)>5.f;}));
        auto sloped = [=](V p,float &z) {z=vice.pos.z+.025f*(p.x-vice.pos.x); return true;};
        assert(survey(s,plane,sloped,free));
        Route trial{};
        trial.variableStops=true;
        trial.drop=s;
        assert(!canUnload(trial,s.pos) && !contains(trial,s.pos));
        trial.dropChecked=true;
        assert(canUnload(trial,offset(s,12,0)) && !contains(trial,offset(s,12,0)));
        for (float sign : {-1.f,1.f}) {
            assert(contains(trial,offset(s,sign*(halfWidth+.49f),-sign*(halfLength+.49f))));
            assert(!contains(trial,offset(s,sign*(halfWidth+.51f),0)));
            assert(!contains(trial,offset(s,0,-sign*(halfLength+.51f))));
        }
        assert(!contains(trial, {s.pos.x,s.pos.y,s.pos.z+2.f}));
        for (int i=0;i<count;++i) {
            const auto p=vertex(s,plane,i);
            assert(inside(p,s,halfWidth+.001f,halfLength+.001f,.3f));
            assert(!inside(p,s,halfWidth-.001f,halfLength-.001f,.3f));
            assert(fabsf(p.z-(s.pos.z+.055f+.025f*(p.x-s.pos.x)))<.001f);
        }
        Frame frame{};
        frame.time=GetTickCount64();
        frame.r=1; frame.g=116/255.f; frame.b=166/255.f;
        for (int i=0;i<count;++i) {
            const auto p=vertex(s,plane,i);
            frame.point[i] = {.5f+(p.x-s.pos.x)/20,.5f+(p.y-s.pos.y)/20,true};
            frame.open[i]=true;
        }
        unsigned paintedLines=0;
        vise_draw_api_v1 hud{};
        hud.ctx=&paintedLines;
        hud.viewport_width=1920; hud.viewport_height=1080;
        hud.draw_line=[](void *ctx,float x,float y,float x2,float y2,float r,float g,float b,float alpha,float w){
            assert(r==1 && g==116/255.f && b==166/255.f && w>0 && (x!=x2 || y!=y2));
            if (alpha==1.f) ++*static_cast<unsigned*>(ctx);
        };
        publish(frame);
        draw(nullptr,&hud);
        assert(paintedLines==count);
        frame.open[0]=false;
        publish(frame);
        draw(nullptr,&hud);
        assert(paintedLines==2*count-1);
        showing=true;
        hide();
        draw(nullptr,&hud);
        assert(paintedLines==2*count-1);
        puts("PASS Vice oriented pink rectangle, slope, entry, clearance, four margins, HUD occlusion and cleanup");
    }
    // Wyatt: the old target was the dispatcher, 56 m from confirmed bay 2.
    route.variableStops = true;
    route.pickup.pos = {-2680.2f, 4034.65f, 23.47f};
    route.spawn.pos = {-2723.12f, 4071.12f, 23.75f};
    assert(order.begin());
    Observation sample{};
    guidance(sample, route.pickup, player);
    assert(!marker.id && !locatePickup());
    sample.cargoPresent = true;
    guidance(sample, route.pickup, player);
    assert(marker.id && marker.target == Input::Pickup && withinStall(marker.last, route.spawn.pos));
    carrierTruck = Entity{4};
    sample.truckPresent = true;
    sample.health = {1000, 1000, true};
    sample.atPickup = pickupReached(route.pickup.pos, route.spawn.pos);
    order.update(sample, .2f);
    assert(order.phase == Phase::Pickup);
    guidance(sample, route.pickup, player);
    assert(withinStall(marker.last, route.spawn.pos));
    V truck = route.spawn.pos;
    truck.x += 15.f;
    sample.atPickup = pickupReached(truck, route.spawn.pos);
    order.update(sample, .2f);
    assert(order.phase == Phase::Loading);
    sample.atPickup = false;
    sample.lowered = true;
    assert(guidance(sample, route.pickup, player) == uiText::get(uiText::Id::SecureCargo));
    sample.linked = true;
    order.update(sample, .2f);
    assert(guidance(sample, route.pickup, player) == uiText::get(uiText::Id::StowLoaded));
    assert(!marker.id);
    sample.lowered = false;
    assert(!guidance(sample, route.pickup, player) && !marker.id);
    sample.stowed = true;
    order.update(sample, .2f);
    assert(order.phase == Phase::Hauling);
    route.drop = unloadSite(0, 1);
    guidance(sample, route.pickup, player);
    assert(marker.target == Input::Drop && withinStall(marker.last, route.drop.pos));
    const int distant = marker.id;
    route.drop.pos.x += 12.f;
    guidance(sample, route.pickup, player);
    assert(marker.id != distant && withinStall(marker.last, route.drop.pos));
    assert(inYard(marker.last, route.drop));
    puts("PASS VT corrected drop replaces GPS target and shares unloading coordinates");
    sample.linked = false;
    order.update(sample, .2f);
    assert(order.phase == Phase::Reload);
    sample.linked = true;
    sample.stowed = false;
    sample.lowered = true;
    order.update(sample, .2f);
    assert(guidance(sample, route.pickup, player) == uiText::get(uiText::Id::StowLoaded) && !marker.id);
    sample.lowered = false;
    sample.stowed = true;
    order.update(sample, .2f);
    assert(order.phase == Phase::Hauling);
    sample.atDrop = true;
    order.update(sample, 1.f);
    assert(order.phase == Phase::Unloading);
    assert(guidance(sample, route.pickup, player) == uiText::get(uiText::Id::Release));
    sample.lowered = true;
    sample.stowed = false;
    assert(guidance(sample, route.pickup, player) == uiText::get(uiText::Id::UnhookCargo));
    sample.lowered = sample.atDrop = false;
    sample.stowed = true;
    order.cancel();
    assert(order.begin());
    order.update(sample, .2f);
    assert(order.phase == Phase::Hauling);
    puts("PASS assigned car secured outside pickup, reattachment and already stowed at first observation");
    puts("PASS Wyatt pickup marker and arrival share confirmed stall, no dispatcher detour");

    order.cancel();
    retiringCar = {};
    cargoCar = {};
    carrierTruck = {};
    request = {};
    for (unsigned i = 0; i < depotCount; ++i) {
        hub = i;
        entrance = meetingPoints[hub];
        assert(nearEntrance(pinAt(i).pos, entrance.pos, false));
        if (i == 2) {
            assert(!nearEntrance(legacyPinAt(i).pos, entrance.pos, false));
            assert(fixedViceSpot(pinAt(i)));
            const V roadside{-1645.44f, 414.52f, 3.35f};
            assert(!nearEntrance(roadside, entrance.pos, false));
            assert(dispatcherRange(roadside, entrance, false));
            assert(!dispatcherRange({roadside.x, roadside.y, 8.f}, entrance, true));
            assert(dispatcherInteriorAllowed(entrance.pos, 402433));
            assert(!dispatcherInteriorAllowed(entrance.pos, 402434));
            assert(!dispatcherInteriorAllowed(meetingPoints[0].pos, 402433));
            puts("PASS Vice workshop 402433, approach at 24.23m, floor and other depot guards");
            V stand{};
            int attempts = 0;
            assert(!findDispatcherSpot(entrance, stand, [&](V &) { return ++attempts > 1; }));
            assert(attempts == 1);
            assert(findDispatcherSpot(entrance, stand, [](V &v) { v.z = 2.55f; return true; }));
            assert(stand.x == -1625.265991f && stand.y == 401.099609f);
            puts("PASS Vice dispatcher holds Jason's exact spot when blocked and snaps only height");
            dispatcher.ped = mechanicPed;
            dispatcher.station = stand;
            assert(distance(pinAt(i).pos, dispatcher.station) == 0.f);
            dispatcher.ped = {};
        }
        const auto next = cursors[i];
        route = {pinAt(i), entrance, {{}, 0, shipment(i, next).model}, {}, {}, true};
        assert(!phoneAvailable((i + 1) % depotCount, Input::None));
        assert(!phoneAvailable(i, Input::DebugRoute));
        assert(phoneAvailable(i, Input::None));
        const auto serialBefore = order.id;
        accept(true);
        assert(order.id == serialBefore + 1 && order.phase == Phase::Pickup && route.byPhone);
        assert(!phoneAvailable(i, Input::None) && order.baseFare == quote(i, next));
        assert(withinStall(route.drop.pos, unloadSite(i, next).pos));
        assert(cursors[i] == next && !dispatcher.greeting);
        Observation remote{};
        guidance(remote, entrance, player);
        assert(marker.id && marker.target == Input::Approach);
        const int approach = marker.id;
        request.submit(false);
        guidance(remote, entrance, player);
        assert(marker.id == approach && marker.target == Input::Approach);
        request = {};
        if (hub != mudClub) assert(withinStall(marker.last, parking[hub][0].pos));
        route.spawn.pos = hub == mudClub ? yardSpace(entrance, 2, false).pos : parking[hub][2].pos;
        remote.cargoPresent = true;
        guidance(remote, entrance, player);
        assert(marker.target == Input::Pickup && marker.id != approach);
        assert(withinStall(marker.last, route.spawn.pos));
        order.cancel();
        setBlip(Input::None);
    }
    request.submit(true);
    assert(phoneAvailable(hub, Input::None));
    accept(true);
    assert(request.previousOrder() && !phoneAvailable(hub, Input::None));
    order.cancel();
    assert(!phoneAvailable(hub, Input::None));
    request = {};
    requestPhoneOrder();
    shutdownPhone();
    assert(!phoneRequested);
    puts("PASS phone dispatch at five depots, busy guard, in-flight adoption and lot-to-vehicle GPS");
    const V lo{-1,-2,0}, hi{1,2,1};
    assert(!carVolumeFree(parking[2][4].pos,lo,hi) && !carVolumeFree(parking[2][6].pos,lo,hi));
    nearestProp = Entity{0, 23};
    assert(!carVolumeFree(parking[2][2].pos,lo,hi));
    nearestProp = {};
    assert(carVolumeFree(parking[2][2].pos,lo,hi));
    puts("PASS Vice dumpster, pallet stack, new object in empty bay and cleared space");
    const auto originalLocale = uiText::current();
    uiText::selected = uiText::Locale::ZhCn;
    order.begin();
    route.spawn.model = fleet[3].model;
    const auto *hint = uiText::get(uiText::Id::SecureCargo);
    const unsigned shown = objectivesShown;
    showObjective(hint, .1f);
    assert(strstr(objectiveText, u8"哨兵") && strstr(objectiveText, hint));
    showObjective(hint, .1f);
    assert(objectivesShown == shown + 1);
    route.spawn.model = fleet[2].model;
    showObjective(hint, .1f);
    assert(strstr(objectiveText, u8"女妖") && objectivesShown == shown + 2);
    showObjective(nullptr, .1f);
    assert(!objectiveText[0]);
    order.cancel();
    uiText::selected = originalLocale;
    puts("PASS task objective uses current cargo model and refreshes without duplicate submissions");

    struct Titles { unsigned writes{}, clears{}; bool retry{}; } cache;
    sharedLook.prepared = true;
    sharedLook.title = dispatchTitle;
    sharedLook.api.ctx = &cache;
    sharedLook.api.size = sizeof sharedLook.api;
    sharedLook.api.text_set = [](void *ctx, Hash key, const char *text) {
        auto &state = *static_cast<Titles *>(ctx);
        if (key == activityIndex::sectionTitle) {
            assert(!strcmp(text, uiText::get(uiText::Id::Job)));
            return VISE_OK;
        }
        for (unsigned i=0; i<depotCount; ++i) {
            if (key != depotTitles[i]) continue;
            if (state.retry && !i) {
                state.retry = false;
                return VISE_ERR_UNAVAILABLE;
            }
            assert(strstr(text, originAt(i).displayName()));
            assert(strstr(text, destination(i, cursors[i]).displayName()));
            assert(strstr(text, shipment(i, cursors[i]).displayName()));
            ++state.writes;
            return VISE_OK;
        }
        return VISE_ERR_INVALID_ARG;
    };
    sharedLook.api.text_clear = [](void *ctx, Hash) {
        ++static_cast<Titles *>(ctx)->clears;
        return VISE_OK;
    };
    const int initialId = nextMarker;
    for (unsigned i=0; i<unsigned(uiText::Locale::Count); ++i) {
        uiText::selected = uiText::Locale(i);
        cache.retry = i == 1;
        setBlip(Input::Dispatch);
        setBlip(Input::Dispatch);
        assert(cache.writes == (i+1)*depotCount && nextMarker == initialId + int(depotCount));
    }
    setBlip(Input::None);
    assert(cache.clears == depotCount + 2);
    assert(order.begin());
    const auto saved = cursors[hub];
    requestPhoneCancel(order.id + 1);
    assert(!cancelledByPhone);
    requestPhoneCancel(order.id);
    tick(.02f);
    assert(!order.active() && !cancelledByPhone && !resetting && !order.due && saved == cursors[hub]);
    puts("PASS phone cancellation only affects the confirmed active job and preserves rotation");
    {
        namespace sv=surveyView;
        const char *options[64]{};
        assert(!surveyEnabled() && surveyOptions(options,64)==64 && surveyOptions(options,63)==0);
        assert(strstr(options[3],"D03") && strstr(options[10],"P01") && strstr(options[39],"P30"));
        assert(strstr(options[40],"Y01") && strstr(options[63],"Y24"));
        for (unsigned i=0;i<sv::total;++i) {
            const auto &s=sv::spots[i];
            assert(s.key && finite(s.bay.pos));
            if (i<9) assert(distance(s.bay.pos,approaches[i].pos)==0);
            else if (i<39) assert(!serviceAreaBlocked(s.bay.pos));
            else assert(fabsf(distance(s.bay.pos,meetingPoints[mudClub].pos)-yardRadii[(i-39)/8])<.01f);
            for (unsigned j=0;j<i;++j) assert(s.key!=sv::spots[j].key);
        }
        const auto setup=[] {
            sv::look.prepared=true;
            sv::look.api.version=VISE_GAMEUI_API_VERSION;
            sv::look.api.size=sizeof sv::look.api;
            sv::look.api.text_set=[](void *,Hash key,const char *title) {
                assert(key && title && strlen(title)<160 && title[0]);
                return VISE_OK;
            };
            sv::look.api.text_clear=[](void *,Hash key) {
                assert(key && key!=dispatchTitle);
                return VISE_OK;
            };
        };
        const auto countPins=[] {
            unsigned count=0;
            for (auto &p:sv::pins) if (p.id) ++count;
            return count;
        };
        setup();
        const auto serial=order.id;
        const auto gps=stoppedGPS;
        const int initial=nextMarker;
        recordSurvey=true;
        enableSurvey(true);
        for (unsigned i=0;i<30;++i) sv::sync(true);
        assert(countPins()==63 && nextMarker==initial+63);
        for (unsigned i=0;i<sv::total;++i)
            assert(sameTarget(sv::pins[i].id,sv::spots[i].bay.pos));
        auto &batch=sv::published;
        batch.time=GetTickCount64();
        batch.size=1;
        auto &line=batch.items[0];
        memcpy(line.code,"D03",4);
        line.label={.5f,.5f,true};
        for (auto &p:line.corner) p={.25f,.4f,true};
        unsigned count[2]{};
        vise_draw_api_v1 view{};
        view.ctx=count;
        view.viewport_width=1920; view.viewport_height=1080;
        view.draw_line=[](void *ctx,float,float,float,float,float,float,float,float,float){
            ++static_cast<unsigned *>(ctx)[0];
        };
        view.draw_text=[](void *ctx,float,float,vise_str_view_t title,float,float,float,float,float,int32_t){
            assert(title.len==3 && !memcmp(title.data,"D03",3));
            ++static_cast<unsigned *>(ctx)[1];
        };
        delivery::draw(nullptr,&view);
        enableSurvey(false);
        delivery::draw(nullptr,&view);
        assert(count[0]==4 && count[1]==1);
        batch={};
        enableSurvey(true);
        sv::save(100);
        for (auto &p:sv::pins) p={};
        sv::adopt(sv::et_vt_survey_v1,31001);
        assert(!countPins());
        sv::adopt(sv::et_vt_survey_v1,110);
        assert(countPins()==63);
        selectSurvey(3);
        selectSurvey(64);
        assert(surveyIndex()==3);
        declineRemove=true;
        sv::sync(true);
        assert(countPins()==63);
        declineRemove=false;
        sv::sync(true);
        assert(countPins()==1 && sv::pins[2].id);
        order.begin();
        route.variableStops=route.dropChecked=true;
        route.drop=deliveryShop(2);
        route.drop.pos={-1577.7f,365.f,2.35f};
        sv::sync(true);
        assert(countPins()==1 && sameTarget(sv::pins[2].id,route.drop.pos));
        order.cancel();
        order.id=serial;
        route={};
        selectSurvey(63);
        sv::sync(true);
        assert(countPins()==1 && sv::pins[62].id);
        assert(sv::sync(false) && !countPins());
        setup();
        selectSurvey(0);
        for (int i=0;i<8;++i) sv::sync(true);
        assert(countPins()==63);
        enableSurvey(false);
        assert(sv::sync(true) && sv::sync(true) && !countPins());
        assert(!order.active() && gps==stoppedGPS && !marker.gps.owner && saved==cursors[hub]);
        recordSurvey=false;
        puts("PASS VT survey 30 painted, 24 candidates, 9 deliveries, filter, corrected delivery, handoff and cleanup");
    }
    puts("PASS VT live offer labels in 13 languages, retry after refusal, no duplicate markers");
}
