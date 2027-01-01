// The game's animation job resets the script-time pose and rotates the pose
// buffer. Sample the current pose at palette generation. Only the renderer
// sees this local copy, never the live rig, collision system or attachment code.
namespace deckDraw {
constexpr int maxBones = 768;
constexpr size_t poseBytes(int n, int slots) {
    // Root, local and model transforms, two index maps and the dirty bitset.
    return 48 + 96 * slots + 4 * n + 4 * ((n + 31) / 32);
}
// Each locked excavator owns one immutable sample. The worker only
// reads it and patches its private palette, never the simulation rig.
struct Treads {
    static constexpr int links = 100, capacity = links + 22;
    int bone[capacity]{}, used{};
    Pose pose[capacity]{};
    mutable std::atomic<unsigned> passes{};
};
struct Selection {
    unsigned char *rig{};
    int total{}, count{}, used{};
    int bone[20]{};
    V pivot{};
    float progress{};
    unsigned char *vehicle{};
    float tilt = nominalTilt;
    DeckSpec spec = standardBed;
    std::shared_ptr<const Treads> treads{};
};
static std::list<Selection> selections;
static SRWLOCK lock = SRWLOCK_INIT;
static std::atomic<bool> hasSelections{};
static std::atomic<bool> hasMovingDeck{};
static thread_local unsigned char *drawingVehicle;
static std::atomic<unsigned> widePasses{};
static std::atomic<unsigned> seen{}, drawn{}, rejected{}, panels{};
static std::atomic<unsigned> vehicles{}, packets{}, full{}, copies{};
static bool moving(const Selection &s) {
    return s.vehicle && s.progress > 0.f && s.progress < 1.f;
}
static void refreshMotion() {
    hasMovingDeck.store(std::any_of(selections.begin(), selections.end(), moving),
                        std::memory_order_release);
}
static void publish(const Selection &next) {
    AcquireSRWLockExclusive(&lock);
    for (auto &entry : selections)
        if ((next.vehicle && entry.vehicle == next.vehicle) || entry.rig == next.rig) {
            bool changedMotion = moving(entry) != moving(next);
            entry = next;
            if (changedMotion)
                refreshMotion();
            ReleaseSRWLockExclusive(&lock);
            return;
        }
    if (next.rig)
        selections.push_back(next);
    hasSelections.store(!selections.empty(), std::memory_order_release);
    if (moving(next))
        refreshMotion();
    ReleaseSRWLockExclusive(&lock);
}
static void forget(const unsigned char *vehicle, const unsigned char *rig) {
    if (!vehicle && !rig)
        return;
    AcquireSRWLockExclusive(&lock);
    selections.remove_if([&](const Selection &s) { return vehicle ? s.vehicle == vehicle : s.rig == rig; });
    hasSelections.store(!selections.empty(), std::memory_order_release);
    refreshMotion();
    ReleaseSRWLockExclusive(&lock);
}
static Selection selectionFor(const unsigned char *vehicle, const unsigned char *rig) {
    if (!hasSelections.load(std::memory_order_acquire))
        return {};
    Selection found{};
    AcquireSRWLockShared(&lock);
    for (const auto &s : selections)
        if (vehicle ? vehicle == s.vehicle : rig == s.rig) {
            found = s;
            break;
        }
    ReleaseSRWLockShared(&lock);
    return found;
}
static bool isMoving(const unsigned char *vehicle) {
    return vehicle && hasMovingDeck.load(std::memory_order_acquire) &&
           moving(selectionFor(vehicle, nullptr));
}
static void report(const char *phase) {
    char line[224];
    snprintf(line, sizeof line,
             "Benson preview: %s passes=%u drawn=%u deck=%u skipped=%u vehicle=%u packets=%u full=%u "
             "copies=%u",
             phase, seen.load(), drawn.load(), panels.load(), rejected.load(), vehicles.load(),
             packets.load(), full.load(), copies.load());
    logLine(line);
}
template <class T> static T field(const unsigned char *addr) {
    T value;
    memcpy(&value, addr, sizeof value);
    return value;
}
// A render pass can run on several workers. Keep the staging storage off
// the worker stack and never share a writable copy between calls.
struct Scratch {
    std::atomic_flag busy = ATOMIC_FLAG_INIT;
    alignas(64) unsigned char header[0x1e0], buffer[poseBytes(maxBones, maxBones)];
    bool prepare(const Selection &s, const uint16_t *indices, unsigned n) {
        if (!n || n > 4096 || s.total < 1 || s.total > maxBones || s.count < 1 || s.count > s.total ||
            s.used < 1 || s.used > 20)
            return false;
        memcpy(header, s.rig, sizeof header);
        auto src = field<unsigned char *>(header);
        int mapped = field<int>(header + 0x1d8);
        if (!src || (uintptr_t(src) & 15) || field<int>(header + 0x1d4) != s.total || mapped < 1 ||
            mapped > s.total)
            return false;
        memcpy(buffer, src, poseBytes(s.total, mapped));
        auto copy = buffer;
        memcpy(header, &copy, sizeof copy);
        bool included = false, deck = false;
        auto map = buffer + 48 + 96 * mapped;
        auto inherited = map + 4 * s.total;
        if (s.treads) {
            const auto &belt = *s.treads;
            if (belt.used < Treads::links || belt.used > Treads::capacity)
                return false;
            bool touched = false;
            for (int j = 0; j < belt.used; ++j) {
                const int b = belt.bone[j];
                if (b < 0 || b >= s.total)
                    return false;
                const int slot = field<short>(map + 2*b);
                if (slot < 0 || slot >= mapped)
                    continue; // this LOD inherits its parent
                auto dst = buffer + 48 * (1 + mapped + slot);
                memcpy(dst, &belt.pose[j], 32); // position and quaternion only
                touched = true;
            }
            if (touched) ++belt.passes;
            return touched;
        }
        for (int j = 0; j < s.used; ++j) {
            int b = s.bone[j];
            if (b < 0 || b >= s.total)
                return false;
            int i = field<short>(map + 2 * b);
            if (i < 0 || i >= mapped) {
                if (!j)
                    return false;
                continue;
            }
            auto dst = buffer + 48 * (1 + mapped + i);
            auto p = field<Pose>(dst);
            if (!j && !upright(p, s.spec))
                return false;
            auto moved = roll(p, s.pivot, s.progress, s.tilt, s.spec);
            if (s.spec.lateralScale != 1.f) {
                // Move side markers with the panel. Leave their size, the frame,
                // the live rig and the native tie-down transforms untouched.
                if (!j) {
                    if (!(fabsf(p.scale.x - 1.f) < .02f))
                        return false;
                    moved.scale.x *= s.spec.lateralScale;
                    memcpy(dst + 32, &moved.scale.x, sizeof(float));
                } else {
                    moved.p.x = s.pivot.x + (p.p.x - s.pivot.x) * s.spec.lateralScale;
                }
            }
            memcpy(dst, &moved, 32);
            // With a valid animated slot, use its own transform instead of
            // falling back to the rigid parent in the render copy.
            inherited[b / 8] &= static_cast<unsigned char>(~(1u << (b % 8)));
            if (!indices) {
                included = true;
                deck |= j == 0;
                continue;
            }
            for (unsigned k = 0; k < n; ++k)
                if (indices[k] == b) {
                    included = true;
                    deck |= j == 0;
                    break;
                }
        }
        if (deck) {
            ++panels;
            if (s.spec.lateralScale != 1.f)
                ++widePasses;
        }
        return included;
    }
};
static Scratch pool[4];
static Scratch *stage(unsigned char *rig, const uint16_t *indices, unsigned n, bool whole = false) {
    if (!rig || (!indices && !whole))
        return nullptr;
    auto s = selectionFor(drawingVehicle, rig);
    if (!s.rig)
        return nullptr;
    if (rig != s.rig) {
        ++copies;
        s.rig = rig;
    }
    if (whole)
        n = s.total;
    ++seen;
    for (auto &scratch : pool) {
        if (scratch.busy.test_and_set(std::memory_order_acquire))
            continue;
        if (scratch.prepare(s, indices, n)) {
            ++drawn;
            return &scratch;
        }
        scratch.busy.clear(std::memory_order_release);
        break;
    }
    ++rejected;
    return nullptr;
}
using Palette = void (*)(unsigned char *, void *, unsigned, const uint16_t *);
using Batch = void (*)(void *, unsigned char *, const uint16_t *, unsigned, bool);
static Palette originalPalette;
static Batch originalBatch;
static void palette(unsigned char *rig, void *out, unsigned n, const uint16_t *ids) {
    auto *copy = stage(rig, ids, n);
    originalPalette(copy ? copy->header : rig, out, n, ids);
    if (copy)
        copy->busy.clear(std::memory_order_release);
}
static void batch(void *out, unsigned char *rig, const uint16_t *ids, unsigned n, bool dual) {
    // Standard batches tail-call palette. Do not transform them twice.
    auto *copy = dual ? stage(rig, ids, n) : nullptr;
    originalBatch(out, copy ? copy->header : rig, ids, n, dual);
    if (copy)
        copy->busy.clear(std::memory_order_release);
}
// The vehicle path prepares a single packet, often without an index list.
// Keep the owner scoped to this synchronous call on this render worker.
using VehicleDraw = void (*)(void *, unsigned char *, unsigned, unsigned, unsigned, bool, bool);
static VehicleDraw originalVehicle;
static void vehicleDraw(void *out, unsigned char *vehicle, unsigned frame, unsigned flags, unsigned mode,
                        bool alternate, bool attachments) {
    auto previous = drawingVehicle;
    drawingVehicle = vehicle;
    if (vehicle && selectionFor(vehicle, nullptr).rig)
        ++vehicles;
    originalVehicle(out, vehicle, frame, flags, mode, alternate, attachments);
    drawingVehicle = previous;
}
struct SkinPacket {
    unsigned char *rig;
    void *output;
    unsigned mode, padding;
    const uint16_t *ids;
    uint16_t count;
    unsigned char relative, leading;
};
static_assert(offsetof(SkinPacket, ids) == 0x18 && offsetof(SkinPacket, leading) == 0x23);
using SkinJob = void (*)(const SkinPacket *);
static SkinJob originalJob;
static void skinJob(const SkinPacket *job) {
    if (!hasSelections.load(std::memory_order_acquire))
        return originalJob(job);
    auto copy = stage(job->rig, job->ids, job->count, !job->ids);
    if (!copy)
        return originalJob(job);
    ++packets;
    if (!job->ids)
        ++full;
    SkinPacket local = *job;
    local.rig = copy->header;
    originalJob(&local);
    copy->busy.clear(std::memory_order_release);
}
#ifndef MULE_TEST
static bool enabled;
static void install() {
    size_t size = 0;
    auto base = static_cast<unsigned char *>(getGameImage(&size));
    if (!base || size < 0x534dff0 || getGameVersion() != 1794606036u)
        return;
    constexpr unsigned char mat[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
                                     0x55, 0x53, 0x48, 0x81, 0xec, 0xd8, 0,    0,    0};
    constexpr unsigned char dq[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55,
                                    0x53, 0x48, 0x81, 0xec, 0x10, 1,    0,    0};
    constexpr unsigned char job[] = {0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57,
                                     0x55, 0x53, 0x48, 0x81, 0xec, 0xf8, 0,    0,    0};
    constexpr unsigned char vehicle[] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56,
                                         0x57, 0x53, 0x48, 0x81, 0xec, 0x88, 0,    0,    0};
    enabled = hookInstall(base + 0x4e333f0, (void *)skinJob, (void **)&originalJob, job,
                          sizeof job) > 0;
    if (!enabled)
        return logLine("Benson preview: vehicle skin job unavailable, preview disabled.");
    bool scoped = hookInstall(base + 0x79d80, (void *)vehicleDraw, (void **)&originalVehicle,
                              vehicle, sizeof vehicle) > 0;
    bool matrix = hookInstall(base + 0x534dba0, (void *)palette, (void **)&originalPalette, mat,
                              sizeof mat) > 0;
    bool dual =
        hookInstall(base + 0x534d620, (void *)batch, (void **)&originalBatch, dq, sizeof dq) > 0;
    char line[120];
    snprintf(line, sizeof line, "Benson preview: vehicle packets ready, owner=%d matrix=%d dual=%d",
             scoped, matrix, dual);
    logLine(line);
}
#endif
} // namespace deckDraw
