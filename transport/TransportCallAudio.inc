// VISE 1.2.2 game_ui_phone_sound ABI. These outgoing cues live in the
// 1.0.2.1 Phone_SoundSet_Default soundbank, not the UI navigation sound set.
struct CallAudio {
    static constexpr Hash bankName = 0x028C8633, dial = 0xFBA10395,
                          ring = 0x955B80D6, connect = 0x48DE476B;
    int bank{-1}, sound{-1};
    Hash cue{};
    uint64_t started{};
    bool heard{};
    template<typename... T> static int create(uint64_t hash, T... args) {
        game::Call c;
        (c.push(args), ...);
        return c.submit(hash) && c.ctx.return_count ? int(c.ctx.returns[0]) : -1;
    }
    void stop() {
        using namespace vise::natives::AUDIO;
        if (sound >= 0) {
            game::invoke<void>(_AUDIO_SOUNDBANK_SOUND_STOP, sound, 0);
            game::invoke<void>(_AUDIO_SOUNDBANK_SOUND_CLEANUP, sound);
        }
        if (bank >= 0) game::invoke<void>(_AUDIO_SOUNDBANK_CLEANUP, bank);
        *this = {};
    }
    bool play(Hash key, uint64_t now) {
        using namespace vise::natives::AUDIO;
        stop();
        bank = create(_AUDIO_SOUNDBANK_CREATE, bankName, 0);
        alignas(16) uint64_t options[11]{};
        // The native skips an eight-byte VM header before aligned SIMD loads.
        auto *params = options + 1;
        game::Call prepare, play;
        if (bank >= 0 && game::invoke<BOOL>(_AUDIO_SOUNDBANK_CHECK_SOUND_EXISTS, bank, key))
            sound = create(_AUDIO_SOUNDBANK_SOUND_CREATE, bank, key, params);
        prepare.push(sound);
        play.push(sound);
        play.push(params);
        if (sound < 0 || !prepare.submit(_AUDIO_SOUNDBANK_SOUND_PREPARE) ||
            !play.submit(_AUDIO_SOUNDBANK_SOUND_PLAY)) {
            stop();
            logLine("Transport: phone sound unavailable.");
            return false;
        }
        cue = key;
        started = now;
        return true;
    }
    void poll(uint64_t now) {
        if (sound < 0) return;
        const auto age = now - started;
        if (age >= 50 && !heard && game::invoke<BOOL>(
                vise::natives::AUDIO::_AUDIO_SOUNDBANK_SOUND_IS_PLAYING, sound)) {
            heard = true;
            logLine(cue == connect ? "Transport: connect sound playing." :
                    cue == dial ? "Transport: dial and ring playing." : "Transport: remote ring playing.");
        }
        if (cue == dial && !heard && age >= 650) play(ring, now);
        else if (cue == connect && age >= 850) stop();
    }
};
