// Loose objects use their own attachment. The native vehicle slot and
// factory fitted cargo are owned by the game.
namespace objectCargo {
namespace native = vise::natives::ENTITY;
struct Type {
    uint64_t model;
    const char *name;
};
constexpr Type types[] = {
    {0xe6c230a9527076a7ull, "wood crate"},
    {0x6b147f8a2361efa9ull, "palletized crates"},
    {0x4111fb4f81db9113ull, "cement bags"},
    {0x0fc815fcddfbe1adull, "empty pallet"},
    {0x594066c8ae7fec66ull, "metal barrel"},
    {0x132e2bf3c9dd250dull, "short container"},
    {0x64f18c912125cf84ull, "portable generator"},
};
static bool dimensions(uint64_t model, V &lo, V &hi) {
    bounds(model, lo, hi);
    return std::isfinite(lo.x + lo.y + lo.z + hi.x + hi.y + hi.z) &&
           hi.x > lo.x && hi.y > lo.y && hi.z > lo.z;
}

#ifdef MULE_TEST
static bool fits(const DeckSpec &spec, V pivot, V lo, V hi, V &home) {
    const float width = hi.x - lo.x, depth = hi.y - lo.y, height = hi.z - lo.z;
    const float rear = pivot.y + spec.lip + .12f, front = pivot.y + spec.hook - .18f;
    if (!(width > .1f && width <= 2 * spec.width - .16f &&
          depth > .1f && depth <= front - rear && height > .05f && height <= 3.f))
        return false;
    home = {pivot.x - (lo.x + hi.x) * .5f, (rear + front - lo.y - hi.y) * .5f,
            pivot.z + spec.slotZ - lo.z + .03f};
    return true;
}

#endif
// Apply the sliding bed's pitch to the cargo's original basis. The native
// expects ZXY Euler angles. Forward cross up supplies the third axis.
static V attachmentRotation(const ObjectCargo &load) {
    const float s = sinf(load.pitch), c = cosf(load.pitch);
    const V f = load.forward, u = load.up;
    const float rightY = f.z * u.x - f.x * u.z;
    const float rightZ = f.x * u.y - f.y * u.x;
    return {asinf(std::clamp(s * f.y + c * f.z, -1.f, 1.f)),
            atan2f(-s * rightY - c * rightZ, s * u.y + c * u.z),
            atan2f(-f.x, c * f.y - s * f.z)};
}
static void attach(const ObjectCargo &load, Entity truck) {
    game::invoke<void>(native::ATTACH_ENTITY_TO_ENTITY, load.object, truck, -1, load.offset,
                       attachmentRotation(load), false, false, false, false, 2);
}

static void discard(Entity object) {
    alignas(16) Entity owned = object;
    OBJECT::DELETE_OBJECT((Any)&owned);
}
} // namespace objectCargo

void ObjectCargo::updatePose(Entity truck, V pivot, float progress, float tilt, const DeckSpec &spec) {
    if (!confirmed || !linked(truck))
        return;
    Pose rest{};
    rest.p = home;
    rest.q._w = 1;
    const Pose pose = roll(rest, pivot, progress, tilt, spec);
    const float angle = 2 * asinf(pose.q.x);
    if (DeckContact::separation(offset, pose.p) < .001f && fabsf(pitch - angle) < .001f)
        return;
    offset = pose.p;
    pitch = angle;
    objectCargo::attach(*this, truck);
}

void ObjectCargo::monitor(Entity truck, float dt) {
    if (!object.valid())
        return;
    deadline -= dt;
    if ((check -= dt) > 0)
        return;
    check = .12f;
    if (linked(truck)) {
        if (DeckContact::separation(offset, relative(truck, object)) < .20f) {
            if (!confirmed)
                logLine("Cargo: object secured to the carrier.");
            confirmed = true;
            warned = false;
            deadline = 1.5f;
            return;
        }
        if (deadline > 0 && spawnedByMod) {
            game::invoke<void>(objectCargo::native::DETACH_ENTITY, object, false, false);
            objectCargo::attach(*this, truck);
            return;
        }
        // Retain the owned object for a manual unload if the attachment
        // exists but the game keeps the old offset.
        if (!warned)
            logLine("Cargo: attachment still holds, but the position did not match. Unload while stationary.");
        warned = true;
        check = 1.f;
        return;
    }
    if (deadline > 0)
        return;
    if (!confirmed && spawnedByMod && same(object, model) && !IS_ENTITY_ATTACHED(object))
        objectCargo::discard(object);
    logLine(confirmed ? "Cargo: attachment lost." : "Cargo: the game refused the object attachment.");
    *this = {};
}

namespace objectCargo {
#ifdef MULE_TEST
static bool freeUnloadSite(Entity truck, V lo, V hi, V &destination) {
    alignas(16) V truckLo{}, truckHi{};
    bounds(model(truck), truckLo, truckHi);
    if (!std::isfinite(truckLo.y) || truckLo.y > -2.f || truckLo.y < -10.f)
        return false;
    float width = hi.x - lo.x, depth = hi.y - lo.y;
    const float y = std::min(truckLo.y, carrierRear(truck, model(truck))) - .95f - depth * .5f;
    const float radius = hypotf(width, depth) * .5f + .15f;
    const float centerY = y - (lo.y + hi.y) * .5f;
    for (float side : {0.f, -3.7f, 3.7f}) {
        const float centerX = side - (lo.x + hi.x) * .5f;
        V center = point(truck, y, side);
        const float floor = DeckContact::height(center, truck);
        if (!std::isfinite(floor))
            continue;
        bool level = true;
        for (float x : {lo.x, hi.x}) {
            for (float edge : {lo.y, hi.y}) {
                const float z = DeckContact::height(point(truck, centerY + edge, centerX + x), truck);
                level &= std::isfinite(z) && fabsf(z - floor) < .12f;
            }
        }
        center.z = floor + std::max(.25f, (hi.z - lo.z) * .5f);
        if (!level || MISC::IS_POSITION_OCCUPIED(center, radius, false, true, true, true, false, truck, false))
            continue;
        destination = point(truck, centerY, centerX);
        destination.z = floor - lo.z + .08f;
        return true;
    }
    return false;
}

static void unload(VehicleState &state) {
    auto &load = state.objectCargo;
    if (!load.linked(state.entity))
        return logLine("Cargo: no attached object to unload.");
    alignas(16) V lo{}, hi{};
    V destination{};
    if (!dimensions(load.model, lo, hi) || !freeUnloadSite(state.entity, lo, hi, destination))
        return logLine("Cargo: no level, clear unload space behind the truck.");
    const auto object = load.object;
    game::invoke<void>(native::DETACH_ENTITY, object, true, true);
    if (IS_ENTITY_ATTACHED(object))
        return logLine("Cargo: release is not confirmed.");
    SET_ENTITY_COORDS_NO_OFFSET(object, destination, false, false, false, 0);
    SET_ENTITY_ROTATION(object, {0, 0, GET_ENTITY_HEADING(state.entity)}, 2, false);
    SET_ENTITY_COLLISION(object, true, true, false);
    alignas(16) Entity released = object;
    game::invoke<void>(native::SET_OBJECT_AS_NO_LONGER_NEEDED, &released);
    load = {};
    logLine("Cargo: object unloaded behind the truck.");
}

static void load(VehicleState &state, const Type &type) {
    const Entity truck = state.entity;
    if (!carrierAccess::canAcceptCargo(truck))
        return logLine("Cargo: an empty stowed bed is required.");
    DeckSpec spec = largeCarrier(state.key) ? largeBed : standardBed;
    PoseView rig{};
    Pose deck{};
    alignas(16) V lo{}, hi{};
    V home{};
    if (!rig.bind(truck) || !fittedDeckPose(rig, truck, spec, deck) ||
        !dimensions(type.model, lo, hi) || !fits(spec, deck.p, lo, hi, home))
        return logLine("Cargo: this object does not fit the verified bed.");
    V staging = point(truck, home.y, home.x, home.z);
    staging.z += .12f;
    Entity object{};
    if (!spawnObject(type.model, staging, &object) || !same(object, type.model))
        return;
    if (!same(truck, state.key) || driven() != truck || !parked(truck) ||
        DeckContact::separation(point(truck, home.y, home.x, home.z), staging) > .35f) {
        discard(object);
        return logLine("Cargo: truck moved during loading.");
    }
    state.objectCargo = {object, type.model, home, home, 0, 1.5f};
    state.objectCargo.spawnedByMod = true;
    attach(state.objectCargo, truck);
    char line[96];
    snprintf(line, sizeof line, "Cargo: loading %s.", type.name);
    logLine(line);
}
#endif
} // namespace objectCargo

#ifdef MULE_TEST
[[maybe_unused]] static void controlObjectCargo(int choice) {
    const Entity truck = driven();
    if (!truck.valid() || !parked(truck) || !transporter(truck))
        return;
    auto &state = trackVehicle(truck);
    if (state.deck.active() || state.steel.mode != Idle)
        return logLine("Cargo: stow the bed and external ramp before loading or unloading.");
    if (!choice)
        return objectCargo::unload(state);
    if (choice > 0 && choice <= static_cast<int>(sizeof objectCargo::types / sizeof *objectCargo::types))
        objectCargo::load(state, objectCargo::types[choice - 1]);
}

#endif
