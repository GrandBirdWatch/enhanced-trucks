// Stand to one side of the Wyatt entrance, facing out toward the forecourt.
static constexpr Site dispatcherEntrance{{-2680.20f, 4034.65f, 23.5f}, -1.095f};

// The always-visible map pin is independent of the small storefront encounter.
static bool nearEntrance(V player, V door, bool present) {
    return finite(player) && fabsf(player.z - door.z) <= 4.f &&
           distance(player, door) <= (present ? 22.f : 15.f);
}
static bool inConversationRange(V player, V npc) {
    return finite(player) && finite(npc) && fabsf(player.z - npc.z) <= 2.5f &&
           distance(player, npc) <= 5.f;
}

template <typename Check>
static bool findDispatcherSpot(const Site &contact, V &out, Check check) {
    // Local right/forward offsets. If the door is crowded, retry here next tick.
    constexpr V offsets[] = {{0, 0}, {-1.2f, 0}, {0, 1.1f}, {-1.2f, 1.1f}};
    const float c = cosf(contact.heading), s = sinf(contact.heading);
    for (V offset : offsets) {
        V candidate{contact.pos.x + c * offset.x - s * offset.y,
                    contact.pos.y + s * offset.x + c * offset.y, contact.pos.z};
        if (check(candidate) && fabsf(candidate.z - contact.pos.z) < 1.5f) {
            out = candidate;
            return true;
        }
    }
    return false;
}

// The dispatch contact is an owned game ped, identified by the create task result.
struct Dispatcher {
    static constexpr uint64_t mechanic = 0x203B84A16BA6BC77ull; // s_m_x_aa_genmechanic_00
    static constexpr uint64_t pedTaskType = 0x50C400F33D4A0D55ull;
    steelSpawn::Task creation;
    Ped ped{}, dialoguePlayer{};
    V site{}, station{};
    float retry{}, standRefresh{}, calmRemaining{};
    bool modelRequested{}, discardPending{}, greeting{};

    void resetDialogue() {
        dialoguePlayer = {};
        greeting = false;
    }

    void releaseModel() {
        if (modelRequested)
            game::invoke<void>(native::STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED, mechanic);
        modelRequested = false;
    }

    static bool remove(Entity npc) {
        if (same(npc, mechanic) && game::invoke<BOOL>(native::ENTITY::IS_ENTITY_A_PED, npc)) {
            alignas(16) Entity owned = npc;
            game::invoke<void>(native::PED::DELETE_PED, &owned);
            return !same(npc, mechanic);
        }
        return true;
    }

    // Fear flags can stay set even after the player puts the weapon away.
    // Only a continuing threat restarts the timer. A fresh ped also clears
    // the native social interaction state, which a stand task cannot reset.
    bool recoveryDue(bool frightened, bool danger, float dt) {
        if (calmRemaining <= 0.f && !frightened && !danger)
            return false;
        resetDialogue();
        if (calmRemaining <= 0.f) {
            logLine("Transport: dispatcher startled, waiting for safety.");
            calmRemaining = 5.f;
        }
        if (danger)
            calmRemaining = 5.f;
        else
            calmRemaining = std::max(0.f, calmRemaining - dt);
        return calmRemaining <= 0.f;
    }

    bool recovering(Ped player, V playerPosition, float dt) {
        const V here = point(ped);
        const float separation = distance(playerPosition, here);
        const bool danger =
            (separation < 30.f && game::invoke<BOOL>(native::PED::IS_PED_SHOOTING, player)) ||
            (separation < 5.f && game::invoke<BOOL>(native::PED::IS_PED_IN_MELEE_COMBAT, player)) ||
            (game::invoke<BOOL>(native::WEAPON::IS_PED_ARMED, player, 4) &&
             game::invoke<BOOL>(native::PLAYER::IS_PLAYER_FREE_AIMING_AT_ENTITY, PLAYER::GET_PLAYER_INDEX(), ped));
        const bool alarm = game::invoke<BOOL>(native::PED::_IS_PED_INTIMIDATED, ped) ||
                           game::invoke<BOOL>(native::PED::_IS_PED_COWERING, ped) ||
                           game::invoke<BOOL>(native::PED::IS_PED_FLEEING, ped) ||
                           PED::IS_PED_IN_COMBAT(ped, player) || PED::IS_PED_RAGDOLL(ped) ||
                           (finite(here) && (here.x || here.y) && distance(here, station) > 4.f);
        if (!recoveryDue(alarm, danger, dt))
            return calmRemaining > 0.f;
        if (!remove(ped)) {
            calmRemaining = 1.f;
            return true;
        }
        ped = {};
        retry = 0.f;
        logLine("Transport: restoring dispatcher at the contact point.");
        return true;
    }

    bool dismiss() {
        resetDialogue();
        calmRemaining = 0.f;
        if (!remove(ped))
            return false;
        ped = {};
        if (creation.owner) {
            discardPending = true;
            Entity late{};
            if (!creation.finish(steelSpawn::collector(steelSpawn::block()), late))
                return false;
            ped = late;
            if (!remove(ped))
                return false;
            ped = {};
        }
        releaseModel();
        discardPending = false;
        retry = 0.f;
        return true;
    }

    bool canTalk(Ped player) const {
        return same(ped, mechanic) && inConversationRange(point(player), point(ped));
    }

    void refresh(const Site &contact, Ped player, float dt) {
        const V playerPosition = point(player);
        if (!finite(playerPosition))
            return;
        const bool relocated = distance(site, contact.pos) > .1f || fabsf(site.z - contact.pos.z) > .1f;
        const bool leaving = !nearEntrance(playerPosition, contact.pos, ped.valid());
        if (relocated || leaving || discardPending || (ped.valid() && (!same(ped, mechanic) || IS_ENTITY_DEAD(ped)))) {
            if (!dismiss())
                return;
            site = contact.pos;
            if (!nearEntrance(playerPosition, contact.pos, false))
                return;
        }
        const auto tls = steelSpawn::block();
        const auto heap = steelSpawn::collector(tls);
        if (creation.owner) {
            Entity spawned{};
            if (!creation.finish(heap, spawned))
                return;
            releaseModel();
            if (!discardPending && same(spawned, mechanic) &&
                game::invoke<BOOL>(native::ENTITY::IS_ENTITY_A_PED, spawned)) {
                ped = spawned;
                game::invoke<void>(native::ENTITY::SET_ENTITY_AS_MISSION_ENTITY, ped, true, true);
                SET_ENTITY_ALPHA(ped, 255, false);
                SET_ENTITY_VISIBLE(ped, true);
                standRefresh = 0;
                char line[128];
                snprintf(line, sizeof line, "Transport: dispatcher ready at %.2f %.2f %.2f.",
                         station.x, station.y, station.z);
                logLine(line);
            } else {
                remove(spawned);
            }
            discardPending = false;
            retry = 2.f;
        }
        if (ped.valid()) {
            if (recovering(player, playerPosition, dt))
                return;
            if ((standRefresh -= dt) <= 0 && !greeting &&
                !game::invoke<BOOL>(native::AUDIO::IS_ANY_SPEECH_PLAYING, ped)) {
                TASK::TASK_STAND_STILL(ped, 60000);
                standRefresh = 55.f;
            }
            return;
        }
        if ((retry -= dt) > 0)
            return;
        retry = .65f;
        if (!modelRequested) {
            game::invoke<void>(native::STREAMING::REQUEST_MODEL, mechanic);
            modelRequested = true;
        }
        if (!game::invoke<BOOL>(native::STREAMING::HAS_MODEL_LOADED, mechanic) || !heap)
            return;
        V pos{};
        if (!findDispatcherSpot(contact, pos, dispatcherGround))
            return;
        const auto token = steelSpawn::currentToken(tls, pedTaskType);
        if (!token)
            return;
        // VISE 0.8.0's submit_ped_create_task uses the current program's ped token.
        const float heading = contact.heading;
        auto task = game::invoke<uintptr_t>(native::PED::_CREATE_PED_OUTFIT_VARIANT, mechanic, pos,
                                           heading, 1, 0, 1, 0, 0, uint32_t(-15793149), 1, 0, 0, token);
        if (!creation.adopt(heap, mechanic, task)) {
            retry = 5.f;
            logLine("Transport: dispatcher create task was not accepted.");
        } else {
            station = pos;
        }
    }

    bool listen(Ped player, bool available) {
        if (!ped.valid() || calmRemaining > 0.f)
            return false;
        // The response belongs to this NPC/player pair and starts after the game's Greet choice.
        const bool responding = game::invoke<BOOL>(native::PED::_GET_IS_PED_SAYING_HELLO_TO_PED, ped, player);
        const bool newGreeting = dialoguePlayer == player && responding && !greeting;
        dialoguePlayer = player;
        greeting = responding;
        return available && newGreeting;
    }
};
