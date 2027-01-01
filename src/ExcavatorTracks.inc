// B3000 has 50 links on each side and 11 track wheels per side.
// Resolve all names on this instance, including after a skeleton change.
namespace excavatorTracks {
using Belt = deckDraw::Treads;
static Hash name(int index, bool lower) {
    const bool wheel = index >= Belt::links;
    const int count = wheel ? 11 : 50;
    const int local = index - (wheel ? Belt::links : 0);
    char text[48]{};
    snprintf(text, sizeof text, wheel ? "track_wheel_%cm_%03d" : "Tracks_SkinBone_%c_%02d",
             local < count ? 'l' : 'r', local % count + 1);
    return labelHash(text, lower);
}
static bool sample(Entity car, const PoseView &view, Belt &belt) {
    if (view.total > deckDraw::maxBones || view.count < Belt::links)
        return false;
    bool seen[deckDraw::maxBones]{};
    for (int i = 0; i < Belt::capacity; ++i) {
        int b = GET_ENTITY_BONE_INDEX_BY_NAME(car, name(i,true));
        if (b < 0 && i < Belt::links)
            b = GET_ENTITY_BONE_INDEX_BY_NAME(car, name(i,false));
        int slot = view.slot(b);
        Pose p{};
        if (slot < 0 || seen[slot] || !PoseView::read(view.modelPose(slot), p)) {
            if (i < Belt::links) return false;
            continue;
        }
        float norm = p.q.x*p.q.x + p.q.y*p.q.y + p.q.z*p.q.z + p.q._w*p.q._w;
        if (!(norm > .95f && norm < 1.05f && fabsf(p.p.x) < 3.f &&
              fabsf(p.p.y) < 4.f && fabsf(p.p.z) < 3.f))
            return false;
        seen[slot] = true;
        belt.bone[belt.used] = b;
        belt.pose[belt.used++] = p;
    }
    unsigned char *data{};
    return PoseView::read(view.rig, data) && data == view.data;
}
static void update(Cargo &load, float dt) {
    auto &m = load.mount;
    if ((m.treadCheck -= dt) > 0) return;
    m.treadCheck = .35f;
    PoseView view{};
    if (!view.bind(load.car)) return;
    auto old = deckDraw::selectionFor(view.vehicle,nullptr);
    if (old.treads && old.rig == view.rig && old.total == view.total && m.treadOwner == view.vehicle) {
        if (!m.measured && old.treads->passes.load() && fabsf(GET_ENTITY_SPEED(load.truck)) > 1.f) {
            const auto &belt = *old.treads;
            Pose p{};
            const int slot = view.slot(belt.bone[0]);
            if (slot < 0 || !PoseView::read(view.modelPose(slot),p)) return;
            char line[224];
            snprintf(line, sizeof line,
                     "Tracks: B3000 travel truck=%.2f cargo=%.2f engine=%d handbrake=%d drift=%.3f liveLinkDelta=%.3f frozenPasses=%u",
                     GET_ENTITY_SPEED(load.truck), GET_ENTITY_SPEED(load.car),
                     game::invoke<bool>(vise::natives::VEHICLE::GET_IS_VEHICLE_ENGINE_RUNNING,load.car),
                     game::invoke<bool>(vise::natives::VEHICLE::_IS_VEHICLE_HANDBRAKE_ON,load.car),
                     DeckContact::separation(m.offset, relative(load.truck,load.car)),
                     DeckContact::separation(p.p, belt.pose[0].p), belt.passes.load());
            logLine(line);
            m.measured = true;
        }
        return;
    }
    if (m.treadOwner) {
        deckDraw::forget(m.treadOwner,nullptr);
        m.treadOwner = nullptr;
    }
    auto belt = std::make_shared<Belt>();
    if (!sample(load.car,view,*belt)) {
        if (!m.warned) {
            char line[144];
            snprintf(line,sizeof line,"Tracks: B3000 incomplete sample bones=%d mapped=%d matched=%d.",
                     view.total,view.count,belt->used);
            logLine(line);
            m.warned = true;
        }
        m.treadCheck = 1.f;
        return;
    }
    deckDraw::Selection next{view.rig,view.total,view.count,1};
    next.vehicle = view.vehicle;
    next.treads = belt;
    deckDraw::publish(next);
    m.treadOwner = view.vehicle;
    m.measured = false;
    char line[120];
    snprintf(line,sizeof line,"Tracks: B3000 frozen links=100 wheels=%d.",belt->used-Belt::links);
    logLine(line);
}
} // namespace excavatorTracks
