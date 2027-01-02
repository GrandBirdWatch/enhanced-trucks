// The plea does not capture input. Only the focused driver can own the lock-on option.
namespace npcPrompt {
namespace player = vise::natives::PLAYER;
static vise_gameui_api_v1 api{};

static bool ready() {
#ifndef MULE_TEST
    if (!api.ctx) {
        using GetApi = int (VISE_CALL *)(void *, uint32_t);
        auto core = GetModuleHandleW(L"vise_core.dll");
        auto get = core ? reinterpret_cast<GetApi>(reinterpret_cast<void *>(
                           GetProcAddress(core, "vise_core_get_gameui_api"))) : nullptr;
        vise_gameui_api_v1 live{};
        if (!get || !get(&live, sizeof live) || live.version != VISE_GAMEUI_API_VERSION ||
            live.size < sizeof live || !live.ctx ||
            !live.phone_screen_state || !live.phone_call_state) return false;
        api = live;
    }
    if (!gameInView() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() ||
        STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT() ||
        CAM::IS_SCREEN_FADING_OUT() || MISC::GET_FRAME_TIME() <= 0.f ||
        game::invoke<bool>(vise::natives::PED::IS_PED_RUNNING_MOBILE_PHONE_TASK,
                           PLAYER::PLAYER_PED_ID())) return false;
#endif
    vise_gameui_phone_state_v1 screen{};
    vise_gameui_phone_call_info_t call{};
    screen.size = sizeof screen;
    call.size = sizeof call;
    return api.ctx && api.phone_screen_state(api.ctx, &screen) == VISE_OK &&
           !screen.home_active && !screen.native_overlay_busy && !screen.focused_app_kind &&
           api.phone_call_state(api.ctx, &call) == VISE_OK && !call.active_id && !call.is_on_call;
}

// Same standalone Y / Triangle definition as transport's JoeyWork on 1.0.2.1.
// Do not displace a stock or dispatcher action that already occupies this slot.
constexpr Hash verb = 0x83B97C89u, control = 0x09A92B8Bu;
using Resolve = const unsigned char *(*)(int);
static Resolve lookup{};
static Resolve resolver() {
    constexpr unsigned char code[] = {0x56,0x48,0x83,0xec,0x20,0xe8,0x36,0x79,
                                      0xed,0xff,0x48,0x85,0xc0,0x74,0x1e};
    constexpr uintptr_t rva = 0x9e4c30;
    size_t bytes{};
    auto *base = static_cast<unsigned char *>(getGameImage(&bytes));
    return base && bytes >= rva + sizeof code && !memcmp(base + rva, code, sizeof code)
        ? reinterpret_cast<Resolve>(base + rva) : nullptr;
}

static bool focused(Entity npc) {
    if (!game::host || !npc.valid()) return false;
    const int index = PLAYER::GET_PLAYER_INDEX();
    if (index < 0) return false;
    alignas(16) Entity target{};
    if (game::invoke<BOOL>(player::GET_PLAYER_INTERACTION_TARGET_ENTITY,
                           index, &target, true, false) && target.valid())
        return target == npc;
    return game::invoke<BOOL>(player::IS_PLAYER_TARGETTING_ENTITY, index, npc, false);
}

struct Offer {
    Entity npc{};
    int amount{}, option{};
    uiText::Locale language{};
    uint32_t caption{};
    float retry{}, report{};
    bool live{}, armed{}, accepted{};
    char label[256]{};

    const unsigned char *row() const {
        auto *p = option > 0 && lookup ? lookup(option) : nullptr;
        Hash actual{};
        uintptr_t parent{};
        if (!p || !memRead(p + 0x24, &actual, sizeof actual) || actual != verb ||
            !memRead(p + 0x250, &parent, sizeof parent) || parent) return nullptr;
        return p;
    }
    void hide() {
        if (game::host && row()) game::invoke<void>(player::_UNREGISTER_STANDALONE_INTERACTION, option);
        option = 0;
        live = armed = false;
    }
    void dismiss() {
        hide();
        if (caption && game::host) game::invoke<BOOL>(0x5649534553554230ull, caption);
        caption = 0;
    }
    bool registerOption() {
        retry = .25f;
        if (!lookup) lookup = resolver();
        if (!lookup || game::invoke<BOOL>(player::_GET_LOCAL_PLAYER_INTERACTION_ACTIVE, verb))
            return false;
        option = game::invoke<int>(player::_REGISTER_STANDALONE_INTERACTION,
                                   verb, V{}, npc, V{}, true, false, 0, false);
        game::Call words;
        words.push(option);
        words.push(static_cast<const char *>(label));
        if (!row() || !words.submit(0x5649534549505431ull)) {
            hide();
            retry = 1.f;
            logLine("NPC: driver lock-on option or caption refused.");
            return false;
        }
        game::invoke<void>(player::_GRANT_INTERACTION, option);
        logLine("NPC: driver lock-on Y option granted.");
        report = .35f;
        return true;
    }
    bool poll(float dt) {
        if (!option && ((retry -= dt) > 0.f || !registerOption())) return false;
        const auto *p = row();
        unsigned states[2]{}, input{}, resolved{}, mapped{}, header{};
        if (!p || !memRead(p + 0x70, states, sizeof states) ||
            !memRead(p + 0x98, &mapped, sizeof mapped) ||
            !memRead(p + 0x2e8, &resolved, sizeof resolved) ||
            !memRead(p + 0x6a0, &input, sizeof input) ||
            !memRead(p + 0x708, &header, sizeof header)) {
            hide();
            retry = .25f;
            return false;
        }
        const bool matched = mapped == control && !header;
        const bool bound = matched && input && input == resolved;
        const bool active = bound && ((states[0] == 1 && states[1] == 1) ||
            game::invoke<BOOL>(player::_IS_INTERACTION_READY, option, true));
        if ((active && !live) || (report > 0.f && (report -= dt) <= 0.f)) {
            char line[200]{};
            snprintf(line, sizeof line, "NPC: lock-on id=%d state=%u/%u control=%08x input=%08x/%08x header=%08x ready=%d",
                     option, states[0], states[1], mapped, input, resolved, header, active);
            logLine(line);
            report = 0.f;
        }
        // A native tap may consume readiness on its completion frame. Only
        // accept this handle's event after a released frame on the same target.
        const bool completed = game::invoke<BOOL>(player::_GET_HAS_INTERACTION_BEEN_COMPLETED, option);
        if (live && armed && matched && completed) return true;
        live = active;
        if (!live) armed = false;
        else if (!completed && !PAD::IS_CONTROL_PRESSED(0, control)) armed = true;
        return false;
    }
};
static Offer current{};

static void clear() {
    current.dismiss();
    current = {};
}

static bool offer(Entity npc, int amount, bool canAccept, float dt) {
    auto &o = current;
    if (!game::host || !npc.valid() || amount <= 0 || !ready()) {
        clear();
        return false;
    }
    if (npc != o.npc || amount != o.amount || o.language != uiText::current()) {
        clear();
        o.npc = npc;
        o.amount = amount;
        o.language = uiText::current();
        char line[256]{};
        snprintf(line, sizeof line, uiText::get(uiText::Id::NpcPlea, o.language), amount);
        o.caption = game::invoke<uint32_t>(0x5649534553554231ull, line, 5000);
        snprintf(o.label, sizeof o.label, uiText::get(uiText::Id::NpcAccept, o.language), amount);
    }
    if (o.accepted) return false;
    if (!canAccept || !focused(npc)) {
        o.hide();
        return false;
    }
    if (!o.poll(dt)) return false;
    o.accepted = true;
    o.dismiss();
    logLine("NPC: driver lock-on payment selected.");
    return true;
}
} // namespace npcPrompt
