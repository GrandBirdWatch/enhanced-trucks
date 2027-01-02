#pragma once
#include "TransportOrder.h"
#include <cstdio>

namespace transport {
// Subtitles follow the native greeting. Nothing here accepts or advances a job.
struct Dialogue {
    char lines[3][320]{};
    unsigned next{3};
    float wait{};
    uint32_t handle{};

    void start(const char *pickup, const char *drop, int price = fare, const char *model = nullptr) {
        next = 0;
        wait = .6f;
        if (pickup)
            std::snprintf(lines[0], sizeof lines[0], uiText::get(uiText::Id::DialogueRoute), pickup, drop);
        else if (model)
            std::snprintf(lines[0], sizeof lines[0], uiText::get(uiText::Id::DialogueCar), model, drop);
        else
            std::snprintf(lines[0], sizeof lines[0], uiText::get(uiText::Id::DialogueDoor), drop);
        std::snprintf(lines[1], sizeof lines[1], "%s", uiText::get(uiText::Id::DialogueAsk));
        std::snprintf(lines[2], sizeof lines[2], uiText::get(uiText::Id::DialogueFare), price);
    }

    template<class Show>
    bool tick(float dt, bool talking, Show show) {
        if (next == 3 && wait <= 0)
            return false;
        wait -= dt;
        if (wait > 0)
            return true;
        handle = 0;
        if (next == 3)
            return false;
        if (talking && wait > -4.f)
            return true;
        constexpr int duration[] = {4200, 2200, 4700};
        handle = show(lines[next], duration[next]);
        wait = handle ? .001f * duration[next] + .15f : 0.f;
        ++next;
        return true;
    }
};
} // namespace transport
