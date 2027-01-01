// The game drops the carrier's unhook action a moment after granting it when
// the driver's car is not in a native load slot, and a HUD prompt is accepted
// but not drawn there. On beds without that slot draw the hint at the bottom
// right through the VISE overlay for as long as the car can be released.
namespace unhookHint {
// The script thread renews the time, so a stalled script or a closed seat
// takes the hint down by itself.
static std::atomic<uint64_t> shownAt{};
constexpr uint64_t StaleMs = 300;

// Overlay render thread: no game natives here.
static void VISE_CALL draw(void *, const vise_draw_api_v1 *d) {
    const uint64_t at = shownAt.load(std::memory_order_relaxed);
    if (!at || GetTickCount64() - at > StaleMs || !d ||
        d->size < offsetof(vise_draw_api_v1, measure_text_px) + sizeof d->measure_text_px || d->viewport_height < 1)
        return;
    const float s = d->viewport_height / 1080.f, size = 22 * s;
    const auto text = game::view(uiText::get(uiText::Id::Unhook));
    float w{}, h{};
    d->measure_text_px(d->ctx, text, size, VISE_TEXT_WEIGHT_SEMIBOLD, &w, &h);
    const float icon = 30 * s, pad = 12 * s, height = 50 * s;
    const float width = pad + icon + pad + w + pad;
    const float x = d->viewport_width - 48 * s - width, y = d->viewport_height - 150 * s;
    d->draw_rect(d->ctx, x, y, width, height, 0, 0, 0, .62f, 6 * s);
    // A D-pad with its right arm lit.
    const float arm = icon / 3, left = x + pad, top = y + (height - icon) * .5f;
    d->draw_rect(d->ctx, left + arm, top, arm, icon, .5f, .5f, .5f, 1, 2 * s);
    d->draw_rect(d->ctx, left, top + arm, icon, arm, .5f, .5f, .5f, 1, 2 * s);
    d->draw_rect(d->ctx, left + 2 * arm, top + arm, arm, arm, 1, 1, 1, 1, 2 * s);
    d->draw_text_px(d->ctx, left + icon + pad, y + (height - h) * .5f, text, size, VISE_TEXT_WEIGHT_SEMIBOLD,
                    1, 1, 1, 1, VISE_TEXT_ALIGN_LEFT);
}
} // namespace unhookHint

// Read the button directly, and no other control: the general context action
// also fires when the driver gets out.
struct UnhookPrompt {
    static constexpr Hash control = 0x5d1bfa76u;
    float held{};
    bool armed{}, shown{};

    void hide() {
        unhookHint::shownAt = 0;
        *this = {};
    }
    bool poll(float dt) {
        unhookHint::shownAt = GetTickCount64();
        if (!shown)
            logLine("Tracks: unhook hint shown.");
        shown = true;
        // The input can be masked in an ordinary car. Holding it still works.
        const bool pressed = PAD::IS_CONTROL_JUST_PRESSED(0, control);
        const bool down =
            game::invoke<float>(vise::natives::PAD::GET_CONTROL_UNBOUND_NORMAL, 0, control) > .5f;
        if (!armed) { // Ignore a button held since before the hint.
            armed = !pressed && !down;
            return false;
        }
        held = down ? held + dt : 0;
        if (!pressed && held < HoldMs * .001f)
            return false;
        logLine(pressed ? "Tracks: unhook by control." : "Tracks: unhook by hold.");
        return true;
    }
};

#ifndef MULE_TEST
// 1.0.2.1 carrier update (0x874850) selects this verb for the driver
// of the slot occupant. Its playeractions entry supplies INTERACT_VEH_UNHOOK,
// the controller glyph and the input. No HUD control registration or pad mask.
struct TrackUnhook {
    static constexpr Hash verb = 0x17493a6fu;
    static constexpr Hash control = UnhookPrompt::control;
    NativePrompt action{};
    UnhookPrompt fixed{};
    Entity car{};
    bool armed{};

    void clear() {
        if (car.valid()) {
            action.hide();
            fixed.hide();
            car = {};
            armed = false;
        }
    }
    void update(Entity driver, float dt) {
        namespace player = vise::natives::PLAYER;
        const Entity truck = trackReleaseTruck(driver);
        if (!truck.valid() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
            CAM::IS_SCREEN_FADED_OUT() || MISC::GET_FRAME_TIME() <= 0.f)
            return clear();
        if (car != driver || action.truck != truck) {
            clear();
            car = driver;
            action.truck = truck;
        }
        if (!transporter(truck)) {
            if (fixed.poll(dt)) {
                clear();
                trackControl();
            }
            return;
        }

        bool completed = false;
        if (action.valid()) {
            if (!action.ready && game::invoke<bool>(player::_IS_INTERACTION_READY, action.id, false)) {
                action.ready = true;
                logLine("Tracks: carrier unhook interaction ready.");
            }
            completed = game::invoke<bool>(player::_GET_HAS_INTERACTION_BEEN_COMPLETED, action.id);
        } else if ((action.retry -= dt) <= 0) {
            // Zero offset targets the occupied vehicle itself. The second
            // flag uses the same action manager path as the carrier.
            const int id = game::invoke<int>(RegisterAction, verb, V{}, car, V{}, false, true, 0, false);
            action.id = id > 0 ? id : 0;
            action.ready = false;
            action.retry = 1.f;
            if (action.valid()) {
                game::invoke<void>(GrantAction, id);
                logLine("Tracks: requested carrier unhook on driver's vehicle.");
            } else {
                logLine("Tracks: carrier unhook interaction unavailable.");
            }
        }

        // Read only the game's vehicle-unhook control. Ignore a held button
        // across seat changes, focus changes and the initial lock.
        const bool down = PAD::IS_CONTROL_PRESSED(0, control);
        const bool pressed = PAD::IS_CONTROL_JUST_PRESSED(0, control);
        if (!armed) {
            armed = !down && !pressed && !completed;
            return;
        }
        if (completed || pressed) {
            clear();
            trackControl();
        }
    }
} trackUnhook;
#endif
