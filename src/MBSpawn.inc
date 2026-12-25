// F10 operates only on the new handle returned by spawnVehicle.
namespace mbSpawn {
static bool press(DWORD key, BOOL alt, BOOL ctrl, BOOL shift, BOOL held, BOOL up) {
    return key == VK_F10 && !alt && !ctrl && !shift && !held && !up;
}
struct Fit {
    Entity truck{};
    int scans{}, installs{};
    float delay{};
    void tick(float dt) {
        if (!truck.valid() || (delay -= dt) > 0)
            return;
        if (!same(truck, MB210) || alive(VEHICLE::GET_DRIVER_OF_VEHICLE(truck)) ||
            (findVehicle(truck) && (slideActive(truck) || steelFor(truck)->mode != Idle ||
                                    cargoFor(truck)->car.valid()))) {
            *this = {};
            return;
        }
        delay = .35f;
        ++scans;
        uint32_t parts[512]{}, bed{}, cargo{};
        int n = getVehicleParts(truck, parts, 512);
        bool valid = n > 0 && n <= 512;
        if (valid) {
            for (int i = 0; i < n; ++i) {
                if (knownSlot(truckbedIds, parts[i]))
                    bed = parts[i];
                if (isCargo(MB210, parts[i]))
                    cargo = parts[i];
            }
        }
        int bone = GET_ENTITY_BONE_INDEX_BY_NAME(truck, largeBed.bone);
        int slot = GET_ENTITY_BONE_INDEX_BY_NAME(truck, 0xa4f43033u);
        char line[144];
        snprintf(line, sizeof line, "MB2-10 spawn: scan=%d bed=%08x cargo=%08x bone=%d slot=%d",
                 scans, bed, cargo, bone, slot);
        logLine(line);
        if (valid && !cargo && bed == MBTransport && bone >= 0 && slot >= 0 && scans >= 3) {
            lastBenson = truck;
            *this = {};
            return logLine("MB2-10: carrier ready.");
        }
        if (valid && scans >= 2 && scans <= 6) {
            if (cargo)
                removeVehiclePart(truck, cargo);
            if (bed != MBTransport && installs < 2 && (scans == 2 || scans >= 5)) {
                ++installs;
                logLine(addVehiclePart(truck, MBTransport) ? "MB2-10: large carrier bed requested."
                                                            : "MB2-10: bed refused.");
            }
        }
        if (scans >= 12) {
            *this = {};
            logLine("MB2-10: could not verify sliding bed. Check vise.log.");
        }
    }
};
#ifndef MULE_TEST
static Fit fit;
static std::atomic<bool> requested{};
static void tick(float dt) {
    fit.tick(dt);
    if (!requested.exchange(false))
        return;
    static uint64_t again{};
    if (!gameInView() || GetTickCount64() < again || fit.truck.valid())
        return;
    Ped ped = PLAYER::PLAYER_PED_ID();
    if (!alive(ped) || alive(PED::GET_VEHICLE_PED_IS_USING(ped, false)))
        return logLine("MB2-10: stand on foot facing an open road.");
    V pos = point(ped, 12.f);
    float heading = GET_ENTITY_HEADING(ped), z = ground(pos);
    if (!isfinite(heading) || !isfinite(pos.x) || !isfinite(pos.y) || !isfinite(z))
        return logLine("MB2-10: no road 12 m ahead.");
    for (float y : {-6.2f, -4.f, -2.f, 0.f, 2.f, 4.5f}) {
        for (float x : {-1.5f, 0.f, 1.5f}) {
            V at = point(ped, 12.f + y, x);
            auto hit = verticalHit(at, {}, ped);
            if (!isfinite(hit.z) || fabsf(hit.z - z) > .45f || alive(hit.entity))
                return logLine("MB2-10: road blocked or uneven.");
        }
    }
    again = GetTickCount64() + 3000;
    pos.z = z + 1.32f;
    Entity h{};
    if (!spawnVehicle(MB210, pos, heading, &h) || !same(h, MB210))
        return logLine("MB2-10: spawn failed.");
    fit = {h};
    logLine("MB2-10: fitting carrier. Wait for Ready.");
}
#endif
} // namespace mbSpawn
