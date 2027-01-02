// Included on the MuleRamp script thread and in the offline native fixture.
enum class Input { None, Dispatch, Pickup, Cargo, Drop, Bay, DebugRoute, Approach };
static constexpr const char *names[] = {"dispatch", "pickup", "cargo", "unloading", "delivery", "debug", "approach"};

// Use KM's long-range contact style on the map. The pause index is
// independently attached to the root Activities list.
static constexpr Hash contactStyle = 0x3010C163u;
static constexpr Hash unknownSprite = 0x84BA40CCu; // BLIP_MISSION_UNKNOWN
static constexpr Hash objectiveStyle = 0x1857A152u;
static constexpr Hash dispatchTitle = 0x202BAB7Au; // muleramp_transport_dispatch

// joaat("muleramp_vt_depot_0") through depot_4
static constexpr Hash depotTitles[] = {0x0C8E6E2Cu, 0xFA3BC987u, 0x7011B531u, 0x5DE810DEu, 0xD3B6FC7Au};

struct DispatchLook {
    Hash title{};
    bool prepared{};
#ifdef VISE_GAMEUI_API_VERSION
    vise_gameui_api_v1 api{};
    uiText::Locale titleLanguage{uiText::Locale::Count};
    void refreshTitle() {
        const auto language = uiText::current();
        if ((title && titleLanguage == language) || api.version != VISE_GAMEUI_API_VERSION)
            return;
        if (api.size >= offsetof(vise_gameui_api_v1, text_set) + sizeof api.text_set && api.text_set &&
            api.text_set(api.ctx, dispatchTitle, uiText::get(uiText::Id::Offer, language)) == VISE_OK) {
            title = dispatchTitle;
            titleLanguage = language;
        }
    }
#endif
    void prepare(bool withTitle = true) {
        if (prepared)
            return;
        prepared = true;
#ifdef VISE_GAMEUI_API_VERSION
#ifndef MULE_TEST
        using GetApi = int (VISE_CALL *)(void *, uint32_t);
        auto core = GetModuleHandleW(L"vise_core.dll");
        auto get = core ? reinterpret_cast<GetApi>(reinterpret_cast<void *>(
                              GetProcAddress(core, "vise_core_get_gameui_api"))) : nullptr;
        if (get)
            get(&api, sizeof api);
#endif
        if (withTitle) refreshTitle();
#else
        (void)withTitle;
#endif
    }

    void release() {
#ifdef VISE_GAMEUI_API_VERSION
        if (title && api.size >= offsetof(vise_gameui_api_v1, text_clear) + sizeof api.text_clear && api.text_clear)
            api.text_clear(api.ctx, title);
#endif
        *this = {};
    }
};

// VISE may leave the previous ASI's map point alive on hot reload. Validate
// the complete signature, including the exact scripted position: the real
// shop marker has the same text and is only centimetres away.
struct MapRecord {
    uint8_t prefix[0x50];
    uintptr_t self;
    uint8_t beforeStyle[0x30];
    Hash style;
    uint8_t beforeName[0x3c];
    Hash label;
    uint32_t pad;
    V pos;
    uint8_t beforeSprite[0x20];
    Hash sprite;
    uint8_t beforeId[0x3c];
    int id;
    uint32_t slot;
    uint8_t flags, refs, pending, reserved[5];

    bool matches(uintptr_t address, unsigned index, V site) const {
        if (self != address || id <= 0 || slot != index || (unsigned(id) >> 8) != index ||
            pending || !refs || pos.x != site.x || pos.y != site.y || pos.z != site.z)
            return false;
        bool depotTitle = false;
        for (auto key : depotTitles) depotTitle |= label == key;
        if (style == contactStyle && sprite == transport::cargoSprite)
            return depotTitle || label == dispatchTitle || label == 0x9BA1AEFEu;
        const bool oldDot = style == objectiveStyle && sprite == 0xDDFBA6ABu && label == 0x9BA1AEFEu;
        const bool vt = style - 0x4D53544Cu < 64u && sprite - 0x4D535052u < 64u;
        return oldDot || ((vt || ((style == 0xC277C3A0u || style == contactStyle) && sprite == unknownSprite)) &&
                          (depotTitle || label == dispatchTitle || label == 0x9BA1AEFEu));
    }
};
static_assert(sizeof(MapRecord) == 0x150 && offsetof(MapRecord, id) == 0x140);

#ifndef MULE_TEST
static int previousDispatch(V site, int retiredApproach = 0, Hash depotKey = 0) {
    // Read-only 1.0.2.1 pool, once at startup. Removal uses MAP::REMOVE_BLIP.
    uintptr_t pool{};
    struct { uintptr_t first; uint32_t stride, count; } header{};
    if (!steelSpawn::read(game::image.base_address + 0x7BC6828, pool) ||
        !steelSpawn::read(pool, header) || !header.first || header.stride != sizeof(MapRecord) ||
        header.count > 4096)
        return 0;
    for (unsigned start = 0; start < header.count; start += 32) {
        MapRecord rows[32];
        const auto count = std::min(32u, header.count - start);
        const auto first = header.first + start * sizeof(MapRecord);
        if (!memRead(reinterpret_cast<void *>(first), rows, count * sizeof(MapRecord)))
            continue;
        for (unsigned j = 0; j < count; ++j) {
            const auto &entry = rows[j];
            const auto address = first + j * sizeof(MapRecord);
            V expected = site;
            // A blocked meeting point can shift the owned pin by one local offset.
            if (depotKey && entry.label == depotKey && entry.style == contactStyle &&
                entry.sprite == transport::cargoSprite &&
                distance(entry.pos, site) <= (depotKey == depotTitles[4] ? 32.f : 2.81f) &&
                fabsf(entry.pos.z - site.z) < (depotKey == depotTitles[4] ? 2.5f : 1.5f))
                expected = entry.pos;
            if (retiredApproach) {
                // A targeted upgrade can supply the old session's logged VT handle.
                // Generic objective icons alone are never proof of ownership.
                if (entry.id != retiredApproach || entry.self != address || entry.slot != start + j ||
                    unsigned(entry.id) >> 8 != entry.slot || entry.pending || !entry.refs ||
                    entry.style != objectiveStyle || entry.sprite != 0xDDFBA6ABu || entry.label != 0x2496EF5Fu ||
                    entry.pos.x != site.x || entry.pos.y != site.y || entry.pos.z != site.z)
                    continue;
            } else if (!entry.matches(address, start + j, expected)) continue;
            const V pos = game::invoke<V>(native::MAP::GET_BLIP_COORDS, rows[j].id);
            if (pos.x == expected.x && pos.y == expected.y && pos.z == expected.z)
                return rows[j].id;
        }
    }
    return 0;
}
#endif

static constexpr Hash objectiveColor = 0x0490DEB3u; // COLOR_OBJECTIVE
struct MissionGps {
    // VISE gps-route.md. Leave slot 0 to the player and 1 to story missions.
    static constexpr int slot = 2;
    static constexpr uint64_t start = 0x5649534547505332ull;
    int owner{};
    uint64_t poll{};
    bool reported{};
    static int flag(uint64_t hash) {
        game::Call c;
        c.push(slot);
        return c.submit(hash) && c.ctx.return_count ? int(c.ctx.returns[0] & 1) : -1;
    }
    void stop() {
        if (owner) {
            game::invoke<void>(native::PATH::_STOP_ROUTE_IN_GPS_SLOT, slot);
            logLine("Transport: GPS stop requested for VT target.");
        }
        *this = {};
    }
    void update(int blip, uint64_t now) {
        if (!blip || now < poll)
            return;
        poll = now + 2000;
        const int pending = flag(native::PATH::_IS_PENDING_ROUTE_IN_GPS_SLOT);
        const int active = flag(native::PATH::_HAS_ROUTE_IN_GPS_SLOT);
        if (active < 0 || pending != 0)
            return;
        if (active) {
            if (owner == blip && !reported && flag(native::PATH::_GET_RENDER_ROUTE_IN_GPS_SLOT) == 1) {
                logLine("Transport: GPS slot 2 active, render enabled.");
                reported = true;
            }
            return;
        }
        owner = 0;
        reported = false;
        if (game::invoke<int>(start, slot, objectiveColor, 0u, blip) == 1) {
            owner = blip;
            char line[100];
            snprintf(line, sizeof line, "Transport: GPS requested slot=2 marker=%d.", blip);
            logLine(line);
        } else {
            logLine("Transport: GPS request unavailable, keeping target marker.");
            poll = now + 10000;
        }
    }
};

struct TransportMarker {
    MissionGps gps;
    DispatchLook offer;
    Input target{};
    int id{};
    V last{};
    uint64_t checkAt{};

    // VISE can switch game scripts between ticks. DOES_BLIP_EXIST alone only
    // sees markers owned by the current script. Failed reads are inconclusive.
    bool gone() const {
        game::Call read;
        read.push(id);
        if (!read.submit(native::MAP::GET_BLIP_COORDS) || read.ctx.return_count < 2)
            return false;
        V pos;
        std::memcpy(&pos, read.ctx.returns, sizeof pos);
        if (pos.x || pos.y || pos.z)
            return false;
        game::Call exists;
        exists.push(id);
        return exists.submit(native::MAP::DOES_BLIP_EXIST) && exists.ctx.return_count &&
               !(exists.ctx.returns[0] & 255);
    }

    void update(Input next, V pos, Hash label, uint64_t now, DispatchLook *shared = nullptr) {
        // A locally resolved unloading lane can differ from the distant approach.
        // Recreate the blip so the GPS and arrival zone share the final coordinates.
        const bool changed = next != target || (id && (next == Input::Drop || next == Input::Dispatch) &&
            (distance(last, pos) > .5f || fabsf(last.z - pos.z) > .5f));
        if (changed) {
            gps.stop();
            if (id) {
                game::invoke<void>(native::MAP::REMOVE_BLIP, &id);
                if (id && !gone())
                    return; // Retry under the owning script before creating another.
                id = 0;
            }
            if (target == Input::Dispatch && !shared)
                offer.release();
            target = next;
            checkAt = 0;
        }
        if (next == Input::None || !finite(pos))
            return;
        if (id && now >= checkAt) {
            checkAt = now + 2500;
            if (gone()) {
                gps.stop();
                logLine("Transport: map marker lost, restoring.");
                id = 0;
            }
        } else if (!id && now < checkAt) {
            return;
        }
        if (id) {
            if (next == Input::Drop || next == Input::Pickup || next == Input::Approach)
                gps.update(id, now);
            if ((next == Input::Cargo || next == Input::Pickup) && (distance(last, pos) >= .5f || fabsf(last.z - pos.z) >= .5f) &&
                game::invoke<bool>(native::MAP::SET_BLIP_COORDS, id, pos))
                last = pos;
            return;
        }
        const bool dispatch = next == Input::Dispatch;
        auto &look = shared ? *shared : offer;
        if (dispatch)
            look.prepare();
        const Hash style = dispatch ? contactStyle : objectiveStyle;
        checkAt = now + 2500;
        id = game::invoke<int>(native::MAP::BLIP_ADD_FOR_COORDS, style, pos);
        if (id <= 0) {
            id = 0;
            if (changed)
                logLine("Transport: waiting for the game to create the map marker.");
            return;
        }
        last = pos;
        if (next == Input::Drop || next == Input::Pickup || next == Input::Approach)
            gps.update(id, now);
        if (dispatch) {
            game::invoke<void>(native::MAP::SET_BLIP_SPRITE, id, transport::cargoSprite, false);
            if (look.title && (!shared || !label))
                label = look.title;
        }
        if (label)
            game::invoke<void>(native::MAP::_BLIP_SET_TEXT_BY_HASH, id, label);
        char line[160];
        snprintf(line, sizeof line, "Transport: %s marker id=%d at %.1f %.1f %.1f style=%08X sprite=%08X label=%08X",
                 names[static_cast<unsigned>(target) - 1], id, pos.x, pos.y, pos.z, style,
                 dispatch ? transport::cargoSprite : 0u, label);
        logLine(line);
    }
};
