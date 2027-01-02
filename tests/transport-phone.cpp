// Standalone test using the same plugin include paths as transport-switch.cpp.
#undef NDEBUG
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "../common/Bindings.h"
#include "../common/GameText.h"
#include <vise/game_ui.hpp>
#include <cassert>
#include <cstdio>
#include <deque>
static unsigned orders{};
static uint64_t cancelled{};
static void requestPhoneCancel(uint64_t id) { assert(!cancelled); cancelled = id; }
static void requestPhoneOrder() { ++orders; }
static void logLine(const char *s) { puts(s); }
namespace voice {
enum class Cue { Keep, Cancel };
unsigned kept{}, stopped{};
void respond(Cue cue) { ++(cue == Cue::Keep ? kept : stopped); }
}
#define MULE_TEST
#include "../transport/TransportPhone.inc"

namespace {
using namespace phone;
struct Host {
    unsigned contacts{}, removed{}, calls{}, ended{};
    unsigned activeRow{}, updates{}, banks{}, sounds{}, played{};
    Hash cue{};
    bool rejectDial{};
    bool busy{}, closed{}, overlay{}, missing{}, refuse{}, armedOnly{};
    uint64_t generation{};
    Hash back{};
    vise_gameui_phone_call_info_t line{};
    std::deque<Event> queue;
    int32_t answer{};
    bool shown{};
    void issue(unsigned kind, unsigned row = 0) {
        queue.push_back({sizeof(Event), kind, row ? row : activeRow, -1, 0});
    }
    void install() {
        auto &api = dispatch.api;
        api.version = VISE_GAMEUI_API_VERSION;
        api.size = sizeof api;
        api.ctx = this;
        api.group_show = [](void *ctx, const char *heading, const char *const *buttons,
                            uint32_t count, uint32_t *out) {
            auto &h = *static_cast<Host *>(ctx);
            assert(!h.shown && count == 2 && !*heading && h.line.is_on_call);
            assert(!strcmp(buttons[0], uiText::get(uiText::Id::CancelJob)));
            assert(!strcmp(buttons[1], uiText::get(uiText::Id::KeepJob)));
            h.shown = true;
            *out = 101;
            return VISE_OK;
        };
        api.group_poll = [](void *ctx, uint32_t id, int32_t *choice) {
            auto &h = *static_cast<Host *>(ctx);
            assert(h.shown && id == 101);
            *choice = h.answer;
            if (*choice) h.shown = false;
            return VISE_OK;
        };
        api.group_close = [](void *ctx, uint32_t id) {
            auto &h = *static_cast<Host *>(ctx);
            assert(h.shown && id == 101);
            h.shown = false;
            return VISE_OK;
        };
        api.phone_contact_callable_add = [](void *ctx, uint32_t id, const char *name,
                                             const Options *opts, uint32_t *out) {
            auto &h = *static_cast<Host *>(ctx);
            assert(!strcmp(name, uiText::get(uiText::Id::Job)));
            assert(opts && opts->size == sizeof *opts && !opts->arm_call && opts->icon_key == avatar::pictureKey);
            assert(!strcmp(opts->subtitle, uiText::get(uiText::Id::Offer)));
            assert(id == h.activeRow);
            if (!id) h.activeRow = 1000 + ++h.contacts;
            *out = h.activeRow;
            return VISE_OK;
        };
        api.phone_contact_callable_remove = [](void *ctx, uint32_t id) {
            auto &h = *static_cast<Host *>(ctx);
            assert(id && id == h.activeRow);
            if (h.refuse) return VISE_ERR_UNAVAILABLE;
            h.activeRow = 0;
            ++h.removed;
            h.queue.clear();
            return VISE_OK;
        };
        api.phone_contact_callable_poll = [](void *ctx, uint32_t id, Event *out) {
            auto &h = *static_cast<Host *>(ctx);
            assert(id == h.activeRow && out->size == sizeof *out);
            if (!h.queue.empty()) {
                *out = h.queue.front();
                h.queue.pop_front();
            }
            return VISE_OK;
        };
        api.phone_screen_state = [](void *ctx, vise_gameui_phone_state_v1 *out) {
            auto &h = *static_cast<Host *>(ctx);
            out->home_active = !h.closed;
            out->native_overlay_busy = h.overlay;
            out->home_clear_generation = h.generation;
            return VISE_OK;
        };
        api.phone_call_state = [](void *ctx, vise_gameui_phone_call_info_t *out) {
            auto &h = *static_cast<Host *>(ctx);
            *out = h.line;
            if (h.busy) out->is_on_call = 1;
            return VISE_OK;
        };
        api.phone_call_show = [](void *ctx, const char *, const char *, uint64_t picture, uint64_t,
                                 int32_t state, uint32_t *out) {
            auto &h = *static_cast<Host *>(ctx);
            assert(picture && picture == avatar::pictureKey);
            assert(!h.busy && !h.line.active_id && state == VISE_GAMEUI_PHONE_CALL_CONNECTED);
            *out = h.line.active_id = ++h.calls;
            h.line.state = state;
            h.line.is_on_call = 1;
            return h.armedOnly ? VISE_ERR_UNAVAILABLE : VISE_OK;
        };
        api.phone_call_update = [](void *ctx, uint32_t id, const char *, const char *, uint64_t icon,
                                   uint64_t, int32_t state) {
            auto &h = *static_cast<Host *>(ctx);
            assert(h.closed && h.line.active_id == id && icon == avatar::pictureKey);
            assert(state == VISE_GAMEUI_PHONE_CALL_CONNECTED);
            ++h.updates;
            return h.missing ? VISE_ERR_NOT_FOUND : h.armedOnly ? VISE_ERR_UNAVAILABLE : VISE_OK;
        };
        api.phone_call_end = [](void *ctx, uint32_t id) {
            auto &h = *static_cast<Host *>(ctx);
            assert(id && id <= h.calls);
            if (h.line.active_id != id) return VISE_ERR_NOT_FOUND;
            h.line = {};
            if (h.missing) return VISE_ERR_NOT_FOUND;
            ++h.ended;
            return VISE_OK;
        };
    }
};
}
int main() {
    Host h;
    vise_host_api_v1 host{};
    host.ctx = &h;
    host.invoke_native = [](void *ctx, uint64_t hash, vise_native_ctx_v1 *call) {
        auto &h = *static_cast<Host *>(ctx);
        call->return_count = 1;
        using namespace vise::natives::AUDIO;
        if (hash == _AUDIO_SOUNDBANK_CREATE) {
            assert(call->args[0] == CallAudio::bankName && !h.banks);
            ++h.banks;
            call->returns[0] = 0; // zero is a valid handle
        } else if (hash == _AUDIO_SOUNDBANK_CHECK_SOUND_EXISTS) {
            call->returns[0] = !(h.rejectDial && call->args[1] == CallAudio::dial);
        } else if (hash == _AUDIO_SOUNDBANK_SOUND_CREATE) {
            assert(h.banks && !h.sounds && (call->args[2] & 15) == 8);
            h.cue = (Hash)call->args[1];
            ++h.sounds;
            call->returns[0] = 7;
        } else if (hash == _AUDIO_SOUNDBANK_SOUND_PREPARE || hash == _AUDIO_SOUNDBANK_SOUND_STOP) {
            assert(h.sounds && call->args[0] == 7);
        } else if (hash == _AUDIO_SOUNDBANK_SOUND_PLAY) {
            assert(h.sounds && (call->args[1] & 15) == 8);
            ++h.played;
        } else if (hash == _AUDIO_SOUNDBANK_SOUND_IS_PLAYING) {
            call->returns[0] = h.sounds;
        } else if (hash == _AUDIO_SOUNDBANK_SOUND_CLEANUP) {
            assert(h.sounds && h.banks);
            --h.sounds;
        } else if (hash == _AUDIO_SOUNDBANK_CLEANUP) {
            assert(h.banks && !h.sounds);
            --h.banks;
        } else if (hash == vise::natives::PAD::IS_CONTROL_JUST_PRESSED)
            call->returns[0] = call->args[1] == h.back;
        else if (hash == 0x5649534553554231ull) call->returns[0] = 42;
        else assert(hash == 0x5649534553554230ull && call->args[0] == 42);
        return VISE_OK;
    };
    game::host = &host;
    tick(false);
    h.install();
    dispatch.api.size = 648;
    dispatch.update(true, 100);
    assert(!h.activeRow);
    h.install();
    dispatch.update(true, 3200);
    uiText::selected = uiText::Locale::ZhCn;
    dispatch.update(true, 3300);
    assert(h.contacts == 1 && h.activeRow);
    for (unsigned i = 0; i < unsigned(uiText::Locale::Count); ++i) {
        uiText::selected = uiText::Locale(i);
        dispatch.update(true, 3301 + i);
        assert(h.contacts == 1 && h.activeRow && dispatch.language == uiText::current());
    }
    h.issue(callEvent, 123);
    h.issue(3);
    dispatch.update(true, 3400);
    assert(!h.calls);
    testScreen = Screen::All;
    h.issue(selectEvent);
    h.issue(callEvent);
    dispatch.update(true, 3600);
    assert(h.calls == 1 && !orders && sent == 1 && last.parameter == exitAll);
    dispatch.update(true, 3650);
    assert(sent == 1);
    testScreen = Screen::Main;
    dispatch.update(true, 3750);
    assert(sent == 2 && last.parameter == exitScreen);
    testScreen = Screen::Home;
    ++h.generation;
    dispatch.update(true, 4000);
    assert(sent == 3 && last.parameter == exitScreen);
    h.closed = true;
    testScreen = Screen::Main;
    h.issue(selectEvent);
    dispatch.update(true, 4799);
    assert(!orders);
    assert(h.updates && h.cue == CallAudio::dial && h.played == 1);
    dispatch.update(true, 6400);
    assert(!orders && h.cue == CallAudio::connect && h.played == 2);
    dispatch.update(true, 7200);
    assert(orders == 1 && h.line.active_id);
    dispatch.update(true, 9000, 1);
    assert(!h.banks && !h.sounds);
    assert(orders == 1 && h.ended == 1 && sent == 3);
    h.closed = false;
    h.issue(callEvent);
    dispatch.update(true, 9050);
    assert(h.calls == 1);
    h.busy = true;
    h.issue(selectEvent);
    dispatch.update(true, 10100);
    assert(h.calls == 1);
    h.busy = false;
    for (unsigned i = 0; i < 9; ++i) {
        auto now = 11000 + 6000 * i;
        h.issue(callEvent);
        dispatch.update(true, now);
        assert(h.line.active_id);
        if (i == 0) { h.closed = true; dispatch.update(true, now + 100); h.closed = false; }
        if (i == 1) h.overlay = true;
        if (i == 2) ++h.generation;
        if (i == 3) h.line.active_id = 500;
        if (i == 4) h.closed = h.missing = true;
        if (i == 5) h.back = 0x308588E6;
        if (i == 6) h.back = 0x22A3B800;
        if (i == 7) h.back = 0x156F7119;
        dispatch.update(true, now + (i == 8 ? 5000 : 1200));
        assert(orders == 1 && !dispatch.call);
        if (i == 3) { assert(h.line.active_id == 500); h.line = {}; }
        h.back = 0;
        h.closed = h.overlay = h.missing = false;
    }
    h.rejectDial = h.armedOnly = true;
    h.issue(callEvent);
    dispatch.update(true, 70000);
    h.closed = true;
    assert(h.cue == CallAudio::ring);
    dispatch.update(true, 72800);
    dispatch.update(true, 73600);
    dispatch.update(true, 75400);
    h.rejectDial = false;
    h.closed = false;
    assert(orders == 2);
    h.issue(selectEvent);
    dispatch.update(true, 76500);
    h.refuse = true;
    dispatch.update(false, 76501);
    assert(!dispatch.call && h.activeRow);
    h.refuse = false;
    h.issue(callEvent);
    dispatch.update(true, 76502);
    assert(!h.activeRow && h.removed == 1);
    h.install();
    dispatch.update(true, 77500);
    h.issue(callEvent);
    dispatch.update(true, 78000);
    shutdown();
    shutdown();
    assert(!h.activeRow && !h.line.active_id && orders == 2 && h.contacts == h.removed);
    h.install();
    dispatch.update(true, 80000, 42);
    for (int i = 0; i < 8; ++i) {
        const auto now = 81000 + i * 25000;
        h.issue(selectEvent);
        dispatch.update(true, now, 42);
        h.closed = true;
        dispatch.update(true, now + 2800, 42);
        dispatch.update(true, now + 3600, i == 0 ? 0 : 42);
        if (i == 0) { h.closed = false; assert(!h.shown && orders == 2); continue; }
        assert(h.shown && !cancelled);
        h.answer = i == 6 ? 2 : 1;
        h.closed = i != 1;
        h.issue(selectEvent);
        dispatch.update(i != 5, now + (i == 2 ? 3610 : i == 3 ? 23000 : 4200), i == 4 ? 43 : 42);
        h.closed = false;
        assert(!h.shown && !h.line.active_id && cancelled == (i == 7 ? 42u : 0u) && orders == 2);
        assert(voice::kept == unsigned(i >= 6) && voice::stopped == unsigned(i == 7));
        if (i == 5) { h.install(); dispatch.update(true, now + 4500, 42); }
    }
    shutdown();
    assert(!h.banks && !h.sounds);
    puts("PASS VT outgoing audio, delayed connection, fallback ring, handset update and owned cleanup");
    puts("PASS VT phone cancellation, continue, debounce, timeout, changed job and disable");
    puts("PASS VT outgoing dispatch, row ownership, duplicate events, cancellation, interruption and shutdown");
}
