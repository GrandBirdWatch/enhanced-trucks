// Included on the MuleRamp script thread and in the offline native fixture.
enum class Input { None, Dispatch, Pickup, Cargo, Drop, Bay, DebugRoute, Cancel };
static constexpr const char *names[] = {"dispatch", "pickup", "cargo", "unloading", "delivery"};

// Use KM's long-range contact style on the map. The pause index is
// independently attached to the root Activities list.
static constexpr Hash contactStyle = 0x3010C163u;
static constexpr Hash unknownSprite = 0x84BA40CCu; // BLIP_MISSION_UNKNOWN
static constexpr Hash objectiveStyle = 0x1857A152u;
static constexpr Hash dispatchTitle = 0x202BAB7Au; // muleramp_transport_dispatch

struct DispatchLook {
    Hash style{contactStyle}, sprite{unknownSprite}, title{};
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
    bool registerVT() {
        if (api.version != VISE_GAMEUI_API_VERSION)
            return false;
        refreshTitle();
        if (api.size < offsetof(vise_gameui_api_v1, map_sprite_remove) + sizeof api.map_sprite_remove ||
            !api.map_sprite_add || !api.map_sprite_remove || !api.map_style_add || !api.map_style_remove)
            return false;
        static const transport::Icon icon;
        vise_gameui_map_sprite_v1 image{};
        image.size = sizeof image;
        image.name = "muleramp_vt";
        image.rgba = icon.rgba.data();
        image.width = image.height = icon.side;
        image.shape = VISE_GAMEUI_MAP_SPRITE_FRAME_NONE;
        Hash glyph{};
        if (api.map_sprite_add(api.ctx, &image, &glyph) != VISE_OK || !glyph)
            return false;
        vise_gameui_map_style_v1 look{};
        look.size = sizeof look;
        look.name = "muleramp_vt_contact";
        look.parent_style = contactStyle;
        look.flags = VISE_GAMEUI_MAP_STYLE_SCALE;
        look.scale = 1.2f;
        look.sprite = glyph;
        Hash custom{};
        if (api.map_style_add(api.ctx, &look, &custom) != VISE_OK || !custom) {
            api.map_sprite_remove(api.ctx, glyph);
            return false;
        }
        style = custom;
        sprite = glyph;
        return true;
    }
#endif
    void prepare() {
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
        if (registerVT())
            return;
#endif
        logLine("Transport: VT unavailable, using the unknown contact marker.");
    }

    void release() {
#ifdef VISE_GAMEUI_API_VERSION
        if (style != contactStyle) {
            api.map_style_remove(api.ctx, style);
            api.map_sprite_remove(api.ctx, sprite);
        }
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
        const bool oldDot = style == objectiveStyle && sprite == 0xDDFBA6ABu && label == 0x9BA1AEFEu;
        const bool vt = style - 0x4D53544Cu < 64u && sprite - 0x4D535052u < 64u;
        return oldDot || ((vt || ((style == 0xC277C3A0u || style == contactStyle) && sprite == unknownSprite)) &&
                          (label == dispatchTitle || label == 0x9BA1AEFEu));
    }
};
static_assert(sizeof(MapRecord) == 0x150 && offsetof(MapRecord, id) == 0x140);

#ifndef MULE_TEST
static int previousDispatch(V site) {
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
            if (!rows[j].matches(first + j * sizeof(MapRecord), start + j, site))
                continue;
            const V pos = game::invoke<V>(native::MAP::GET_BLIP_COORDS, rows[j].id);
            if (pos.x == site.x && pos.y == site.y && pos.z == site.z)
                return rows[j].id;
        }
    }
    return 0;
}
#endif

struct TransportMarker {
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

    void update(Input next, V pos, Hash label, uint64_t now) {
        const bool changed = next != target;
        if (changed) {
            if (id) {
                game::invoke<void>(native::MAP::REMOVE_BLIP, &id);
                if (id && !gone())
                    return; // Retry under the owning script before creating another.
                id = 0;
            }
            if (target == Input::Dispatch)
                offer.release();
            target = next;
            checkAt = 0;
        }
        if (next == Input::None || !finite(pos))
            return;
        if (id && now >= checkAt) {
            checkAt = now + 2500;
            if (gone()) {
                logLine("Transport: map marker lost, restoring.");
                id = 0;
            }
        } else if (!id && now < checkAt) {
            return;
        }
        if (id) {
            if (next == Input::Cargo && (distance(last, pos) >= .5f || fabsf(last.z - pos.z) >= .5f) &&
                game::invoke<bool>(native::MAP::SET_BLIP_COORDS, id, pos))
                last = pos;
            return;
        }
        const bool dispatch = next == Input::Dispatch;
        if (dispatch)
            offer.prepare();
        const Hash style = dispatch ? offer.style : objectiveStyle;
        checkAt = now + 2500;
        id = game::invoke<int>(native::MAP::BLIP_ADD_FOR_COORDS, style, pos);
        if (id <= 0) {
            id = 0;
            if (changed)
                logLine("Transport: waiting for the game to create the map marker.");
            return;
        }
        last = pos;
        if (dispatch) {
            if (style == contactStyle)
                game::invoke<void>(native::MAP::SET_BLIP_SPRITE, id, offer.sprite, false);
            if (offer.title)
                label = offer.title;
        }
        if (label)
            game::invoke<void>(native::MAP::_BLIP_SET_TEXT_BY_HASH, id, label);
        char line[160];
        snprintf(line, sizeof line, "Transport: %s marker id=%d at %.1f %.1f %.1f style=%08X sprite=%08X label=%08X",
                 names[static_cast<unsigned>(target) - 1], id, pos.x, pos.y, pos.z, style,
                 dispatch ? offer.sprite : 0u, label);
        logLine(line);
    }
};
