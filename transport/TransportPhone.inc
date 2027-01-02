// Included on the mission script thread. VISE consumes the Contacts event
// before the stock controller can use the appended row as a stock index.
namespace phone {
#include "TransportAvatar.inc"
#include "TransportPhoneExit.inc"
#ifdef VISE_GAMEUI_API_VERSION
#ifdef VISE_GAMEUI_PHONE_CONTACT_MAX_CHOICES
using Api = vise_gameui_api_v1;
using Options = vise_gameui_phone_contact_opts_v1;
using Event = vise_gameui_phone_contact_event_v1;
#else
// Callable Contacts is an append-only extension after phone_overlay_set.
// Match VISE 1.2.2 core/include/vise/game_ui.hpp with the pinned 0.8 headers.
struct Options {
    uint32_t size;
    const char *subtitle;
    uint64_t icon_key;
    const char *const *choices;
    uint32_t choice_count;
    int32_t arm_call;
};
struct Event {
    uint32_t size, kind, contact_id;
    int32_t choice;
    uint32_t call_id;
};
static_assert(sizeof(vise_gameui_api_v1) == 648 && sizeof(Options) == 40 && sizeof(Event) == 20);
struct Api : vise_gameui_api_v1 {
    vise_status_t (VISE_CALL *phone_contact_callable_add)(void *, uint32_t, const char *, const Options *, uint32_t *);
    vise_status_t (VISE_CALL *phone_contact_callable_remove)(void *, uint32_t);
    vise_status_t (VISE_CALL *phone_contact_callable_clear)(void *);
    vise_status_t (VISE_CALL *phone_contact_callable_poll)(void *, uint32_t, Event *);
};
#endif
constexpr unsigned selectEvent = 1, callEvent = 2;
#include "TransportCallAudio.inc"
constexpr uint64_t dialMs = 2800, answerMs = 800, replyMs = 1800;
static bool bind(Api &api) {
#ifndef MULE_TEST
    using GetApi = int (VISE_CALL *)(void *, uint32_t);
    auto core = GetModuleHandleW(L"vise_core.dll");
    auto get = core ? reinterpret_cast<GetApi>(reinterpret_cast<void *>(
                        GetProcAddress(core, "vise_core_get_gameui_api"))) : nullptr;
    api = {};
    if (!get || !get(&api, sizeof api)) return false;
#endif
    return api.version == VISE_GAMEUI_API_VERSION && api.size >= 648 + 4 * sizeof(void *) &&
           api.ctx && api.phone_contact_callable_add && api.phone_contact_callable_remove &&
           api.phone_contact_callable_poll && api.phone_screen_state && api.phone_call_state &&
           api.phone_call_show && api.phone_call_update && api.phone_call_end;
}

struct Contact {
    Api api{};
    uint32_t row{}, call{}, subtitle{};
    uint64_t retry{}, dialed{}, cooldown{}, generation{};
    uiText::Locale language{uiText::Locale::Count};
    bool warned{}, removing{};
    uint64_t dialOrder{}, opened{};
    uint32_t prompt{};
    Screen sentFrom{};
    CallAudio audio{};
    uint64_t connected{}, replying{}, nextHandset{};
    bool atEar{};
    void caption(const char *text, int ms) {
        if (subtitle) game::invoke<BOOL>(0x5649534553554230ull, subtitle);
        subtitle = game::invoke<uint32_t>(0x5649534553554231ull, text, ms);
    }
    bool syncCall(uint64_t now, bool answer) {
        // VISE only starts its handset task after Home has unregistered.
        // RINGING posts a stock incoming notification, even for an outbound call.
        if (!call || (!answer && (atEar || now < nextHandset))) return true;
        nextHandset = now + 350;
        const auto result = api.phone_call_update(api.ctx, call, uiText::get(uiText::Id::Job),
            uiText::get(answer || connected ? uiText::Id::PhoneConnected : uiText::Id::PhoneDialing),
            avatar::pictureKey, 0, VISE_GAMEUI_PHONE_CALL_CONNECTED);
        if (result != VISE_OK && result != VISE_ERR_UNAVAILABLE) return false;
#ifndef MULE_TEST
        const auto state = game::invoke<int>(vise::natives::MOBILE::_GET_MOBILE_PHONE_STATE_FOR_PED,
                                             PLAYER::PLAYER_PED_ID());
        if (!atEar && state == 7) {
            atEar = true;
            report("handset at ear");
        }
#endif
        return true;
    }
    bool followExit(const vise_gameui_phone_state_v1 &screen, const vise_gameui_phone_call_info_t &info) {
        if (!screen.home_active) {
            if (sentFrom == Screen::Unknown || (info.active_id && info.active_id != call)) return false;
            if (sentFrom != Screen::Closed) {
                sentFrom = Screen::Closed;
                report("home closed");
                // The stock call screen may unregister with the phone.
                if (!info.active_id && !info.is_on_call) call = 0;
            }
            return call ? info.active_id == call && info.is_on_call &&
                          info.state == VISE_GAMEUI_PHONE_CALL_CONNECTED :
                          !info.active_id && !info.is_on_call && info.state != VISE_GAMEUI_PHONE_CALL_RINGING;
        }
        if (sentFrom == Screen::Closed || info.active_id != call || !info.is_on_call ||
            info.state != VISE_GAMEUI_PHONE_CALL_CONNECTED) return false;
        if (screen.home_fill_active) return true;
        const auto current = currentScreen();
        if (current == Screen::Unknown) return true;
        if (current < sentFrom || (current == Screen::Home && sentFrom == Screen::Unknown)) return false;
        if (current == sentFrom) return screen.home_clear_generation == generation;
        return stepBack(current, screen.home_clear_generation);
    }
    bool stepBack(Screen current, uint64_t grid) {
        if (current == Screen::Unknown || !sendBack({select, 0, current == Screen::All ? exitAll : exitScreen, 0, 0}))
            return false;
        sentFrom = current;
        generation = grid;
        report(current == Screen::All ? "exit all contacts" :
               current == Screen::Main ? "exit contacts" : "exit home");
        return true;
    }
    bool closePrompt() {
        opened = 0;
        if (!prompt) return true;
        const auto status = api.group_close(api.ctx, prompt);
        if (status != VISE_OK && status != VISE_ERR_NOT_FOUND) return false;
        prompt = 0;
        return true;
    }
    void offerCancel(uint64_t now) {
        const char *buttons[] = {uiText::get(uiText::Id::CancelJob), uiText::get(uiText::Id::KeepJob)};
        if (api.group_show && api.group_poll && api.group_close &&
            api.group_show(api.ctx, "", buttons, 2, &prompt) == VISE_OK && prompt) {
            opened = now;
            report("cancel prompt opened");
        } else {
            report("cancel prompt unavailable");
            finish();
        }
    }
    void pollCancel(uint64_t now, uint64_t active) {
        vise_gameui_phone_state_v1 screen{};
        vise_gameui_phone_call_info_t info{};
        int32_t choice{};
        bool valid = opened && active && active == dialOrder && now - opened < 12000 &&
                     language == uiText::current() && ready(screen, info) &&
                     !screen.home_active && followExit(screen, info);
        if (valid && api.group_poll(api.ctx, prompt, &choice) == VISE_OK) {
            if (!choice) return;
            prompt = 0; // VISE deletes the group on selection.
            valid = (choice == 1 || choice == 2) && now - opened >= 350;
        } else valid = false;
        cooldown = now + 900;
        closePrompt();
        if (finish(false, true) && valid) {
            if (choice == 2) {
                report("continue confirmed");
                voice::respond(voice::Cue::Keep);
                return;
            }
            report("cancel confirmed");
            requestPhoneCancel(active);
            voice::respond(voice::Cue::Cancel);
        } else report("job retained");
    }

    void report(const char *event) const {
        char line[152];
        snprintf(line, sizeof line, "Transport: phone %s id=%08X call=%08X.", event, row, call);
        logLine(line);
    }
    bool finish(bool unloading = false, bool requireLine = false) {
        if (subtitle && !unloading)
            game::invoke<BOOL>(0x5649534553554230ull, subtitle);
        subtitle = 0;
        audio.stop();
        connected = replying = nextHandset = 0;
        atEar = false;
        dialed = 0;
        sentFrom = Screen::Unknown;
        if (call) {
            // Never use id 0 (ends any call), even after losing ownership.
            const auto status = api.phone_call_end(api.ctx, call);
            if (status != VISE_OK && status != VISE_ERR_NOT_FOUND)
                return false;
            call = 0;
            if (requireLine && status != VISE_OK) return false;
        }
        return true;
    }
    void remove(bool unloading) {
        removing = true;
        if (!closePrompt() && !unloading) return;
        if (!finish(unloading) && unloading) report("hangup unavailable");
        if (row) {
            const auto status = api.phone_contact_callable_remove(api.ctx, row);
            if (status != VISE_OK && status != VISE_ERR_NOT_FOUND) {
                if (!warned) report("contact removal pending");
                warned = true;
                return;
            }
            report("contact removed");
        }
        if (!call) *this = {};
        else row = 0;
    }
    bool registerRow(uint64_t now) {
        if (row && language == uiText::current()) return true;
        if (now < retry) return false;
        retry = now + 3000;
        if (!row && !bind(api)) {
            if (!warned) report("callable Contacts unavailable");
            warned = true;
            return false;
        }
        // The default arm_call=1 can replace someone else's call on SELECT
        // and displays incoming ringing. Always request an unarmed row.
        Options opts{};
        opts.size = sizeof opts;
        opts.icon_key = avatar::pictureKey;
        opts.subtitle = uiText::get(uiText::Id::Offer);
        uint32_t id{};
        const auto status = api.phone_contact_callable_add(api.ctx, row, uiText::get(uiText::Id::Job), &opts, &id);
        if (status != VISE_OK || !id || (row && id != row)) {
            if (status == VISE_ERR_NOT_FOUND) row = 0;
            if (!warned) report("registration pending");
            warned = true;
            return false;
        }
        row = id;
        language = uiText::current();
        warned = false;
        retry = 0;
        report("contact registered");
        return true;
    }
    bool ready(vise_gameui_phone_state_v1 &screen, vise_gameui_phone_call_info_t &info) const {
        screen.size = sizeof screen;
        info.size = sizeof info;
        if (api.phone_screen_state(api.ctx, &screen) != VISE_OK || (!dialed && !screen.home_active) ||
            screen.native_overlay_busy || screen.focused_app_kind == VISE_GAMEUI_PHONE_FOCUS_VISE_APP ||
            api.phone_call_state(api.ctx, &info) != VISE_OK)
            return false;
#ifndef MULE_TEST
        if (!gameInView() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())
            return false;
#endif
        // Observe the native Back aliases without consuming stock input.
        for (Hash action : {0x308588E6u, 0x22A3B800u, 0x156F7119u})
            if (PAD::IS_CONTROL_JUST_PRESSED(0, action)) return false;
        return true;
    }
    void update(bool enabled, uint64_t now, uint64_t active = 0) {
        if (!enabled || removing) {
            if (row || call || retry || prompt) remove(false);
            return;
        }
        if (call && !dialed && !finish()) return;
        if (!dialed && !prompt && !registerRow(now)) return;
        bool dial = false;
        // VISE queues up to four events. SELECT is an explicit row accept,
        // distinct from focus. A paired CALL belongs to the same gesture.
        for (int i = 0; i < 4; ++i) {
            Event event{};
            event.size = sizeof event;
            const auto status = api.phone_contact_callable_poll(api.ctx, row, &event);
            if (status != VISE_OK) {
                closePrompt();
                finish();
                if (status == VISE_ERR_NOT_FOUND) row = 0;
                return;
            }
            if (!event.kind) break;
            if (event.contact_id == row && !event.call_id &&
                (event.kind == selectEvent || event.kind == callEvent)) {
                dial = true;
                report(event.kind == selectEvent ? "contact selected" : "call requested");
            }
        }
        audio.poll(now);
        if (prompt) return pollCancel(now, active);
        if (!dialed && (!dial || now < cooldown)) return;
        vise_gameui_phone_state_v1 screen{};
        vise_gameui_phone_call_info_t info{};
        if (!ready(screen, info) || (dialed && (now - dialed > 8500 ||
            (!replying && active != dialOrder) || !followExit(screen, info)))) {
            report("cancelled");
            cooldown = now + 500;
            finish();
            return;
        }
        if (dialed) {
            if (sentFrom != Screen::Closed) {
                if (now - dialed >= 4000) finish();
                return;
            }
            if (replying) {
                if (now - replying >= replyMs) {
                    cooldown = now + 900;
                    finish(); // VISE plays Hang_Up once and puts its handset away.
                    report("hangup");
                }
                return;
            }
            const bool answer = !connected && now - dialed >= dialMs;
            if (!syncCall(now, answer)) {
                finish();
                return;
            }
            if (answer) {
                connected = now;
                audio.play(CallAudio::connect, now);
                caption(uiText::get(uiText::Id::PhoneConnected), int(answerMs));
                report("connected");
                return;
            }
            if (!connected || now - connected < answerMs) return;
            cooldown = now + 900;
            if (active) offerCancel(now);
            else {
                replying = now;
                requestPhoneOrder();
            }
            return;
        }
        if (info.active_id || info.is_on_call || info.state == VISE_GAMEUI_PHONE_CALL_RINGING ||
            info.state == VISE_GAMEUI_PHONE_CALL_CONNECTED) {
            report("line busy");
            return;
        }
        const auto *status = uiText::get(uiText::Id::PhoneDialing);
        const auto result = api.phone_call_show(api.ctx, uiText::get(uiText::Id::Job), status,
                                              avatar::pictureKey, 0, VISE_GAMEUI_PHONE_CALL_CONNECTED, &call);
        // VISE returns UNAVAILABLE with a valid armed id if UiCallScreen
        // isn't mounted yet. Require a matching connected readback either way.
        if (!call || (result != VISE_OK && result != VISE_ERR_UNAVAILABLE)) {
            report("dial failed");
            finish();
            return;
        }
        caption(status, int(dialMs));
        const auto current = currentScreen();
        if ((current != Screen::Main && current != Screen::All) ||
            !stepBack(current, screen.home_clear_generation)) {
            report("contacts exit unavailable");
            finish();
            cooldown = now + 900;
            return;
        }
        dialOrder = active;
        dialed = now;
        if (!audio.play(CallAudio::dial, now)) audio.play(CallAudio::ring, now);
        report("outgoing");
    }
};
static Contact dispatch;
static void tick(bool enabled, uint64_t active = 0) { dispatch.update(enabled, GetTickCount64(), active); }
static void shutdown() { dispatch.remove(true); }
#else
static void tick(bool, uint64_t = 0) {}
static void shutdown() {}
#endif
} // namespace phone
