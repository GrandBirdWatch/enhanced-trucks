#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <windows.h>
#include "../common/GameText.h"

namespace transport::bank {
// Menu callbacks may run on the overlay thread. Only the script books money.
inline std::atomic<bool> testRequested{};
inline constexpr int testAmount = 100;
inline SRWLOCK statusLock = SRWLOCK_INIT;
inline char lastResult[256]{};
inline void status(const char *text) {
    AcquireSRWLockExclusive(&statusLock);
    std::snprintf(lastResult, sizeof lastResult, "%s", text);
    ReleaseSRWLockExclusive(&statusLock);
}
inline void snapshot(char (&out)[256]) {
    AcquireSRWLockShared(&statusLock);
    std::snprintf(out, sizeof out, "%s", lastResult[0] ? lastResult : uiText::get(uiText::Id::NoPayment));
    ReleaseSRWLockShared(&statusLock);
}

enum class State { Idle, Waiting, Submitted, Confirmed, Full, Refused, Unavailable, Unverified };
struct Booking {
    State state;
    int64_t amount{};
};
Booking deposit(uintptr_t base, uint64_t size, uint32_t timestamp, int amount) noexcept;

struct Payment {
    State state{};
    int due{};
    bool test{};
    int64_t before{-1}, after{-1}, submitted{};
    float elapsed{}, delay{};

    bool busy() const { return state == State::Waiting || state == State::Submitted; }
    bool start(int amount, bool debug) {
        if (busy() || amount <= 0)
            return false;
        *this = {};
        due = amount;
        test = debug;
        state = State::Waiting;
        return true;
    }

    // Retry reads and inventory readiness only. A submitted transaction can
    // settle on a later frame. Never repeat it even if the readback times out.
    template<class Read, class Submit>
    bool tick(float dt, Read read, Submit submit) {
        if (!busy())
            return false;
        elapsed += dt;
        if ((delay -= dt) > 0.f)
            return false;
        delay = .25f;
        if (state == State::Waiting) {
            before = read(false);
            const auto result = before < 0 ? Booking{State::Waiting} : submit(due);
            state = result.state;
            if (state == State::Waiting) {
                if (elapsed < 8.f)
                    return false;
                state = State::Unavailable;
            }
            submitted = result.amount;
            if (state == State::Submitted && (submitted <= 0 || submitted > due))
                state = State::Unverified;
            elapsed = 0.f;
            return true;
        }
        // VISE 1.2.2 refresh=true scans the whole script heap synchronously.
        // Poll inventory only and leave the HUD alone.
        after = read(false);
        if (after >= 0 && after - before == submitted)
            state = State::Confirmed;
        else if (elapsed >= 8.f)
            state = State::Unverified;
        else
            return false;
        return true;
    }
};
} // namespace transport::bank
