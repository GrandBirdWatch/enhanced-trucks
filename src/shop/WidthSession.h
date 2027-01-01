#pragma once
#include "WidthCatalog.h"

namespace etshop::width {
// The store's button event carries an index or "use focus", never an SKU.
// Match a current native row snapshot as well as the event. This code does
// not receive, consume or forge input on the game's global event channel.
struct Route {
    Entity vehicle{};
    uint64_t model{}, generation{};
    uint32_t spec{}, owner{}, revision{}, page{}, count{}, labels[2]{};
    bool eligible{};
    bool valid() const {
        return eligible && vehicle.valid() && generation && owner && supported(model, spec) &&
               page == tab::bedId && count == 2 && labels[0] != labels[1] &&
               choice(labels[0]) && choice(labels[1]);
    }
    bool matches(const Route &r) const {
        return valid() && r.valid() && vehicle == r.vehicle && model == r.model && generation == r.generation &&
               owner == r.owner && revision == r.revision && labels[0] == r.labels[0] && labels[1] == r.labels[1];
    }
};
struct Event {
    uint32_t kind{}, index{}, action{};
    uint64_t sequence{};
};
enum class Result { Ignore, Focus, Close, Applied, Rejected };
class Session {
    Route active{};
    uint64_t last{}, deadline{};
    unsigned focus{2};
public:
    void cancel() { active = {}; focus = 2; deadline = 0; }
    bool begin(const Route &r, uint64_t now, uint64_t sequence) {
        cancel();
        if (!r.valid() || now > UINT64_MAX - 20000) return false;
        active = r;
        last = sequence;
        deadline = now + 20000;
        return true;
    }
    // A verified, exclusive dispatcher must have consumed the native
    // activation BEFORE the purchase pipeline. An observer cannot commit.
    template<class Fit>
    Result dispatch(const Route &live, Event e, uint64_t now, bool consumedBeforeCheckout, Fit fit) {
        if (!active.matches(live) || now > deadline || now < deadline - 20000) {
            cancel();
            return Result::Ignore;
        }
        if (e.sequence <= last) return Result::Ignore;
        last = e.sequence;
        if (e.kind == 0x984750E7u) {
            focus = e.index < 2 ? e.index : 2;
            return focus < 2 ? Result::Focus : Result::Ignore;
        }
        if (e.kind == 0xD4E9057Du || e.kind == 703281244u ||
            (e.kind == 0xB841988Cu && (e.action == 0x32CEDAF3u || e.action == 0x728E4B44u))) {
            cancel();
            return Result::Close;
        }
        if (e.kind != 0xB841988Cu) return Result::Ignore;
        const auto i = !e.action ? e.index : e.action == 0xAE6E6837u ? focus : 2u;
        auto *selected = i < 2 ? choice(active.labels[i]) : nullptr;
        const auto truck = active.vehicle;
        cancel(); // consume first, including failure and reentrant callbacks
        if (!selected || !consumedBeforeCheckout) return Result::Rejected;
        return fit(truck, selected->wide) ? Result::Applied : Result::Rejected;
    }
};
} // namespace etshop::width
