#pragma once
#include <cstdint>

// Two factory rear-window sticker height controls, usable only on a truck
// without a rear sticker or any height controls. Never add a global slot.
namespace etshop {
inline constexpr uint32_t partWide = 0xD4A328A1u, partStock = 0xD2D937FFu;
inline constexpr uint32_t itemWide = 0xEF370AD3u, itemStock = 0xEF370AD4u;
inline constexpr uint32_t slotWidth = 0x12E67559u;
inline constexpr uint64_t shops = 0x800ull;
// Keep writes off until the store can distinguish a paid selection from
// a preview and restore a clean vehicle during hot unloading.
inline constexpr bool safeSlot = false;
} // namespace etshop
