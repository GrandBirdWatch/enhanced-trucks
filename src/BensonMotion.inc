// 1.0.2.1 vehicle door interaction descriptor. The game resolves the lock
// bone and chooses its own clips when both action overrides are zero.
struct alignas(16) DoorTask {
    uint32_t flags{}, mode{}, action{}, variant{};
    Entity target{};
    V offset{};
    uint32_t bone{}, targetKind = 2;
    uint32_t reserved[10]{};
};
static_assert(sizeof(DoorTask) == 0x60 && offsetof(DoorTask, targetKind) == 0x34);
struct HoodMotion {
    static constexpr int door = 4;
    Entity truck{};
    float wait = 0;
    bool opening = false, native = false;
    static float ratio(Entity h) {
        if (!game::invoke<BOOL>(0x668E1BDBC2DA5019ull, h, door) ||
            VEHICLE::_IS_VEHICLE_DOOR_BROKEN(h, door))
            return -1;
        float t = game::invoke<float>(0x098A5D55219FEBD4ull, h, door);
        return isfinite(t) && t >= 0 && t <= 1.1f ? t : -1;
    }
    void drive() {
        if (opening)
            VEHICLE::SET_VEHICLE_DOOR_OPEN(truck, door, false, false);
        else
            VEHICLE::SET_VEHICLE_DOOR_SHUT(truck, door, false);
        native = false;
        wait = 1.55f;
        logLine("Benson hood: using vehicle hinge.");
    }
    void start(Entity h, bool open) {
        if (wait > 0 || station(h) != Station::Hood)
            return;
        float t = ratio(h);
        if (t < 0 || (t <= .12f) != open)
            return;
        truck = h;
        opening = open;
        DoorTask task{};
        task.target = h;
        native = game::invoke<BOOL>(0x36B0DA5231CFE40Bull, PLAYER::PLAYER_PED_ID(), &task, door, open);
        logLine(open ? "Benson hood: open requested." : "Benson hood: close requested.");
        if (native) {
            wait = 3.6f;
            logLine("Benson hood: game accepted character interaction.");
        } else
            drive();
    }
    void tick(float dt) {
        if (wait <= 0 || (wait -= dt) > 0)
            return;
        if (!carrier(truck))
            return;
        float t = ratio(truck);
        char line[96];
        snprintf(line, sizeof line, "Benson hood: open=%d task=%d ratio=%.3f", opening, native, t);
        logLine(line);
        if (native && t >= 0 && (opening ? t <= .12f : t > .12f) && station(truck) == Station::Hood)
            drive();
    }
} hoodMotion;

static bool transporter(Entity h) {
    if (h.valid() && workshopTruck == h)
        return false;
    const auto key = model(h);
    const auto expected = carrierPart(key);
    if (!expected)
        return false;
    uint32_t parts[512]{};
    int n = getVehicleParts(h, parts, 512);
    bool found = false;
    if (n < 1 || n > 512)
        return false;
    for (int i = 0; i < n; ++i) {
        if (isCargo(key, parts[i]))
            return false;
        found |= parts[i] == expected || (expected==MBTransport && parts[i]==MBWideTransport);
    }
    // Spawned builds can omit shared parts from the reported preset.
    if (key == MB210 && !found)
        found = GET_ENTITY_BONE_INDEX_BY_NAME(h, 0x21b09112u) >= 0 &&
                GET_ENTITY_BONE_INDEX_BY_NAME(h, 0xa4f43033u) >= 0;
    return found;
}
struct DeckFit {
    float shift{}, height{};
};
static Entity verifiedDeckObject(Entity truck);
static bool carrierDeckFit(Entity h, uint64_t key, DeckFit &fit);
static bool canRollDeck(Entity h, const Ramp &steel, const Cargo &load,
                        Entity *existing = nullptr, bool cab = false, Entity staged = {}) {
    if (steel.mode != Idle || !transporter(h))
        return false;
    Entity secured = staged, object = staged;
    if (hasDeckObject(h)) {
        object = verifiedDeckObject(h);
        if (!object.valid() || load.car.valid())
            return false;
        secured = object;
    }
    if (load.car.valid()) {
        if (load.truck != h || !load.confirmed || !connected(load) ||
            alive(VEHICLE::GET_DRIVER_OF_VEHICLE(load.car)))
            return false;
        secured = load.car;
    }
    const uint64_t key = model(h);
    const bool large = largeCarrier(key), shared = !originalCarrier(key);
    DeckFit fit{};
    if (shared && !carrierDeckFit(h, key, fit))
        return false;
    for (float fraction : {0.f, .5f, 1.f}) {
        float y = fit.shift + (large ? -4.95f + 4.45f * fraction : -4.f + 2.8f * fraction);
        // All samples are behind the cab. Excluding the seated player can
        // also exclude the truck. Ignore only the verified native load.
        V at = point(h, y);
        // Some mod shops have a roof at +4.19 m. Retry below that
        // ceiling only for a high world hit. Never skip an entity.
        auto sample = [&](V start, Entity ignore, bool skip) {
            auto hit = verticalHit(start, h, ignore, skip);
            if (!hit.entity.valid() && hit.z - start.z > 3.8f)
                hit = verticalHit(start, h, ignore, skip, 3.5f);
            return hit;
        };
        Hit a = sample(at, secured, !cab);
        // A passive lever check must see through the previous plugin's
        // transparent support without removing anything on approach.
        if (!secured.valid() && !a.truck && staleSupport(h, a.entity))
            a = verticalHit(at, h, a.entity);
        if (!secured.valid() && !a.truck && onCarrier(h, a.entity) &&
            (nativeLink(h, a.entity) || (trackedModel(model(a.entity)) && IS_ENTITY_ATTACHED_TO_ENTITY(a.entity, h))) &&
            !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(a.entity))) {
            secured = a.entity;
            a = verticalHit(point(h, y), h, secured);
        }
        auto deckHit = [shared, &fit](Hit hit, V ref) {
            float z = hit.z - ref.z - fit.height;
            return hit.truck && (shared ? z > -.28f && z < .49f : z > -.2f && z < .95f);
        };
        if (deckHit(a, at))
            continue;
        // A seam or an elevated part of the truck may cover the centre.
        // Require both tyre lanes. Never bypass another vehicle or prop.
        bool clear = a.truck || !a.entity.valid();
        for (float x : {-.76f, .76f}) {
            V lane = point(h, y, x);
            clear = clear && deckHit(sample(lane, secured, false), lane);
        }
        if (cab) {
            char line[160];
            snprintf(line, sizeof line, "Carrier dock: y=%.2f centre=%.2f truck=%d model=%016llx lanesClear=%d",
                     y, a.z - at.z, a.truck, (unsigned long long)(alive(a.entity) ? model(a.entity) : 0), clear);
            logLine(line);
        }
        if (!clear)
            return false;
    }
    if (existing)
        *existing = secured == object ? Entity{} : secured;
    return true;
}
// The visual part of manual rollback uses per-instance transforms.
struct Pose {
    V q, p, scale;
};
static_assert(sizeof(Pose) == 48);
static float ease(float x) {
    x = fminf(1.f, fmaxf(0.f, x));
    return x * x * (3.f - 2.f * x);
}
// Dimensions relative to the main bed bone, in metres. The large bed has
// its own frame, wheel surface, native slot and tie-down spacing.
struct DeckSpec {
    float originY, hinge, slotY, slotZ, hook, lip, bottom, width, railY, railZ;
    uint32_t bone, frame;
    float lateralScale = 1.f;
    float supportOffset{};
};
namespace deckWidth {
// Measured stock plate 2.75 m. B3000 track bounds span 3.40 m.
// The existing temporary steel surface is 2.74 m wide, centred at local X -0.0625.
constexpr float net = 3.80f;
static Entity owner{};
static bool wide(Entity h) { return owner.valid() && owner == h; }
static void widen(DeckSpec &spec) {
    spec.lateralScale = net / 2.75f;
    spec.width = 1.5f * spec.lateralScale;
    spec.supportOffset = (net - 2.74f) * .5f;
}
} // namespace deckWidth
constexpr DeckSpec standardBed{-3.464f, .43f, .782f, .536f, 2.846f, -1.913f, .4454f, 1.10f,
                               -1.295f, .354f, 0x3122409cu, 0x853ffa95u};
constexpr DeckSpec largeBed{-4.256f, .55f, 1.7118f, .6698f, 4.6056f, -1.951f, .6341f, 1.50f,
                            -1.27f, .495f, 0x21b09112u, 0x2fbe4a6fu};
constexpr float nominalTilt = .26179938f;
static Pose roll(const Pose &base, V pivot, float progress, float tilt = nominalTilt,
                 const DeckSpec &spec = standardBed) {
    // The origin is well forward of the last crossmember. The frame bound
    // ends at local Y -1.48, top Z .449. Roll over the back of the rails,
    // not through them. Use the model's 4 m travel to keep the lip low.
    pivot.y -= 1.50f;
    pivot.z += spec.hinge;
    float angle = tilt * ease((progress - .48f) / .52f);
    float slide = 4.f * ease(progress);
    float lift = .035f * ease(progress / .32f);
    float y = base.p.y - pivot.y - slide, z = base.p.z - pivot.z;
    float c = cosf(angle), s = sinf(angle);
    Pose out = base;
    out.p.y = pivot.y + c * y - s * z;
    out.p.z = pivot.z + lift + s * y + c * z;
    c = cosf(angle * .5f);
    s = sinf(angle * .5f);
    V q = base.q;
    out.q = {c * q.x + s * q._w, c * q.y - s * q.z, c * q.z + s * q.y, c * q._w - s * q.x};
    return out;
}
static bool upright(const Pose &b, const DeckSpec &spec = standardBed) {
    return fabsf(b.q.x) < .025f && fabsf(b.q.y) < .025f && fabsf(b.q.z) < .025f &&
           fabsf(fabsf(b.q._w) - 1) < .005f && fabsf(b.p.x) < .1f && fabsf(b.p.y - spec.originY) < .55f &&
           fabsf(b.p.z) < .85f;
}
// Match the vehicle resolver and GET_WORLD_POSITION_OF_ENTITY_BONE's
// per-instance pose layout. Validate the slot map on every frame.
struct PoseView {
    unsigned char *rig{}, *data{}, *vehicle{};
    int total{}, count{};
    template <class T> static bool read(const unsigned char *p, T &v) {
#ifdef MULE_TEST
        return p && memRead(p, &v, sizeof v);
#else
        // Small, typed snapshots of the current process. Avoid a separate
        // virtual region walk for each field in a moving rig/constraint.
        SIZE_T copied{};
        return p && ReadProcessMemory(GetCurrentProcess(), p, &v, sizeof v, &copied) &&
               copied == sizeof v;
#endif
    }
    bool bind(Entity h) {
#ifdef MULE_TEST
        vehicle = h == fake::car ? fake::altHeader : fake::rigHeader;
        return fake::bindPose(h, rig, data, total, count);
#else
        size_t size{};
        auto image = static_cast<unsigned char *>(getGameImage(&size));
        if (!image || getGameVersion() != 1794606036u || size < 0x4fb5074 ||
            memcmp(image + 0xd35050, "\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff", 10) ||
            memcmp(image + 0x4fb4f26, "\x4c\x63\x89\xd8\x01\x00\x00\x48\x8b\x01\x4d\x63\xd8", 13))
            return false;
        using Resolve = unsigned char *(*)(const Entity *);
        using Skeleton = unsigned char *(*)(void *);
        alignas(16) Entity handle = h;
        auto car = reinterpret_cast<Resolve>(image + 0xd35050)(&handle);
        vehicle = car;
        unsigned char *vt{}, *fn{};
        if (!read(car, vt) || !vt || !read(vt + 0xa8, fn) || fn < image || fn >= image + size)
            return false;
        rig = reinterpret_cast<Skeleton>(fn)(car);
        return read(rig, data) && data && !(uintptr_t(data) & 15) && read(rig + 0x1d4, total) &&
               read(rig + 0x1d8, count) && total > 0 && total < 4096 && count > 0 && count <= total;
#endif
    }
    int slot(int bone) const {
        short i{};
        if (bone < 0 || bone >= total || !read(data + 48 + 96 * count + 2 * bone, i) || i < 0 ||
            i >= count)
            return -1;
        return i;
    }
    unsigned char *modelPose(int i) const { return data + 48 * (1 + count + i); }
};
static bool fittedDeckPose(const PoseView &rig, Entity h, DeckSpec &spec, Pose &deck) {
    const int base = rig.slot(GET_ENTITY_BONE_INDEX_BY_NAME(h, spec.bone));
    const int frame = rig.slot(GET_ENTITY_BONE_INDEX_BY_NAME(h, spec.frame));
    const int slot = rig.slot(GET_ENTITY_BONE_INDEX_BY_NAME(h, 0xa4f43033u)); // cargo_bed
    Pose anchor{};
    if (base < 0 || frame < 0 || base == frame || slot < 0 || slot == base || slot == frame ||
        !PoseView::read(rig.modelPose(base), deck) || !PoseView::read(rig.modelPose(slot), anchor) ||
        !(deck.p.y > -7.f && deck.p.y < -1.f) ||
        !(fabsf(anchor.p.x - deck.p.x) < .12f &&
          fabsf(anchor.p.y - deck.p.y - spec.slotY) < .12f &&
          fabsf(anchor.p.z - deck.p.z - spec.slotZ) < .12f))
        return false;
    spec.originY = deck.p.y;
    return upright(deck, spec);
}
static bool carrierDeckFit(Entity h, uint64_t key, DeckFit &fit) {
    DeckSpec spec = largeCarrier(key) ? largeBed : standardBed;
    const float reference = spec.originY;
    PoseView rig{};
    Pose base{};
    if (!rig.bind(h) || !fittedDeckPose(rig, h, spec, base))
        return false;
    fit = {base.p.y - reference, base.p.z + spec.slotZ};
    return true;
}
static float carrierDeckShift(Entity h, uint64_t key) {
    DeckFit fit{};
    if (!originalCarrier(key))
        carrierDeckFit(h, key, fit);
    return fit.shift;
}
static float carrierRear(Entity h, uint64_t key) {
    DeckFit fit{};
    if (!originalCarrier(key) && carrierDeckFit(h, key, fit)) {
        const auto &spec = largeCarrier(key) ? largeBed : standardBed;
        return spec.originY + fit.shift + spec.lip + .9f;
    }
    return rearOffset(key);
}
#include "BensonDraw.inc"
#include "BensonContact.inc"
static float staticRoadAtTail(Entity truck, float rear) {
    return DeckContact::height(point(truck, rear), truck);
}
#include "BensonSurface.inc"
#include "BensonPins.inc"
#include "BensonWarning.inc"
static void followDeck(Cargo &load, V pivot, float progress, float tilt, const DeckSpec &spec);
static void recoverTrackMount(Cargo &load);
struct ObjectCargo {
    Entity object{};
    uint64_t model{};
    V home{}, offset{};
    float pitch{}, deadline{}, check{};
    bool confirmed{}, warned{};
    V forward{0, 1, 0}, up{0, 0, 1};
    bool spawnedByMod{};

    bool linked(Entity truck) const {
        return same(object, model) && IS_ENTITY_ATTACHED_TO_ENTITY(object, truck);
    }
    void updatePose(Entity truck, V pivot, float progress, float tilt, const DeckSpec &spec);
    void monitor(Entity truck, float dt);
};
static ObjectCargo *deckObject(Entity truck);
struct DeckPreview {
    Entity truck{};
    uint64_t key{};
    DeckSpec spec = standardBed;
    DeckContact contact{};
    DeckSurface support{}, rightSupport{};
    Ramp lowered{};
    float progress{}, recheck{};
    bool closing{};
    CarrierPins pins{};
    bool active() const { return truck.valid(); }
    bool busy() const { return active() && (closing || progress < 1); }
    PoseView initial{};
    struct Part {
        int bone{}, slot{};
        Pose rest{};
    } parts[20]{};
    int used{}, swaps{};
    bool publish() {
        PoseView now{};
        if (!now.bind(truck) || initial.vehicle != now.vehicle || initial.total != now.total ||
            initial.count != now.count)
            return false;
        if (initial.rig != now.rig && GET_ENTITY_BONE_INDEX_BY_NAME(truck, spec.bone) != parts[0].bone)
            return false;
        bool changed = initial.data != now.data || initial.rig != now.rig;
        if (changed)
            ++swaps;
        // The render pass samples the current buffer itself. Once lowered,
        // a stable rig needs no per-frame copy or repeated per-bone reads.
        if (initial.rig == now.rig && progress == 1 && !closing && recheck > 0) {
            // The draw callback already reads the latest data buffer. Swapping
            // buffers alone does not invalidate the selection on this rig.
            initial.data = now.data;
            return true;
        }
        deckDraw::Selection next{now.rig, now.total, now.count, used};
        next.vehicle = now.vehicle;
        next.pivot = parts[0].rest.p;
        next.progress = progress;
        next.tilt = contact.tilt;
        next.spec = spec;
        for (int j = 0; j < used; ++j) {
            const auto &a = parts[j];
            Pose live{};
            if (now.slot(a.bone) != a.slot || !PoseView::read(now.modelPose(a.slot), live))
                return false;
            // Tolerate floating point noise from the animation update.
            auto d = a.rest.p;
            // In the stowed view suspension motion is live. Only enforce the
            // captured 5 mm tolerance while the slide owns the pose.
            const float tolerance = spec.supportOffset && progress == 0 ? .35f : .005f;
            if (!(fabsf(live.p.x - d.x) < tolerance && fabsf(live.p.y - d.y) < tolerance &&
                  fabsf(live.p.z - d.z) < tolerance) ||
                (!j && !upright(live, spec)))
                return false;
            next.bone[j] = a.bone;
        }
        initial = now;
        deckDraw::publish(next);
        if (progress == 1)
            recheck = .35f;
        return true;
    }
    bool capture(Entity h) {
        if (!initial.bind(h) || initial.total > deckDraw::maxBones)
            return false;
        key = model(h);
        const bool large = largeCarrier(key);
        spec = large ? largeBed : standardBed;
        if (large && deckWidth::wide(h))
            deckWidth::widen(spec);
        Pose base{};
        if (!originalCarrier(key) && !fittedDeckPose(initial, h, spec, base))
            return false;
        contact.spec = spec;
        const char *names[] = {large ? "ctbct01l_cargobed" : "ctbc01m_cargobed",
                               "ctbc01m_cargobed_rotation",
                               "cargo_bed",        "body_storage",
                               "auxlight_fs1_mod", "auxlight_fs1_glass_mod",
                               "auxlight_fs_mod",  "auxlight_fs_glass_mod",
                               "marker_ls1_mod",   "marker_ls_mod1_glass_mod",
                               "marker_ls2_mod",   "marker_ls_mod2_glass_mod",
                               "marker_rs1_mod",   "marker_rs_mod1_glass_mod",
                               "marker_rs2_mod",   "marker_rs_mod2_glass_mod"};
        int frame = initial.slot(GET_ENTITY_BONE_INDEX_BY_NAME(h, spec.frame));
        for (auto name : names) {
            if (large && name == names[1])
                continue;
            int b = GET_ENTITY_BONE_INDEX_BY_NAME(h, labelHash(name, true));
            int i = initial.slot(b);
            if (used == 0) {
                char msg[144];
                snprintf(msg, sizeof msg, "Benson preview: bones=%d mapped=%d frame=%d deck=%d slot=%d",
                         initial.total, initial.count, frame, b, i);
                logLine(msg);
                if (i < 0 || i == frame)
                    return false;
            }
            if (i < 0 || i == frame)
                continue;
            bool duplicate = false;
            for (int j = 0; j < used; ++j)
                duplicate |= parts[j].slot == i;
            if (duplicate)
                continue;
            Pose p{};
            if (!PoseView::read(initial.modelPose(i), p))
                return false;
            if (!used) {
                char msg[160];
                snprintf(msg, sizeof msg,
                         "Benson preview: pose=(%.3f %.3f %.3f) q=(%.3f %.3f %.3f %.3f)", p.p.x, p.p.y,
                         p.p.z, p.q.x, p.q.y, p.q.z, p.q._w);
                logLine(msg);
                if (!upright(p, spec))
                    return false;
            }
            float norm = p.q.x * p.q.x + p.q.y * p.q.y + p.q.z * p.q.z + p.q._w * p.q._w;
            float center = originalCarrier(key) ? -2.7f : spec.originY + 2.f;
            if (!(fabsf(norm - 1) < .015f && fabsf(p.p.x) < 1.55f && fabsf(p.p.y - center) < 3.4f &&
                  fabsf(p.p.z) < 1.6f))
                continue;
            parts[used++] = {b, i, p};
        }
        return used > 0;
    }
    void stop(Cargo &load) {
        if (active() && load.mount.active && load.confirmed && !load.mount.releasing && connected(load))
            followDeck(load, parts[0].rest.p, 0, contact.tilt, spec);
        if (active())
            if (auto *object = deckObject(truck))
                object->updatePose(truck, parts[0].rest.p, 0, contact.tilt, spec);
        pins.restore(load, truck, initial.vehicle);
        deckDraw::forget(initial.vehicle, initial.rig);
        support.remove();
        rightSupport.remove();
        if (active()) {
            char line[112];
            snprintf(line, sizeof line, "released, swaps=%d progress=%.2f", swaps, progress);
            deckDraw::report(line);
        }
        *this = {};
    }
    void toggle(Entity h, const Ramp &steel, Cargo &load, bool cab = false) {
        if (busy())
            return;
        if (cab) {
            if (driven() != h || !carrier(h) || !parked(h) || steel.mode != Idle ||
                !transporter(h) || (active() && truck != h))
                return;
        } else if (station(h) != Station::Deck)
            return;
        if (active()) {
            if (h == truck) {
                if (load.car.valid() && (load.truck != truck || !load.confirmed || !connected(load) ||
                                         alive(VEHICLE::GET_DRIVER_OF_VEHICLE(load.car)))) {
                    logLine("Benson: waiting for native cargo confirmation.");
                    return;
                }
                if (support.occupied(truck, load.car) || rightSupport.occupied(truck, load.car)) {
                    logLine("Benson: clear the lowered bed before closing.");
                    return;
                }
                closing = true;
                logLine(load.car.valid() ? "Benson preview: manual stow with native cargo."
                                         : "Benson preview: manual stow requested.");
            }
            return;
        }
        if (steel.mode != Idle || !clearStaleSupport(h))
            return;
        Entity existing{};
        if (!canRollDeck(h, steel, load, &existing, cab)) {
            logLine("Benson preview: requires clear bed or confirmed native cargo and stowed steel.");
            return;
        }
        if (!capture(h)) {
            *this = {};
            logLine("Benson preview: no verified live deck pose. Steel unchanged.");
            return;
        }
        truck = h;
        if (key == MB210)
            logLine("MB2-10: large sliding bed and frame captured.");
        else if (!originalCarrier(key)) {
            char line[128];
            snprintf(line, sizeof line, "Carrier: %s bed=%08x anchor=%.2f, %.2f.",
                     name(key), carrierPart(key), parts[0].rest.p.y, parts[0].rest.p.z);
            logLine(line);
        }
        if (existing.valid() && !load.car.valid()) {
            load = {h, existing, model(existing), parts[0].rest.p.z + spec.slotZ, 0, 0, true, key};
            if (trackedModel(load.model) && IS_ENTITY_ATTACHED_TO_ENTITY(existing, h)) {
                recoverTrackMount(load);
            } else {
#ifndef MULE_TEST
                cargoTracker::trackLoad(load);
#endif
                logLine("Benson cargo: recovered native attachment without reattaching.");
            }
        }
        deckDraw::seen = deckDraw::drawn = deckDraw::panels = deckDraw::rejected = 0;
        deckDraw::vehicles = deckDraw::packets = deckDraw::full = deckDraw::copies = 0;
        logLine(load.car.valid() ? "Benson preview: loaded rollback requested."
                                 : "Benson preview: empty bed rollback requested.");
    }
    void tick(Cargo &load, float dt) {
        if (!active())
            return;
        if (!same(truck, key))
            return stop(load);
        monitor(dt, lowered, load, true);
        recheck -= dt;
        float old = progress;
        progress = fminf(1.f, fmaxf(0.f, progress + (closing ? -dt : dt) / 3.2f));
        if (closing && progress == 0)
            return stop(load);
        if ((!contact.sampled || progress >= .45f) &&
            contact.update(truck, parts[0].rest.p, dt, progress))
            recheck = 0;
        const float side = spec.supportOffset;
        if (!support.update(load, truck, parts[0].rest.p, dt, contact.tilt, progress, spec, -side) ||
            (side && (!same(truck, key) ||
                      !rightSupport.update(load, truck, parts[0].rest.p, dt, contact.tilt, progress, spec, side) ||
                      rightSupport.sheet == support.sheet))) {
            logLine(support.sheet.valid() ? "Benson: could not position bed collision. Check the truck and ground."
                                       : "Benson: support sheet creation failed. See Enhanced Trucks steel in vise.log.");
            return stop(load);
        }
        if (!publish()) {
            logLine("Benson preview: live skeleton or pose no longer matches.");
            return stop(load);
        }
        if (auto *object = deckObject(truck))
            object->updatePose(truck, parts[0].rest.p, progress, contact.tilt, spec);
        if (progress == 1 && !closing) {
            if (old < 1) {
                lowered.truck = truck;
                lowered.key = key;
                lowered.muleCarrier = key == Mule;
                lowered.mode = Ready;
                lowered.bed = parts[0].rest.p.z + spec.slotZ;
                deckDraw::report("extended, awaiting manual close");
            }
            lowered.rear = DeckSurface::toeY;
            lowered.supportX = -side;
            if (!side || (support.verified && rightSupport.verified))
                latch(dt, lowered, load, support.sheet);
        }
        if (load.mount.active) {
            if (load.confirmed && !load.mount.releasing)
                followDeck(load, parts[0].rest.p, progress, contact.tilt, spec);
        } else {
            pins.move(load, truck, initial.vehicle, parts[0].rest.p, progress, dt, contact.tilt, spec);
        }
    }
};

struct VehicleState {
    Entity entity{};
    uint64_t key{};
    DeckPreview deck{};
    Ramp steel{};
    Cargo cargo{};
    ObjectCargo objectCargo{};
#ifndef MULE_TEST
    const unsigned char *warningVehicle{};
    void syncSteelWarning() {
        if (!deckWarning::steelInMotion(steel.mode))
            return stopSteelWarning();
        if (!warningVehicle && deckWarning::resolveHandle) {
            alignas(16) Entity handle = entity;
            warningVehicle = deckWarning::resolveHandle(&handle);
            deckWarning::setSteelMotion(warningVehicle, true);
        }
    }
    void stopSteelWarning() {
        deckWarning::setSteelMotion(warningVehicle, false);
        warningVehicle = nullptr;
    }
#endif
};
// Only the script fiber touches these records. Render and physics hooks
// publish their own small, keyed snapshots.
static std::list<VehicleState> vehicleStates;
// VISE unloads the old script before shutdown. Its native cleanup cannot
// remove the invisible tyre support if the bed was extended during reload.
static bool staleSupport(Entity truck, Entity sheet) {
    if (!same(sheet, Steel) || game::invoke<int>(vise::natives::ENTITY::GET_ENTITY_ALPHA, sheet) != 0)
        return false;
    for (const auto &state : vehicleStates)
        if (state.deck.support.sheet == sheet || state.deck.rightSupport.sheet == sheet || state.steel.plate == sheet)
            return false;
    V local = relative(truck, sheet);
    return fabsf(local.x - .0625f) < .30f && local.y > -7.6f && local.y < -1.6f &&
           fabsf(local.z) < 1.5f && cosf(GET_ENTITY_HEADING(sheet) - GET_ENTITY_HEADING(truck)) > .98f;
}
static bool clearStaleSupport(Entity truck) {
    for (float y : {-4.95f, -6.8f, -3.f}) {
        Entity sheet = verticalHit(point(truck, y), truck, truck).entity;
        if (!staleSupport(truck, sheet))
            continue;
        DeckSurface old{};
        old.sheet = sheet;
        if (old.occupied(truck)) {
            logLine("Carrier: vehicle on previous support. Drive clear before deploying.");
            return false;
        }
        old.remove();
        logLine("Carrier: removed previous transparent support after reload.");
        return true;
    }
    return true;
}
static VehicleState *findVehicle(Entity h) {
    for (auto &state : vehicleStates)
        if (state.entity == h)
            return &state;
    return nullptr;
}
static ObjectCargo *deckObject(Entity truck) {
    auto *state = findVehicle(truck);
    return state && state->objectCargo.object.valid() ? &state->objectCargo : nullptr;
}
static bool hasDeckObject(Entity truck) { return deckObject(truck) != nullptr; }
static Entity verifiedDeckObject(Entity truck) {
    auto *load = deckObject(truck);
    return load && load->confirmed && load->linked(truck) ? load->object : Entity{};
}
static VehicleState &trackVehicle(Entity h) {
    if (auto *state = findVehicle(h))
        return *state;
    vehicleStates.push_back({h, model(h)});
    return vehicleStates.back();
}
static const Cargo *cargoFor(Entity h) {
    auto *state = findVehicle(h);
    return state ? &state->cargo : nullptr;
}
static const Ramp *steelFor(Entity h) {
    auto *state = findVehicle(h);
    return state ? &state->steel : nullptr;
}
static bool slideActive(Entity h) {
    auto *state = findVehicle(h);
    return state && state->deck.active();
}
static Entity cargoOwner(Entity car) {
    for (const auto &state : vehicleStates)
        if (car == state.cargo.car)
            return state.entity;
    return {};
}
static void steelCommand(float dt, Command cmd, Entity target = {}) {
    Entity aboard{};
    bool onFoot = true;
    if (!target.valid())
        target = steelTarget(aboard, onFoot);
    if (!target.valid() || slideActive(target))
        return;
    if (hasDeckObject(target) && cmd != Inspect)
        return logLine("Cargo: unload the object before deploying the external steel ramp.");
    if (!findVehicle(target) && cmd != Toggle && cmd != ForcePlate && cmd != Inspect && cmd != Lever)
        return;
    if (!carrier(target) && !same(target, Mule))
        return;
    auto &state = trackVehicle(target);
    frame(state.steel, state.cargo, dt, cmd, target, aboard, onFoot);
#ifndef MULE_TEST
    state.syncSteelWarning();
#endif
}
static void eraseVehicle(VehicleState &state) {
#ifndef MULE_TEST
    state.stopSteelWarning();
#endif
    state.deck.stop(state.cargo);
    restoreTrackPhysics(state.cargo);
    closeRamp(state.steel);
    clearCarrierSlot(state.entity);
}
