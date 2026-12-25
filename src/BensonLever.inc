// Single ped track for PLAY_ENTITY_SCRIPTED_ANIM, 1.0.2.1. The task
// reads the track at +8. Leave scene targets, extra tracks and flags off.
struct alignas(16) LeverClip {
    uint64_t reserved{};
    uint32_t dictionary{}, clip{};
    float start{}, weight = 1, rate = 1;
    uint32_t filter{};
    float blendIn = .125f, blendOut = .125f;
    int duration = 1400;
    unsigned char defaults[0x48 - 0x24]{};
    float blend = -1;
    unsigned char unused[0x520 - 0x54]{};
};
static_assert(offsetof(LeverClip, dictionary) == 8 && offsetof(LeverClip, duration) == 0x28 &&
              offsetof(LeverClip, blend) == 0x50 && sizeof(LeverClip) == 0x520);
struct LeverMotion {
    Entity truck{}, actor{};
    uint32_t dict{}, clip{};
    float time{};
    bool sent{}, checked{};
    void clear() {
        if (dict)
            STREAMING::REMOVE_ANIM_DICT(dict);
        *this = {};
    }
    void start(Entity h) {
        if (dict || station(h) != Station::Deck)
            return;
        Ped ped = PLAYER::PLAYER_PED_ID();
        V local = relative(h, ped);
        bool left = local.x < 0;
        auto name = left ? "gameplay@interaction_prop@ambient@lever_tow_truck@default@stand@left_side@lh@mid"
                         : "gameplay@interaction_prop@ambient@lever_tow_truck@default@stand@right_side@rh@mid";
        uint32_t key = labelHash(name, true);
        if (!STREAMING::DOES_ANIM_DICT_EXIST(key))
            return logLine("Benson lever: stock dictionary unavailable.");
        dict = key;
        clip = labelHash(left ? "lf_enter" : "rf_enter", true);
        actor = ped;
        truck = h;
        STREAMING::REQUEST_ANIM_DICT(dict);
        uint64_t truckKey = model(h);
        TASK::TASK_TURN_PED_TO_FACE_COORD(
            actor, point(h, deckControlY(h, truckKey), (left ? -1 : 1) * leverX(truckKey)), 250);
        logLine(left ? "Benson lever: left requested." : "Benson lever: right requested.");
    }
    void tick(float dt) {
        if (!dict)
            return;
        time += dt;
        if (!sent) {
            if (time > 1.2f || actor != PLAYER::PLAYER_PED_ID() || station(truck) != Station::Deck) {
                logLine("Benson lever: left station or stream timed out.");
                return clear();
            }
            if (time < .25f || !STREAMING::HAS_ANIM_DICT_LOADED(dict))
                return;
            LeverClip action{};
            action.dictionary = dict;
            action.clip = clip;
            TASK::PLAY_ENTITY_SCRIPTED_ANIM(actor, (Any)&action);
            sent = true;
            time = 0;
        } else if (!checked && time >= .25f) {
            checked = true;
            bool playing = alive(actor) && IS_ENTITY_PLAYING_ANIM(actor, dict, clip, 3);
            logLine(playing ? "Benson lever: ped clip playing." : "Benson lever: ped clip unconfirmed.");
        } else if (time > 1.8f)
            clear();
    }
} leverMotion;
