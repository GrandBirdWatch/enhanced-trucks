// Alternative to the body-length estimate. Require all four wheel centres
// on the sheet and two hits on this car, one between each pair of tyres.
static bool scoopAxles(const Ramp &ramp, Entity sheet) {
    const auto car = ramp.scoop.car;
    float y[2]{};
    int index = 0;
    constexpr const char *pairs[][2] = {{"wheel_lf","wheel_rf"},{"wheel_lr","wheel_rr"}};
    for (const auto &pair : pairs) {
        V mid{};
        float first{};
        for (auto name : pair) {
            int bone = GET_ENTITY_BONE_INDEX_BY_NAME(car,labelHash(name,true));
            if (bone < 0) return false;
            V hub = game::invoke<V>(vise::natives::ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE,car,bone);
            V p = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(sheet,hub);
            float along = p.y-ramp.rear;
            if (!(fabsf(p.x+.0625f+ramp.supportX)<(ramp.supportX ? 1.80f : 1.275f) &&
                  along>.15f && along<6.55f && p.z>.14f && p.z<.95f)) return false;
            if (name==pair[0]) first=p.x;
            else if (fabsf(p.x-first)<.9f) return false;
            mid.x += p.x*.5f;
            mid.y += p.y*.5f;
        }
        y[index++] = mid.y;
        if (verticalHit(point(sheet,mid.y,mid.x,.045f),ramp.truck,ramp.truck).entity != car) return false;
    }
    return fabsf(y[0]-y[1])>1.25f;
}
// Re-authorize every frame. No AI task, persistent handbrake, steering
// lock or attachment to undo on driver change, handoff or departure.
static void guideFrontWheels(Ramp &ramp, Entity sheet, V root, float along, float dt) {
    namespace e = vise::natives::ENTITY;
    const Entity car = ramp.scoop.car;
    const auto driver = VEHICLE::GET_DRIVER_OF_VEHICLE(car);
    if (!alive(driver) || driver==PLAYER::PLAYER_PED_ID() || PED::IS_PED_A_PLAYER(driver) ||
        driven()!=ramp.truck || nativeLink(ramp.truck,car)) return;
    const V start = point(sheet), right = point(sheet,0,1);
    const float width = hypotf(right.x-start.x,right.y-start.y);
    if (!(width>.85f && width<1.01f)) return;
    const float x = (right.x-start.x)/width, y = (right.y-start.y)/width;
    const auto truckV = game::invoke<V>(e::GET_ENTITY_VELOCITY,ramp.truck,-1);
    const auto turn = game::invoke<V>(e::GET_ENTITY_ROTATION_VELOCITY,ramp.truck);
    auto v = game::invoke<V>(e::GET_ENTITY_VELOCITY,car,-1);
    auto angular = game::invoke<V>(e::GET_ENTITY_ROTATION_VELOCITY,car);
    // Match the truck's yaw and the lateral velocity at this point on
    // the bed, including the sweep of its tail while turning.
    const V origin = point(ramp.truck);
    const float slip = x*(v.x-truckV.x+turn.z*(root.y-origin.y)) +
                       y*(v.y-truckV.y-turn.z*(root.x-origin.x));
    if (!(isfinite(slip) && isfinite(v.z) && isfinite(angular.x) && isfinite(angular.y) &&
          isfinite(angular.z) && fabsf(turn.z)<2.f)) return;
    game::invoke<void>(vise::natives::VEHICLE::SET_VEHICLE_STEER_BIAS,car,0.f);
    if (fabsf(angular.z-turn.z)>.001f) {
        angular.z = turn.z;
        game::invoke<void>(e::SET_ENTITY_ANGULAR_VELOCITY,car,angular);
    }
    if (fabsf(slip)>.025f) {
        const float amount = std::clamp(slip,-dt*12.f,dt*12.f);
        v.x -= amount*x;
        v.y -= amount*y;
        game::invoke<void>(e::SET_ENTITY_VELOCITY,car,v);
    }
    if (!ramp.scoop.wheels.frontHeld) {
        char line[128];
        snprintf(line,sizeof line,"Benson scoop: NPC front wheels held at %.2f m, slip=%.2f.",along,slip);
        logLine(line);
        ramp.scoop.wheels.frontHeld = true;
    }
}
// A frozen sheet moved by the script can pass through a tyre between
// physics steps. Supply only the missing vertical speed at a penetrating
// axle. The NPC steering guard below operates independently of lift.
static void supportScoop(Ramp &ramp, Entity sheet, float dt) {
    namespace e = vise::natives::ENTITY;
    auto &s = ramp.scoop;
    auto &w = s.wheels;
    const Entity car = s.car;
    if (!(dt > 0 && dt <= .10f) || !same(car,s.model) || IS_ENTITY_ATTACHED(car) ||
        cargoOwner(car).valid() || !same(sheet,Steel) || GET_ENTITY_COLLISION_DISABLED(sheet))
        return;
    const float alignment = fabsf(cosf(GET_ENTITY_HEADING(car)-GET_ENTITY_HEADING(ramp.truck)));
    if (!(alignment>.86f)) return;
    const bool slow = fabsf(GET_ENTITY_SPEED(ramp.truck)) < 2.5f && fabsf(GET_ENTITY_SPEED(car)) < 2.5f;
    const bool first = !w.measured;
    if (first) {
        alignas(16) V lo{}, hi{};
        bounds(s.model,lo,hi);
        if (!carrierSizeFits(ramp.key,hi.x-lo.x,hi.y-lo.y)) return;
        w.measured = true;
    }
    const float half = ramp.supportX ? 1.90f : 1.375f;
    const V root = point(car);
    const V centre = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(sheet,root);
    const float side = fabsf(centre.x + .0625f + ramp.supportX);
    if (!(side<1.1f && centre.y-ramp.rear > -4.f && centre.y-ramp.rear < 5.75f)) return;
    V axle[2]{};
    float depth[2]{};
    constexpr const char *names[] = {"wheel_lf","wheel_rf","wheel_lr","wheel_rr"};
    int measured = 0;
    V fronts[2]{};
    int contact = 0;
    for (int i=0; i<4; ++i) {
        int bone = GET_ENTITY_BONE_INDEX_BY_NAME(car,labelHash(names[i],true));
        if (bone < 0) continue;
        V hub = game::invoke<V>(e::GET_WORLD_POSITION_OF_ENTITY_BONE, car, bone);
        if (!(DeckContact::separation(root,hub) < 4.5f)) continue;
        V p = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(sheet,hub);
        float along = p.y-ramp.rear;
        // Measure the loaded tyre on the road, before it reaches the lip.
        // Do not infer a radius from body bounds, which include bodywork.
        if (!w.radius[i] && along < .08f) {
            float radius = hub.z - DeckContact::height(hub,car);
            if (radius > .17f && radius < .75f) w.radius[i] = radius;
        }
        if (i<2 && along>=0 && along<length && fabsf(p.x+.0625f+ramp.supportX)<half &&
            p.z>.03f && p.z<(w.radius[i]>0 ? w.radius[i]+.19f : .75f)) {
            fronts[i]=p;
            ++contact;
        }
        if (!(w.radius[i] > 0)) continue;
        ++measured;
        auto &a = axle[i/2];
        a.x += hub.x*.5f;
        a.y += hub.y*.5f;
        if (!(fabsf(p.x+.0625f+ramp.supportX) < half && along > -.15f && along < length &&
              p.z > -.04f)) continue;
        // Round tyre touching the rear edge, then the flat upper face.
        float dy = fminf(0,along);
        float gap = .045f + sqrtf(w.radius[i]*w.radius[i]-dy*dy) - p.z;
        depth[i/2] = fmaxf(depth[i/2],gap);
    }
    if (first) {
        char line[128];
        snprintf(line,sizeof line,"Benson scoop: road wheels %d/4 radii=%.2f %.2f %.2f %.2f.",
                 measured,w.radius[0],w.radius[1],w.radius[2],w.radius[3]);
        logLine(line);
    }
    if (contact==2 && fabsf(fronts[0].x-fronts[1].x)>.90f &&
        fabsf(fronts[0].y-fronts[1].y)<1.35f)
        guideFrontWheels(ramp,sheet,root,centre.y-ramp.rear,dt);
    else
        w.frontHeld = false;
    if (!slow || side>=.8f || alignment<=.94f || measured != 4 || fmaxf(depth[0],depth[1]) < .012f) return;
    float dx = axle[0].x-axle[1].x, dy = axle[0].y-axle[1].y;
    float span = hypotf(dx,dy);
    if (!(span > 1.25f && span < 5.6f)) return;
    dx /= span;
    dy /= span;
    float rear = (axle[1].x-root.x)*dx + (axle[1].y-root.y)*dy;
    float front = rear+span;
    if (!(rear < -.1f && front > .1f)) return;
    V v = game::invoke<V>(e::GET_ENTITY_VELOCITY,car,-1);
    V carrierV = game::invoke<V>(e::GET_ENTITY_VELOCITY,ramp.truck,-1);
    V angular = game::invoke<V>(e::GET_ENTITY_ROTATION_VELOCITY,car);
    V start = point(sheet), end = point(sheet,1);
    float run = hypotf(end.x-start.x,end.y-start.y);
    if (!(run > .85f && run < 1.01f && fabsf(end.z-start.z) < .55f &&
          fabsf(v.z) < 1.5f && fabsf(angular.x) < 1.f && fabsf(angular.y) < 1.f &&
          fabsf(angular.z) < 1.f)) return;
    float speed = ((v.x-carrierV.x)*(end.x-start.x)+(v.y-carrierV.y)*(end.y-start.y))/run;
    if (!(speed > -.05f && speed < 3.f)) return;
    float climb = speed*(end.z-start.z)/run;
    float pitchRate = angular.x*dy-angular.y*dx;
    auto lift = [&](float d, float arm) {
        if (d < .012f) return 0.f;
        float want = fminf(1.12f,climb + 6.f*(d-.008f));
        return std::clamp(want-v.z-pitchRate*arm,0.f,fminf(.65f,dt*23.f));
    };
    float f = lift(depth[0],front), r = lift(depth[1],rear);
    if (!(f > 0 || r > 0)) return;
    float rate = (f-r)/span;
    v.z += r-rate*rear;
    angular.x += rate*dy;
    angular.y -= rate*dx;
    if (!w.lifted) PHYSICS::ACTIVATE_PHYSICS(car);
    game::invoke<void>(e::SET_ENTITY_VELOCITY,car,v);
    game::invoke<void>(e::SET_ENTITY_ANGULAR_VELOCITY,car,angular);
    if (!w.lifted) {
        char line[128];
        snprintf(line,sizeof line,"Benson scoop: axle lift front=%.3f rear=%.3f at %.2f m, speed=%.2f.",
                 depth[0],depth[1],centre.y-ramp.rear,speed);
        logLine(line);
        w.lifted = true;
    }
}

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
                if (h.entity != sheet && alive(h.entity) && IS_ENTITY_A_VEHICLE(h.entity) &&
                    driven() == truck) {
                    // A bumper can cover the first probe before its tyre
                    // arrives. Still require a hit on this exact sheet.
                    auto under = verticalHit(want, truck, h.entity);
                    if (under.entity == sheet) h = under;
                }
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
