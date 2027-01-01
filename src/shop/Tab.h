#pragma once
#include "../../common/Runtime.h"
#include "../../common/GameText.h"
#include <vise/game_ui.hpp>
#include <new>

// Native CAR_SHOP tree only. No input, alerts, purchase, model or vehicle
// changes. Page layout follows Maze Wheels (see Store-LICENSE.txt).
namespace etshop::tab {
constexpr uint32_t cargoId = 0xEF370AE1u, bedId = 0xEF370AE2u;
constexpr uint32_t listBase = 0xEF370AF0u;
constexpr uiText::Row cargoText = {"Freight","Fret","Fracht","Trasporto","Carga","Carga","Ładunek",
                                  "Грузоперевозки","화물","貨運","貨物","Carga","货运"};
constexpr uiText::Row bedText = {"Truck bed","Plateau","Ladefläche","Pianale","Plataforma","Plataforma",
                                "Platforma","Платформа","적재판","載車板","荷台","Plataforma","载车板"};
static_assert(uiText::complete(cargoText) && uiText::complete(bedText));
struct Page;
struct Pages {
    Page **data{};
    uint16_t count{}, capacity{};
    uint32_t reserved{};
    bool valid() const { return data && count && count <= capacity && count <= 256; }
};
struct Page {
    uint32_t id{}, type{}, flags{}, text{};
    uint64_t special{};
    Pages pages{}, items{};
};
static_assert(sizeof(Page) == 56 && offsetof(Page, pages) == 24);
template<class T> inline T read(const void *address) {
    T result{};
    return memRead(address, &result, sizeof result) ? result : T{};
}
inline bool same(Pages a, Pages b) { return !std::memcmp(&a, &b, sizeof a); }
inline Page *child(Pages rows, uint32_t key) {
    if (!rows.valid()) return nullptr;
    Page *found{};
    for (unsigned i = 0; i < rows.count; ++i) {
        auto *ptr = read<Page *>(rows.data + i);
        if (read<uint32_t>(ptr) != key) continue;
        if (found) return nullptr;
        found = ptr;
    }
    return found;
}
inline Page *findRoot() {
    size_t size{};
    auto *base = static_cast<uint8_t *>(getGameImage(&size));
    if (!base || !game::supportedImage(getGameVersion(), size)) return nullptr;
    auto *db = read<uint8_t *>(base + 0xABB8E50);
    if (!db) return nullptr;
    auto *layouts = read<uint8_t *>(db + 16);
    const auto n = read<uint16_t>(db + 24);
    if (!layouts || !n || n > 512) return nullptr;
    Page *root{};
    for (unsigned i = 0; i < n; ++i) {
        auto *entry = layouts + 40 * i;
        if (read<uint32_t>(entry) != 0x497F3BBEu) continue;
        if (root) return nullptr;
        root = child(read<Pages>(entry + 8), 0x3CCEB8F5u);
        if (!root) return nullptr;
    }
    return root;
}
struct NativeTab {
    Page *root{}, *original[32]{}, *extended[33]{}, *children[1]{};
    Page cargo{}, bed{}, lists[4]{};
    Page *entries[4]{};
    Pages before{}, after{};
    bool build(Page *target) {
        root = target;
        auto parent = read<Page>(root);
        before = parent.pages;
        if (parent.id != 0x3CCEB8F5u || parent.type != 0xB9FDE434u || !before.valid() ||
            before.count < 6 || before.count > 32 ||
            !memRead(before.data, original, before.count * sizeof(Page *))) return false;
        constexpr uint32_t standard[] = {0x0169856Bu, 0xE7FFFEEEu, 0xBB56EFE1u, 0x784F9A50u, 0xA8994901u, 0xA38D597Fu};
        unsigned next{};
        for (unsigned i = 0; i < before.count; ++i) {
            const auto p = read<Page>(original[i]);
            if (!p.id || (p.id >= cargoId && p.id <= listBase + 3)) return false;
            if (next < 6 && p.id == standard[next]) {
                if (p.type != 0xBAEE5C24u) return false;
                ++next;
                if (p.id == 0xBB56EFE1u) cargo = p;
            }
            extended[i] = original[i];
        }
        if (next != 6 || cargo.flags || cargo.items.count || cargo.text || cargo.special) return false;
        bed = read<Page>(child(cargo.pages, 0x015D0497u));
        const auto style = read<Page>(child(bed.pages, 0xB594AFA4u));
        const auto leaf = read<Page>(child(style.pages, 0x1C9DD6FEu));
        if (bed.type != 0xB9FDE434u || bed.flags || bed.items.count || bed.text || bed.special ||
            style.type != 0x5AB69BD4u || leaf.type != 0xF797A3D8u || leaf.pages.count ||
            style.items.count != 1 || read<uint32_t>(style.items.data) != 0x16B8DFF6u) return false;
        // The game indexes menus by ID, even across different tabs. Keep
        // the original parts, prices and localisation on independent pages.
        constexpr uint32_t stock[] = {0xB594AFA4u, 0xF4785975u, 0xFF0287CBu, 0xD94A0DDBu};
        if (bed.pages.count != 4) return false;
        for (unsigned i = 0; i < 4; ++i) {
            auto &list = lists[i];
            list = read<Page>(child(bed.pages, stock[i]));
            if (!list.id || !list.pages.valid() || list.pages.count != 1 ||
                (list.type != 0x5AB69BD4u && list.type != 0x89BA4F9Au)) return false;
            if (!list.text) list.text = list.id;
            list.id = listBase + i;
            entries[i] = &list;
        }
        bed.pages = {entries, 4, 4, 0};
        bed.text = bed.id = bedId;
        children[0] = &bed;
        cargo.text = cargo.id = cargoId;
        cargo.pages = {children, 1, 1, 0};
        extended[before.count] = &cargo;
        const auto count = uint16_t(before.count + 1);
        after = {extended, count, count, before.reserved};
        return matches(false);
    }
    bool matches(bool active) const {
        Page *snapshot[33]{};
        const auto expected = active ? after : before;
        return same(read<Pages>(&root->pages), expected) &&
               memRead(expected.data, snapshot, expected.count * sizeof(Page *)) &&
               !std::memcmp(snapshot, original, before.count * sizeof(Page *)) &&
               (!active || snapshot[before.count] == &cargo);
    }
    bool switchTo(bool active) const {
        if (!matches(!active)) return false;
        const Pages &from = active ? before : after, &to = active ? after : before;
        auto *address = &root->pages;
        auto pointer = [&] { return memWrite(&address->data, &to.data, sizeof to.data); };
        auto counts = [&] { return memWrite(&address->count, &to.count, 4); };
        if ((active ? pointer() && counts() : counts() && pointer()) && matches(active)) return true;
        auto partial = before;
        partial.data = after.data;
        if (same(read<Pages>(address), partial)) memWrite(address, &from, offsetof(Pages, reserved));
        return false;
    }
};
inline NativeTab *tree{};
inline bool visible{};
inline vise_gameui_api_v1 ui{};
inline uiText::Locale language{uiText::Locale::Count};
inline unsigned owned{};
inline constexpr uint32_t bedSkus[] = {0xEF370AB3u, 0xEF370AB4u, 0xEF370AB5u};
inline constexpr uint32_t ids[] = {cargoId, bedId, bedSkus[0], bedSkus[1], bedSkus[2]};
constexpr uiText::Row sliding = {"Sliding carrier bed","Plateau coulissant","Schiebeplateau","Pianale scorrevole",
    "Plataforma deslizante","Plataforma deslizante","Platforma przesuwna","Сдвижная платформа","슬라이딩 적재판",
    "滑動式載車板","スライド式荷台","Plataforma deslizante","滑动载车板"};
constexpr uiText::Row fixed = {"Fixed flatbed","Plateau fixe","Feste Pritsche","Pianale fisso","Plataforma fija",
    "Plataforma fixa","Platforma stała","Неподвижная платформа","고정식 적재판","固定平板","固定式荷台",
    "Plataforma fija","固定平板"};
static_assert(uiText::complete(sliding) && uiText::complete(fixed));
inline bool labels() {
    if (!ui.ctx) {
        using GetApi = int (VISE_CALL *)(void *, uint32_t);
        const auto core = GetModuleHandleW(L"vise_core.dll");
        auto get = core ? reinterpret_cast<GetApi>(reinterpret_cast<void *>(
                             GetProcAddress(core, "vise_core_get_gameui_api"))) : nullptr;
        if (!get || !get(&ui, sizeof ui)) return false;
    }
    if (ui.version != VISE_GAMEUI_API_VERSION || ui.size < offsetof(vise_gameui_api_v1, text_clear) +
        sizeof ui.text_clear || !ui.text_set || !ui.text_clear) return false;
    auto locale = uiText::current();
    if (owned == 5 && language == locale) return true;
    const auto l = unsigned(locale);
    const char *words[] = {cargoText[l],bedText[l],sliding[l],fixed[l],uiText::get(uiText::Id::ExcavatorDeck,locale)};
    for (unsigned i = 0; i < 5; ++i) {
        if (i >= owned && game::invoke<bool>(0x8BA6C1B45C849525ull, ids[i])) return false;
        if (ui.text_set(ui.ctx, ids[i], words[i]) != VISE_OK) return false;
        if (i == owned) ++owned;
    }
    language = locale;
    return true;
}
inline bool offer(bool enabled) {
    if (!enabled && !visible) return true;
    auto *root = findRoot();
    if (!root || (visible && root != tree->root)) return false;
    if (visible) {
        if (enabled) return tree->matches(true) && labels();
        if (!tree->switchTo(false)) return false;
        visible = false;
        logLine("DeckTab: restored native CAR_SHOP root.");
        return true;
    }
    if (!game::host) return false;
    if (!tree) {
        auto *memory = HeapAlloc(GetProcessHeap(), 0, sizeof(NativeTab));
        if (!memory) return false;
        tree = new (memory) NativeTab{};
        if (!tree->build(root)) {
            HeapFree(GetProcessHeap(), 0, tree);
            tree = nullptr;
            logLine("DeckTab: native modification tree did not match.");
            return false;
        }
    }
    if (tree->root != root || !tree->matches(false) || !labels() || findRoot() != root ||
        !tree->switchTo(true)) return false;
    visible = true;
    char message[180];
    snprintf(message, sizeof message, "DeckTab: CAR_SHOP root %u -> %u, Freight %08X, Truck bed %08X, %u native lists. UI display unverified.",
             tree->before.count, tree->after.count, cargoId, bedId, tree->bed.pages.count);
    logLine(message);
    return true;
}
inline bool shutdown() {
    if (!offer(false)) {
        logLine("DeckTab: provider or root list changed. Foreign data left intact.");
        return false;
    }
    while (owned && ui.text_clear) {
        if (ui.text_clear(ui.ctx, ids[owned - 1]) != VISE_OK) return false;
        --owned;
    }
    // Reuse the same small allocation across visits. Native readers can keep
    // a page pointer beyond plugin unload, so it must not live inside a DLL.
    language = uiText::Locale::Count;
    return true;
}
} // namespace etshop::tab
