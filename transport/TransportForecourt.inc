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

// Only public poi_cat_pay_n_spray businesses, outside the pickup district.
static constexpr Site deliveryShops[] = {
    {{-3959.20f, 5004.60f, 18.40f}, 0, 0, 0xDEDE6F51u, uiText::Id::MudClub},
    {{-1850.20f, 5649.40f, 28.70f}, 0, 0, 0x22818A74u, uiText::Id::Willie},
    {{-1611.90f, 390.00f, 6.80f}, 0, 0, 0x4AF2946Eu, uiText::Id::ViceCustoms}
};

static constexpr const Site &deliveryShop(uint64_t index) {
    return deliveryShops[index % std::size(deliveryShops)];
}

// Face away from the showroom. Each bay is relative to the door, never to the truck.
template <typename Check>
static bool findCargoSpace(Site &spot, V lo, V hi, Check check) {
    const float heading = dispatcherEntrance.heading;
    const float c = cosf(heading), s = sinf(heading);
    auto offset = [&](V p, float right, float ahead) -> V {
        return {p.x + c * right - s * ahead, p.y + s * right + c * ahead, p.z};
    };
    for (float side : {4.8f, -4.5f, 7.8f, -7.5f}) {
        V center = offset(dispatcherEntrance.pos, side, 3.1f);
        if (!check(center, 3.1f) || fabsf(center.z - dispatcherEntrance.pos.z) > 1.5f)
            continue;
        bool clear = true;
        for (float x : {lo.x - .15f, hi.x + .15f}) {
            for (float y : {lo.y - .15f, hi.y + .15f}) {
                V corner = offset(center, x, y);
                if (!check(corner, .4f) || fabsf(corner.z - center.z) > .55f) {
                    clear = false;
                    break;
                }
            }
            if (!clear)
                break;
        }
        if (!clear)
            continue;
        spot.pos = center;
        spot.pos.z += .35f;
        spot.heading = heading;
        return true;
    }
    return false;
}
