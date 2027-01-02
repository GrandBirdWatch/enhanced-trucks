// Only a reverse scoop or a validated, unpaid handoff can start a negotiation.
namespace npcRelease {
enum class Phase { Idle, Waiting, Offer, Lowering, Paying, Paid, Detaching, Leaving };
struct Deal {
    Phase phase{};
    Entity truck{}, car{}, npc{}, player{};
    uint64_t truckKey{}, carKey{};
    int amount{};
    float elapsed{}, probe{}, speed{};
    bool blocked{};
};
static Deal deal{};
static bool restored{}, focusOwned{}, guardRelease{};
#ifdef MULE_TEST
static bool testAccept{};
#endif
static bool busy(Entity truck) {
    return deal.phase >= Phase::Lowering && deal.truck == truck;
}
static bool ownsFocus() { return focusOwned; }
// Triangle also maps to EnterVehicle. Keep the lever out of the completion
// frame even if the native option is unregistered immediately after the tap.
static void guardEntry(bool selected) {
    focusOwned = true;
    guardRelease = selected || PAD::IS_CONTROL_PRESSED(0, npcPrompt::control) ||
                   game::invoke<float>(0x13ADF63AA47B2F63ull, 0, EnterVehicle) > .5f;
    PAD::DISABLE_CONTROL_ACTION(0, EnterVehicle, false);
}
static void stop() {
    npcPrompt::clear();
    npcPayment::stop();
    deal = {};
}
static void enter(Phase phase, const char *reason) {
    deal.phase = phase;
    deal.elapsed = deal.probe = 0;
    char line[160];
    snprintf(line, sizeof line, "NPC release: %s amount=%d.", reason, deal.amount);
    logLine(line);
    if (phase == Phase::Idle) stop();
}
static bool occupant(Entity car, Entity npc) {
    return alive(npc) && npc != PLAYER::PLAYER_PED_ID() && !PED::IS_PED_A_PLAYER(npc) &&
           VEHICLE::GET_DRIVER_OF_VEHICLE(car) == npc && !IS_ENTITY_DEAD(npc) &&
           !game::invoke<BOOL>(vise::natives::ENTITY::IS_ENTITY_A_MISSION_ENTITY, npc);
}
static float footDistance(Entity player, Entity truck) {
    const auto p = point(player), t = point(truck);
    const float dx = p.x - t.x, dy = p.y - t.y, dz = p.z - t.z;
    return dx*dx + dy*dy + dz*dz;
}
constexpr float footRange = 12.f * 12.f;
static bool eligible(const Cargo &load, Entity truck) {
    return load.scoopDriver.valid() && !load.offerSeen && !load.mount.active &&
           securedForSlide(truck, load) && !transport::mission::usesCarrier(truck) &&
           occupant(load.car, load.scoopDriver);
}
static VehicleState *candidate(Entity driver, Entity player) {
    if (driver.valid()) {
        auto *v = findVehicle(driver);
        return v && eligible(v->cargo, driver) ? v : nullptr;
    }
    // The player may already be out before the game confirms the latch.
    VehicleState *nearest = nullptr;
    float best = footRange;
    for (auto &v : vehicleStates) {
        if (!v.cargo.scoopDriver.valid() || v.cargo.offerSeen || !eligible(v.cargo, v.entity)) continue;
        if (!PED::IS_PED_ON_FOOT(player)) return nullptr;
        const float distance = footDistance(player, v.entity);
        if (distance < best && !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(v.entity))) {
            nearest = &v;
            best = distance;
        }
    }
    return nearest;
}
// Called only with a fresh, unpaid snapshot from the previous generation.
// The old price proves there was an offer. Requote using the current table.
static bool restoreUnpaid(Entity truck, Entity car, Entity npc, Entity player,
                          uint64_t truckKey, uint64_t carKey, int amount) {
    if (restored || deal.phase != Phase::Idle || amount <= 0 ||
        npcPayment::payment.state != npcPayment::State::Idle ||
        !truckKey || !carKey || !same(truck, truckKey) || !same(car, carKey) ||
        player != PLAYER::PLAYER_PED_ID() || !alive(player) || IS_ENTITY_DEAD(player) ||
        IS_ENTITY_DEAD(truck) || IS_ENTITY_DEAD(car) || !occupant(car, npc) ||
        !carrier(truck) || !transporter(truck) || trackedModel(carKey) ||
        !nativeLink(truck, car) || transport::mission::usesCarrier(truck) ||
        hasDeckObject(truck)) return false;
    if (driven() != truck && (!PED::IS_PED_ON_FOOT(player) ||
        !(footDistance(player, truck) < footRange) || alive(VEHICLE::GET_DRIVER_OF_VEHICLE(truck))))
        return false;
    auto &v = trackVehicle(truck);
    auto &load = v.cargo;
    if (v.key != truckKey || v.steel.mode != Idle || load.offerSeen ||
        (load.scoopDriver.valid() && load.scoopDriver != npc)) return false;
    if (!load.car.valid()) {
        const auto &spec = largeCarrier(truckKey) ? largeBed : standardBed;
        PoseView view{};
        Pose base{};
        if (v.deck.active()) base = v.deck.parts[0].rest;
        else {
            if (!view.bind(truck)) return false;
            const int slot = view.slot(GET_ENTITY_BONE_INDEX_BY_NAME(truck, spec.bone));
            if (slot < 0 || !PoseView::read(view.modelPose(slot), base)) return false;
        }
        if (!isfinite(base.p.z)) return false;
        recoverDeckLoad(load, truck, car, base.p.z + spec.slotZ);
    }
    if (load.car != car || load.model != carKey || load.truckKey != truckKey ||
        load.mount.active || !securedForSlide(truck, load)) return false;
    load.scoopDriver = npc;
    restored = true;
    deal = {Phase::Waiting, truck, car, npc, player, truckKey, carKey};
    logLine("NPC release: restored unpaid offer, checking current price.");
    return true;
}
static bool supported(const DeckPreview &deck) {
    auto good = [](const DeckSurface &s) {
        return s.enabled && s.verified && same(s.sheet, Steel);
    };
    return deck.active() && !deck.busy() && !deck.waitingRig && !deck.pins.aligning() &&
           deck.lowered.mode == Ready && good(deck.support) &&
           (!deck.spec.supportOffset || good(deck.rightSupport));
}
// Sample the road behind the lip with the departing car excluded. A vehicle,
// pedestrian, step or drop here must stop automatic unloading.
static bool clearRoad(const DeckPreview &deck) {
    alignas(16) V lo{}, hi{};
    bounds(deal.carKey, lo, hi);
    const float length = hi.y - lo.y, side = (hi.x - lo.x) * .4f;
    if (!(length > 2.f && length < 8.f && side > .25f && side < 2.f)) return false;
    V lip = point(deck.support.sheet, DeckSurface::toeY, -.0625f - deck.lowered.supportX);
    const V origin = point(deal.truck), front = point(deal.truck, 1);
    const float x = front.x - origin.x, y = front.y - origin.y;
    for (float lateral : {0.f, -side, side}) {
        float previous = lip.z;
        for (float distance = .85f; distance < length + 1.8f; distance += 1.5f) {
            const V at{lip.x - distance*x + lateral*y, lip.y - distance*y - lateral*x, previous};
            const auto hit = verticalHit(at, deal.truck, deal.car, true, 1.7f);
            if (hit.entity.valid() || !(fabsf(hit.z - previous) < .60f)) return false;
            previous = hit.z;
        }
    }
    return true;
}
static void leave(const DeckPreview &deck, float dt, float heading) {
    const V p = relative(deck.support.sheet, deal.car);
    alignas(16) V lo{}, hi{};
    bounds(deal.carKey, lo, hi);
    const float inner = heading > 0 ? hi.y : -lo.y;
    if (!(inner > 0 && inner < 7.f) || deal.elapsed > 9.f)
        return enter(Phase::Idle, "departure timed out");
    if (p.y + inner < DeckSurface::toeY - .45f)
        return enter(Phase::Idle, "car cleared ramp");
    if (!(fabsf(p.x + .0625f + deck.lowered.supportX) < 1.6f &&
          p.y < 3.5f && fabsf(p.z) < 3.f) || IS_ENTITY_ATTACHED(deal.car))
        return enter(Phase::Idle, "departure interrupted");
    // No persistent AI task or handbrake survives a driver change, hot
    // unload or a vehicle leaving the ramp. A backwards load exits nose first.
    deal.speed = fminf(1.65f, deal.speed + 2.f * dt);
    game::invoke<void>(vise::natives::VEHICLE::SET_VEHICLE_STEER_BIAS, deal.car, 0.f);
    game::invoke<void>(vise::natives::VEHICLE::SET_VEHICLE_FORWARD_SPEED, deal.car,
                        heading > 0 ? -deal.speed : deal.speed, false);
}
static void settle(float dt) {
    const auto result = npcPayment::tick(dt);
    if (result == npcPayment::Result::Pending) return;
    if (result != npcPayment::Result::Paid) return enter(Phase::Idle, "payment not confirmed");
    enter(Phase::Paid, "BuckMe confirmed");
}
static void tick(float dt, Entity driver, bool focus) {
    auto &d = deal;
    focusOwned = false;
    if (guardRelease && focus) guardEntry(false);
    else guardRelease = false;
    if (d.phase == Phase::Idle) {
        if (!focus) return;
        const Entity player = PLAYER::PLAYER_PED_ID();
        auto *v = candidate(driver, player);
        if (!v) return;
        auto &load = v->cargo;
        d = {Phase::Waiting, v->entity, load.car, load.scoopDriver, player,
             load.truckKey, load.model};
    }
    auto *v = findVehicle(d.truck);
    if (!v || !same(d.truck, d.truckKey) || !same(d.car, d.carKey) ||
        PLAYER::PLAYER_PED_ID() != d.player || !alive(d.player) || IS_ENTITY_DEAD(d.player) ||
        !occupant(d.car, d.npc) ||
        transport::mission::usesCarrier(d.truck) || IS_ENTITY_DEAD(d.car) || IS_ENTITY_DEAD(d.truck))
        return enter(Phase::Idle, "vehicle or occupant changed");
    auto &load = v->cargo;
    auto &deck = v->deck;
    if (d.phase < Phase::Detaching &&
        (load.car != d.car || load.scoopDriver != d.npc || !securedForSlide(d.truck, load)))
        return enter(Phase::Idle, "lost attachment");
    if (d.phase >= Phase::Detaching && load.car.valid() && load.car != d.car)
        return enter(Phase::Idle, "new load");
    // A submitted payment only polls the balance. Finish that readback even
    // if the exit becomes blocked. Check the road again before unhooking.
    if (d.phase == Phase::Paying && npcPayment::payment.state == npcPayment::State::Submitted)
        return settle(dt);
    if (!focus) {
        npcPrompt::clear();
        return;
    }
    if (driver != d.truck) {
        if (driver.valid() || !(footDistance(d.player, d.truck) < footRange))
            return enter(Phase::Idle, "left carrier");
        // While dismounting, the game can report neither a driver nor an
        // on-foot ped. Keep the quote, but do not consume an interaction.
        if (!PED::IS_PED_ON_FOOT(d.player)) {
            npcPrompt::clear();
            const auto vehicle = PED::GET_VEHICLE_PED_IS_USING(d.player, false);
            if (vehicle.valid() && vehicle != d.truck) return stop();
            return;
        }
        if (alive(VEHICLE::GET_DRIVER_OF_VEHICLE(d.truck)))
            return enter(Phase::Idle, "another carrier driver");
    }
    d.elapsed += dt;
    if (d.phase == Phase::Waiting) {
        if (d.elapsed < 3.f) return;
        d.amount = npcPayment::quote(d.car);
        if (d.amount <= 0) {
            load.offerSeen = true;
            return enter(Phase::Idle, "no verified sale price");
        }
        enter(Phase::Offer, "offered");
    }
    const bool stationary = parked(d.truck);
    if (d.phase == Phase::Offer) {
        const bool canAccept = stationary && v->steel.mode == Idle && !deck.busy() &&
                               !deck.waitingRig && !deck.pins.aligning();
#ifdef MULE_TEST
        const bool active = canAccept && npcPrompt::focused(d.npc);
        const bool accepted = testAccept && active;
#else
        const bool accepted = npcPrompt::offer(d.npc, d.amount, canAccept, dt);
        const bool active = npcPrompt::current.option > 0;
#endif
        if (accepted || active) guardEntry(accepted);
        if (!accepted) return;
        npcPrompt::clear();
        enter(Phase::Lowering, "accepted, lowering deck");
        if (!deck.active()) deck.toggle(d.truck, v->steel, load, true, true);
        if (!deck.active()) return enter(Phase::Idle, "could not lower deck");
    }
    if (!deck.active() || deck.closing || d.elapsed > 15.f)
        return enter(Phase::Idle, "deck unavailable or timeout");
    const float heading = cosf(GET_ENTITY_HEADING(d.car) - GET_ENTITY_HEADING(d.truck));
    if (!stationary || !supported(deck) || !(fabsf(heading) > .90f)) {
        if (d.phase >= Phase::Detaching)
            return enter(Phase::Idle, "departure unsafe");
        return;
    }
    if ((d.probe -= dt) <= 0.f) {
        d.blocked = !clearRoad(deck);
        if (d.blocked && d.phase >= Phase::Detaching)
            return enter(Phase::Idle, "departure blocked");
        d.probe = .20f;
    }
    if (d.blocked) return;
    if (d.phase == Phase::Lowering) {
        if (!npcPayment::begin(d.amount)) return enter(Phase::Idle, "bank unavailable");
        load.offerSeen = true;
        return enter(Phase::Paying, "payment requested");
    }
    if (d.phase == Phase::Paying) return settle(dt);
    if (d.phase == Phase::Paid) {
        load.mount.releasing = true;
        load.timeout = 1.f;
        load.wait = 0;
        game::invoke<void>(vise::natives::VEHICLE::_DETACH_VEHICLE_FROM_ANY_CARRIER, d.car);
        monitor(0.f, deck.lowered, load, true);
        return enter(Phase::Detaching, "native unhook requested");
    }
    if (d.phase == Phase::Detaching) {
        if (d.elapsed > 2.f) return enter(Phase::Idle, "unhook not confirmed");
        if (load.car.valid() || nativeLink(d.truck, d.car) || IS_ENTITY_ATTACHED(d.car)) return;
        enter(Phase::Leaving, "unhook confirmed, departing");
    }
    if (d.phase == Phase::Leaving)
        leave(deck, dt, heading);
}
} // namespace npcRelease
