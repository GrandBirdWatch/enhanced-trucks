// The carrier stops nearby. Only the unloaded car belongs in this rectangle.
// Site.heading is in radians, local Y along the bay, local X across it.
namespace delivery {
constexpr float halfWidth = 1.75f, halfLength = 3.10f, margin = .50f;
constexpr float widthLimit = halfWidth + margin, lengthLimit = halfLength + margin;
static V offset(const Site &s, float x, float y) {
    const float c = cosf(s.heading), t = sinf(s.heading);
    return {s.pos.x + x*c - y*t, s.pos.y + x*t + y*c, s.pos.z};
}
static bool contains(const Route &r, V p) {
    return r.variableStops ? r.dropChecked && inside(p, r.drop, widthLimit, lengthLimit, 1.5f)
                           : inside(p, r.bay, 2.4f, 3.8f, 2.4f);
}
static bool canUnload(const Route &r, V truck) {
    return r.dropChecked && inYard(truck, r.drop);
}

struct Surface {
    float z{}, dx{}, dy{};
    V at(const Site &s, float x, float y) const {
        V p = offset(s,x,y);
        p.z = z + x*dx + y*dy;
        return p;
    }
};
static Surface surface;

// The old Vice target returned interior 0 even under a roof at 8.60 m.
// Require the first collision from above to agree with the road surface.
static bool outdoor(V p, float &z) {
    z = ground(p);
    if (!std::isfinite(z) || fabsf(z - p.z) > 1.65f) return false;
    p.z = z;
    if (game::invoke<int>(native::INTERIOR::GET_INTERIOR_AT_COORDS, V{p.x,p.y,z+1.f}))
        return false;
    const Hit top = verticalHit(p, {}, {}, false, 12.f);
    return std::isfinite(top.z) && fabsf(top.z - z) <= .16f;
}

template<class Sample, class Clear>
static bool survey(Site &s, Surface &plane, Sample sample, Clear clear) {
    if (!finite(s.pos) || !std::isfinite(s.heading) || !sample(s.pos, plane.z)) return false;
    s.pos.z = plane.z;
    float right{}, front{};
    if (!sample(offset(s,widthLimit,0),right) || !sample(offset(s,0,lengthLimit),front)) return false;
    plane.dx = (right - plane.z)/widthLimit;
    plane.dy = (front - plane.z)/lengthLimit;
    if (fabsf(plane.dx) > .11f || fabsf(plane.dy) > .11f) return false;
    const auto level = [&](float x, float y) {
        const V p = plane.at(s,x,y);
        float z{};
        return sample(p,z) && fabsf(p.z - z) <= .17f;
    };
    for (float y : {-lengthLimit,-halfLength*.5f,0.f,halfLength*.5f,lengthLimit})
        for (float x : {-widthLimit,0.f,widthLimit}) {
            if ((y == 0 && x >= 0) || (x == 0 && y == lengthLimit)) continue;
            if (!level(x,y)) return false;
        }
    const auto lane = [&](float x1, float y1, float x2, float y2) {
        V a = plane.at(s,x1,y1), b = plane.at(s,x2,y2);
        for (float height : {.36f,1.12f,1.95f})
            if (!clear(V{a.x,a.y,a.z+height}, V{b.x,b.y,b.z+height})) return false;
        return true;
    };
    for (float y : {-lengthLimit, 0.f, lengthLimit})
        if (!lane(-widthLimit,y,widthLimit,y)) return false;
    // One unobstructed approach is enough for a nose-in or reverse park.
    for (float sign : {1.f,-1.f}) {
        bool open = true;
        for (float x : {-widthLimit,0.f,widthLimit}) {
            if (!level(x,sign*6.f) || !level(x,sign*9.f) ||
                !lane(x,-sign*lengthLimit,x,sign*9.f)) {
                open = false;
                break;
            }
        }
        if (open) return true;
    }
    return false;
}

static bool candidate(const Site &anchor, const Site &shop, unsigned attempt, Site &site) {
    site = anchor;
    // Vice, including the driveway surveyed on the same floor as row 9779.
    if (shop.label == 0x4AF2946Eu && attempt < 3) {
        if (attempt == 1) site.pos = {-1577.70f,365.f,2.35f};
        if (attempt == 2) site.pos = {-1583.60f,361.95f,2.35f};
        return true;
    }
    if (!attempt) return true;
    for (unsigned i=0; i<depotCount; ++i) {
        if (originAt(i).label != shop.label || attempt > paintedCount(i)) continue;
        const auto &slot = parking[i][attempt-1];
        site.pos = slot.pos;
        site.heading = slot.heading;
        return !serviceAreaBlocked(site.pos);
    }
    // Scan local ground around the mapped approach. A nearby road node may
    // belong to an elevated highway, so never snap to its centre or height.
    const unsigned index = attempt - 1;
    const float angle = float(index%12)*.523598776f;
    const float radius = 8.f + 8.f*float(index/12);
    site.pos.x += radius*cosf(angle);
    site.pos.y += radius*sinf(angle);
    if (index%2) site.heading += 1.57079633f;
    return distance(site.pos,shop.pos) > 8.f && distance(site.pos,shop.pos) <= 70.f &&
           !serviceAreaBlocked(site.pos);
}
} // namespace delivery

static void resolveDrop(V truck) {
    if (!route.variableStops || order.phase != Phase::Hauling || !finite(truck)) return;
    const float range = distance(truck,route.drop.pos);
    if (range > 100.f) {
        if (!route.dropChecked) route.dropProbe = 0;
        return;
    }
    if (route.dropChecked) {
        // Recheck once when parked vehicles and small props stream in. Never
        // chase the truck with a moving target during unloading.
        if (route.dropFinal || range > 44.f) return;
        route.dropChecked = false;
    }
    const auto &shop = destination(hub,cursors[hub]);
    const unsigned attempt = route.dropProbe++ % 49;
    Site site{};
    delivery::Surface floor{};
    if (!delivery::candidate(unloadSite(hub,cursors[hub]), shop, attempt, site) ||
        !delivery::survey(site, floor, delivery::outdoor, clearBodyLine)) return;
    route.drop = site;
    delivery::surface = floor;
    route.dropChecked = true;
    route.dropFinal = distance(truck,site.pos) <= 44.f;
    route.dropProbe = attempt; // check this spot first when entering the lot
    char line[160];
    snprintf(line, sizeof line, "Transport: outdoor bay %.2f %.2f %.2f heading=%.3f probe=%u close=%d",
             site.pos.x, site.pos.y, site.pos.z, site.heading, attempt, route.dropFinal);
    logLine(line);
}

// Project on the script thread. The VISE render callback receives only
// immutable screen coordinates and never invokes a game native.
namespace delivery {
constexpr int pieces = 5, count = 4*pieces;
struct Point { float x{}, y{}; bool visible{}; };
struct Frame {
    Point point[count]{};
    bool open[count]{};
    uint64_t time{};
    float r{}, g{}, b{}, thickness{};
};
static SRWLOCK frameLock = SRWLOCK_INIT;
static Frame published;
static bool registered{}, showing{};
static std::atomic<bool> painted{};
static void publish(const Frame &frame) {
    AcquireSRWLockExclusive(&frameLock);
    published = frame;
    ReleaseSRWLockExclusive(&frameLock);
}
static void drawSurvey(const vise_draw_api_v1 *api);
static void VISE_CALL draw(void *, const vise_draw_api_v1 *api) {
    if (!api || !api->draw_line || !TryAcquireSRWLockShared(&frameLock)) return;
    const Frame frame = published;
    ReleaseSRWLockShared(&frameLock);
    drawSurvey(api);
    if (!frame.time || GetTickCount64()-frame.time > 150) return;
    const float w = api->viewport_width, h = api->viewport_height;
    for (int i=0; i<count; ++i) {
        const auto &a = frame.point[i], &b = frame.point[(i+1)%count];
        if (!frame.open[i] || !a.visible || !b.visible) continue;
        const float width = std::max(1.5f,frame.thickness*h/1080.f);
        api->draw_line(api->ctx,a.x*w,a.y*h,b.x*w,b.y*h,frame.r,frame.g,frame.b,.22f,width*2.f);
        api->draw_line(api->ctx,a.x*w,a.y*h,b.x*w,b.y*h,frame.r,frame.g,frame.b,1.f,width);
        painted.store(true,std::memory_order_relaxed);
    }
}
static void install() {
    if (registered || !game::host || game::host->size < offsetof(vise_host_api_v1,register_hud)+sizeof(void*) ||
        !game::host->register_hud) return;
    vise_handle_t token{};
    registered = game::host->register_hud(game::host->ctx,draw,nullptr,&token) == VISE_OK;
    logLine(registered ? "Transport: delivery bay HUD registered." : "Transport: delivery bay HUD unavailable.");
}
static void hide() {
    if (showing) publish({});
    showing = false;
}
static V vertex(const Site &s, const Surface &floor, int i) {
    const float f = float(i%pieces)/pieces;
    const float u = 2.f*f-1.f;
    const float x[] = {u,1,-u,-1}, y[] = {-1,u,1,-u};
    V p = floor.at(s,x[i/pieces]*halfWidth,y[i/pieces]*halfLength);
    p.z += .055f;
    return p;
}
static void update(bool enabled) {
    if (!registered || !enabled || !route.variableStops || !route.dropChecked ||
        (order.phase != Phase::Hauling && order.phase != Phase::Unloading) ||
        !gameInView() || CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT() ||
        !game::invoke<BOOL>(native::CAMERA::IS_GAMEPLAY_CAM_RENDERING)) return hide();
    const V camera = game::invoke<V>(native::CAMERA::GET_FINAL_RENDERED_CAM_COORD);
    const Site &site = route.drop;
    const float dist = distance(camera,site.pos);
    if (!finite(camera) || dist > 85.f || fabsf(camera.z-site.pos.z) > 50.f) return hide();
    static Frame line;
    static V previous{};
    static unsigned cursor{};
    static bool logged{};
    if (!showing || distance(previous,site.pos) > .1f) {
        previous = site.pos;
        cursor = 0;
        line = {};
        // COLOR_OBJECTIVE, shared with the mission GPS. 1.0.2.1 reads FF74A6.
        int r=-1,g=-1,b=-1,a=-1;
        game::invoke<void>(native::HUD::_GET_COLOR_FROM_NAME, objectiveColor,&r,&g,&b,&a);
        const bool valid = a>0 && unsigned(r)<=255 && unsigned(g)<=255 && unsigned(b)<=255;
        line.r = valid ? r/255.f : 1.f;
        line.g = valid ? g/255.f : 116/255.f;
        line.b = valid ? b/255.f : 166/255.f;
        showing = true;
        logged = false;
        painted = false;
    }
    V vertices[count];
    for (int i=0; i<count; ++i) {
        vertices[i] = vertex(site,surface,i);
        auto &p = line.point[i];
        p.visible = game::invoke<BOOL>(native::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD,
                                      vertices[i],&p.x,&p.y) && std::isfinite(p.x) && std::isfinite(p.y);
    }
    // Stagger visibility tests to avoid drawing through the cab or shop walls.
    for (int n=0; n<4; ++n) {
        const unsigned i = cursor++%count;
        const V a=vertices[i], b=vertices[(i+1)%count];
        line.open[i] = clearBodyLine(camera,{(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f});
    }
    line.thickness = std::clamp(75.f/(dist+3.f),2.f,6.f);
    line.time = GetTickCount64();
    publish(line);
    if (!logged && painted.load(std::memory_order_relaxed)) {
        logged = true;
        logLine("Transport: objective pink bay segments submitted to HUD.");
    }
}
} // namespace delivery
