static void testNpcPrompt() {
    namespace prompt = mule::npcPrompt;
    namespace player = vise::natives::PLAYER;
    namespace pad = vise::natives::PAD;
    struct Mock {
        bool phone{}, call{}, onCall{}, down{}, done{}, occupied{}, targeted{}, failText{};
        int captions{}, rows{}, grants{}, events{};
        Entity target{99};
    } sim;
    auto &api = prompt::api;
    auto previousApi = api;
    api.ctx = &sim;
    api.phone_screen_state = [](void *ctx, vise_gameui_phone_state_v1 *out) {
        assert(out->size == sizeof *out);
        out->home_active = static_cast<Mock *>(ctx)->phone;
        return VISE_OK;
    };
    api.phone_call_state = [](void *ctx, vise_gameui_phone_call_info_t *out) {
        assert(out->size == sizeof *out);
        out->active_id = static_cast<Mock *>(ctx)->call;
        out->screen_registered = 1; // a registered screen alone owns no input
        out->is_on_call = static_cast<Mock *>(ctx)->onCall;
        return VISE_OK;
    };
    // Reuse the large checked read range provided by offline.cpp's memRead mock.
    auto previousLookup = prompt::lookup;
    bool priorRange = fake::gearTest;
    unsigned char backup[0x710]{};
    memcpy(backup, fake::gear, sizeof backup);
    memset(fake::gear, 0, sizeof backup);
    fake::gearTest = true;
    prompt::lookup = [](int id) -> const unsigned char * {
        return id == 516 ? fake::gear : nullptr;
    };
    struct Row {
        static void set(int offset, uint32_t value) {
            memcpy(fake::gear + offset, &value, sizeof value);
        }
    };
    vise_host_api_v1 host{};
    host.ctx = &sim;
    host.invoke_native = [](void *ctx, uint64_t hash, vise_native_ctx_v1 *c) {
        auto &m = *static_cast<Mock *>(ctx);
        c->return_count = 1;
        auto &out = c->returns[0];
        auto arg = c->args[0];
        switch (hash) {
        case 0x5649534553554231ull:
            assert(strstr(reinterpret_cast<const char *>(arg), "500") && ++m.captions == 1);
            out = 20;
            break;
        case 0x5649534553554230ull: assert(arg == 20 && --m.captions == 0); break;
        case player::GET_PLAYER_INDEX: out = 3; break;
        case player::GET_PLAYER_INTERACTION_TARGET_ENTITY:
            assert(arg == 3 && !(c->args[1] & 15));
            *reinterpret_cast<Entity *>(c->args[1]) = m.target;
            out = m.target.valid();
            break;
        case player::IS_PLAYER_TARGETTING_ENTITY: out = m.targeted; break;
        case player::_GET_LOCAL_PLAYER_INTERACTION_ACTIVE:
            assert(arg == 0x83B97C89u);
            out = m.occupied;
            break;
        case player::_REGISTER_STANDALONE_INTERACTION:
            assert(c->arg_count == 11 && arg == 0x83B97C89u && ++m.rows == 1);
            assert(c->args[3] == 88 || c->args[3] == 89);
            Row::set(0x24, 0x83B97C89u);
            Row::set(0x98, 0x09A92B8Bu);
            Row::set(0x2e8, 0x201d5);
            Row::set(0x6a0, 0x201d5);
            Row::set(0x70, 1);
            Row::set(0x74, 1);
            out = 516;
            break;
        case 0x5649534549505431ull:
            assert(arg == 516 && strstr(reinterpret_cast<const char *>(c->args[1]), "500"));
            if (m.failText) return VISE_ERR_UNAVAILABLE;
            break;
        case player::_GRANT_INTERACTION: assert(arg == 516); ++m.grants; break;
        case player::_IS_INTERACTION_READY: assert(arg == 516); break;
        case player::_GET_HAS_INTERACTION_BEEN_COMPLETED:
            assert(arg == 516);
            ++m.events;
            out = m.done;
            break;
        case player::_UNREGISTER_STANDALONE_INTERACTION: assert(arg == 516 && --m.rows == 0); break;
        case pad::IS_CONTROL_PRESSED: assert(c->args[1] == 0x09A92B8Bu); out = m.down; break;
        default: assert(false);
        }
        return VISE_OK;
    };
    auto previous = game::host;
    game::host = &host;
    Entity npc{88};
    int price = 1500;
    auto frame = [&](bool can = true, float dt = .02f) { return prompt::offer(npc, price, can, dt); };
    assert(!frame(false) && sim.captions && !sim.rows);
    sim.targeted = true;
    assert(!frame() && !sim.rows); // another focused ped wins over the targeting fallback
    sim.target = {};
    sim.occupied = true;
    assert(!frame() && !sim.rows);
    sim.occupied = false;
    sim.failText = true;
    assert(!frame(true, .3f) && !sim.rows && !sim.grants);
    sim.failText = false;
    sim.down = sim.done = true;
    assert(!frame() && !sim.rows); // failed registration backoff
    assert(!frame(true, 1.f) && sim.rows && sim.grants == 1);
    assert(!frame() && !frame()); // held on entry
    sim.done = sim.down = false;
    assert(!frame());
    sim.down = true;
    assert(!frame()); // physical tap without completion
    sim.done = true;
    sim.target = Entity{99};
    assert(!frame() && !sim.rows);
    sim.target = npc;
    assert(!frame(true, .3f) && !frame() && sim.rows);
    sim.phone = true;
    assert(!frame() && !sim.rows && !sim.captions);
    sim.phone = false;
    sim.call = true;
    assert(!frame() && !sim.rows);
    sim.call = false;
    sim.onCall = true;
    assert(!frame() && !sim.rows);
    sim.onCall = false;
    auto arm = [&] {
        sim.down = sim.done = false;
        assert(!frame(true, .3f) && sim.rows);
        sim.done = true;
    };
    arm();
    npc = sim.target = Entity{89};
    assert(!frame() && !frame());
    arm();
    price = 2500;
    assert(!frame() && !frame());
    arm();
    assert(!frame(false) && !sim.rows);
    arm();
    Row::set(0x708, 1);
    assert(!frame()); // wrong header
    Row::set(0x708, 0);
    arm();
    Row::set(0x24, 7);
    assert(!frame() && sim.rows); // handle now belongs to someone else
    sim.rows = 0;
    arm();
    Row::set(0x70, 0); // native consumed readiness on completion
    assert(frame() && !frame() && !sim.rows && !sim.captions);
    prompt::clear();
    prompt::clear();
    memcpy(fake::gear, backup, sizeof backup);
    fake::gearTest = priorRange;
    prompt::lookup = previousLookup;
    api = previousApi;
    game::host = previous;
    puts("PASS NPC driver lock-on Triangle, targeting, slot conflict, stale handles and one native tap");
}
