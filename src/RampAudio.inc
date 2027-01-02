// The stock ReverseWarning component owns the sound, emitter, handle and stop logic.
using Resolve = const unsigned char *(*)(const void *);
using Update = void (*)(unsigned char *);
using Init = void *(*)(unsigned char *);
using Release = void (*)(unsigned char *);
using Play = bool (*)(unsigned char *, uint64_t, unsigned char *, unsigned char *, bool);
static Resolve resolveVehicle, resolveVoice;
static Update originalUpdate;
static Init initParams;
static Release releaseParams;
static Play play;

// On a parked MB2-10 the slot exists but the component need not exist.
// Use the same counted request as the vehicle's reversing event (group 17)
// while the game processes its component queue. Release in this same pass.
// The game defers retirement until the next pass, so another request can
// cancel it without restarting the sound. No retained game reference on unload.
constexpr uint32_t warningKey = 0xa91aa87d;
using Lookup = const unsigned char *(*)(unsigned char *, uint32_t);
using RequestSlot = void (*)(unsigned char *, uint32_t, bool);
static Update originalController;
static Lookup lookup;
static RequestSlot requestSlot;

static void prepare(unsigned char *controller) {
    using deckDraw::field;
    if (!active.load() || !settings::warningVolume.load()) return originalController(controller);
    const auto owner = field<const unsigned char *>(controller + 0x48);
    auto ticket = owner ? find(resolveVehicle(owner)) : nullptr;
    if (!ticket) return originalController(controller);
    ticket->controllerSeen = true;
    auto slot = lookup(controller, warningKey);
    // Leave a stock request, an always-on component or an absent slot alone.
    if (!slot || slot[0x1d] || (slot[0x1e] & 0x20)) return originalController(controller);
    auto policy = field<const unsigned char *>(slot + 8);
    auto definition = field<const unsigned char *>(slot + 0x10);
    if (!policy || (policy[4] & 1) || !definition || definition[0] != 0x84)
        return originalController(controller);
    requestSlot(controller, warningKey, true);
    originalController(controller);
    requestSlot(controller, warningKey, false);
}

static void update(unsigned char *component) {
    using deckDraw::field;
    if (!active.load()) return originalUpdate(component);
    const auto owner = field<const unsigned char *>(component + 0x40);
    const auto ticket = find(resolveVehicle(owner));
    const int percent = settings::warningVolume.load();
    if (!ticket || !percent) return originalUpdate(component);

    ticket->matched = true;
    auto handle = component + 0x68;
    // Reuse a playing warning, including one started by actual reversing.
    // Once motion ends the stock update resumes its normal stop test.
    if (!resolveVoice(handle)) {
        originalUpdate(component);
        if (!resolveVoice(handle)) {
            auto config = field<const unsigned char *>(component + 0x48);
            auto profile = config ? field<const unsigned char *>(config + 0x10) : nullptr;
            if (!profile) return;
            const auto cue = field<uint64_t>(profile + 0x0c);
            // Same arguments as the reversing branch at 0x1951848.
            alignas(16) unsigned char params[0x3a0]{};
            initParams(params);
            params[0x390] = 0;
            params[0x396] |= 0x82;
            if (percent < 100) {
                const float db = 20.f * log10f(percent / 100.f);
                memcpy(params + 0x14c, &db, sizeof db);
            }
            play(component, cue, handle, params, true);
            releaseParams(params + 0x37a);
            if (!resolveVoice(handle)) return;
        }
    }
    if (!ticket->bound.load()) {
        ticket->delay = GetTickCount64() - ticket->started;
        ticket->bound = true;
    }
}
