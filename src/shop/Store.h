#pragma once
#include "../../common/Runtime.h"
#include "../../common/GameText.h"
#include <vise/game_ui.hpp>
#include <atomic>
#include "StoreTables.h"

namespace etshop::store {
struct Page {
    uint32_t id, type, flags, text;
    uint64_t special;
    Rows pages, items;
};
struct PartGroup { const uint32_t *parts; uint32_t count, stride; };
static_assert(sizeof(Page) == 56 && sizeof(PartGroup) == 16);
struct Menu {
    Page category{}, leaf{}, *child{};
    uint32_t ids[2]{partStock, partWide};
};
struct Bindings {
    uint8_t *base{}, *items{}, *costs{}, *stock{}, *layouts{}, *unlocks{};
    bool identify() {
        size_t bytes{};
        base = static_cast<uint8_t *>(getGameImage(&bytes));
        if (!base || !game::supportedImage(getGameVersion(), bytes)) return false;
        items = load<uint8_t *>(base + 0xABB75A0);
        costs = load<uint8_t *>(base + 0xABB9AA8);
        stock = load<uint8_t *>(base + 0xABB81F8);
        layouts = load<uint8_t *>(base + 0xABB8E50);
        unlocks = load<uint8_t *>(base + 0xA922F90);
        return items && costs && stock && layouts && unlocks;
    }
    bool current() const {
        Bindings now{};
        return now.identify() && now.base == base && now.items == items && now.costs == costs &&
               now.stock == stock && now.layouts == layouts && now.unlocks == unlocks;
    }
    uint8_t *unique(Rows rows, size_t stride, uint32_t key, unsigned limit) const {
        if (!rows.valid() || rows.count > limit) return nullptr;
        uint8_t *found{};
        for (size_t i = 0; i < rows.count; ++i) {
            auto *row = rows.data + stride * i;
            if (load<uint32_t>(row) != key) continue;
            if (found) return nullptr;
            found = row;
        }
        return found;
    }
    bool bind(Tables &tables) const {
        auto *shop = unique(load<Rows>(stock + 24), 112, 0xE3A29974u, 4096);
        if (!shop) return false;
        uint8_t *headers[] = {items + 8, items + 88, items + 272, costs + 24, costs + 48,
                              costs + 96, costs + 144, shop + 48};
        static_assert(sizeof(headers) / sizeof(*headers) == TableCount);
        for (unsigned i = 0; i < TableCount; ++i)
            tables.table[i].address = reinterpret_cast<Rows *>(headers[i]);
        return true;
    }
    Page *child(Rows pages, uint32_t id) const {
        if (!pages.valid() || pages.count > 256) return nullptr;
        Page *found{};
        for (unsigned i = 0; i < pages.count; ++i) {
            auto *p = load<Page *>(pages.data + 8 * i);
            if (!p || load<uint32_t>(p) != id) continue;
            if (found) return nullptr;
            found = p;
        }
        return found;
    }
    bool stageMenu(Copy &copy, Menu *menu, Arena &arena) const {
        auto *layout = unique(load<Rows>(layouts + 16), 40, 0x497F3BBEu, 512);
        if (!layout || !menu) return false;
        auto *root = child(load<Rows>(layout + 8), 0x3CCEB8F5u);
        auto *parent = child(load<Page>(root).pages, 0xBB56EFE1u);
        if (!parent || load<Page>(parent).type != 0xBAEE5C24u) return false;
        copy.address = &parent->pages;
        copy.old = copy.next = load<Rows>(copy.address);
        if (!arena.clone(copy.next, 8, 255, 1)) return false;
        for (unsigned i = 0; i < copy.next.count; ++i) {
            const uint32_t id = load<uint32_t>(field<Page *>(copy.next.data, 8 * i));
            if (!id || id == pageId || id == groupId) return false;
        }
        Page &category = menu->category, &leaf = menu->leaf;
        category = load<Page>(child(copy.old, 0x9B554F65u));
        leaf = load<Page>(child(category.pages, 0x8D608FF1u));
        if (category.type != 0x5AB69BD4u || category.flags || category.pages.count != 1 ||
            category.items.count != 1 || load<uint32_t>(category.items.data) != 0x8B16FF0Du ||
            leaf.type != 0xF797A3D8u || leaf.pages.count || leaf.items.count) return false;
        // The factory page has a separate $50 service. Never inherit that SKU.
        category.id = pageId;
        category.items = {};
        menu->child = &leaf;
        category.pages = list(&menu->child, 1);
        leaf.id = groupId;
        leaf.text = slotWidth;
        field<Page *>(copy.next.data, 8 * copy.next.count++) = &category;
        return true;
    }
    bool signatures() const {
        return load<uint64_t>(base + 0x93E950) == 0x4820EC8348535756ull &&
               load<uint64_t>(base + 0x2B24F80) == 0x5756544156415741ull &&
               load<uint64_t>(base + 0x4B40) == 0x5355575656415741ull &&
               load<uint64_t>(base + 0x4D9DAB0) == 0x2A751049FF018B48ull;
    }
};
struct Unlocks {
    uint8_t granted[3]{};
    template<size_t N=2> bool change(const Bindings &b, bool enable, const uint32_t (&keys)[N] = options) {
        static_assert(N<=3);
        if (!b.current() || !b.signatures()) return false;
        using Lock = void (*)(void *);
        using Lookup = uint8_t *(*)(void *, uint32_t);
        auto findItem = reinterpret_cast<Lookup>(b.base + 0x93E950);
        auto add = reinterpret_cast<Lookup>(b.base + 0x2B24F80);
        auto *mutex = b.unlocks + 40;
        reinterpret_cast<Lock>(b.base + 0x4B40)(mutex);
        auto *source = enable ? findItem(b.unlocks, donor) : nullptr;
        const uint8_t flags = source ? *source : 0;
        bool ok = !enable || flags;
        for (unsigned i = 0; i < N; ++i) {
            auto *entry = findItem(b.unlocks, keys[i]);
            if (!enable) {
                if (entry && granted[i] && *entry == granted[i]) *entry = 0;
                granted[i] = 0;
            } else if (ok) {
                if (!entry) entry = add(b.unlocks, keys[i]);
                if (!entry || (*entry && *entry != granted[i])) ok = false;
                else *entry = granted[i] = flags;
            }
        }
        reinterpret_cast<Lock>(b.base + 0x4D9DAB0)(mutex);
        return ok;
    }
};

struct Labels {
    vise_gameui_api_v1 api{};
    uiText::Locale language{uiText::Locale::Count};
    uint32_t ids[4]{pageId, groupId, itemWide, itemStock};
    unsigned owned{};
    bool update() {
        if (!api.ctx) {
            using Get = int (VISE_CALL *)(void *, uint32_t);
            auto core = GetModuleHandleW(L"vise_core.dll");
            auto get = core ? reinterpret_cast<Get>(reinterpret_cast<void *>(
                GetProcAddress(core, "vise_core_get_gameui_api"))) : nullptr;
            if (!get) return false;
            get(&api, sizeof api);
        }
        if (api.version != VISE_GAMEUI_API_VERSION || api.size < offsetof(vise_gameui_api_v1, text_clear) +
            sizeof api.text_clear || !api.text_set || !api.text_clear) return false;
        const auto locale = uiText::current();
        if (owned == 4 && locale == language) return true;
        constexpr uiText::Row titles = {
            "Deck width", "Largeur du plateau", "Plattformbreite", "Larghezza pianale", "Ancho de plataforma",
            "Largura da plataforma", "Szerokość platformy", "Ширина платформы", "적재판 너비", "載車板寬度",
            "荷台の幅", "Ancho de plataforma", "载车板宽度"
        };
        const char *title = titles[unsigned(locale)];
        const char *labels[] = {title, title, uiText::get(uiText::Id::ExcavatorDeck, locale),
                                uiText::get(uiText::Id::OriginalDeck, locale)};
        for (unsigned i = 0; i < 4; ++i) {
            if (i >= owned && game::invoke<bool>(0x8BA6C1B45C849525ull, ids[i])) return false;
            if (api.text_set(api.ctx, ids[i], labels[i]) != VISE_OK) return false;
            if (i == owned) ++owned;
        }
        language = locale;
        return true;
    }
    void release() {
        if (game::host && api.text_clear)
            while (owned) api.text_clear(api.ctx, ids[--owned]);
    }
};
} // namespace etshop::store

namespace etshop::store {
struct Controller {
    Bindings providers{};
    Tables tables{};
    Copy menu{};
    Menu *content{};
    Unlocks unlocks{};
    Labels labels{};
    int token{};
    bool ready{}, failed{};
    unsigned seen{};
    bool stage() {
        if (!providers.identify() || !providers.signatures() || !providers.bind(tables)) return false;
        auto &arena = tables.arena;
        arena.capacity = 20u << 20;
        arena.data = static_cast<uint8_t *>(HeapAlloc(GetProcessHeap(), 0, arena.capacity));
        auto *storage = arena.alloc(sizeof(Menu));
        if (!storage) return false;
        content = new (storage) Menu{};
        return providers.stageMenu(menu, content, arena) && tables.stage() && providers.current() &&
               menu.current() && tables.current();
    }
    bool current() const { return providers.current() && menu.current() && tables.current(); }
};
inline Controller state{};
inline std::atomic<Menu *> serving{};
inline std::atomic<unsigned> visits{};
using ListParts = void *(*)(PartGroup *, uint32_t);
inline ListParts vanilla{};
inline void *partsInGroup(PartGroup *out, uint32_t group) {
    if (group == groupId && out) {
        auto *active = serving.load(std::memory_order_acquire);
        if (active) {
            ++visits;
            *out = {active->ids, 2, sizeof(uint32_t)};
        } else *out = {};
        return out;
    }
    return vanilla ? vanilla(out, group) : out;
}
inline bool offer(bool enabled) {
    auto &m = state.menu;
    if (!enabled) {
        serving.store(nullptr, std::memory_order_release);
        if (!m.live) return true;
        if (!exchange(m.address, m.next, m.old)) {
            logLine("DeckShop: Bodywork ownership changed, leaving foreign page list intact.");
            return false;
        }
        m.live = false;
        logLine("DeckShop: Bodywork page detached.");
        return true;
    }
    if (!safeSlot || !state.ready || !game::host || !state.current()) {
        offer(false);
        return false;
    }
    if (m.live) return true;
    serving.store(state.content, std::memory_order_release);
    if (!exchange(m.address, m.old, m.next)) {
        serving.store(nullptr, std::memory_order_release);
        return false;
    }
    m.live = true;
    logLine("DeckShop: Bodywork page EF370AD8 attached. Awaiting native part group query.");
    return true;
}
inline void shutdown() {
    if (!offer(false)) state.failed = true;
    state.ready = false;
    if (state.token && game::host) {
        hookRemove(state.token);
        if (vise_handle_valid(game::hooks[state.token - 1])) {
            logLine("DeckShop: group hook removal pending at host.");
            state.failed = true;
        } else state.token = 0;
    }
    auto &t = state.tables;
    if (state.unlocks.granted[0] || state.unlocks.granted[1]) {
        if (!state.unlocks.change(state.providers, false))
            logLine("DeckShop: unlock provider changed, stale set untouched.");
    }
    if (t.published && !t.restore()) {
        state.failed = true;
        logLine("DeckShop: catalogue ownership changed, retained backing data.");
    }
    state.labels.release();
    // The game and later providers can retain pointers to a previously
    // published snapshot. An unpublished staging buffer has no readers.
    if (t.arena.data && !t.published) {
        HeapFree(GetProcessHeap(), 0, t.arena.data);
        t.arena = {};
    }
}
inline bool prepare() {
    if (!safeSlot || !game::host || state.failed) return false;
    if (state.ready) {
        const unsigned hits = visits.load();
        if (hits != state.seen) {
            if (!state.seen) logLine("DeckShop: native group EF370AD9 queried. This is not a purchase.");
            state.seen = hits;
        }
        if (state.current() && state.labels.update() && state.unlocks.change(state.providers, true)) return true;
        state.failed = true;
        shutdown();
        return false;
    }
    auto abort = [](const char *why) {
        logLine(why);
        state.failed = true;
        shutdown();
        return false;
    };
    if (state.tables.published) {
        if (!state.current()) return abort("DeckShop: retired snapshot no longer matches providers.");
    } else if (!state.stage()) return abort("DeckShop: catalogue or menu preflight refused.");
    if (!state.labels.update()) return abort("DeckShop: label collision or unavailable game UI.");
    constexpr uint8_t expected[] = {
        0x56,0x57,0x48,0x83,0xEC,0x28,0x4C,0x8B,0x05,0x43,0x37,0xE7,0x05,0x4D,0x85,0xC0
    };
    state.token = hookInstall(state.providers.base + 0x4AAF800, reinterpret_cast<void *>(&partsInGroup),
                              reinterpret_cast<void **>(&vanilla), expected, sizeof expected);
    if (!state.token || !vanilla) return abort("DeckShop: group hook unavailable.");
    if (!state.current() || !state.tables.publish() || !state.unlocks.change(state.providers, true) ||
        !state.current()) return abort("DeckShop: catalogue or unlock publication refused.");
    state.ready = true;
    logLine("DeckShop: catalogue registered (stock $0, wide $1). Page hidden until target confirmed.");
    return true;
}
} // namespace etshop::store
