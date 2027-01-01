// Each hidden steel prop carries one or both tracks. Keep it
// separate from r.plate, which belongs to the original visible tail ramp.
struct DeckSurface {
    Entity sheet{};
    float offset{};
    V lastFoot{}, axis{};
    float pitch{}, check{}, rebuildDelay{};
    int attempts{};
    bool enabled{}, verified{};
    // Anchor the actual bottom rear edge of prop_am_steel_sheet_01a at
    // the deck lip. Extra length runs forward over the fixed frame.
    static constexpr float toeY = -3.3445f, seamY = toeY + 4.013f;
    float lastTilt = -1, lastProgress = -1;
    static V surfacePoint(Entity sheet, float along, float x = 0) {
        return point(sheet, seamY + along, x - .0625f, .045f);
    }
    void remove() {
        if (same(sheet, Steel)) {
            SET_ENTITY_COLLISION(sheet, false, false, false);
            SET_ENTITY_VISIBLE(sheet, false);
            alignas(16) Entity owned = sheet;
            OBJECT::DELETE_OBJECT((Any)&owned);
            if (alive(sheet))
                logLine("Benson surface: deletion pending, collider disabled.");
        }
        *this = {};
    }
    bool occupied(Entity truck, Entity secured = {}) const {
        if (!same(sheet, Steel))
            return false;
        for (float y : {-3.65f, -2.f, -.45f, .9f}) {
            for (float x : {offset ? -.98f : -.66f, offset ? .98f : .66f}) {
                auto h = verticalHit(surfacePoint(sheet, y, x), truck, truck);
                if (h.entity != sheet && h.entity != secured && alive(h.entity) &&
                    IS_ENTITY_A_VEHICLE(h.entity))
                    return true;
            }
        }
        return false;
    }
    void enable(const Cargo &load, Entity truck) {
        SET_ENTITY_NO_COLLISION_ENTITY(sheet, truck, false);
        if (load.truck == truck && load.car.valid() && connected(load))
            SET_ENTITY_NO_COLLISION_ENTITY(sheet, load.car, true);
        SET_ENTITY_COLLISION(sheet, true, true, false);
        FREEZE_ENTITY_POSITION(sheet, true);
        enabled = !GET_ENTITY_COLLISION_DISABLED(sheet);
    }
    bool place(const Cargo &load, Entity truck, V base, float tilt, float progress,
               const DeckSpec &spec) {
        const float settled = ease((progress - .68f) / .32f);
        Pose lip{};
        lip.p = {0, base.y + spec.lip,
                 base.z + spec.bottom + (spec.slotZ - spec.bottom - .045f) * (1.f - settled)};
        V toe = roll(lip, base, progress, tilt, spec).p;
        V foot = point(truck, toe.y, 0, toe.z);
        V side = point(truck, toe.y, 1, toe.z);
        V right{side.x - foot.x, side.y - foot.y, side.z - foot.z};
        if (!isfinite(foot.z) || !(hypotf(right.x, right.y) > .90f) || !(fabsf(right.z) < .35f))
            return false;
        bool first = !enabled;
        if (!first && lastTilt == tilt && lastProgress == progress &&
            DeckContact::separation(foot, lastFoot) < .004f &&
            DeckContact::separation(right, axis) < .002f)
            return true;
        // Match the moved tyre surface at the frame seam. Using the stowed
        // bed height here made the hidden sheet progressively higher than
        // the visible deck under the leading axle.
        const float seam = base.y - 1.90f;
        Pose track{};
        track.p = {0, base.y, base.z + spec.slotZ};
        V movedTrack = roll(track, base, 1, tilt, spec).p;
        const float tread = movedTrack.z + (seam - movedTrack.y) * tanf(tilt);
        V edge = point(truck, seam, 0, fmaxf(tread + .008f, base.z + spec.slotZ - .075f));
        V fullyLowered = DeckContact::toe(base, tilt, 1, spec);
        V roadFoot = point(truck, fullyLowered.y, 0, fullyLowered.z);
        float distance = hypotf(roadFoot.x - edge.x, roadFoot.y - edge.y);
        if (!(distance > 3.25f && distance < 4.5f))
            return false;
        float landingPitch = atan2f(edge.z - roadFoot.z - .045f, distance);
        float angle = tilt * ease((progress - .48f) / .52f);
        auto forward = point(truck, toe.y + cosf(angle), 0, toe.z + sinf(angle));
        float motionPitch = atan2f(forward.z - foot.z, hypotf(forward.x - foot.x, forward.y - foot.y));
        pitch = motionPitch + (landingPitch - motionPitch) * settled;
        float bank = -asinf(right.z / cosf(pitch));
        float heading = atan2f(right.y, right.x) - atan2f(sinf(pitch) * sinf(bank), cosf(bank));
        float dx = (.0625f + offset) * cosf(bank);
        float dz = -(.0625f + offset) * sinf(bank);
        float dy = -toeY * cosf(pitch) - dz * sinf(pitch);
        V center{foot.x + cosf(heading) * dx - sinf(heading) * dy,
                 foot.y + sinf(heading) * dx + cosf(heading) * dy,
                 foot.z + dz * cosf(pitch) - toeY * sinf(pitch)};
        if (!isfinite(center.x) || !isfinite(center.y) || !isfinite(center.z))
            return false;
        SET_ENTITY_ROTATION(sheet, {pitch, bank, heading}, 2, false);
        SET_ENTITY_COORDS_NO_OFFSET(sheet, center, false, false, false, 0);
        lastFoot = foot;
        lastTilt = tilt;
        lastProgress = progress;
        axis = right;
        if (first) {
            V got = point(sheet, toeY, -.0625f - offset, 0);
            if (!(DeckContact::separation(foot, got) < .025f))
                return false;
            enable(load, truck);
            char line[144];
            snprintf(line, sizeof line, "Benson surface: enabled=%d pitch=%.2f seamZ=%.3f footZ=%.3f",
                     enabled, pitch * 57.29578f, edge.z, got.z);
            logLine(line);
        }
        return enabled;
    }
    bool update(const Cargo &load, Entity truck, V base, float dt, float tilt, float progress,
                const DeckSpec &spec, float shift = 0) {
        rebuildDelay = fmaxf(0.f, rebuildDelay - dt);
        if (!same(sheet, Steel)) {
            if (sheet.valid()) {
                if (rebuildDelay > 0) {
                    logLine("Benson surface: object lost repeatedly.");
                    return false;
                }
                *this = {};
                logLine("Benson surface: object lost, rebuilding.");
            }
            V spawn = point(truck, base.y - 3.9f, 0, -5.f);
            if (!spawnObject(Steel, spawn, &sheet) || !same(sheet, Steel))
                return false;
            SET_ENTITY_COLLISION(sheet, false, true, false);
            // Some game builds omit hidden props from physics queries.
            // Keep the prop active and set its render alpha to zero.
            SET_ENTITY_ALPHA(sheet, 0, false);
            SET_ENTITY_VISIBLE(sheet, true);
            FREEZE_ENTITY_POSITION(sheet, true);
            if (!carrier(truck))
                return false;
            check = .16f;
            rebuildDelay = 1.f;
        }
        offset = shift;
        if (!place(load, truck, base, tilt, progress, spec))
            return false;
        if (load.truck == truck && load.car.valid() && connected(load))
            SET_ENTITY_NO_COLLISION_ENTITY(sheet, load.car, true);
        if (progress < 1.f || (check -= dt) > 0)
            return true;
        if (verified) {
            check = .75f;
            if (GET_ENTITY_COLLISION_DISABLED(sheet)) {
                enable(load, truck);
                verified = false;
                attempts = 0;
            }
            return enabled;
        }
        check = .25f;
        int hits = 0, blocked = 0;
        // Check each outer track independently, outside the overlapping area.
        for (float x : {offset ? copysignf(.55f, offset) : -.78f,
                        offset ? copysignf(1.19f, offset) : .78f}) {
            for (float y : {-3.94f, -3.55f, -1.85f, .45f}) {
                V want = surfacePoint(sheet, y, x);
                auto h = verticalHit(want, truck, truck);
                hits += h.entity == sheet && fabsf(h.z - want.z) < .12f;
                blocked += h.entity != sheet && alive(h.entity) && IS_ENTITY_A_VEHICLE(h.entity);
            }
        }
        // A vehicle between the probe and the surface is not a failure.
        if (blocked) {
            check = 1.f;
            return true;
        }
        if (attempts < 6)
            ++attempts;
        char line[112];
        snprintf(line, sizeof line, "Benson surface: wheel probes %d/8 offset=%.2f", hits, offset);
        if (attempts <= 5 || hits == 8)
            logLine(line);
        if (hits == 8) {
            verified = true;
            check = .75f;
        } else if (attempts >= 5) {
            if (attempts == 5)
                logLine("Benson surface: incomplete wheel coverage, keeping support in place.");
            check = 3.f;
        }
        return enabled;
    }
};
