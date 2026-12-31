#pragma once
#include "Bindings.h"
#include <cstdio>
#include <initializer_list>
#include <xinput.h>

namespace game {
inline vise_target_image_info_v1 image{};
inline vise_str_view_t view(const char *s) { return {s, std::strlen(s)}; }

// VISE identifies the 1.0.2.1 title and returns the mapped PE size. Native
// LMB and Tequila Native have distinct mapped spans. Match each exactly.
inline constexpr bool supportedImage(uint32_t timestamp, uint64_t size) {
    return timestamp == 0x6AF783D4u &&
           (size == 0x0B06D000u || size == 0x0B545000u || size == 0x0B073000u);
}

inline bool available(const char *feature) {
    int32_t present{};
    return host->query_capability(host->ctx, view(feature), &present) == VISE_OK && present;
}

template<void (*run)()> void VISE_CALL script(void *) { run(); }

inline vise_status_t start(const vise_host_api_v1 *api, vise_plugin_info_v1 *info,
                           const char *name, const char *version,
                           std::initializer_list<vise_script_fn> scripts,
                           vise_key_fn keyboard = nullptr, bool needsHooks = true) {
    if (!vise_host_compatible(api))
        return VISE_ERR_ABI_MISMATCH;
    if (!info || !api->query_capability || !api->target_image || !api->register_script ||
        !api->script_wait || !api->is_menu_open || !api->invoke_native || !api->log)
        return VISE_ERR_INVALID_ARG;
    host = api;
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR, view(name), view(version), view("gta6mod")};
    if (!available("fibers") || !available("natives") ||
        (needsHooks && (!api->register_hook || !api->unregister_hook || !available("hooks"))) ||
        (keyboard && (!api->register_key || !available("keyboard"))))
        return VISE_ERR_NOT_SUPPORTED;
    image.size = sizeof image;
    if (api->target_image(api->ctx, &image) != VISE_OK || !image.base_address ||
        !supportedImage(image.coff_timestamp, image.image_size))
        return VISE_ERR_NOT_SUPPORTED;

    // VISE owns registrations, including rollback on a failed init.
    vise_handle_t handle{};
    for (auto run : scripts) {
        auto status = api->register_script(api->ctx, run, nullptr, &handle);
        if (status != VISE_OK)
            return status;
    }
    return keyboard ? api->register_key(api->ctx, keyboard, nullptr, &handle) : VISE_OK;
}
} // namespace game

inline void logLine(const char *message) {
    if (game::host)
        game::host->log(game::host->ctx, VISE_LOG_INFO, game::view(message));
}
inline void scriptWait(unsigned ms) {
    game::host->script_wait(game::host->ctx, ms);
}
inline void *getGameImage(size_t *bytes) {
    *bytes = game::image.image_size;
    return reinterpret_cast<void *>(game::image.base_address);
}
inline uint32_t getGameVersion() { return game::image.coff_timestamp; }
inline bool memRead(const void *p, void *out, size_t n) {
    SIZE_T copied{};
    return p && ReadProcessMemory(GetCurrentProcess(), p, out, n, &copied) && copied == n;
}
inline bool memWrite(void *p, const void *src, size_t n) {
    SIZE_T copied{};
    return p && WriteProcessMemory(GetCurrentProcess(), p, src, n, &copied) && copied == n;
}

// Call sites use positive tokens to roll back a partially installed group.
// Keep the full VISE handle (including its generation) for each token.
namespace game {
inline vise_handle_t hooks[96]{};
}
inline int hookInstall(void *target, void *detour, void **original,
                       const void *expected, size_t length) {
    const auto rva = uintptr_t(target) - game::image.base_address;
    if (rva >= game::image.image_size || !length || length > VISE_HOOK_MAX_EXPECTED_BYTES ||
        length > game::image.image_size - rva)
        return 0;
    vise_hook_desc_v1 desc{sizeof desc, 0, rva, detour, original, static_cast<const uint8_t *>(expected), uint32_t(length), 0};
    int token = 0;
    for (auto &handle : game::hooks) {
        ++token;
        if (vise_handle_valid(handle))
            continue;
        auto status = game::host->register_hook(game::host->ctx, &desc, &handle);
        if (status == VISE_OK)
            return token;
        char msg[100];
        snprintf(msg, sizeof msg, "VISE hook +0x%llx: %s", (unsigned long long)rva, vise_status_name(status));
        logLine(msg);
        return 0;
    }
    return 0;
}
inline void hookRemove(int token) {
    if (token <= 0 || size_t(token) > sizeof game::hooks / sizeof *game::hooks)
        return;
    auto &handle = game::hooks[token - 1];
    if (vise_handle_valid(handle) && game::host->unregister_hook(game::host->ctx, handle) == VISE_OK)
        handle = {};
}

inline bool gameInView() {
    DWORD pid{};
    int32_t menu{};
    return GetWindowThreadProcessId(GetForegroundWindow(), &pid) && pid == GetCurrentProcessId() &&
           game::host->is_menu_open(game::host->ctx, &menu) == VISE_OK && !menu;
}

// Merge XInput with open SDL3 gamepads (including PlayStation controllers).
inline WORD padButtons() {
    WORD bits{};
    for (DWORD index = 0; index != XUSER_MAX_COUNT; ++index) {
        XINPUT_STATE state{};
        if (XInputGetState(index, &state) == ERROR_SUCCESS)
            bits |= state.Gamepad.wButtons;
    }
    if (auto lib = GetModuleHandleW(L"SDL3.dll")) {
        auto symbol = [lib](const char *name) { return reinterpret_cast<void *>(GetProcAddress(lib, name)); };
        auto list = reinterpret_cast<uint32_t *(*)(int *)>(symbol("SDL_GetGamepads"));
        auto find = reinterpret_cast<void *(*)(uint32_t)>(symbol("SDL_GetGamepadFromID"));
        auto held = reinterpret_cast<bool (*)(void *, int)>(symbol("SDL_GetGamepadButton"));
        auto release = reinterpret_cast<void (*)(void *)>(symbol("SDL_free"));
        int count{};
        if (list && find && held && release) {
            if (auto ids = list(&count)) {
                for (int i = 0; i < count; ++i) {
                    if (auto pad = find(ids[i])) {
                        if (held(pad, 3)) bits |= XINPUT_GAMEPAD_Y;
                        if (held(pad, 8)) bits |= XINPUT_GAMEPAD_RIGHT_THUMB;
                        if (held(pad, 9)) bits |= XINPUT_GAMEPAD_LEFT_SHOULDER;
                    }
                }
                release(ids);
            }
        }
    }
    return bits;
}
