#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace transport {
// Straight-alpha VT at map atlas size. The keyline separates the two letters
// from light roads as well as dark terrain.
struct Icon {
    static constexpr unsigned side = 128;
    std::array<uint8_t, side * side * 4> rgba{};

    static bool ink(float x, float y, float edge) {
        if (y < 23 - edge || y > 105 + edge)
            return false;
        const float axis = std::fabs(x - 35);
        const float slope = (y - 23) * .215f;
        const bool v = axis <= 28 - slope + edge && axis >= 10 - slope * .78f - edge;
        const bool t = std::fabs(x - 95) <= 10 + edge ||
                       (y <= 41 + edge && std::fabs(x - 95) <= 26 + edge);
        return v || t;
    }

    Icon() {
        for (unsigned y = 0; y < side; ++y) {
            for (unsigned x = 0; x < side; ++x) {
                unsigned face = 0, covered = 0;
                for (unsigned j = 0; j < 4; ++j) {
                    for (unsigned i = 0; i < 4; ++i) {
                        const float px = x + (i + .5f) * .25f, py = y + (j + .5f) * .25f;
                        face += ink(px, py, 0);
                        covered += ink(px, py, 5);
                    }
                }
                if (!covered)
                    continue;
                auto *pixel = rgba.data() + (y * side + x) * 4;
                constexpr unsigned pink[] = {255, 116, 166};
                for (unsigned i = 0; i < 3; ++i)
                    pixel[i] = uint8_t(17 + (pink[i] - 17) * face / covered);
                pixel[3] = uint8_t((255 * covered + 8) / 16);
            }
        }
    }
};
} // namespace transport
