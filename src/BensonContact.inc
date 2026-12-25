// Stop the deck against the world, ignoring the truck, its cargo and the
// movable wheel support. Dimensions are in the E5AD64B7 main bed frame.
struct DeckContact {
    DeckSpec spec = standardBed;
    static constexpr float pad = .009f;
    static constexpr float maxTilt = .384f;
    float tilt = nominalTilt, landing = nominalTilt;
    V previous{}, side{};
    bool sampled{};
    float wait{};
    static V toe(V base, float tilt, float progress = 1, const DeckSpec &shape = standardBed) {
        Pose p{};
        p.p = {0, base.y + shape.lip, base.z + shape.bottom};
        return roll(p, base, progress, tilt, shape).p;
    }
    static float height(V at, Entity truck) {
        V a = at, b = at;
        a.z += 1.65f;
        b.z -= 2.5f;
        int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, 1, truck, 7);
        alignas(16) V pos{}, normal{};
        alignas(16) Entity entity{};
        alignas(16) int hit[4]{};
        if (ray && SHAPETEST::GET_SHAPE_TEST_RESULT(ray, (Any)hit, (Any)&pos, (Any)&normal,
                                                   (Any)&entity, false) == 2 &&
            hit[0] && pos.z >= b.z && pos.z <= a.z &&
            (!entity.valid() || (entity != truck && !same(entity, Steel) && !IS_ENTITY_A_VEHICLE(entity))))
            return pos.z;
        return NAN;
    }
    static float separation(V a, V b) {
        return fmaxf(fabsf(a.z - b.z), hypotf(a.x - b.x, a.y - b.y));
    }
    // During the last part of the slide a curb can lie under the moving
    // edge even though the final landing point is clear.
    float sweep(Entity truck, V base, float progress) const {
        if (progress < .70f || progress >= 1.f)
            return landing;
        V tip = toe(base, landing, progress, spec);
        float limit = landing;
        for (float x : {-spec.width, 0.f, spec.width}) {
            V p = point(truck, tip.y, x, tip.z);
            float floor = height(p, truck);
            if (!isfinite(floor) || p.z >= floor + pad)
                continue;
            float lo = 0, hi = limit;
            for (int i = 0; i < 11; ++i) {
                float a = (lo + hi) * .5f;
                V edge = toe(base, a, progress, spec);
                if (point(truck, edge.y, x, edge.z).z >= floor + pad)
                    lo = a;
                else
                    hi = a;
            }
            limit = lo;
        }
        return limit;
    }
    bool update(Entity truck, V base, float dt, float progress = 1.f) {
        sample(truck, base, dt);
        float target = sweep(truck, base, progress);
        if (fabsf(target - tilt) < .00045f)
            return false;
        tilt = target;
        return true;
    }
    void sample(Entity truck, V base, float dt) {
        V tip = toe(base, nominalTilt, 1, spec);
        V center = point(truck, tip.y, 0, tip.z);
        V corner = point(truck, tip.y, 1.37f, tip.z);
        wait -= dt;
        if (sampled && separation(center, previous) < .006f &&
            separation(corner, side) < .006f && wait > 0)
            return;
        // Solve in the truck's local frame, so suspension pitch and road
        // camber affect the limit even when the truck is standing still.
        float rear = base.y - 1.50f, top = base.z + spec.hinge + .035f;
        V rail = point(truck, rear, 0, top);
        float dzY = point(truck, rear + 1, 0, top).z - rail.z;
        float dzZ = point(truck, rear, 0, top + 1).z - rail.z;
        float dzX = (corner.z - center.z) / 1.37f;
        if (!(dzZ > .75f && dzZ < 1.1f))
            return;
        float target = landing;
        int hits = 0;
        for (int pass = 0; pass < 3; ++pass) {
            float limit = maxTilt;
            int count = 0;
            // Include the support's wider corners, deck underside and both
            // side rails where their bevel ends 62 cm forward of the lip.
            float w = spec.width, railX = fmaxf(1.21f, w);
            for (auto v : {V{-1.37f, spec.lip, spec.bottom}, V{-w, spec.lip, spec.bottom},
                           V{0, spec.lip, spec.bottom}, V{w, spec.lip, spec.bottom},
                           V{1.37f, spec.lip, spec.bottom}, V{-railX, spec.railY, spec.railZ},
                           V{railX, spec.railY, spec.railZ}}) {
                float y = v.y - 2.5f, z = v.z - spec.hinge;
                float along = rear + y * cosf(target) - z * sinf(target);
                float up = top + y * sinf(target) + z * cosf(target);
                V at = point(truck, along, v.x, up);
                float floor = height(at, truck);
                // Only before creating the wheel support. A later ground
                // query could pick up the sheet itself and ratchet upward.
                if (!isfinite(floor) && !sampled && !v.x)
                    floor = ground(at);
                if (!isfinite(floor))
                    continue;
                ++count;
                float lo = 0, hi = maxTilt;
                for (int n = 0; n < 13; ++n) {
                    float a = (lo + hi) * .5f;
                    float h = rail.z + v.x * dzX + (y * dzY + z * dzZ) * cosf(a) +
                              (y * dzZ - z * dzY) * sinf(a);
                    if (h >= floor + pad)
                        lo = a;
                    else
                        hi = a;
                }
                limit = fminf(limit, lo);
            }
            if (!count)
                break;
            hits = count;
            float change = fabsf(limit - target);
            target = limit;
            if (change < .001f)
                break;
        }
        previous = center;
        side = corner;
        wait = hits == 7 ? 1.f : .25f;
        if (!hits) {
            if (!sampled)
                logLine("Benson contact: no static ground, holding deck level.");
            target = sampled ? landing : 0;
        }
        if (!sampled || fabsf(target - landing) > .03f) {
            char msg[120];
            snprintf(msg, sizeof msg, "Benson contact: ground=%d/7 tilt=%.2f deg", hits, target * 57.29578f);
            logLine(msg);
        }
        sampled = true;
        landing = target;
    }
};
