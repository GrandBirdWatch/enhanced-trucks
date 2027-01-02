// 1.0.2.1 story000 speech contexts shared by Jason and Lucia.
// Use a per-request speaker. Never change the global ambient voice.
namespace voice {
enum class Cue : Hash { Accept = 0x697B520F, Keep = 0x8A9AE125, Cancel = 0x10C5479D };
struct alignas(16) Request {
    uint64_t reserved{}, name{};
    Hash context{}, speaker{};
    int32_t variation{-1};
    Hash params{0xF85DD899}; // Script force preset, only after the conversation and speech guards.
    uint32_t reserved2{}, mode{4}, channel{2};
    Ped listener{};
    uint32_t reserved3{}, flags{2}, playback{0x00010101};
};
static_assert(offsetof(Request, speaker) == 0x14 && offsetof(Request, listener) == 0x2C &&
              offsetof(Request, flags) == 0x40 && sizeof(Request) == 0x50);
struct Playback {
    Ped player{};
    Hash context{};
    uint64_t until{};
};
static Playback pending{};
static void observe(uint64_t now, Ped player) {
    if (!pending.context) return;
    if (player != pending.player || now >= pending.until) {
        logLine("Transport: player speech not confirmed.");
        pending = {};
    } else if (game::invoke<Hash>(native::AUDIO::_GET_PLAYING_SPEECH_CONTEXT, player) == pending.context) {
        logLine("Transport: player speech context playing.");
        pending = {};
    }
}
static void respond(Cue cue) {
    using namespace vise::natives::AUDIO;
    const Ped player = PLAYER::PLAYER_PED_ID();
    const Hash character = game::invoke<Hash>(native::PLAYER::_GET_PLAYER_CHARACTER_HASH, 0);
    Request request{};
    request.speaker = character == 0x072B3FF4 ? 0x257E5BAC : character == 0xD058819F ? 0x2FE5AF54 : 0;
    if (!request.speaker || !alive(player) || IS_ENTITY_DEAD(player) ||
        game::invoke<BOOL>(IS_SCRIPTED_CONVERSATION_ONGOING) ||
        game::invoke<BOOL>(IS_AMBIENT_SPEECH_DISABLED, player) ||
        game::invoke<BOOL>(_IS_PED_SCRIPTED_SPEECH_DISABLED, player) ||
        game::invoke<BOOL>(IS_ANY_SPEECH_PLAYING, player)) {
        logLine("Transport: player speech skipped, unavailable or busy.");
        return;
    }
    request.context = static_cast<Hash>(cue);
    const bool accepted = game::invoke<BOOL>(PLAY_PED_AMBIENT_SPEECH_NATIVE, player, &request);
    char line[128];
    snprintf(line, sizeof line, "Transport: player speech voice=%08X context=%08X accepted=%d.",
             request.speaker, request.context, int(accepted));
    logLine(line);
    if (accepted) pending = {player, request.context, GetTickCount64() + 2200};
}
}
