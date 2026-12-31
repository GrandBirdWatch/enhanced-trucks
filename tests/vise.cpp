// Exercise actual VISE cell marshalling and asynchronous spawn handoff.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#undef NDEBUG
#include <cassert>
#include "../src/SteelSpawn.h"


#include <atomic>
#include <cwchar>

// Reproduce the Tequila child EXE + root VISE core split without playing
// sound or starting a game. Exercise the same load/tick/unload as the ASI.
namespace warningTest {
static int starts, stops;
static bool fail, missing;
static const wchar_t *expected;
static HMODULE WINAPI GetModuleHandleW(LPCWSTR name) {
    assert(name && !wcscmp(name, L"vise_core.dll"));
    return HMODULE(1);
}
static DWORD WINAPI mockModulePath(HMODULE module, LPWSTR dest, DWORD n) {
    const auto source = module ? L"D:\\Truck Test\\vise_core.dll" : L"D:\\Truck Test\\native\\tequila.exe";
    assert(wcscpy_s(dest, n, source) == 0);
    return DWORD(wcslen(dest));
}
static DWORD WINAPI GetFileAttributesW(LPCWSTR path) {
    assert(!wcscmp(path, expected));
    return missing ? INVALID_FILE_ATTRIBUTES : FILE_ATTRIBUTE_NORMAL;
}
static BOOL WINAPI sound(LPCWSTR path, HMODULE, DWORD flags) {
    if (path) {
        assert(!wcscmp(path, expected) && flags == 0x2000b);
        ++starts;
        return !fail;
    }
    assert(!flags);
    ++stops;
    return TRUE;
}
#define GetModuleFileNameW mockModulePath
#include "../src/RampAudio.inc"
#undef GetModuleFileNameW
static void run() {
    using namespace localBeep;
    wchar_t blank[MAX_PATH]{};
    assert(!assetPath(blank,0,L"x") && !assetPath(blank,MAX_PATH,L"x"));
    for (bool integrated : {true, false}) {
        const auto asset = integrated ? L"plugins\\MuleRamp-assets\\ramp-warning.wav" :
            L"plugins\\EnhancedTrucks-assets\\warning-v1\\ramp-warning.wav";
        expected = integrated ? L"D:\\Truck Test\\plugins\\MuleRamp-assets\\ramp-warning.wav" :
            L"D:\\Truck Test\\plugins\\EnhancedTrucks-assets\\warning-v1\\ramp-warning.wav";
        missing = true;
        load(asset);
        assert(!available && !module);
        missing = false;
        for (int round=0; round!=2; ++round) {
            starts = stops = 0;
            load(asset);
            assert(available && playFile);
            playFile = sound;
            tick(false); tick(true); tick(true);
            assert(starts == 1 && !stops);
            tick(false); tick(false); tick(true);
            unload(); unload();
            assert(starts == 2 && stops == 2 && !available && !playing && !module);
        }
        load(asset);
        playFile = sound;
        fail = true;
        tick(true); tick(true);
        assert(starts == 3 && !playing && !available && !playFile);
        unload();
        fail = false;
    }
    puts("PASS Tequila native child, VISE root WAV, missing file, loop, interruption, reload and failed playback");
}
}

namespace {
constexpr uint64_t model = 0x449A8943A9DA8B26ull;
constexpr Entity old{1, 10}, fresh{2, 11};
int ticks, creates, calls;
bool publish;
int pins, releases;
uint64_t task[8]{};
uintptr_t activeProgram;
uintptr_t getProgram(uintptr_t) { return activeProgram; }
vise_status_t VISE_CALL native(void *, uint64_t hash, vise_native_ctx_v1 *c) {
    namespace n = vise::natives;
    ++calls;
    assert(c->size == sizeof *c && !c->flags && !c->return_count);
    c->return_count = 1;
    switch (hash) {
    case n::STREAMING::HAS_MODEL_LOADED:
        assert(c->arg_count == 1 && c->args[0] == model);
        c->returns[0] = 1;
        break;
    case 0x5649534543525631ull:
        assert(c->arg_count == 4 && c->args[0] == model);
        assert(c->args[1] == 0x400000003f800000ull && c->args[2] == 0x40400000);
        assert(c->args[3] == 0x3f000000);
        c->returns[0] = ++creates > 1;
        break;
    case n::OBJECT::CREATE_OBJECT_NO_OFFSET: {
        const uint64_t expected[]{model, 0x400000003f800000ull, 0x40400000, 0, 1, 0, 0, 0, 0, 0, 3661};
        assert(c->arg_count == 11 && !memcmp(c->args, expected, sizeof expected));
        c->returns[0] = uintptr_t(task);
        ++creates;
        break;
    }
    case n::VEHICLE::GET_CLOSEST_VEHICLE: {
        assert(c->arg_count == 5 && c->args[3] == model);
        auto result = publish && ticks >= 3 ? fresh : old;
        c->return_count = 2;
        memcpy(c->returns, &result, sizeof result);
        break;
    }
    case n::ENTITY::GET_ENTITY_MODEL:
        assert(c->arg_count == 2 && c->args[0] == fresh.a && c->args[1] == fresh.b);
        c->returns[0] = model;
        break;
    case 1:
        c->returns[0] = 12; // half a handle must never escape to the game
        break;
    default:
        return VISE_ERR_NOT_FOUND;
    }
    return VISE_OK;
}
void runnerMapping() {
    using namespace steelSpawn;
    // Reproduce Vodka's relocated GS:[58h] access. Only commit the four
    // data pages read by init. No code from the fixture is executed.
    constexpr DWORD size = 184995840, lmb = 190074880;
    auto *image = static_cast<uint8_t *>(VirtualAlloc(nullptr, lmb, MEM_RESERVE, PAGE_NOACCESS));
    assert(image);
    auto page = [&](Ptr offset) {
        assert(VirtualAlloc(image + offset, 128, MEM_COMMIT, PAGE_READWRITE));
        return image + offset;
    };
    auto *pin = page(pinRva);
    auto *release = page(releaseRva);
    auto *stub = page(0x10040);
    page(0x6e08b2c);
    memcpy(pin, "\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x38\x48\x89\xd7\x8b\x05\x06\xea\x5e\x03\xe8", 23);
    int32_t rel = int32_t(stub - (pin + 27));
    memcpy(pin + 23, &rel, sizeof rel);
    memcpy(release, "\x41\x57\x41\x56\x41\x54\x56\x57\x53\x48\x83\xec\x28\x83\x39\x00\x48\x89\xce", 19);
    memcpy(stub, "\x65\x48\x8b\x14\x25\x58\0\0\0\x48\x8d\x92\xb8\0\0\0\xc3", 17);
    game::image.base_address = Ptr(image);
    game::image.image_size = size;
    game::image.coff_timestamp = 1794606036;
    assert(init() && runtime.slot == 23);
    runtime = {};
    stub[16] = 0;
    assert(!init() && runtime.slot < 0);
    game::image.image_size = lmb;
    memcpy(pin + 22, "\x65\x48\x8b\x14\x25\x58\0\0\0\x48\x89\xce\x48\x8b\x04\xc2", 16);
    auto &index = *reinterpret_cast<uint32_t *>(image + 0x6e08b2c);
    assert(init() && runtime.slot == 0 && runtime.size == lmb);
    runtime = {};
    game::image.image_size = 0x0B073000u;
    assert(init() && runtime.slot == 0 && runtime.size == 0x0B073000u);
    runtime = {};
    game::image.image_size++;
    assert(!init());
    game::image.image_size = lmb;
    index = 9;
    assert(init() && runtime.slot == 9);
    runtime = {};
    index = 128;
    assert(!init() && runtime.slot < 0);
    index = 0;
    pin[37] ^= 1;
    assert(!init());
    pin[37] ^= 1;
    pin[18] ^= 4;
    assert(!init());
    pin[18] ^= 4;
    game::image.image_size = lmb + 1;
    assert(!init());
    game::image.image_size = lmb;
    game::image.coff_timestamp++;
    assert(!init());
    game::image.coff_timestamp--;
    release[0] = 0;
    assert(!init() && runtime.slot < 0);
    game::image = {};
    assert(VirtualFree(image, 0, MEM_RELEASE));
    puts("PASS VODKA mapped TLS, LMB 0.9.1 native TLS, bad index, accessor, image and timestamp");
}
void steelTest() {
    using namespace steelSpawn;
    uint8_t stub[]{0x65,0x48,0x8b,0x14,0x25,0x58,0,0,0,0x48,0x8d,0x92,0xb8,0,0,0,0xc3};
    assert(mappedSlot(stub, 0) == 23 && mappedSlot(stub, 1) == 24);
    stub[12] = 0x80;
    assert(mappedSlot(stub, 0) == 16);
    stub[12] = 0x83;
    assert(mappedSlot(stub, 0) < 0);
    stub[12] = stub[16] = 0;
    assert(mappedSlot(stub, 0) < 0);
    struct Program {
        uint8_t pad[0x30];
        Record *records;
        uint8_t gap[0x144 - 0x38];
        uint32_t count;
        Range *table;
    } program{}, imported{};
    Record local[1]{};
    static Record records[1444]{};
    Range table[]{{Ptr(&program), 0, 0, 1}, {Ptr(&imported), 0, 2218, 3662}};
    program.records = local;
    imported.records = records;
    program.count = 2;
    program.table = table;
    assert(!tokenFor(Ptr(&program)));
    records[1443].type = objectTask;
    constexpr uint64_t pedTask = 0x50C400F33D4A0D55ULL;
    records[1441].type = pedTask;
    assert(tokenFor(Ptr(&program), pedTask) == 3659);
    static Ptr vtable[5]{};
    vtable[4] = Ptr(getProgram);
    activeProgram = Ptr(&program);
    Ptr frames[14]{};
    Ptr thread[10]{};
    thread[0] = Ptr(vtable);
    thread[8] = Ptr(frames);
    thread[9] = Ptr(frames + 7);
    Ptr tls[0x1480 / 8]{};
    tls[0x1478 / 8] = Ptr(thread);
    runtime.base = Ptr(GetModuleHandleW(nullptr));
    runtime.size = 184995840;
    const auto token = currentToken(Ptr(tls));
    assert(token == 3661);
    thread[9] = thread[8] - 0x38;
    assert(!currentToken(Ptr(tls)));
    struct Heap {
        uint8_t pad[0x1610];
        Ptr *table;
        uint32_t count, stride;
    } heap{};
    Ptr slots[]{0, Ptr(task) | (1ull << 56)};
    heap.table = slots;
    heap.count = 2;
    heap.stride = 8;
    runtime.pin = [](void *holder, void *p) {
        assert(p == task);
        ++pins;
        *static_cast<uint64_t *>(holder) = 0x80000012u;
    };
    runtime.release = [](void *holder, void *) {
        assert(*static_cast<uint64_t *>(holder) == 0x80000012u);
        ++releases;
    };
    Task t;
    Entity result{};
    creates = 0;
    assert(!t.start(Ptr(&heap), 0, model, {1,2,3}) && !creates);
    assert(t.start(Ptr(&heap), token, model, {1,2,3}));
    assert(!t.start(Ptr(&heap), token, model, {1,2,3}) && creates == 1);
    task[2] = 3 << 16;
    for (int i = 0; i < 130; ++i)
        assert(!t.finish(Ptr(&heap), result) && !releases);
    uint64_t moved[8]{0,0,5 << 16,0,0,fresh.a,fresh.b};
    slots[1] = Ptr(moved) | (1ull << 56);
    assert(!t.finish(Ptr(&program), result) && !releases);
    assert(t.finish(Ptr(&heap), result) && result == fresh && releases == 1);
    assert(!t.finish(Ptr(&heap), result) && releases == 1);
    assert(t.start(Ptr(&heap), token, model, {1,2,3}));
    moved[4] = 1;
    assert(t.finish(Ptr(&heap), result) && !result.valid() && pins == 2 && releases == 2);
    moved[4] = 0;
    assert(t.adopt(Ptr(&heap), model, Ptr(task)));
    assert(t.finish(Ptr(&heap), result) && result == fresh && pins == 3 && releases == 3);
    puts("PASS Vodka TLS, imported object task, static sheet ABI, moving handle, late completion and refusal");
}
} // namespace

int main() {
    vise_host_api_v1 api{};
    api.invoke_native = native;
    api.log = [](void *, vise_log_level_t, vise_str_view_t) {};
    api.script_wait = [](void *, double ms) {
        assert(ms == 0);
        ++ticks;
        return VISE_OK;
    };
    game::host = &api;
    game::Call full;
    for (unsigned i = 0; i < VISE_NATIVE_MAX_ARGS - 1; ++i)
        full.push(i);
    full.push(old);
    assert(!full.submit(1) && calls == 0);
    assert(!game::invoke<Entity>(1).valid());
    assert(!game::invoke<int>(2));
    warningTest::run();
    runnerMapping();
    steelTest();
    for (bool succeeds : {false, true}) {
        publish = succeeds;
        ticks = creates = 0;
        Entity out = old;
        auto ok = spawnVehicle(model, {1, 2, 3}, .5f, &out);
        assert(ok == succeeds && out == (succeeds ? fresh : Entity{}));
        assert(creates == 2);
    }
    puts("PASS VISE cells, overflow, partial handles, busy queue, new entity and timeout");
}
