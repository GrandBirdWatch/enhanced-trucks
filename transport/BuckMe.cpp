#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "BuckMe.h"
#include "../common/Runtime.h"
#include <scarlett_runtime.hpp>

namespace transport::bank {
// Use the same game transaction as VISE Menu's Bank deposit. Direct inventory
// writes would leave BuckMe's spendable balance out of sync.
Booking deposit(uintptr_t base, uint64_t size, uint32_t timestamp, int amount) noexcept {
    using namespace vise_menu::scarlett;
    static bool disabled{};
    if (disabled || !base || !game::supportedImage(timestamp, size))
        return {State::Unavailable};
    // The bundled 0.8.0 transaction adapter takes the original 1.0.2.1
    // profile span. LMB appends runner sections outside it. The adapter
    // still checks the individual transaction signatures before use.
    set_host_target_image(base, 0x0B06D000u, timestamp);
    int64_t fits{};
    __try {
        switch (credit_bank_transaction(amount, fits)) {
        case BankCreditStatus::Submitted: return {State::Submitted, fits};
        case BankCreditStatus::NotReady: return {State::Waiting};
        case BankCreditStatus::AccountFull: return {State::Full};
        case BankCreditStatus::Unsupported: return {State::Unavailable};
        case BankCreditStatus::Faulted:
            disabled = true;
            return {State::Unverified};
        default: return {State::Refused};
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        disabled = true;
        return {State::Unverified};
    }
}
} // namespace transport::bank
