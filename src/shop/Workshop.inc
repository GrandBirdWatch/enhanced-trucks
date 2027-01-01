// Observe the game's visit event for diagnostics only. No prompt, custom
// page or transaction is registered. Publish the native tab before the
// script indexes the car shop layout, which can precede the entry event.
namespace deckShop {
constexpr char eventName[] = "vise:vehicle_shop";
constexpr uint32_t spec(uint64_t key) {
    return key == MB210 ? 0xE63A8533u : key == Biff ? 0x133B5DA6u : key == Rubble ? 0x2F0CAB8Fu : 0u;
}
// Strict, bounded parsing of VISE 1.2.2's canonical payload, not a substring
// match on a model number or on 11. The borrowed view need not be terminated.
static uint32_t parse(vise_str_view_t data) {
    if (!data.data || !data.len || data.len > 256) return 0;
    size_t pos = 0;
    auto take = [&](const char *s) {
        const size_t size = std::strlen(s);
        if (size > data.len - pos || std::memcmp(data.data + pos, s, size)) return false;
        pos += size;
        return true;
    };
    auto number = [&](uint32_t &v) {
        const size_t start = pos;
        v = 0;
        while (pos < data.len && data.data[pos] >= '0' && data.data[pos] <= '9') {
            const auto d = uint32_t(data.data[pos++] - '0');
            if (v > (UINT32_MAX - d) / 10) return false;
            v = v * 10 + d;
        }
        return pos > start && (pos == start + 1 || data.data[start] != '0');
    };
    uint32_t id{}, type{};
    if (!take("{\"vehicle\":") || !number(id) || !take(",\"shop_types\":[")) return 0;

    do {
        if (!number(type) || type >= 48) return 0;
    } while (take(","));
    return take("]}") && pos == data.len ? id : 0;
}

static vise_handle_t subscription{};
static uint64_t retry{}, reportAt{};
static bool failed{};
static Entity lastDriver{};
static bool refreshDue(Entity h, uint64_t now) {
    // Entering at a garage door can trigger a query during the old 500 ms
    // throttle. Never delay the first check after a change of driver.
    if (h == lastDriver && now < retry) return false;
    lastDriver = h;
    retry = now + 500;
    return true;
}
static Entity offered{};
// The stock reset may leave the bed slot empty. This is a vehicle shop
// eligibility check only. Sliding and widening still require a fitted deck.
static bool eligible(uint64_t key, bool loading, bool switching, bool blocked) {
    return spec(key) && !loading && !switching && !blocked;
}
static void refresh(Entity h) {
    auto &shop = etshop::factory::shop;
    const auto key = h.valid() ? model(h) : 0;
    const bool enable = spec(key) && eligible(key,DLC::GET_IS_LOADING_SCREEN_ACTIVE(),
        STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS(),workshopBlocked(h));
    bool ok = true;
    if (!enable || (offered.valid() && offered != h)) {
        ok = etshop::trim::offer(false) && etshop::tab::offer(false) && shop.close();
        if (ok) offered = {};
    }
    if (enable && ok) {
        ok = etshop::tab::offer(true) && shop.open(key);
        if (ok) {
            static bool trimFailed{};
            const bool ready=etshop::trim::offer(key==MB210);
            if (!ready && !trimFailed) logLine("TrimShop: native fit unavailable.");
            trimFailed=!ready;
            offered=h;
        }
    }
    if (!ok && !failed) logLine("DeckTab: native tab update unavailable.");
    failed = !ok;
}
static void inspectLabels() {
    // VISE::_GET_TEXT_LABEL reads unmodified labels in the current locale.
    static unsigned seen{};
    constexpr uint32_t keys[] = {0x015D0497u,0xB594AFA4u,0xF4785975u,0xFF0287CBu,0xD94A0DDBu,
                                 0x16B8DFF6u,0x8B16FF0Du};
    for (unsigned i=0; i<7; ++i) {
        if (seen & (1u << i)) continue;
        char words[256]{};
        const auto n = game::invoke<int>(0x5649534554584C47ull,keys[i],words,int(sizeof words));
        if (n <= 0 || n >= int(sizeof words) || words[n]) continue;
        char line[330]{};
        snprintf(line,sizeof line,"DeckTab: native label %08x = %s",keys[i],words);
        logLine(line);
        seen |= 1u << i;
    }
}
static void VISE_CALL onVisit(void *, vise_str_view_t name, vise_str_view_t payload) {
    if (!vise_handle_valid(subscription) || name.len != sizeof eventName - 1 || !name.data ||
        std::memcmp(name.data, eventName, name.len)) return;
    const uint32_t id = parse(payload);
    const auto now = GetTickCount64();
    if (!id) return;
    Entity h = driven();
    bool already = etshop::tab::visible;
    if (h.valid() && spec(model(h)) == id && !already) refresh(h);
    if (now < reportAt) return;
    if (etshop::tab::visible) inspectLabels();
    char line[200]{};
    snprintf(line, sizeof line, "DeckTab: shop spec=%08x driver=%08x prebound=%d freightTree=%d.",
             id,h.valid() ? spec(model(h)) : 0u,already,etshop::tab::visible);
    logLine(line);
    reportAt = now + 2500;
}
static void tick(uint64_t now, Entity h) {
    if (refreshDue(h,now)) refresh(h);
    if (etshop::tab::visible) {
        etshop::observe::tick(now);
        etshop::engine::tick(now);
    }
}
// Optional local diagnostic for hot development. Do not open a menu or
// issue requests against an entity, save, wallet or player inventory.
static void verifyCatalog() {
    wchar_t name[96]{};
    swprintf(name,96,L"Local\\ET-CheckShop-%lu",GetCurrentProcessId());
    auto event=OpenEventW(SYNCHRONIZE,FALSE,name);
    if (!event) return;
    const bool requested=WaitForSingleObject(event,0)==WAIT_OBJECT_0;
    CloseHandle(event);
    if (!requested || etshop::observe::boundNow() || DLC::GET_IS_LOADING_SCREEN_ACTIVE() ||
        STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || etshop::factory::shop.active) return;
    logLine("DeckShop: diagnostic catalogue check, no vehicle or checkout.");
    auto &shop=etshop::factory::shop;
    const bool beds=shop.open(MB210) && etshop::carrier::extra.current();
    const bool fits=etshop::trim::offer(true);
    const bool clean=etshop::trim::offer(false) && shop.close();
    if (beds && fits && clean) logLine("DeckShop: diagnostic bindings verified and withdrawn.");
    else logLine(clean ? "DeckShop: diagnostic incomplete, changes withdrawn." :
                         "DeckShop: diagnostic restoration not confirmed.");
}
static bool start() {
    if (vise_handle_valid(subscription)) return true;
    if (!game::host || game::host->size < offsetof(vise_host_api_v1, unsubscribe_event) + sizeof(void *) ||
        !game::host->subscribe_event || !game::host->unsubscribe_event) return false;
    if (game::host->subscribe_event(game::host->ctx, {eventName, sizeof eventName - 1}, onVisit,
                                    nullptr, &subscription) != VISE_OK || !vise_handle_valid(subscription)) {
        subscription = {};
        return false;
    }
    logLine("DeckShop: subscribed to vise:vehicle_shop.");
    // Re-link the physical part independently of a trip to the shop.
    // A not-yet-loaded registry is retried when a compatible truck is driven.
    if (!etshop::carrier::extra.ensure()) logLine("DeckShop: wide registry not ready at startup.");
    inspectLabels();
    verifyCatalog();
    return true;
}
static void stop() {
    if (!etshop::trim::offer(false)) logLine("TrimShop: restoration not confirmed.");
    if (!etshop::tab::shutdown()) logLine("DeckTab: native restoration not confirmed.");
    if (!etshop::factory::shop.close()) logLine("DeckShop: native inventory restoration incomplete.");
    offered = {};
    if (vise_handle_valid(subscription) && game::host)
        game::host->unsubscribe_event(game::host->ctx, subscription);
    subscription = {};
    lastDriver = {};
    failed = false;
    retry = reportAt = 0;
}
} // namespace deckShop
