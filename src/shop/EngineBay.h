#pragma once
#include "Observe.h"
#include "StoreTables.h"

// Read the native restore prompt on the active page only. A visible prompt
// has passed the service/part checks. Neither a low health value nor a
// damaged body panel is evidence of a restorable worn equipment variant.
namespace etshop::engine {
using observe::peek;
using observe::Ptr;

struct Service { uint32_t category, item; const char *label; };
inline constexpr Service entries[] = {
    {0xE7FFFEEEu,0x7F6E2856u,"finish"}, {0xBB56EFE1u,0x7521F812u,"body"},
    {0x784F9A50u,0x83CAB5F0u,"engine-bay"}, {0xA8994901u,0x9B13BCEBu,"wheels"},
    {0xA38D597Fu,0xD43AD209u,"interior"}
};
inline const Service *lookup(const observe::Snapshot &s) {
    if (s.current<0 || s.count>32 || unsigned(s.current)>=s.count) return nullptr;
    for (const auto &e : entries) if (s.labels[s.current]==e.category) return &e;
    return nullptr;
}

struct Prompt {
    uint32_t mode{}, show{}, allow{}, hidden{}, blocked{};
    uint8_t busy{}, visible{}, enabled{};
    bool operator==(const Prompt &p) const {
        return mode==p.mode && show==p.show && allow==p.allow && hidden==p.hidden &&
               blocked==p.blocked && busy==p.busy && visible==p.visible && enabled==p.enabled;
    }
    // shared.zscript 29B053 and 29B107 publish two independent bindings.
    bool consistent() const {
        bool active=!busy && (mode==1 || mode==3);
        return busy<=1 && visible==(active && (show&4) && !(hidden&4)) &&
               enabled==(active && (allow&4) && !(blocked&4));
    }
    const char *reason() const {
        if (!consistent() || busy || (mode!=1 && mode!=3)) return "transition";
        if (hidden&4) return "shop-hidden";
        if (!(show&4)) return "no-offer";
        if (blocked&4) return "shop-disabled";
        return (allow&4) ? "ready" : "quote-or-eligibility";
    }
};
inline bool prompt(Ptr obj, Prompt &p) {
    const Ptr root=obj+8;
    return observe::type(obj,observe::rootType) && peek(root,p.busy) && peek(root+4,p.show) &&
        peek(root+8,p.allow) && peek(root+12,p.hidden) && peek(root+16,p.blocked) &&
        peek(root+0x34,p.mode) && peek(root+0x78,p.visible) && peek(root+0x79,p.enabled) && p.consistent();
}

// Catalog amount, before shop-specific adjustments. Never use it for checkout.
inline int basePrice(Ptr table, uint32_t item) {
    store::Rows rows{}, end{}, costs{};
    if (!peek(table,rows) || !rows.valid()) return -1;
    unsigned lo=0, hi=rows.count;
    while (lo<hi) {
        unsigned mid=(lo+hi)/2;
        Ptr row=Ptr(rows.data)+40*mid;
        uint32_t id{};
        if (!peek(row,id)) return -1;
        if (id<item) { lo=mid+1; continue; }
        if (id>item) { hi=mid; continue; }
        if (!peek(row+24,costs) || !costs.valid() || costs.count>8) return -1;
        int price=-1;
        for (unsigned i=0;i<costs.count;++i) {
            store::Rows money{};
            if (!peek(Ptr(costs.data)+48*i+16,money)) return -1;
            if (!money.count) continue;
            uint32_t pair[2]{};
            if (!money.valid() || money.count!=1 || !peek(Ptr(money.data),pair) ||
                pair[0]!=0x7C407083u || pair[1]>999999999 || (price>=0 && unsigned(price)!=pair[1])) return -1;
            price=int(pair[1]);
        }
        return peek(table,end) && store::same(rows,end) ? price : -1;
    }
    return -1;
}
template<class... Args> inline int64_t query(uint64_t hash,Args... args) {
    game::Call c;
    (c.push(args),...);
    return c.submit(hash) && c.ctx.return_count ? int64_t(c.ctx.returns[0]) : -1;
}

inline void tick(uint64_t now) {
    static uint64_t next{};
    static char previous[360]{};
    if (now<next) return;
    next=now+250;
    const Ptr base=game::image.base_address;
    observe::Binding b{}, verify{};
    if (!base || !game::supportedImage(getGameVersion(),game::image.image_size) || !observe::find(base,b)) {
        previous[0]=0;
        return;
    }
    const Ptr obj=observe::resolve(base,b.handle);
    observe::Snapshot s{}, again{};
    Prompt p{}, after{};
    if (!obj || !observe::categories(obj,s) || !prompt(obj,p)) return;
    const auto *service=lookup(s);
    if (!service) { previous[0]=0; return; }
    using namespace vise::natives;
    const auto item=service->item;
    Ptr catalog{};
    const int price=peek(base+0xABB9AA8,catalog) ? basePrice(catalog+48,item) : -1;
    const int unlock=int(query(UNLOCK::UNLOCK_IS_VISIBLE,item,0));
    const int blocked=int(query(ITEMDATABASE::_ITEMDATABASE_IS_ITEM_BLOCKED,item));
    const auto ped=game::invoke<Ped>(vise::natives::PLAYER::PLAYER_PED_ID);
    const int inv=ped.valid()?int(query(vise::natives::INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED,ped)):-1;
    auto funds=[inv](uint32_t path) -> long long {
        return inv>0 ? query(vise::natives::INVENTORY::_INVENTORY_GET_ITEM_QUANTITY_IN_PATHSET,inv,0x7C407083u,path) : -1;
    };
    const auto wallet=funds(0x96F2DE61u),bank=funds(0x545AA73Au);
    // 937885 passes 8DDD3E99 to the purchase check. Resolve its path as the
    // inventory script does (FA78), independently of the two HUD balances.
    const auto path=uint32_t(query(ITEMDATABASE::_ITEMDATABASE_GET_ITEM_PATHSET,
                                   0x7C407083u,0x8DDD3E99u,0));
    const auto pooled=path && path!=UINT32_MAX ? funds(path) : -1LL;
    if (!observe::find(base,verify) || verify.owner!=b.owner || verify.handle!=b.handle ||
        observe::resolve(base,b.handle)!=obj || !observe::categories(obj,again) ||
        s.rev!=again.rev || lookup(again)!=service || !prompt(obj,after) || !(p==after)) return;
    char line[sizeof previous]{};
    std::snprintf(line,sizeof line,"DeckRestore: owner=%x %s sku=%08x base=%d wallet=%lld bank=%lld path=%08x quantity=%lld unlock=%d itemBlocked=%d offer=%d allowed=%d hide=%d disable=%d visible=%u enabled=%u state=%s",
        b.owner,service->label,item,price,wallet,bank,path,pooled,unlock,blocked,!!(p.show&4),!!(p.allow&4),
        !!(p.hidden&4),!!(p.blocked&4),unsigned(p.visible),unsigned(p.enabled),p.reason());
    if (std::strcmp(line,previous)) {
        std::memcpy(previous,line,sizeof line);
        logLine(line);
    }
}
} // namespace etshop::engine
