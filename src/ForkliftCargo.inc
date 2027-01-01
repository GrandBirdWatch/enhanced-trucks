namespace forkliftCargo {
constexpr uint64_t Lifta = 0x1e24e10baa8f013aull;
constexpr uint64_t Pallet = objectCargo::types[1].model;
constexpr int World = 1, Vehicles = 2, Objects = 16;

static V subtract(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
static V local(Entity vehicle, V at) { return GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(vehicle, at); }

static Hit probe(V at, float above, float below, Entity ignore, int mask) {
    V a = at, b = at;
    a.z += above;
    b.z -= below;
    const int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, mask, ignore, 7);
    alignas(16) V hitAt{}, normal{};
    alignas(16) Entity hit{};
    alignas(16) int touched[4]{};
    if (ray && SHAPETEST::GET_SHAPE_TEST_RESULT(ray, (Any)touched, (Any)&hitAt, (Any)&normal,
                                               (Any)&hit, false) == 2 &&
        touched[0] && hitAt.z >= b.z && hitAt.z <= a.z)
        return {hitAt.z, false, hit};
    return {NAN, false, {}};
}

struct PalletPose {
    Entity object;
    alignas(16) V lo{}, hi{};
    bool read() { return same(object, Pallet) && objectCargo::dimensions(Pallet, lo, hi); }
    V bottom(float x = .5f, float y = .5f) const {
        return point(object, lo.y + (hi.y - lo.y) * y, lo.x + (hi.x - lo.x) * x, lo.z);
    }
};

static Entity findPallet(Entity forklift) {
    alignas(16) V lo{}, hi{};
    if (!objectCargo::dimensions(Lifta, lo, hi))
        return {};
    Entity found{};
    for (float y : {hi.y - .45f, hi.y + .12f, hi.y + .70f, hi.y + 1.28f}) {
        Entity hit = probe(point(forklift, y), 3.2f, 1.5f, forklift, Objects).entity;
        if (!same(hit, Pallet))
            continue;
        if (found.valid() && hit != found)
            return {};
        found = hit;
    }
    return found;
}

// The short rays contact the moving vehicle collision under two different
// sides of the pallet. The same vehicle has to support both sides.
static unsigned forkContacts(const PalletPose &pallet, Entity forklift, Entity truck = {}) {
    V center = pallet.bottom();
    V at = local(forklift, center);
    if (!(fabsf(at.x) < .65f && at.y > .55f && at.y < 4.f))
        return 0;
    unsigned contacts = 0, side = 1;
    for (float x : {-.31f, .31f}) {
        for (float y : {-.17f, .17f}) {
            V sample = point(forklift, at.y + y, at.x + x, at.z);
            if (probe(sample, .14f, truck.valid() ? .045f : .12f, truck, Vehicles).entity == forklift) {
                contacts |= side;
                break;
            }
        }
        side <<= 1;
    }
    return contacts;
}

static bool stowedAndParked(Entity truck) {
    return alive(truck) && carrierModel(model(truck)) && parked(truck) &&
           !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(truck)) && carrierAccess::deckState(truck).stowed;
}

static Entity landedDeck(const PalletPose &pallet) {
    const Entity truck = probe(pallet.bottom(), .08f, .14f, pallet.object, World | Vehicles | Objects).entity;
    if (!stowedAndParked(truck) || hasDeckObject(truck))
        return {};
    const auto *known = cargoFor(truck);
    if (known && known->car.valid())
        return {};
    DeckSpec spec = largeCarrier(model(truck)) ? largeBed : standardBed;
    PoseView rig{};
    Pose deck{};
    if (!rig.bind(truck) || !fittedDeckPose(rig, truck, spec, deck))
        return {};
    for (float x : {0.f, 1.f}) {
        for (float y : {0.f, 1.f}) {
            const V edge = local(truck, pallet.bottom(x, y));
            if (!(fabsf(edge.x - deck.p.x) < spec.width - .07f &&
                  edge.y > deck.p.y + spec.lip + .08f && edge.y < deck.p.y + spec.hook - .16f &&
                  fabsf(edge.z - deck.p.z - spec.slotZ) < .13f))
                return {};
            if (probe(pallet.bottom(.10f + x * .80f, .10f + y * .80f), .08f, .14f,
                      pallet.object, World | Vehicles | Objects).entity != truck)
                return {};
        }
    }
    return truck;
}

static bool secure(const PalletPose &pallet, Entity truck) {
    const Entity object = pallet.object;
    Entity existing{};
    if (!canRollDeck(truck, {}, {}, &existing, false, object) || existing.valid())
        return false;
    const V home = relative(truck, object);
    ObjectCargo load{object, Pallet, home, home, 0, 1.5f};
    load.forward = subtract(local(truck, point(object, 1)), home);
    load.up = subtract(local(truck, point(object, 0, 0, 1)), home);
    if (!(load.up.z > .95f && std::isfinite(load.forward.x + load.forward.y + load.forward.z +
                                            load.up.x + load.up.y)))
        return false;
    trackVehicle(truck).objectCargo = load;
    objectCargo::attach(load, truck);
    return true;
}

static bool canRelease(Entity forklift, const VehicleState &state) {
    const auto &load = state.objectCargo;
    if (!load.confirmed || load.model != Pallet || !alive(state.entity) || !parked(forklift) ||
        DeckContact::separation(point(forklift), point(state.entity)) > 8.f ||
        !load.linked(state.entity) || !stowedAndParked(state.entity))
        return false;
    PalletPose pallet{load.object};
    return pallet.read() && forkContacts(pallet, forklift, state.entity) == 3;
}

static bool release(Entity forklift, VehicleState &state) {
    if (!canRelease(forklift, state))
        return false;
    const Entity object = state.objectCargo.object;
    game::invoke<void>(objectCargo::native::DETACH_ENTITY, object, true, true);
    if (state.objectCargo.linked(state.entity))
        return false;
    state.objectCargo = {};
    logLine("Cargo: carrier released the pallet to the Lifta.");
    return true;
}

struct Handling {
    Entity forklift{}, candidate{}, landing{}, releaseTruck{}, releaseObject{};
    Entity released{};
    V resting{}, releasedAt{};
    bool tried{};
    float elapsed{}, stable{};
    NativePrompt unloadPrompt{};

    void reset() {
        unloadPrompt.hide();
        *this = {};
    }

    void observe(Entity object, float dt) {
        PalletPose pallet{object};
        Entity truck{};
        V bottom{};
        // This path observes placement only. The game owns lifting,
        // transport and contact until the pallet is resting on the bed.
        if (pallet.read() && parked(object) && !IS_ENTITY_ATTACHED(object) &&
            game::invoke<BOOL>(objectCargo::native::DOES_ENTITY_HAVE_PHYSICS, object)) {
            bottom = pallet.bottom();
            if (object != released || DeckContact::separation(bottom, releasedAt) > .35f) {
                truck = landedDeck(pallet);
                if (truck.valid() && forkContacts(pallet, forklift))
                    truck = {};
            }
        }
        if (!truck.valid() || truck != landing || object != candidate ||
            DeckContact::separation(resting, bottom) > .03f) {
            landing = truck;
            candidate = truck.valid() ? object : Entity{};
            resting = bottom;
            stable = 0;
            tried = false;
            return;
        }
        stable += dt;
        if (stable < .40f || tried)
            return;
        tried = true;
        if (secure(pallet, truck))
            candidate = landing = {};
    }

    void tick(Entity active, float dt) {
        if (!same(active, Lifta)) {
            if (forklift.valid())
                reset();
            return;
        }
        if (active != forklift)
            reset();
        forklift = active;
        elapsed += dt;
        if (elapsed >= .10f) {
            const Entity previous = releaseObject;
            releaseTruck = releaseObject = {};
            for (const auto &state : vehicleStates) {
                if (canRelease(forklift, state)) {
                    releaseTruck = state.entity;
                    releaseObject = state.objectCargo.object;
                    break;
                }
            }
            if (previous != releaseObject && unloadPrompt.truck.valid())
                unloadPrompt.hide();
            if (!releaseTruck.valid()) {
                const bool nearby = same(candidate, Pallet) &&
                                    DeckContact::separation(point(forklift), point(candidate)) < 5.f;
                observe(nearby ? candidate : findPallet(forklift), elapsed);
            } else
                observe({}, elapsed);
            elapsed = 0;
        }
        if (!releaseTruck.valid()) {
            if (unloadPrompt.truck.valid())
                unloadPrompt.hide();
            return;
        }
        unloadPrompt.show(false, forklift, false, dt, Station::Forklift);
        if (!unloadPrompt.pressed)
            return;
        unloadPrompt.hide();
        auto *state = findVehicle(releaseTruck);
        if (state && state->objectCargo.object == releaseObject && release(forklift, *state)) {
            PalletPose pallet{releaseObject};
            if (pallet.read()) {
                released = releaseObject;
                releasedAt = pallet.bottom();
            }
            candidate = landing = releaseTruck = releaseObject = {};
            stable = 0;
        }
    }
};

#ifndef MULE_TEST
static Handling handling{};

#endif
} // namespace forkliftCargo
