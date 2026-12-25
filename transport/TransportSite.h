#pragma once
#include "../common/GameText.h"

namespace transport {
struct Site {
    Vector3 pos{};
    float heading{};
    uint64_t model{};
    Hash label{};
    uiText::Id localizedName{uiText::Id::Count};
    const char *displayName() const {
        return localizedName == uiText::Id::Count ? nullptr : uiText::get(localizedName);
    }
};
} // namespace transport
