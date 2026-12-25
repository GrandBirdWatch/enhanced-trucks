#pragma once

#include <cstdint>
#include "../common/Native.h"

namespace transport::mission {
bool usesCarrier(Entity truck);
void install();
bool key(std::uint32_t key, bool ctrl, bool shift);
void tick(float dt);
}
