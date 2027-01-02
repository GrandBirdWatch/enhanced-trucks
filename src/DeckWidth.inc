// Single-vehicle fit test. Never edit the shared truckbed part, a preset or a save.
namespace deckWidth {
static DeckPreview parkedView{};
static bool rolled{}, reported{}, fromItem{};
static unsigned baseline{};
static uint64_t nextCheck{}, lostAt{};
static uint64_t retryAt{}, probeAt{};
static bool ownsSurface(Entity truck, Entity sheet) {
    return wide(truck) && sheet.valid() &&
           (sheet == parkedView.support.sheet || sheet == parkedView.rightSupport.sheet) && same(sheet, Steel);
}
static void removeSurfaces() {
    if (parkedView.support.sheet.valid() || parkedView.rightSupport.sheet.valid()) {
        parkedView.support.remove();
        parkedView.rightSupport.remove();
        logLine("DeckWidth: stowed edge supports withdrawn.");
    }
    probeAt = 0;
}
static bool footNearby(Entity truck) {
    const Entity ped = PLAYER::PLAYER_PED_ID();
    return alive(ped) && !alive(PED::GET_VEHICLE_PED_IS_USING(ped, false)) && parked(truck) &&
           DeckContact::separation(point(ped),point(truck,-3.f)) < 16.f;
}
// The palette scale does not affect the original vehicle collision.
// Use the same physical footprint as the lowered bed for a nearby walker.
static void walkSurface(uint64_t now) {
    if (lostAt || workshopTruck == owner || !footNearby(owner))
        return removeSurfaces();
    const auto *state = findVehicle(owner);
    if (state && (state->steel.mode != Idle || state->objectCargo.object.valid()))
        return removeSurfaces();
    if (now < retryAt) return;
    const Cargo empty{};
    const Cargo &cargo = state ? state->cargo : empty;
    auto &left = parkedView.support;
    auto &right = parkedView.rightSupport;
    const auto &spec = parkedView.spec;
    const float side = spec.supportOffset;
    V base = parkedView.parts[0].rest.p;
    base.z -= .012f; // keep the stock centre as the highest surface
    auto place = [&](DeckSurface &s, float shift) {
        auto prior = s.sheet;
        if (!s.update(cargo, owner, base, .016f, nominalTilt, 0, spec, shift)) return false;
        if (prior != s.sheet) {
            probeAt = 0;
            if (!same(owner, parkedView.key) || !footNearby(owner) || !transporter(owner)) return false;
        }
        if (GET_ENTITY_COLLISION_DISABLED(s.sheet)) s.enable(cargo, owner);
        return s.enabled;
    };
    if (!(side > 0) || !place(left,-side) || !place(right,side) || left.sheet == right.sheet) {
        removeSurfaces();
        retryAt = now + 2500;
        return;
    }
    if (now < probeAt) return;
    int hits = 0;
    for (auto *s : {&left, &right}) {
        for (float y : {-3.7f,-1.9f,-.2f,1.7f}) {
            V at = DeckSurface::surfacePoint(s->sheet, y, copysignf(1.19f,s->offset));
            auto hit = verticalHit(at,owner,owner);
            hits += hit.entity == s->sheet && fabsf(at.z-hit.z) < .08f;
        }
    }
    char line[96];
    snprintf(line,sizeof line,"DeckWidth: stowed edge probes %d/8 at +/-1.72 m.",hits);
    logLine(line);
    probeAt = hits == 8 ? UINT64_MAX : now + 3000;
}
static void clear() {
    removeSurfaces();
    deckDraw::forget(parkedView.initial.vehicle, parkedView.initial.rig);
    parkedView = {};
    owner = {};
    nextCheck = lostAt = retryAt = 0;
    fromItem = rolled = reported = false;
}
static int installedWidth(Entity h);
static bool fit(Entity h, bool wantWide, const deckReload::Snapshot *prior = nullptr, uint64_t now = 0, bool fittedItem = false) {
    auto selected = [&]() { return fittedItem ? alive(h) && installedWidth(h)==2 && !slideActive(h)
                                             : driven() == h; };
    if (!h.valid() || !selected() || !largeCarrier(model(h)) || !transporter(h))
        return logLine("DeckWidth: sit in a large carrier with the sliding bed."), false;
    if (owner.valid() && owner != h)
        return logLine("DeckWidth: restore the previous truck first."), false;
    if (!fittedItem && (workshopBlocked(h) || !carrierAccess::canAcceptCargo(h)))
        return logLine("DeckWidth: park, empty and stow the bed outside a job."), false;
    if (!wantWide) {
        clear();
        logLine("DeckWidth: restored stock 2.75 m.");
        return true;
    }
    if (owner == h)
        return true;
#ifndef MULE_TEST
    if (!deckDraw::enabled)
        return logLine("DeckWidth: render interface unavailable."), false;
#endif
    DeckPreview candidate{};
    if (!candidate.capture(h) || !candidate.used)
        return logLine("DeckWidth: unverified deck."), false;
    if (prior && !prior->matches(now,h,candidate.key,uintptr_t(candidate.initial.vehicle),uintptr_t(candidate.initial.rig)))
        return false;
    auto &pose = candidate.parts[0].rest;
    if (!(fabsf(pose.scale.x - 1.f) < .02f) ||
        candidate.initial.slot(GET_ENTITY_BONE_INDEX_BY_NAME(h, largeBed.frame)) < 0 ||
        (candidate.initial.count == candidate.initial.total &&
         candidate.initial.slot(GET_ENTITY_BONE_INDEX_BY_NAME(h, 0xa4f43033u)) < 0)) {
        char msg[120];
        snprintf(msg, sizeof msg, "DeckWidth: unsupported frame or scale %.3f %.3f %.3f.",
                 pose.scale.x, pose.scale.y, pose.scale.z);
        logLine(msg);
        return false;
    }
    widen(candidate.spec);
    candidate.truck = h;
    baseline = deckDraw::widePasses.load();
    if (!selected() || !candidate.publish())
        return logLine("DeckWidth: truck or rig changed."), false;
    parkedView = candidate;
    owner = h;
    fromItem = fittedItem;
    char line[150];
    snprintf(line, sizeof line, "DeckWidth: selected 3.80 m model=%016llx vehicle=%llx/%llx bone=%d.",
             (unsigned long long)candidate.key, (unsigned long long)h.a, (unsigned long long)h.b,
             candidate.parts[0].bone);
    logLine(line);
    return true;
}
// A preview and an installed bed both change the actual fitted part list.
// Follow that list reversibly. No local receipt, charge or forced re-install.
static int installedWidth(Entity h) {
    if (!h.valid()) return -1;
    const auto key=model(h);
    if (!largeCarrier(key)) return -1;
    uint32_t ids[512]{};
    const int n=getVehicleParts(h,ids,512);
    if (n<1 || n>512) return -1;
    int bed=0;
    for (int i=0;i<n;++i) {
        if (!isBed(key,ids[i])) continue;
        if (bed) return -1;
        bed=ids[i]==MBWideTransport ? 2 : 1;
    }
    return bed;
}
static void followItem(Entity h) {
    if (!alive(h) || !largeCarrier(model(h)) || slideActive(h) || workshopTruck==h) return;
    const int state=installedWidth(h);
    if (state<0) return;
    if (state!=2) {
        if (owner==h && fromItem && state==1) {
            clear();
            logLine("DeckWidth: native wide part removed, stock rendering restored.");
        }
        return;
    }
    if (owner.valid() && owner!=h) {
        if (workshopBlocked(owner) || slideActive(owner)) return;
        clear();
    }
    if (owner==h) { fromItem=true; return; }
    if (fit(h,true,nullptr,0,true)) logLine("DeckWidth: rendering fitted FFFFF3D8 (preview or installed).");
}
static bool resume(const deckReload::Snapshot &prior, Entity h, uint64_t now) {
    return !owner.valid() && h.valid() && prior.truck == h && prior.time && now >= prior.time &&
           now-prior.time <= 10000 && fit(h,true,&prior,now);
}
static void maintain(uint64_t now) {
    if (!owner.valid())
        return;
    if (!same(owner, parkedView.key))
        return clear();
    if (!reported && deckDraw::widePasses.load() != baseline) {
        reported = true;
        logLine("DeckWidth: wide deck reached renderer. Check both track probes separately.");
    }
    if (slideActive(owner)) {
        rolled = true;
        return removeSurfaces();
    }
    if (!rolled && now < nextCheck)
        return walkSurface(now);
    rolled = false;
    nextCheck = now + 250;
    if (workshopTruck == owner) {
        lostAt = 0;
        return removeSurfaces();
    }
    if (fromItem && installedWidth(owner)==1) {
        logLine("DeckWidth: fitted bed replaced, restoring stock.");
        return clear();
    }
    const bool fitted = transporter(owner);
    if (fitted && !lostAt && parkedView.publish())
        return walkSurface(now);
    removeSurfaces();
    // Mod shop previews and LOD changes may temporarily replace the rig.
    // Drop the stale render key immediately, then verify the new rig by name.
    if (!lostAt) {
        lostAt = now;
        deckDraw::forget(parkedView.initial.vehicle, parkedView.initial.rig);
    }
    if (fitted && parkedView.rebindRig() && parkedView.publish()) {
        lostAt = 0;
        baseline = deckDraw::widePasses.load();
        reported = false;
        return walkSurface(now);
    }
    if (!fromItem && !fitted && now - lostAt >= 2000) {
        logLine("DeckWidth: lost bed or rig, clearing selection.");
        clear();
    }
}
#ifndef MULE_TEST
// VISE shutdown no longer permits natives. New code rechecks the physical
// truck, its rig, cargo, job and parked state before publishing a fresh copy.
static void retire() {
    auto &edges = deckReload::et_wide_surfaces_v1;
    edges = {};
    if (owner.valid() && (fromItem || parkedView.support.sheet.valid() || parkedView.rightSupport.sheet.valid())) {
        edges = {deckReload::record(GetTickCount64(),owner,parkedView.key,
                    uintptr_t(parkedView.initial.vehicle),uintptr_t(parkedView.initial.rig)),
                 parkedView.support.sheet,parkedView.rightSupport.sheet};
    }
    auto &handoff = deckReload::et_deck_handoff_v1;
    handoff = {};
    if (fromItem || !owner.valid() || rolled || lostAt || !reported || parkedView.truck != owner || workshopTruck == owner)
        return;
    auto *state = findVehicle(owner);
    if (state && (state->deck.active() || state->steel.mode != Idle || state->cargo.car.valid() ||
                  state->deck.support.sheet.valid() || state->deck.rightSupport.sheet.valid() ||
                  state->steel.plate.valid())) return;
    handoff = deckReload::record(GetTickCount64(),owner,parkedView.key,
                                 uintptr_t(parkedView.initial.vehicle),uintptr_t(parkedView.initial.rig));
}
// The menu callback may run off the game thread. Capture only the last
// script-side driver snapshot and revalidate it when handling this request.
static SRWLOCK gate = SRWLOCK_INIT;
static Entity driver{}, target{};
static int request{};
static uint64_t stamp{};
static void VISE_CALL choose(void *wideOption) {
    AcquireSRWLockExclusive(&gate);
    request = wideOption ? 2 : 1;
    target = driver;
    stamp = GetTickCount64();
    ReleaseSRWLockExclusive(&gate);
}
static void tick(bool running, uint64_t now) {
    Entity h = running ? driven() : Entity{};
    AcquireSRWLockExclusive(&gate);
    driver = h;
    int pending = request;
    request = 0;
    const bool valid = target == h && h.valid() && GetTickCount64() - stamp < 1000;
    ReleaseSRWLockExclusive(&gate);
    static bool firstTick = true;
    if (firstTick) {
        firstTick = false;
        deckReload::Surfaces edges{};
        if (deckReload::readExport("et_wide_surfaces_v1",edges) && edges.owner.fresh(now)) {
            for (auto sheet : {edges.left,edges.right}) {
                if (!same(sheet,Steel) || game::invoke<int>(vise::natives::ENTITY::GET_ENTITY_ALPHA,sheet) != 0)
                    continue;
                DeckSurface old{};
                old.sheet = sheet;
                old.remove();
            }
            auto truck = edges.owner.truck;
            if (running && !pending && !h.valid() && same(truck,edges.owner.model) &&
                !DLC::GET_IS_LOADING_SCREEN_ACTIVE() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() &&
                installedWidth(truck) == 2)
                followItem(truck);
        }
        deckReload::Snapshot prior{};
        if (running && !pending && deckReload::readPrevious(prior) && prior.time &&
            !DLC::GET_IS_LOADING_SCREEN_ACTIVE() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())
            logLine(resume(prior,h,now) ? "DeckWidth: resumed previous driver's selection." :
                                         "DeckWidth: previous selection expired, changed or unsafe.");
    }
    if (!running)
        return;
    maintain(now);
    static Entity previous{};
    static uint64_t check{};
    if (previous!=h || now>=check) {
        previous=h;
        check=now+150;
        if (!DLC::GET_IS_LOADING_SCREEN_ACTIVE() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS()) {
            if (h.valid()) followItem(h);
            else if (!owner.valid() && !pending)
                followItem(PLAYER::GET_PLAYERS_LAST_VEHICLE());
        }
    }
    if (pending) {
        if (valid)
            fit(h, pending == 2);
        else
            logLine("DeckWidth: driving target changed or expired.");
    }
#ifdef ET_WIDTH_SESSION
    // A developer can arm this session once, without a persistent preference.
    // Never choose a parked neighbour, follow a vehicle change or override a menu choice.
    static uint64_t deadline{};
    static Entity selected{};
    static bool first = true;
    if (first && GetCurrentProcessId() == ET_WIDTH_SESSION) {
        first = false;
        wchar_t eventName[96];
        swprintf(eventName, 96, L"Local\\ET-DeckTrial-%lu", GetCurrentProcessId());
        if (auto event = OpenEventW(SYNCHRONIZE, FALSE, eventName)) {
            if (WaitForSingleObject(event, 0) == WAIT_OBJECT_0) {
                deadline = now + 300000;
                logLine("DeckWidth: armed for the driver's MB2-10 for five minutes.");
            }
            CloseHandle(event);
        }
    }
    if (pending || owner.valid() || (selected.valid() && h != selected) || now >= deadline)
        deadline = 0;
    if (deadline && same(h, MB210)) {
        selected = h;
        if (parked(h) && !workshopBlocked(h)) {
            deadline = 0;
            fit(h, true);
        }
    }
#endif
}
#endif
} // namespace deckWidth
