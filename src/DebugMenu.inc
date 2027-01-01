namespace debugMenu {
using Handle = uint64_t;
using Action = void(VISE_CALL *)(void *);
using Toggle = void(VISE_CALL *)(void *, int32_t);
using Slot = void(VISE_CALL *)();
struct Api {
    uint32_t size;
    uint16_t major, minor;
    vise_status_t(VISE_CALL *submenu)(const char *, const char *, const char *, Handle *);
    vise_status_t(VISE_CALL *remove)(Handle);
    vise_status_t(VISE_CALL *action)(const char *, const char *, const char *, Action, void *, Handle *);
    vise_status_t(VISE_CALL *toggle)(const char *, const char *, const char *, int32_t, Toggle, void *, Handle *);
    Slot unregisterItem, setToggle;
    int32_t(VISE_CALL *open)();
    Slot number, decimal, list, header, setNumber, setDecimal, setIndex;
    vise_status_t(VISE_CALL *info)(const char *, const char *, const char *, Handle *);
    vise_status_t(VISE_CALL *update)(Handle, const char *);
};
static_assert(offsetof(Api, info) == 120 && sizeof(Api) == 136);
using GetApi = const Api *(VISE_CALL *)();
struct Module {
    HMODULE handle{};
    const Api *api{};
    Module() {
        if (!GetModuleHandleExW(0, L"vise-menu.asi", &handle))
            return;
        auto get = reinterpret_cast<GetApi>((void *)GetProcAddress(handle, "vise_menu_get_ext_v1"));
        if (get)
            api = get();
    }
    ~Module() {
        if (handle)
            FreeLibrary(handle);
    }
};


static Handle page{};
static const Api *owner{};
static uiText::Locale menuLanguage{};
static void VISE_CALL toggleMaster(void *, int32_t on) {
    settings::master = on != 0;
    settings::dirty = true;
}
static void VISE_CALL toggleTransport(void *, int32_t on) {
    settings::transport = on != 0;
    settings::dirty = true;
}
static void detach() {
    Module m;
    if (page && m.api && owner == m.api)
        m.api->remove(page);
    page = 0;
    owner = nullptr;
}
static std::atomic<bool> reportRequested{};
static void VISE_CALL report(void *) { reportRequested = true; }
static void VISE_CALL requestDeposit(void *) {
    if (settings::vt())
        transport::bank::testRequested = true;
}
static void tick() {
    if (reportRequested.exchange(false) && settings::master)
        logLine(rampStatus(driven(), true));
    static uint64_t next{};
    const uint64_t now = GetTickCount64();
    if (now < next)
        return;
    next = now + 1000;
    Module m;
    const auto *api = m.api;
    if (api == owner && page) {
        if (menuLanguage == uiText::current())
            return;
        detach();
    }
    owner = nullptr;
    page = 0;
    if (!api || api->size < sizeof(Api) || api->major != 1 ||
        !api->submenu || !api->toggle || !api->remove || !api->action)
        return;
    constexpr const char *id = "enhanced_trucks";
    if (api->submenu(id, "Enhanced Trucks", uiText::get(uiText::Id::Settings), &page) != VISE_OK) {
        page = 0;
        return;
    }
    owner = api;
    menuLanguage = uiText::current();
    Handle toggle{};
    static int wideOption;
    if (api->toggle(id, uiText::get(uiText::Id::Master), uiText::get(uiText::Id::MasterHelp), settings::master,
                    toggleMaster, nullptr, &toggle) != VISE_OK ||
        (settings::showVT && api->toggle(id, "VT", uiText::get(uiText::Id::JobHelp), settings::transport,
                                        toggleTransport, nullptr, &toggle) != VISE_OK) ||
        api->action(id, uiText::get(uiText::Id::ExcavatorDeck), uiText::get(uiText::Id::WidthHelp),
                    deckWidth::choose, &wideOption, &toggle) != VISE_OK ||
        api->action(id, uiText::get(uiText::Id::OriginalDeck), uiText::get(uiText::Id::WidthHelp),
                    deckWidth::choose, nullptr, &toggle) != VISE_OK ||
        api->action(id, uiText::get(uiText::Id::Log), uiText::get(uiText::Id::LogHelp), report,
                    nullptr, &toggle) != VISE_OK ||
        (settings::showVT && api->action(id, uiText::get(uiText::Id::BankTest), uiText::get(uiText::Id::BankHelp),
                                        requestDeposit, nullptr, &toggle) != VISE_OK))
        detach();
    if (page)
        logLine("DeckWidth: both menu actions registered.");
}
} // namespace debugMenu
