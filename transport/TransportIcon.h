#pragma once
#include <cstdint>

namespace transport {
// Verified against the 1.0.2.1 sprite table. The title owns both glyph and
// plate. Assign this key only to our own dispatch blips at the stock scale.
inline constexpr std::uint32_t cargoSprite = 0xC7B47821u; // BLIP_VEHICLE_CARGO
} // namespace transport
