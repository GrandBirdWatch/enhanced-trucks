// Keep the native attachment at the current car pose when the carrier
// constructs its constraints. Only the selected pair and slot zero qualify.
namespace carrierSlot {
struct Pair {
    Entity entity;
    unsigned char *truck{}, *car{};
    unsigned matches{};
};
static SRWLOCK pairsLock = SRWLOCK_INIT;
static std::list<Pair> pairs;
static void set(Pair pair) {
    AcquireSRWLockExclusive(&pairsLock);
    pairs.remove_if([&](const Pair &old) { return old.entity == pair.entity; });
    pairs.push_back(pair);
    ReleaseSRWLockExclusive(&pairsLock);
}
static Pair get(Entity truck) {
    Pair match{};
    AcquireSRWLockShared(&pairsLock);
    for (const auto &pair : pairs)
        if (pair.entity == truck) {
            match = pair;
            break;
        }
    ReleaseSRWLockShared(&pairsLock);
    return match;
}
static void clear(Entity truck) {
    AcquireSRWLockExclusive(&pairsLock);
    pairs.remove_if([&](const Pair &pair) { return pair.entity == truck; });
    ReleaseSRWLockExclusive(&pairsLock);
}
static bool matching(unsigned char *truck, unsigned char *car, int slot) {
    if (!truck || !car || slot)
        return false;
    bool found = false;
    AcquireSRWLockExclusive(&pairsLock);
    for (auto &pair : pairs)
        if (pair.truck == truck && pair.car == car) {
            ++pair.matches;
            found = true;
            break;
        }
    ReleaseSRWLockExclusive(&pairsLock);
    return found;
}
using Placement = bool (*)(unsigned char *, unsigned char *, int, void *);
static Placement original{};
using Frames = bool (*)(unsigned char *, unsigned char *, int, void *, void *);
static Frames originalFrames{};
using Attach = unsigned (*)(unsigned char *, unsigned char *, int, int, bool);
using Accept = bool (*)(unsigned char *, const void *, void *);
static Attach originalAttach{};
static Accept originalAccept{};
struct Attempt {
    unsigned char *truck, *car;
    bool fitsCarrier, checking{}, usedFit{};
    int result = -1;
};
static thread_local Attempt *attempt{};
[[maybe_unused]] static bool acceptsLoad(unsigned char *car, const void *criteria, void *results) {
    const bool accepted = originalAccept(car, criteria, results);
    auto *active = attempt;
    if (accepted || !active || !active->checking || car != active->car || !active->fitsCarrier ||
        !criteria || results)
        return accepted;
    active->usedFit = true;
    return true;
}
[[maybe_unused]] static unsigned attachLoad(unsigned char *truck, unsigned char *car, int fixed, int slot,
                                            bool remote) {
    auto *active = attempt;
    if (!active || active->checking || truck != active->truck || car != active->car || fixed != 1 ||
        slot != -1 || remote)
        return originalAttach(truck, car, fixed, slot, remote);
    active->checking = true;
    unsigned result = originalAttach(truck, car, fixed, slot, remote);
    active->checking = false;
    active->result = static_cast<int>(result);
    return result;
}
static bool matchingFrames(unsigned char *truck, unsigned char *car, int slot, void *carFrame,
                           void *bedFrame) {
    bool ok = originalFrames(truck, car, slot, carFrame, bedFrame);
    if (ok && carFrame && bedFrame && matching(truck, car, slot)) {
        memcpy(bedFrame, carFrame, 64);
    }
    return ok;
}
static bool placement(unsigned char *truck, unsigned char *car, int slot, void *result) {
    bool ok = original(truck, car, slot, result);
    if (ok && result && matching(truck, car, slot)) {
        memcpy(result, car + 0x40, 64);
    }
    return ok;
}
#ifndef MULE_TEST
static bool enabled{};
static void install() {
    size_t size{};
    auto image = static_cast<unsigned char *>(getGameImage(&size));
    if (image && size > 0x1b2bcd0 && getGameVersion() == 1794606036u) {
        constexpr unsigned char attachSig[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                               0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xec, 0x08};
        constexpr unsigned char acceptSig[] = {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec,
                                               0x28, 0x48, 0x89, 0xcb, 0x8b, 0x89, 0x9c, 0x00};
        if (hookInstall(image + 0x1b2bcc0, (void *)attachLoad,
                        (void **)&originalAttach, attachSig, sizeof attachSig) > 0) {
            bool installed = hookInstall(image + 0x13b3550, (void *)acceptsLoad,
                                         (void **)&originalAccept, acceptSig, sizeof acceptSig) > 0;
            logLine(installed ? "Carrier: load-area compatibility check ready."
                              : "Carrier: native result logging only.");
        }
    }
    constexpr unsigned char signature[] = {0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0xb0, 0,    0,
                                           0,    0xc5, 0xfa, 0x10, 0x05, 0x66, 0xb4, 0x49, 0x04};
    enabled = image && size > 0x1b2bb00 && getGameVersion() == 1794606036u &&
              hookInstall(image + 0x1b2ba60, (void *)placement, (void **)&original,
                          signature, sizeof signature) > 0;
    if (!enabled && image && size > 0x1b2bcbf && getGameVersion() == 1794606036u) {
        constexpr unsigned char frameSignature[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56,
                                                    0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x40};
        enabled = hookInstall(image + 0x1b2bb00, (void *)matchingFrames,
                              (void **)&originalFrames, frameSignature, sizeof frameSignature) > 0;
        if (enabled)
            return logLine("Benson slot: carrier frame matching ready.");
    }
    logLine(enabled ? "Benson slot: placement ready." : "Benson slot: placement unavailable.");
}
#endif
} // namespace carrierSlot
static void clearCarrierSlot(Entity truck) {
    carrierSlot::clear(truck);
}
static void attachAtCarrier(Entity truck, Entity car, bool captureSlot, bool fitsCarrier) {
    carrierSlot::Attempt request{nullptr, nullptr, fitsCarrier};
    if (captureSlot && carrierSlot::originalAttach) {
        auto pair = carrierSlot::get(truck);
        request.truck = pair.truck;
        request.car = pair.car;
    }
    auto *previous = carrierSlot::attempt;
    if (request.truck && request.car)
        carrierSlot::attempt = &request;
    game::invoke<void>(0x239E7047ECACEBD3ull, car, truck, -1);
    carrierSlot::attempt = previous;
    char line[136];
    snprintf(line, sizeof line, "Carrier: native attach result=%d inLoadArea=%d fitFallback=%d",
             request.result, fitsCarrier, request.usedFit);
    logLine(line);
}
static bool armCarrierSlot(Entity truck, Entity car) {
#ifndef MULE_TEST
    if (!carrierSlot::enabled)
        return false;
#endif
    PoseView parent{}, child{};
    if (!parent.bind(truck) || !child.bind(car) || parent.vehicle == child.vehicle)
        return false;
    carrierSlot::set({truck, parent.vehicle, child.vehicle});
    return true;
}
#include "BensonStraps.inc"
// Build 1.0.2.1. Only the existing carrier's four live constraints are
// eligible. Never create an attachment or change its IDs, flags or force.
struct CarrierPins {
    struct Values {
        V anchor{}, axes[6]{};
    };
    struct Group {
        unsigned char *bed{};
        uint32_t id[4]{};
        unsigned char *pin[4]{};
        V *field(int i) const {
            return reinterpret_cast<V *>(i ? pin[1 + (i - 1) / 2] + ((i & 1) ? 0xb0 : 0xd0)
                                           : pin[0] + 0x70);
        }
        bool resolve(unsigned char *truck, unsigned char *child) {
#ifdef MULE_TEST
            (void)truck;
            (void)child;
            ++fake::pinChecks;
            for (int i = 0; i < 4; ++i) {
                pin[i] = fake::joints[i];
                id[i] = 100 + i;
            }
            return fake::nativePins;
#else
            size_t size{};
            auto image = static_cast<unsigned char *>(getGameImage(&size));
            if (!truck || !child || !image || size < 0xa95dee8 || getGameVersion() != 1794606036u ||
                memcmp(image + 0x4e4f2e0, "\x89\xc8\x25\0\0\x3e\0", 7) ||
                memcmp(image + 0x517ef70, "\x81\xfa\0\0\x01\0", 6))
                return false;
            using Gadgets = unsigned char *(*)(uint32_t);
            uint32_t index{};
            if (!PoseView::read(truck + 0x9c, index) || (index & 0x3e0000) != 0x40000)
                return false;
            auto gadget = reinterpret_cast<Gadgets>(image + 0x4e4f2e0)(index);
            unsigned char *occupant{}, *world{}, *table{};
            uint32_t slots{}, bone{};
            if (!gadget || !PoseView::read(gadget + 0xb0, bed) || !bed ||
                !PoseView::read(bed + 0xd00, slots) || slots != 1 ||
                !PoseView::read(bed + 0x3b0, bone) || bone != 0xa4f43033 ||
                !PoseView::read(bed + 0x88, occupant) || occupant != child ||
                !PoseView::read(bed + 0x5f8, id) ||
                !PoseView::read(image + 0x17bc235 + 0x91a1cab, world) || !world ||
                !PoseView::read(world + 0x20bb0, table) || !table)
                return false;
            uint64_t bodies[2]{};
            for (int i = 0; i < 4; ++i) {
                auto entry = table + 16 * (id[i] & 65535);
                uint16_t revision{};
                uint32_t active{}, type{};
                uint64_t pair[2]{};
                if (id[i] < 65536 || !PoseView::read(entry + 8, revision) || revision != id[i] >> 16 ||
                    !PoseView::read(entry, pin[i]) || !pin[i] || (uintptr_t(pin[i]) & 15) ||
                    !PoseView::read(pin[i] + 0x10, active) || active != id[i] ||
                    !PoseView::read(pin[i] + 0x14, type) || (type & 0xff001f) != (i ? 15u : 11u) ||
                    !PoseView::read(pin[i] + 0x18, pair) || (i && memcmp(pair, bodies, sizeof pair)))
                    return false;
                if (!i)
                    memcpy(bodies, pair, sizeof bodies);
            }
            return true;
#endif
        }
        Values read() const {
            Values v;
            memcpy(&v.anchor, field(0), 16);
            for (int j = 0; j < 6; ++j)
                memcpy(&v.axes[j], field(j + 1), 16);
            return v;
        }
        void apply(const Values &v) const {
            memcpy(field(0), &v.anchor, 12);
            for (int j = 0; j < 6; ++j)
                memcpy(field(j + 1), &v.axes[j], 12);
        }
    } group{};
    CarrierStraps straps{};
    Entity car{};
    Values rest{}, last{}, landing{};
    float t{}, report{}, retry{}, tilt = nominalTilt, landingTilt = nominalTilt;
    bool warned{}, fromSlope{};
    V shift{}, anchorOffset{};
    float duration{}, elapsed{}, centerYaw{};
    static constexpr float forwardTrim = .30f;
    bool aligning() const { return elapsed < duration; }
    static V correction(V center, float halfLength, V pivot, const DeckSpec &spec) {
        float rear = pivot.y + spec.lip;
        // The winch is ahead of the front tie-downs. The location validated
        // by previous loads is the cab-side limit for the whole body.
        float front = pivot.y + spec.hook + .20f;
        float targetY = fminf((rear + front) * .5f + forwardTrim, front - halfLength);
        return {pivot.x - center.x, targetY - center.y, 0};
    }
    static V deckLocal(Entity truck, V world, V pivot, float tilt, const DeckSpec &spec) {
        V q = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(truck, world);
        const float rear = pivot.y - 1.5f, top = pivot.z + spec.hinge + .035f;
        return {q.x, rear + 4.f + cosf(tilt) * (q.y - rear) + sinf(tilt) * (q.z - top), 0};
    }
    static V turn(V v, float c, float s) {
        return {v.x * c - v.y * s, v.x * s + v.y * c, v.z, v._w};
    }
    static V pitchAxis(V v, float c, float s) {
        return {v.x, v.y * c - v.z * s, v.y * s + v.z * c, v._w};
    }
    void planCenter(const Cargo &load, Entity truck, V pivot, const DeckSpec &spec) {
        alignas(16) V lo{}, hi{};
        bounds(load.model, lo, hi);
        float width = hi.x - lo.x, length = hi.y - lo.y, height = hi.z - lo.z;
        if (!(width > .3f && width < 4.f && length > 1.f && length < 9.f &&
              height > .2f && height < 5.f))
            return logLine("Benson center: no reliable model bounds.");
        // Convert actual vehicle offsets back into the level deck frame.
        // The native constraint origin is not necessarily the mesh origin.
        auto local = [&](float x, float y, float z) {
            return deckLocal(truck, point(car, y, x, z), pivot, landingTilt, spec);
        };
        float x = .5f * (lo.x + hi.x), y = .5f * (lo.y + hi.y), z = .5f * (lo.z + hi.z);
        V center = local(x, y, z), side = local(x + 1, y, z), nose = local(x, y + 1, z);
        V roof = local(x, y, z + 1);
        V forward{nose.x - center.x, nose.y - center.y, 0};
        float direction = forward.y < 0 ? -1.f : 1.f;
        float yaw = atan2f(direction * forward.x, direction * forward.y);
        float c = cosf(yaw), s = sinf(yaw);
        auto alignedY = [&](V end) { return (end.x - center.x) * s + (end.y - center.y) * c; };
        float halfLength = .5f * (fabsf(alignedY(side)) * width + fabsf(alignedY(nose)) * length +
                                  fabsf(alignedY(roof)) * height);
        V delta = correction(center, halfLength, pivot, spec);
        // Turn around the middle of the body, compensating for any offset
        // between that point and the game's physical attachment.
        V offset{rest.anchor.x - center.x, pivot.y + spec.slotY + rest.anchor.y - center.y, 0};
        V turnedOffset = turn(offset, c, s);
        Values target = rest;
        target.anchor.x += delta.x + turnedOffset.x - offset.x;
        target.anchor.y += delta.y + turnedOffset.y - offset.y;
        float distance = hypotf(delta.x, delta.y);
        if (!(isfinite(halfLength) && halfLength > .45f && halfLength < 5.f &&
              fabsf(forward.y) > .9f && fabsf(side.x - center.x) > .9f && fabsf(yaw) < .36f &&
              distance < 3.8f && fabsf(delta.x) < 1.2f && hypotf(offset.x, offset.y) < 1.8f &&
              acceptable(target)))
            return logLine("Benson center: inconsistent geometry, keeping native position.");
        if (distance < .005f && fabsf(yaw) < .002f)
            return;
        shift = delta;
        anchorOffset = offset;
        centerYaw = yaw;
        duration = fmaxf(.65f, 1.45f * (distance + fabsf(yaw) * halfLength));
        char line[168];
        snprintf(line, sizeof line, "Benson center: body=(%.3f %.3f) target=(%.3f %.3f) yaw=%+.2f deg "
                 "length=%.2f time=%.2f", center.x, center.y, center.x + shift.x, center.y + shift.y,
                 yaw * 57.29578f, 2.f * halfLength, duration);
        logLine(line);
    }
    void advanceCenter(float dt) {
        float old = ease(elapsed / duration);
        elapsed = fminf(duration, elapsed + fminf(dt, .05f));
        float step = ease(elapsed / duration) - old;
        float deckC = cosf(landingTilt), deckS = sinf(landingTilt);
        float dx = shift.x * step, dy = shift.y * step;
        float yawStep = centerYaw * step;
        if (yawStep != 0.f) {
            float c = cosf(yawStep), s = sinf(yawStep);
            V turned = turn(anchorOffset, c, s);
            dx += turned.x - anchorOffset.x;
            dy += turned.y - anchorOffset.y;
            anchorOffset = turned;
            for (unsigned i = 0; i < 6; ++i) {
                rest.axes[i] = turn(rest.axes[i], c, s);
                V level = pitchAxis(landing.axes[i], deckC, -deckS);
                landing.axes[i] = pitchAxis(turn(level, c, s), deckC, deckS);
            }
        }
        rest.anchor.x += dx;
        rest.anchor.y += dy;
        landing.anchor.x += dx;
        landing.anchor.y += dy * deckC;
        landing.anchor.z += dy * deckS;
    }
    static bool acceptable(const Values &v) {
        if (!(fabsf(v.anchor.x) < 1.2f && fabsf(v.anchor.y) < 2.5f && fabsf(v.anchor.z) < 2.f))
            return false;
        for (auto a : v.axes)
            if (!(fabsf(a.x * a.x + a.y * a.y + a.z * a.z - 1) < .06f))
                return false;
        return true;
    }
    static Values rotated(Values v, V pivot, float t, float angleLimit = nominalTilt,
              const DeckSpec &spec = standardBed) {
        if (t <= 0)
            return v;
        Pose p{};
        p.q._w = 1;
        p.p = {v.anchor.x, pivot.y + spec.slotY + v.anchor.y, pivot.z + spec.slotZ + v.anchor.z};
        auto target = roll(p, pivot, t, angleLimit, spec);
        v.anchor.y += target.p.y - p.p.y;
        v.anchor.z += target.p.z - p.p.z;
        float angle = 2 * asinf(target.q.x), c = cosf(angle), s = sinf(angle);
        for (auto &a : v.axes) {
            float y = a.y;
            a.y = c * y - s * a.z;
            a.z = s * y + c * a.z;
        }
        return v;
    }
    // Undo the bed rotation around its rear rail. Keep the original
    // parking point when a car was latched on the inclined surface.
    static Values unroll(Values v, float landingTilt = nominalTilt, const DeckSpec &spec = standardBed) {
        float c = cosf(landingTilt), s = sinf(landingTilt);
        float dy = spec.slotY + 1.5f, dz = spec.slotZ - spec.hinge;
        float y = v.anchor.y + dy, z = v.anchor.z + dz - .035f;
        v.anchor.y = c * y + s * z + 4.f - dy;
        v.anchor.z = c * z - s * y - dz;
        for (auto &a : v.axes) {
            float u = a.y;
            a.y = c * u + s * a.z;
            a.z = c * a.z - s * u;
        }
        return v;
    }
    bool current(const Cargo &load, Entity truck, unsigned char *vehicle, Group &live) const {
        if (!truck.valid() || load.truck != truck || !load.car.valid() || !connected(load))
            return false;
        PoseView child{};
        return child.bind(load.car) && live.resolve(vehicle, child.vehicle);
    }
    bool owns(const Cargo &load, const Group &live) const {
        if (car != load.car || memcmp(group.id, live.id, sizeof live.id) ||
            memcmp(group.pin, live.pin, sizeof live.pin))
            return false;
        auto now = live.read();
        return !memcmp(&last, &now, sizeof last);
    }
    void restore(const Cargo &load, Entity truck, unsigned char *vehicle) {
        carrierSlot::clear(truck);
        Group live{};
        if (car.valid() && current(load, truck, vehicle, live) && owns(load, live)) {
            straps.move(live.bed, {}, 0);
            live.apply(rest);
            logLine("Benson pins: original anchors restored.");
        }
        *this = {};
    }
    void move(const Cargo &load, Entity truck, unsigned char *vehicle, V pivot, float progress, float dt,
              float angleLimit = nominalTilt,
              const DeckSpec &spec = standardBed) {
        if (!load.car.valid()) {
            carrierSlot::clear(truck);
            *this = {};
            return;
        }
        if (!load.confirmed || (retry -= dt) > 0)
            return;
        // monitor() still checks the native release. No pose changes or
        // writes are needed while parked. Resolve fresh before moving again.
        bool angleChanged = angleLimit != tilt;
        if (!angleChanged && progress == 1 && t == 1 && car == load.car && truck == load.truck &&
            !aligning() && straps.idle(dt))
            return;
        Group live{};
        if (!current(load, truck, vehicle, live)) {
            if (!warned)
                logLine("Benson pins: waiting for validated cargo_bed constraints.");
            warned = true;
            retry = .25f;
            return;
        }
        if (!car.valid()) {
            rest = last = live.read();
            char line[160];
            snprintf(line, sizeof line, "Benson pins: slot calls=%u pin=(%.3f %.3f %.3f)",
                     carrierSlot::get(truck).matches, rest.anchor.x, rest.anchor.y, rest.anchor.z);
            if (!warned)
                logLine(line);
            carrierSlot::clear(truck);
            if (rest.anchor.y < -2.5f && rest.anchor.y > -6.5f && progress > .95f) {
                landing = rest;
                landingTilt = angleLimit;
                rest = unroll(landing, landingTilt, spec);
                t = 1;
                fromSlope = true;
            }
            if (!acceptable(rest)) {
                if (!warned)
                    logLine("Benson pins: unrecognized attachment geometry.");
                warned = true;
                retry = .5f;
                return;
            }
            car = load.car;
            group = live;
            if (fromSlope && load.onSlope.y < -3.f)
                planCenter(load, truck, pivot, spec);
            logLine("Benson pins: native carrier point and three angle constraints verified.");
        }
        if (!owns(load, live)) {
            if (!warned)
                logLine("Benson pins: attachment changed, no further updates.");
            warned = true;
            retry = .25f;
            return;
        }
        float step = dt / 3.2f;
        float next = fminf(t + step, fmaxf(t - step, progress));
        bool center = aligning();
        if (center || next != t || angleChanged) {
            tilt = angleLimit;
            bool wake = center ? elapsed == 0 : !t || t == 1;
            if (center)
                advanceCenter(dt);
            last = fromSlope && next == 1 && tilt == landingTilt ? landing
                                                                 : rotated(rest, pivot, next, tilt, spec);
            live.apply(last);
            if (wake)
                PHYSICS::ACTIVATE_PHYSICS(car);
            t = next;
            if (center && !aligning())
                logLine("Benson center: native anchor adjustment complete.");
        }
        if (angleChanged || !center || t != 1 || !straps.idle(dt))
            straps.move(live.bed, pivot, t, tilt, spec);
        if ((report -= dt) <= 0) {
            V pos = relative(truck, car);
            char msg[144];
            snprintf(msg, sizeof msg, "Benson pins: motion=%.2f anchorY=%.2f car=(%.2f %.2f %.2f)", t,
                     last.anchor.y, pos.x, pos.y, pos.z);
            logLine(msg);
            report = t == 1 ? 3.f : .6f;
        }
    }
};
