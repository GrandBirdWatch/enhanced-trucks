#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "../common/GameText.h"

namespace transport {
enum class Phase { Idle, Pickup, Loading, Hauling, Unloading, Reload, Delivered, Failed, Cancelled };
constexpr int fare = 1000;

struct Health {
    float body{}, engine{};
    bool valid{};
};

struct Footprint {
    float left = INFINITY, right = -INFINITY, rear = INFINITY, front = -INFINITY;

    void include(float x, float y) {
        left = std::min(left, x);
        right = std::max(right, x);
        rear = std::min(rear, y);
        front = std::max(front, y);
    }

    bool clears(const Footprint &other, float margin) const {
        return left > other.right + margin || right < other.left - margin ||
               rear > other.front + margin || front < other.rear - margin;
    }
};

struct Observation {
    bool truckPresent{}, cargoPresent{}, cargoDestroyed{};
    bool atPickup{}, atDrop{}, inDeliveryBay{};
    bool linked{}, stowed{}, lowered{}, offDeck{}, playerDrivingCargo{};
    Health health{};
};

// Each order owns its low-water marks. The game adapter verifies which
// entities are being observed before sending a sample here.
struct Order {
    Phase phase{Phase::Idle};
    std::uint64_t id{};
    Health initial{}, lowest{};
    int baseFare{fare}, deduction{}, due{};
    const char *failure{};
    bool released{};
    float missing{}, stopped{};

    bool active() const {
        return phase == Phase::Pickup || phase == Phase::Loading || phase == Phase::Hauling ||
               phase == Phase::Unloading || phase == Phase::Reload;
    }

    void enter(Phase next) {
        phase = next;
        stopped = 0;
        released = false;
    }

    bool begin() {
        if (active())
            return false;
        const auto nextId = id + 1;
        *this = {};
        id = nextId;
        enter(Phase::Pickup);
        return true;
    }

    void fail(const char *reason) {
        failure = reason;
        enter(Phase::Failed);
    }

    void cancel() {
        if (active())
            enter(Phase::Cancelled);
    }

    void settle() {
        auto loss = [](float before, float worst) {
            return std::clamp(before - worst, 0.f, 1.f);
        };
        float damage = .7f * loss(initial.body, lowest.body) + .3f * loss(initial.engine, lowest.engine);
        deduction = static_cast<int>(std::lround(damage * baseFare));
        due = baseFare - deduction;
        enter(Phase::Delivered);
    }

    void update(const Observation &sample, float dt) {
        if (!active())
            return;
        const bool observing = sample.truckPresent && (phase == Phase::Pickup || sample.cargoPresent);
        if (!observing) {
            stopped = 0;
            missing += dt;
            if (missing >= 4.f)
                fail(sample.truckPresent ? uiText::get(uiText::Id::CargoMissing) : uiText::get(uiText::Id::CarrierMissing));
            return;
        }
        missing = 0;
        if (sample.cargoPresent && sample.cargoDestroyed)
            return fail(uiText::get(uiText::Id::CargoDestroyed));
        if (sample.cargoPresent && sample.health.valid) {
            if (!initial.valid)
                initial = lowest = sample.health;
            lowest.body = std::min(lowest.body, sample.health.body);
            lowest.engine = std::min(lowest.engine, sample.health.engine);
        }

        switch (phase) {
        case Phase::Pickup:
            // The exact assigned pair can already be secured before the first
            // stationary sample in the pickup radius. Never send it back.
            if (sample.cargoPresent && initial.valid && sample.health.valid &&
                (sample.atPickup || sample.linked))
                enter(sample.linked && sample.stowed ? Phase::Hauling : Phase::Loading);
            break;
        case Phase::Loading:
        case Phase::Reload:
            if (sample.linked && sample.stowed)
                enter(Phase::Hauling);
            break;
        case Phase::Hauling:
            if (!sample.linked) {
                enter(Phase::Reload);
                break;
            }
            stopped = sample.atDrop ? stopped + dt : 0.f;
            if (stopped >= 1.f)
                enter(Phase::Unloading);
            break;
        case Phase::Unloading:
            if (sample.linked) {
                released = false;
                stopped = 0;
                if (!sample.atDrop)
                    enter(Phase::Hauling);
                break;
            }
            if (!released) {
                if (!sample.atDrop || !sample.lowered) {
                    enter(Phase::Reload);
                    break;
                }
                released = true;
            }
            if (sample.offDeck && sample.inDeliveryBay && sample.playerDrivingCargo && sample.health.valid) {
                stopped += dt;
                if (stopped >= 1.f)
                    settle();
            } else {
                stopped = 0;
            }
            break;
        default:
            break;
        }
    }
};
} // namespace transport
