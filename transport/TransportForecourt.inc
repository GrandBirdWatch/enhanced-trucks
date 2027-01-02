// A greeting can arrive while VISE is still creating the display vehicle.
// Keep the request through cancellation so a late result cannot start a new job.
struct CargoRequest {
    enum class Owner { None, Preview, Order };
    enum class Result { Display, Load, Release };
    Owner owner{};
    bool pending() const { return owner != Owner::None; }
    bool previousOrder() const { return owner == Owner::Order; }
    void submit(bool preview) { owner = preview ? Owner::Preview : Owner::Order; }
    void accept() {
        if (owner == Owner::Preview)
            owner = Owner::Order;
    }
    Result finish(bool active, bool nearShop) {
        const auto source = owner;
        owner = Owner::None;
        if (source == Owner::Order && active)
            return Result::Load;
        if (source == Owner::Preview && nearShop && !active)
            return Result::Display;
        return Result::Release;
    }
};

// 1.0.2.1 world_poi_catalog.hpp. Keep the original three indices for saved Wyatt jobs.
static constexpr Site deliveryShops[] = {
    {{-3959.20f, 5004.60f, 18.40f}, 0, 0, 0xDEDE6F51u, uiText::Id::MudClub},
    {{-1850.20f, 5649.40f, 28.70f}, 0, 0, 0x22818A74u, uiText::Id::Willie},
    {{-1611.90f, 390.00f, 6.80f}, 0, 0, 0x4AF2946Eu, uiText::Id::ViceCustoms},
    {{-6633.10f, -133.90f, 7.f}, 0, 0, 0xA12C7E4Eu, uiText::Id::CapriClassic, "Capri Classic"},
    {{-3092.30f, -6616.10f, 2.4f}, 0, 0, 0xFAB575E7u, uiText::Id::CoastalAuto, "Coastal Auto Care"},
    {{-2680.20f, 4034.65f, 23.5f}, 0, 0, 0x9BA1AEFEu, uiText::Id::WyattMotors, "Wyatt Motors"},
    {{-250.40f, 1957.70f, 3.5f}, 0, 0, 0xF780CAA4u, uiText::Id::StockyardSpeedshop, "Stockyard Speedshop"},
    {{-872.30f, 975.f, 4.8f}, 0, 0, 0xA18DFE8Cu, uiText::Id::RideoutCustoms, "Rideout Customs"},
    {{-2243.80f, 287.40f, 4.7f}, 0, 0, 0x43A5885Au, uiText::Id::LowballersCustoms, "Lowballers Customs"}
};

static constexpr const Site &deliveryShop(uint64_t index) {
    return deliveryShops[index % std::size(deliveryShops)];
}

struct Depot {
    unsigned origin;
    const wchar_t *setting;
    unsigned stops[8];
};
static constexpr Depot depots[] = {
    {5, L"NextShop", {0,1,2,4,6,3,7,8}},
    {0, L"MudClub", {5,3,1,7,4,2,8,6}},
    {2, L"Vice", {6,4,8,5,7,0,3,1}},
    {3, L"Capri", {8,0,4,6,1,7,5,2}},
    {4, L"Coastal", {2,7,3,1,8,6,0,5}}
};
// GPS approach anchors, separate from shop POIs used for dispatch and fares.
// 1.0.2.1 streamed path nodes (region/index) or aisles between levels.rpf
// parking rows. Recheck locally once ground and interiors are streamed.
struct UnloadPoint { V pos; float heading; };
static constexpr UnloadPoint approaches[] = {
    {{-3947.78f, 4995.26f, 18.24f}, .04f},   // Mud Club, 2962/683
    {{-1850.20f, 5627.40f, 28.70f}, 0.f},    // Willie, provisional approach, resolve road on arrival
    {{-1573.958f, 357.095f, 2.36f}, -1.041f}, // Vice, outdoor stripe pair 9779
    {{-6668.5f, -103.1f, 6.67f}, 1.27f},     // Capri, beside row 3717
    {{-3104.35f, -6616.54f, 2.45f}, -1.f},     // Coastal, along rows 66/67
    {{-2694.10f, 4059.86f, 23.02f}, -1.11f}, // Wyatt, 2844/747
    {{-267.41f, 1959.09f, 2.69f}, 0.f},      // Stockyard, 2609/762 between 7573/7574
    {{-887.39f, 985.17f, 2.09f}, 0.f},       // Rideout, 2488/1636
    {{-2218.1f, 290.5f, 2.48f}, .09f}        // Lowballers, between rows 4917 and 4915/4916
};
static_assert(std::size(approaches) == std::size(deliveryShops));
static Site unloadSite(unsigned depot, unsigned step) {
    const auto index = depots[depot].stops[step % std::size(depots[depot].stops)];
    Site site = deliveryShop(index);
    site.pos = approaches[index].pos;
    site.heading = approaches[index].heading;
    return site;
}

struct Consignment {
    uint64_t model;
    const char *name;
    uiText::Id localizedName{uiText::Id::Count};
    const char *displayName() const {
        return localizedName == uiText::Id::Count ? name : uiText::get(localizedName);
    }
};
static constexpr Consignment fleet[] = {
    {0x17E47FD641C94862ull, "Sultan", uiText::Id::Sultan}, {0xF061C09618DF81F2ull, "Comet S2", uiText::Id::CometS2},
    {0x4892BE1F9E76DE37ull, "Banshee", uiText::Id::Banshee}, {0x4956E53AFB9AE09Aull, "Sentinel '85", uiText::Id::Sentinel85},
    {0xD13C87879EDBAE35ull, "Comet '88", uiText::Id::Comet88}
};
constexpr unsigned depotCount = std::size(depots), stopCount = std::size(depots[0].stops);
static const Site &originAt(unsigned hub) { return deliveryShop(depots[hub].origin); }
static const Site &destination(unsigned hub, unsigned step) {
    return deliveryShop(depots[hub].stops[step % stopCount]);
}
static const Consignment &shipment(unsigned hub, unsigned step) {
    return fleet[(hub + step) % std::size(fleet)];
}
static int quote(unsigned hub, unsigned step) {
    const float metres = distance(originAt(hub).pos, destination(hub, step).pos);
    return 600 + 100 * int(std::lround(metres / 400.f));
}
static unsigned nearestDepot(V player) {
    unsigned best = 0;
    for (unsigned i = 1; i < depotCount; ++i)
        if (distance(player, originAt(i).pos) < distance(player, originAt(best).pos))
            best = i;
    return best;
}

// GTA VI 1.0.2.1, levels.rpf. Surveyed between pairs of painted stripes,
// nearest first. Dimensions are the perpendicular gap and stripe length.
// IDs identify the filtered stripe pairs in the parking survey. The Mud
// Club yard has no mapped or painted stalls within 650 m.
struct CargoBay { V pos; float heading, width, length; };
static constexpr CargoBay parking[][8] = {
    { // Wyatt Motors
        {{-2709.062f, 4081.348f, 23.238f}, -1.068f, 3.494f, 6.258f}, // 12126
        {{-2659.496f, 3983.028f, 23.509f}, -2.664f, 3.512f, 5.881f}, // 12113
        {{-2723.120f, 4071.108f, 23.244f}, 3.030f, 3.566f, 6.354f}, // 12051
        {{-2665.338f, 3980.021f, 23.529f}, -2.664f, 3.698f, 5.868f}, // 12111
        {{-2668.510f, 3978.411f, 23.535f}, -2.667f, 3.416f, 5.822f}, // 12110
        {{-2693.264f, 3978.175f, 23.467f}, -1.110f, 3.315f, 5.512f}, // 12105
        {{-2726.876f, 4069.172f, 23.243f}, 3.036f, 3.481f, 6.363f}, // 12049
        {{-2710.761f, 4084.331f, 23.239f}, -1.065f, 3.371f, 6.363f}, // 12125
    },
    { // Mud Club (unmarked)
    },
    { // Vice Auto Customs
        {{-1606.248f, 362.702f, 2.349f}, -2.725f, 3.733f, 6.162f}, // 9770
        {{-1609.500f, 360.957f, 2.349f}, -2.725f, 3.626f, 6.162f}, // 9769
        {{-1595.752f, 355.791f, 2.349f}, -1.103f, 3.751f, 6.162f}, // 9767
        {{-1594.159f, 352.596f, 2.349f}, -1.103f, 3.389f, 6.162f}, // 9768
        {{-1582.104f, 356.377f, 2.349f}, -1.059f, 3.345f, 6.162f}, // 9773
        {{-1575.708f, 360.049f, 2.349f}, -1.041f, 3.430f, 6.161f}, // 9777
        {{-1580.437f, 353.411f, 2.349f}, -1.059f, 3.459f, 6.163f}, // 9774
        {{-1573.958f, 357.095f, 2.349f}, -1.041f, 3.436f, 6.160f}, // 9779
    },
    { // Capri Classic
        {{-6660.358f, -98.633f, 6.671f}, -0.270f, 3.312f, 6.259f}, // 2667
        {{-6663.652f, -97.703f, 6.672f}, -0.259f, 3.533f, 6.345f}, // 2666
        {{-6667.070f, -96.688f, 6.672f}, -0.269f, 3.595f, 6.398f}, // 2668
        {{-6670.392f, -95.650f, 6.671f}, -0.277f, 3.364f, 6.366f}, // 2669
        {{-6673.597f, -94.694f, 6.672f}, -0.280f, 3.325f, 6.392f}, // 2665
        {{-6575.917f, -123.220f, 7.231f}, 3.007f, 3.766f, 6.620f}, // 2670
        {{-6676.787f, -93.719f, 6.698f}, -0.282f, 3.345f, 6.356f}, // 2664
        {{-6572.194f, -123.804f, 7.290f}, 3.007f, 3.769f, 6.620f}, // 2671
    },
    { // Coastal Auto Care
        {{-3100.670f, -6605.803f, 2.481f}, -2.545f, 3.538f, 6.235f}, // 132
        {{-3097.752f, -6603.841f, 2.519f}, -2.553f, 3.494f, 6.288f}, // 131
        {{-3103.584f, -6607.741f, 2.481f}, -2.539f, 3.460f, 6.234f}, // 133
        {{-3058.606f, -6630.962f, 2.002f}, -2.552f, 3.461f, 6.242f}, // 134
        {{-3055.702f, -6629.048f, 2.003f}, -2.553f, 3.494f, 6.287f}, // 139
        {{-3052.802f, -6627.066f, 2.004f}, -2.559f, 3.531f, 6.234f}, // 140
        {{-3049.911f, -6625.087f, 2.005f}, -2.560f, 3.474f, 6.200f}, // 141
        {{-3047.014f, -6623.189f, 2.012f}, -2.554f, 3.451f, 6.253f}, // 138
    },
};
static_assert(std::size(parking) == depotCount);
constexpr unsigned mudClub = 1;
static constexpr unsigned paintedCount(unsigned depot) {
    return depot == mudClub ? 0u : std::size(parking[0]);
}
// Sweep close to the dispatcher first. Rotate the middle ring by half a step
// to cover space between the spokes of the other two rings.
static constexpr float yardRadii[] = {7.5f, 13.f, 19.f};
static constexpr unsigned yardDirections = 8;
static constexpr unsigned cargoAttempts(unsigned depot) {
    // Two neighbours, two axes per yard point and both exits per axis.
    return 2u * (paintedCount(depot) + 2u + 2u * yardDirections * std::size(yardRadii));
}

static CargoBay yardSpace(Site door, unsigned index, bool besideParked) {
    if (besideParked) {
        const float side = index ? -3.8f : 3.8f;
        return {{door.pos.x + cosf(door.heading)*side, door.pos.y + sinf(door.heading)*side, door.pos.z},
                door.heading, 3.8f, 6.4f};
    }
    const unsigned ring = index / (2 * yardDirections);
    if (ring >= std::size(yardRadii))
        return {};
    const float angle = door.heading + (index % yardDirections + .5f * (ring % 2)) *
                        (6.2831853f / yardDirections);
    const float heading = angle + ((index / yardDirections) % 2) * 1.57079633f;
    return {{door.pos.x - sinf(angle)*yardRadii[ring], door.pos.y + cosf(angle)*yardRadii[ring], door.pos.z},
            remainderf(heading, 6.2831853f), 3.8f, 6.4f};
}

// The Vice service area has painted stripes underneath a dumpster and pallets.
// Reject the whole footprint even before the props stream, including yard fallbacks.
static bool serviceAreaBlocked(V center) {
    constexpr V clutter[] = {{-1582.39f,356.62f,2.77f}, {-1581.15f,354.63f,2.35f}};
    for (const V &prop : clutter)
        if (fabsf(center.z - prop.z) < 3.f && distance(center, prop) < 5.5f)
            return true;
    return false;
}

// The entity pivot need not be the centre of the vehicle. Align its actual
// bounding rectangle to the stripes, checking both ends for a clear exit.
template <typename Check, typename Clear>
static bool findCargoSpace(Site &spot, V lo, V hi, Check check, Clear clearLine,
                           const CargoBay &bay, bool reverse) {
    if (serviceAreaBlocked(bay.pos) || !finite(bay.pos) || !std::isfinite(bay.heading) || !finite(lo) || !finite(hi) ||
        hi.x <= lo.x || hi.y <= lo.y || hi.z <= lo.z ||
        hi.x - lo.x + .65f > bay.width || hi.y - lo.y + .35f > bay.length)
        return false;
    const float heading = remainderf(bay.heading + (reverse ? 3.14159265f : 0.f), 6.2831853f);
    const float c = cosf(heading), s = sinf(heading);
    auto offset = [&](V p, float right, float ahead) -> V {
        return {p.x + c * right - s * ahead, p.y + s * right + c * ahead, p.z};
    };
    V center = offset(bay.pos, -.5f * (lo.x + hi.x), -.5f * (lo.y + hi.y));
    if (!check(center, 1.3f) || fabsf(center.z - bay.pos.z) > 1.25f)
        return false;
    for (float x : {lo.x - .15f, hi.x + .15f}) {
        for (float y : {lo.y - .15f, hi.y + .15f, hi.y + 1.85f}) {
            V corner = offset(center, x, y);
            if (!check(corner, .4f) || fabsf(corner.z - center.z) > .55f)
                return false;
        }
    }
    // Include door clearance and the first two metres of the way out.
    const float left = lo.x - .65f, right = hi.x + .65f;
    const float rear = lo.y - .45f, front = hi.y + 2.f;
    for (float height : {.35f, (hi.z - lo.z) * .8f}) {
        V p = center;
        p.z += height;
        V a = offset(p, left, rear), b = offset(p, right, rear);
        V c1 = offset(p, right, front), d = offset(p, left, front);
        if (!clearLine(a,b) || !clearLine(b,c1) || !clearLine(c1,d) || !clearLine(d,a) ||
            !clearLine(a,c1) || !clearLine(b,d) ||
            !clearLine(offset(p, 0, rear), offset(p, 0, front)))
            return false;
    }
    // Props completely inside the perimeter may miss both diagonals.
    V mid = center;
    mid.z += .65f;
    for (float y : {lo.y + .35f, .5f * (lo.y + hi.y), hi.y - .35f})
        if (!clearLine(offset(mid, left, y), offset(mid, right, y))) return false;
    spot.pos = center;
    spot.pos.z += .35f;
    spot.heading = heading;
    return true;
}

static bool withinStall(V pos, V expected) {
    return finite(pos) && distance(pos, expected) <= 1.4f && fabsf(pos.z - expected.z) <= 1.5f;
}
static bool atCargoLot(V pos, V expected) {
    return finite(pos) && distance(pos, expected) <= 22.f && fabsf(pos.z - expected.z) <= 3.f;
}
