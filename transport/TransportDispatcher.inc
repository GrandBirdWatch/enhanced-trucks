// Stand to one side of the Wyatt entrance, facing out toward the forecourt.
static constexpr Site dispatcherEntrance{{-2680.20f, 4034.65f, 23.5f}, -1.095f};

// Stream the mechanic around the same point used by the map.
static bool nearEntrance(V player, V door, bool present) {
    return finite(player) && fabsf(player.z - door.z) <= 4.f &&
           distance(player, door) <= (present ? 22.f : 15.f);
}
static bool inConversationRange(V player, V npc) {
    return finite(player) && finite(npc) && fabsf(player.z - npc.z) <= 2.5f &&
           distance(player, npc) <= 5.f;
}

// Vice Auto Customs, sampled on foot from Jason. Never move to a neighbouring spot.
static constexpr Site viceMeeting{{-1625.265991f, 401.099609f, 3.374470f}, .89122242f};
static bool fixedViceSpot(const Site &site) {
    return site.pos.x == viceMeeting.pos.x && site.pos.y == viceMeeting.pos.y &&
           site.pos.z == viceMeeting.pos.z;
}

static constexpr Site coastalMeeting{{-3081.77f, -6612.35f, 3.40f}, 1.57f};
static bool atCoastalMeeting(V pos) {
    return distance(pos, coastalMeeting.pos) <= 3.f && fabsf(pos.z - coastalMeeting.pos.z) < 1.5f;
}

static bool dispatcherRange(V player, const Site &contact, bool present) {
    if (!fixedViceSpot(contact) && !atCoastalMeeting(contact.pos)) return nearEntrance(player, contact.pos, present);
    return finite(player) && fabsf(player.z - contact.pos.z) <= 4.f &&
           distance(player, contact.pos) <= (present ? 58.f : 45.f);
}

template <typename Check>
static bool findDispatcherSpot(const Site &contact, V &out, Check check) {
    // Local right/forward offsets. If the door is crowded, retry here next tick.
    constexpr V offsets[] = {{0, 0}, {-1.2f, 0}, {0, 1.1f}, {-1.2f, 1.1f},
                             {1.2f, 0}, {1.2f, 1.1f}, {0, -1.5f}, {0, 2.8f}, {-2.8f, 0}, {2.8f, 0}};
    const float c = cosf(contact.heading), s = sinf(contact.heading);
    for (V offset : offsets) {
        if ((offset.x || offset.y) && fixedViceSpot(contact)) break;
        V candidate{contact.pos.x + c * offset.x - s * offset.y,
                    contact.pos.y + s * offset.x + c * offset.y, contact.pos.z};
        if (check(candidate) && fabsf(candidate.z - contact.pos.z) < 1.5f) {
            out = candidate;
            return true;
        }
    }
    return false;
}

// 1.0.2.1: the standalone lock-on Y definition matches Greet (3770D4D9)
// byte-for-byte except for its input. Neither has a group or story header.
// Use the stock definition directly, leaving Greet and PartnerWait untouched.
struct JoeyWork {
    static constexpr Hash verb = 0x83B97C89u, control = 0x09A92B8Bu;
    using Resolve = const unsigned char *(*)(int);
    static Resolve resolver() {
        // Same checked resolver as PartnerWait. No shared hooks or template edits.
        constexpr unsigned char code[] = {0x56,0x48,0x83,0xec,0x20,0xe8,0x36,0x79,
                                           0xed,0xff,0x48,0x85,0xc0,0x74,0x1e};
        constexpr uintptr_t rva = 0x9e4c30;
        size_t size{};
        auto *base = static_cast<unsigned char *>(getGameImage(&size));
        return base && size >= rva + sizeof code && !memcmp(base + rva, code, sizeof code)
            ? reinterpret_cast<Resolve>(base + rva) : nullptr;
    }
    static inline Resolve lookup{};
    int option{};
    Ped owner{}, actor{};
    const char *label{};
    bool ready{}, armed{};
    uint64_t retryAt{}, reportAt{};

    const unsigned char *row() const {
        const auto *p = option > 0 && lookup ? lookup(option) : nullptr;
        Hash actual{};
        uintptr_t parent{};
        if (!p || !memRead(p + 0x24, &actual, sizeof actual) || actual != verb ||
            !memRead(p + 0x250, &parent, sizeof parent) || parent) return nullptr;
        return p;
    }
    void clear() {
        if (row()) game::invoke<void>(native::PLAYER::_UNREGISTER_STANDALONE_INTERACTION, option);
        *this = {};
    }
    static bool focused(Ped npc) {
        const int player = PLAYER::GET_PLAYER_INDEX();
        alignas(16) Entity target{};
        if (game::invoke<BOOL>(native::PLAYER::GET_PLAYER_INTERACTION_TARGET_ENTITY,
                               player, &target, true, false) && target.valid())
            return target == npc;
        return game::invoke<BOOL>(native::PLAYER::IS_PLAYER_TARGETTING_ENTITY, player, npc, false);
    }
    bool update(Ped player, Ped npc, bool available) {
        if (!available || !npc.valid() || !player.valid() ||
            PED::GET_VEHICLE_PED_IS_USING(player, false).valid() || !focused(npc)) {
            clear();
            return false;
        }
        const auto now = GetTickCount64();
        if (option && (actor != player || owner != npc || !row())) clear();
        if (!option) {
            if (now < retryAt) return false;
            retryAt = now + 250;
            if (!lookup) lookup = resolver();
            if (!lookup || game::invoke<BOOL>(native::PLAYER::_GET_LOCAL_PLAYER_INTERACTION_ACTIVE, verb))
                return false;
            option = game::invoke<int>(native::PLAYER::_REGISTER_STANDALONE_INTERACTION,
                                        verb, V{}, npc, V{}, true, false, 0, false);
            if (!row()) {
                option = 0;
                retryAt = now + 1000;
                logLine("Transport: Joey Work lock-on slot refused.");
                return false;
            }
            actor = player;
            owner = npc;
        }
        const auto *text = uiText::get(uiText::Id::JoeyWork);
        if (label != text) {
            game::Call words;
            words.push(option);
            words.push(text);
            if (!words.submit(0x5649534549505431ull)) {
                clear();
                retryAt = now + 1000;
                return false;
            }
            if (!label) {
                game::invoke<void>(native::PLAYER::_GRANT_INTERACTION, option);
                reportAt = now + 350;
                logLine("Transport: Joey Work lock-on Y granted.");
            }
            label = text;
        }
        const auto *p = row();
        unsigned states[7]{}, input{}, resolved{}, mapped{}, header{};
        if (!p || !memRead(p + 0x70, states, sizeof states) ||
            !memRead(p + 0x98, &mapped, sizeof mapped) ||
            !memRead(p + 0x2e8, &resolved, sizeof resolved) ||
            !memRead(p + 0x6a0, &input, sizeof input) ||
            !memRead(p + 0x708, &header, sizeof header)) {
            clear();
            return false;
        }
        const bool bound = mapped == control && input && input == resolved && !header;
        const bool live = bound && ((states[0] == 1 && states[1] == 1) ||
            game::invoke<BOOL>(native::PLAYER::_IS_INTERACTION_READY, option, true));
        if ((live && !ready) || (reportAt && now >= reportAt)) {
            char line[200];
            snprintf(line, sizeof line, "Transport: Joey Work id=%d state=%u/%u flags=%08x header=%08x control=%08x input=%08x/%08x live=%d",
                     option, states[0], states[1], states[6], header, mapped, input, resolved, live);
            logLine(line);
            reportAt = 0;
        }
        // The engine can consume readiness on the completion frame. Require
        // a previous live, released frame before accepting this handle's event.
        const bool completed = game::invoke<BOOL>(native::PLAYER::_GET_HAS_INTERACTION_BEEN_COMPLETED, option);
        if (armed && ready && completed && mapped == control && !header) {
            clear();
            logLine("Transport: Joey Work option selected.");
            return true;
        }
        ready = live;
        if (!live) armed = false;
        else if (!completed && !PAD::IS_CONTROL_PRESSED(0, control)) armed = true;
        return false;
    }
};

// The dispatch contact is an owned game ped, identified by the create task result.
struct Dispatcher {
    static constexpr uint64_t mechanic = 0x203B84A16BA6BC77ull; // s_m_x_aa_genmechanic_00
    static constexpr uint64_t pedTaskType = 0x50C400F33D4A0D55ull;
    static constexpr uint64_t joey = 0xCEB6A4F38C4B2053ull; // cs_joey
    uint64_t modelKey{mechanic};
    JoeyWork work;
    bool borrowed{};
    uint64_t nextLookup{};
    static bool shopJoey(Ped npc) {
        if (!same(npc, joey) || IS_ENTITY_DEAD(npc) ||
            game::invoke<BOOL>(native::ENTITY::IS_ENTITY_A_MISSION_ENTITY, npc)) return false;
        const auto where = point(npc);
        return finite(where) && distance(where, coastalMeeting.pos) <= 32.f &&
               fabsf(where.z - coastalMeeting.pos.z) < 2.5f;
    }

    // Borrow the shop's own cs_joey without changing tasks, visibility or ownership.
    // The shop owns Joey. Missing or unstreamed means wait, never create a copy.
    static Ped findJoey() {
        const int count = game::invoke<int>(0x56495345504C534Eull, 0); // VISE ped snapshot
        if (count < 1 || count > 4096) return {};
        for (int i = 0; i < count; ++i) {
            auto npc = game::invoke<Entity>(0x56495345504C5341ull, 0, i);
            if (shopJoey(npc)) return npc;
        }
        return {};
    }
    bool useExisting(Ped npc) {
        if (modelKey != joey || !shopJoey(npc) || creation.owner || !dismiss()) return false;
        ped = npc;
        borrowed = true;
        station = point(npc);
        logLine("Transport: bound existing Coastal cs_joey.");
        return true;
    }
    steelSpawn::Task creation;
    Ped ped{}, dialoguePlayer{};
    V site{}, station{};
    float retry{}, standRefresh{}, calmRemaining{};
    bool modelRequested{}, discardPending{}, greeting{}, reportedBlocked{};

    void resetDialogue() {
        work.clear();
        dialoguePlayer = {};
        greeting = false;
    }

    void releaseModel() {
        if (modelRequested)
            game::invoke<void>(native::STREAMING::SET_MODEL_AS_NO_LONGER_NEEDED, modelKey);
        modelRequested = false;
    }

    bool remove(Entity npc) {
        if (modelKey == joey) return true;
        if (same(npc, modelKey) && game::invoke<BOOL>(native::ENTITY::IS_ENTITY_A_PED, npc)) {
            alignas(16) Entity owned = npc;
            game::invoke<void>(native::PED::DELETE_PED, &owned);
            return !same(npc, modelKey);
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
        nextLookup = 0;
        if (borrowed) {
            borrowed = false;
            ped = {};
        }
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
        return same(ped, modelKey) && inConversationRange(point(player), point(ped));
    }

    void refresh(const Site &contact, Ped player, float dt, bool useJoey = false) {
        const V playerPosition = point(player);
        if (!finite(playerPosition))
            return;
        const uint64_t wanted = useJoey ? joey : mechanic;
        const bool relocated = wanted != modelKey || distance(site, contact.pos) > .1f || fabsf(site.z - contact.pos.z) > .1f;
        const bool leaving = !dispatcherRange(playerPosition, contact, ped.valid()) &&
            !(ped.valid() && nearEntrance(playerPosition, station, true));
        if (relocated || leaving || discardPending || (ped.valid() && (!same(ped, modelKey) || IS_ENTITY_DEAD(ped)))) {
            if (!dismiss())
                return;
            modelKey = wanted;
            site = contact.pos;
            if (!dispatcherRange(playerPosition, contact, false))
                return;
        }
        if (useJoey) {
            if (borrowed) {
                if (!shopJoey(ped)) { dismiss(); return; }
                station = point(ped);
            } else if (GetTickCount64() >= nextLookup) {
                nextLookup = GetTickCount64() + 1200;
                useExisting(findJoey());
            }
            return;
        }
        const auto tls = steelSpawn::block();
        const auto heap = steelSpawn::collector(tls);
        if (creation.owner) {
            Entity spawned{};
            if (!creation.finish(heap, spawned))
                return;
            releaseModel();
            if (!discardPending && same(spawned, modelKey) &&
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
            game::invoke<void>(native::STREAMING::REQUEST_MODEL, modelKey);
            modelRequested = true;
        }
        if (!game::invoke<BOOL>(native::STREAMING::HAS_MODEL_LOADED, modelKey) || !heap)
            return;
        V pos{};
        if (fixedViceSpot(contact) && distance(playerPosition, contact.pos) < 1.1f)
            return;
        if (!findDispatcherSpot(contact, pos, dispatcherGround)) {
            if (fixedViceSpot(contact) && !reportedBlocked) {
                logLine("Transport: Vice dispatcher waiting for clear footing.");
                reportedBlocked = true;
            }
            return;
        }
        reportedBlocked = false;
        const auto token = steelSpawn::currentToken(tls, pedTaskType);
        if (!token)
            return;
        // VISE 0.8.0's submit_ped_create_task uses the current program's ped token.
        const float heading = contact.heading;
        auto task = game::invoke<uintptr_t>(native::PED::_CREATE_PED_OUTFIT_VARIANT, modelKey, pos,
                                           heading, 1, 0, 1, 0, 0, uint32_t(-15793149), 1, 0, 0, token);
        if (!creation.adopt(heap, modelKey, task)) {
            retry = 5.f;
            logLine("Transport: dispatcher create task was not accepted.");
        } else {
            station = pos;
        }
    }

    bool listen(Ped player, bool available) {
        if (!ped.valid() || calmRemaining > 0.f)
            return false;
        if (modelKey == joey)
            return work.update(player, ped, available);
        // The response belongs to this NPC/player pair and starts after the game's Greet choice.
        const bool responding = game::invoke<BOOL>(native::PED::_GET_IS_PED_SAYING_HELLO_TO_PED, ped, player);
        const bool newGreeting = dialoguePlayer == player && responding && !greeting;
        dialoguePlayer = player;
        greeting = responding;
        return available && newGreeting;
    }
};
