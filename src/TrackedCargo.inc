// Hold only the child out of the simulation. Freezing its world position
// would fight the moving carrier. The support sheet has its own pair filter
// in DeckSurface::update; steel.plate is the separate external ramp.
static void isolateTracks(Cargo &load, bool refreshed = false) {
    auto &m = load.mount;
    const auto *state = findVehicle(load.truck);
    SET_ENTITY_NO_COLLISION_ENTITY(load.car, load.truck, true);
    if (state && same(state->steel.plate, Steel))
        SET_ENTITY_NO_COLLISION_ENTITY(load.car, state->steel.plate, true);

    // Leave the parked, empty cab detectable for the game's entry action.
    // Its dynamics and the truck contact stay suppressed until detachment.
    const bool travelling = (state && state->deck.busy()) || !parked(load.truck);
    const bool off = travelling || alive(VEHICLE::GET_DRIVER_OF_VEHICLE(load.car));
    const bool check = !m.isolated || refreshed || load.wait <= 0;
    bool changed = false;
    if (m.restoreCollision && (check || off != m.collisionOff)) {
        if (bool(GET_ENTITY_COLLISION_DISABLED(load.car)) != off) {
            SET_ENTITY_COLLISION(load.car, !off, !off, false);
            changed = true;
        }
        m.collisionOff = off;
    }
    if (m.restoreDynamics && (check || changed)) {
        if (changed || !m.isolated || !game::invoke<bool>(vise::natives::ENTITY::IS_ENTITY_STATIC, load.car))
            game::invoke<void>(vise::natives::ENTITY::SET_ENTITY_DYNAMIC, load.car, false);
    }
    if (!m.isolated)
        logLine("Tracks: cargo physics isolated.");
    m.isolated = true;
}

static void recoverTrackMount(Cargo &load) {
    auto &m = load.mount;
    m.active = m.restoreDynamics = m.restoreCollision = true;
    m.home = m.offset = relative(load.truck, load.car);
    m.reverse = cosf(GET_ENTITY_HEADING(load.car) - GET_ENTITY_HEADING(load.truck)) < 0;
    load.timeout = 1.5f;
    isolateTracks(load);
    logLine("Tracks: recovered rigid load on stowed bed.");
}

static void restoreTrackPhysics(Cargo &load) {
    auto &m = load.mount;
    if (!m.active || !m.isolated || !same(load.car, load.model))
        return;
    if (m.restoreCollision && GET_ENTITY_COLLISION_DISABLED(load.car))
        SET_ENTITY_COLLISION(load.car, true, true, false);
    if (m.restoreDynamics) {
        game::invoke<void>(vise::natives::ENTITY::SET_ENTITY_DYNAMIC, load.car, true);
        PHYSICS::ACTIVATE_PHYSICS(load.car);
    }
    m.isolated = m.collisionOff = false;
    logLine("Tracks: cargo physics restored.");
}

// The sliding bed is animated at draw time. Attach to the truck root and
// apply the same translation and pitch as the deck in truck-local space.
static void attachTracks(Cargo &load) {
    const auto &m = load.mount;
    V rotation{m.reverse ? -m.pitch : m.pitch, 0, m.reverse ? 3.14159265f : 0.f};
    game::invoke<void>(vise::natives::ENTITY::ATTACH_ENTITY_TO_ENTITY, load.car, load.truck, -1,
                       m.offset, rotation, false, false, false, false, 2);
    if (IS_ENTITY_ATTACHED_TO_ENTITY(load.car, load.truck))
        isolateTracks(load, true);
}

static void followDeck(Cargo &load, V pivot, float progress, float tilt, const DeckSpec &spec) {
    auto &m = load.mount;
    Pose base{};
    base.p = m.home;
    base.q._w = 1;
    const Pose target = roll(base, pivot, progress, tilt, spec);
    float pitch = 2.f * asinf(target.q.x);
    if (DeckContact::separation(m.offset, target.p) < .0005f && fabsf(m.pitch - pitch) < .0001f)
        return;
    if (!connected(load))
        return;
    m.offset = target.p;
    m.pitch = pitch;
    attachTracks(load);
}

static void lockTracks(Ramp &ramp, Cargo &load, Entity car, float height, bool reverse, bool sliding) {
    const uint64_t key = model(car);
    TrackMount mount{};
    mount.active = true;
    mount.reverse = reverse;
    if (sliding) {
        auto *state = findVehicle(ramp.truck);
        if (!state || !state->deck.active())
            return;
        const auto &deck = state->deck;
        V pivot = deck.parts[0].rest.p;
        alignas(16) V lo{}, hi{};
        bounds(key, lo, hi);
        float length = hi.y - lo.y;
        float direction = reverse ? -1.f : 1.f;
        if (!(length > 1 && length < 16 && fabsf(lo.x + hi.x) < 2.f)) {
            ramp.blocked = car;
            return logLine("Tracks: invalid vehicle bounds.");
        }
        V center = CarrierPins::correction({}, length * .5f, pivot, deck.spec);
        mount.home = {center.x - direction * (lo.x + hi.x) * .5f,
                      center.y - direction * (lo.y + hi.y) * .5f, ramp.bed + height};
        Pose base{};
        base.p = mount.home;
        mount.pitch = deck.contact.tilt;
        mount.offset = roll(base, pivot, 1, mount.pitch, deck.spec).p;
    } else {
        mount.home = mount.offset = relative(ramp.truck, car);
    }
    mount.restoreCollision = !GET_ENTITY_COLLISION_DISABLED(car);
    mount.restoreDynamics = !game::invoke<bool>(vise::natives::ENTITY::IS_ENTITY_STATIC, car);
    load = {ramp.truck, car, key, ramp.bed, .12f, 1.5f, false, ramp.key, {}, mount};
    attachTracks(load);
    logLine("Tracks: requesting rigid deck lock.");
}

static void monitorTracks(float dt, Ramp &ramp, Cargo &load) {
    auto &m = load.mount;
    load.timeout -= dt;
    load.wait -= dt;
    m.repairDelay = fmaxf(0.f, m.repairDelay - dt);
    bool valid = same(load.truck, load.truckKey) && same(load.car, load.model);
    bool linked = valid && IS_ENTITY_ATTACHED_TO_ENTITY(load.car, load.truck);
    if (linked)
        isolateTracks(load);
    if (linked && load.wait > 0)
        return;
    load.wait = .12f;
    if (linked && m.releasing) {
        if (load.timeout <= 0) {
            m.releasing = false;
            logLine("Tracks: release not confirmed. Retry D-pad right when stopped.");
        }
        return;
    }
    if (linked) {
        // World transforms can be sampled on different physics ticks.
        // Never break a verified link to correct a moving-frame discrepancy.
        const auto *state = findVehicle(load.truck);
        if (load.confirmed && (!parked(load.truck) || (state && state->deck.busy()))) {
            m.repairDelay = .35f;
            return;
        }
        float drift = DeckContact::separation(m.offset, relative(load.truck, load.car));
        if (drift < .15f) {
            if (!load.confirmed)
                logLine("Tracks: rigid lock verified. Use D-pad right in the tracked vehicle to release.");
            load.confirmed = true;
            load.timeout = 1.5f;
            return;
        }
        if (load.confirmed || load.timeout > 0) {
            if (m.repairDelay <= 0) {
                m.repairDelay = .75f;
                attachTracks(load);
            }
            return;
        }
        game::invoke<void>(vise::natives::ENTITY::DETACH_ENTITY, load.car, true, true);
        if (IS_ENTITY_ATTACHED_TO_ENTITY(load.car, load.truck)) {
            m.releasing = true;
            load.timeout = 1.f;
            return;
        }
        logLine("Tracks: initial pose mismatch, cancelling lock.");
    } else if (valid && !m.isolated && !load.confirmed && !m.releasing && load.timeout > 0) {
        return;
    }
    restoreTrackPhysics(load);
    ramp.blocked = load.car;
    ramp.approaching = {};
    ramp.still = 0;
    logLine(m.releasing ? "Tracks: released." : "Tracks: rigid lock lost or refused.");
    load = {};
}

// Both displaying and consuming the unhook action require the same rigid
// attachment. The caller supplies driven(), never a passenger's vehicle.
static Entity trackReleaseTruck(Entity car) {
    if (!car.valid() || !trackedModel(model(car)))
        return {};
    Entity truck = cargoOwner(car);
    if (!truck.valid())
        truck = GET_ENTITY_ATTACHED_TO(car);
    if (!truck.valid() || !IS_ENTITY_ATTACHED_TO_ENTITY(car, truck) ||
        !carrier(truck) || !parked(truck) || !transporter(truck))
        return {};
    const auto *state = findVehicle(truck);
    if (state && (state->deck.busy() || (state->steel.mode != Idle && state->steel.mode != Ready &&
                                         state->steel.mode != Down)))
        return {};
    if (state && state->cargo.car.valid()) {
        const auto &load = state->cargo;
        if (load.car != car || !load.mount.active || !load.confirmed || load.mount.releasing)
            return {};
    } else if (!onCarrier(truck, car) || nativeLink(truck, car)) {
        // After a reload only a direct attachment on the stowed bed belongs to us.
        return {};
    }
    return truck;
}

static void trackControl() {
    const Entity car = driven();
    const Entity truck = trackReleaseTruck(car);
    if (!truck.valid())
        return;
    auto &load = trackVehicle(truck).cargo;
    if (!load.car.valid()) {
        // A stowed attachment can survive a VISE reload. Track it through
        // delayed detach too, so a late release still restores simulation.
        load = {truck, car, model(car), 0, 0, 0, true, model(truck)};
        recoverTrackMount(load);
    }
    load.mount.releasing = true;
    load.timeout = 1.f;
    load.wait = 0;
    game::invoke<void>(vise::natives::ENTITY::DETACH_ENTITY, car, true, true);
    if (!IS_ENTITY_ATTACHED_TO_ENTITY(car, truck))
        restoreTrackPhysics(load);
    logLine("Tracks: release requested from driver's seat.");
}

#ifndef MULE_TEST
// 1.0.2.1 carrier update (0x874850) selects this verb for the driver
// of the slot occupant. Its playeractions entry supplies INTERACT_VEH_UNHOOK,
// the controller glyph and the input. No HUD control registration or pad mask.
struct TrackUnhook {
    static constexpr Hash verb = 0x17493a6fu;
    static constexpr Hash control = 0x5d1bfa76u;
    NativePrompt action{};
    Entity car{};
    bool armed{};

    void clear() {
        if (car.valid()) {
            action.hide();
            car = {};
            armed = false;
        }
    }
    void update(Entity driver, float dt) {
        namespace player = vise::natives::PLAYER;
        const Entity truck = trackReleaseTruck(driver);
        if (!truck.valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
            CAM::IS_SCREEN_FADED_OUT() || MISC::GET_FRAME_TIME() <= 0.f)
            return clear();
        if (car != driver || action.truck != truck) {
            clear();
            car = driver;
            action.truck = truck;
        }

        bool completed = false;
        if (action.valid()) {
            if (!action.ready && game::invoke<bool>(player::_IS_INTERACTION_READY, action.id, false)) {
                action.ready = true;
                logLine("Tracks: carrier unhook interaction ready.");
            }
            completed = game::invoke<bool>(player::_GET_HAS_INTERACTION_BEEN_COMPLETED, action.id);
        } else if ((action.retry -= dt) <= 0) {
            // Zero offset targets the occupied vehicle itself. The second
            // flag uses the same action manager path as the carrier.
            const int id = game::invoke<int>(RegisterAction, verb, V{}, car, V{}, false, true, 0, false);
            action.id = id > 0 ? id : 0;
            action.ready = false;
            action.retry = 1.f;
            if (action.valid()) {
                game::invoke<void>(GrantAction, id);
                logLine("Tracks: requested carrier unhook on driver's vehicle.");
            } else {
                logLine("Tracks: carrier unhook interaction unavailable.");
            }
        }

        // Read only the game's vehicle-unhook control. Ignore a held button
        // across seat changes, focus changes and the initial lock.
        const bool down = PAD::IS_CONTROL_PRESSED(0, control);
        const bool pressed = PAD::IS_CONTROL_JUST_PRESSED(0, control);
        if (!armed) {
            armed = !down && !pressed && !completed;
            return;
        }
        if (completed || pressed) {
            clear();
            trackControl();
        }
    }
} trackUnhook;
#endif
