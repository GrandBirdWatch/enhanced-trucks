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
    vise_status_t(VISE_CALL *number)(const char *, const char *, const char *, int32_t, int32_t, int32_t,
                                    int32_t, Toggle, void *, Handle *);
    Slot decimal;
    vise_status_t(VISE_CALL *list)(const char *, const char *, const char *, const char *const *,
                                  uint32_t, int32_t, Toggle, void *, Handle *);
    Slot header, setNumber, setDecimal, setIndex;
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
static void VISE_CALL toggleSteel(void *, int32_t on) {
    settings::externalSteel = on != 0;
    settings::dirty = true;
}
static void VISE_CALL changeVolume(void *, int32_t percent) {
    settings::setWarningVolume(percent);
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
static void VISE_CALL resetTransport(void *) {
    transport::mission::requestReset();
}
static void VISE_CALL toggleSurvey(void *, int32_t on) {
    transport::mission::enableSurvey(on != 0);
}
static void VISE_CALL selectPoint(void *, int32_t index) {
    transport::mission::selectSurvey(index);
}
static void VISE_CALL routeAction(void *context) {
    transport::mission::requestRouteAction(*static_cast<unsigned *>(context));
}
static void VISE_CALL requestDeposit(void *) {
    if (settings::vt())
        transport::bank::testRequested = true;
}
static void tick() {
    if (reportRequested.exchange(false) && settings::master) {
        logLine(rampStatus(driven(), true));
        Command idle = None;
        command.compare_exchange_strong(idle, Inspect);
    }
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
        (settings::showVT && api->toggle(id, uiText::get(uiText::Id::Job), uiText::get(uiText::Id::JobHelp), settings::transport,
                                        toggleTransport, nullptr, &toggle) != VISE_OK) ||
        api->toggle(id, uiText::get(uiText::Id::ExternalSteel), uiText::get(uiText::Id::ExternalSteelHelp),
                    settings::externalSteel, toggleSteel, nullptr, &toggle) != VISE_OK ||
        api->action(id, uiText::get(uiText::Id::ExcavatorDeck), uiText::get(uiText::Id::WidthHelp),
                    deckWidth::choose, &wideOption, &toggle) != VISE_OK ||
        api->action(id, uiText::get(uiText::Id::OriginalDeck), uiText::get(uiText::Id::WidthHelp),
                    deckWidth::choose, nullptr, &toggle) != VISE_OK ||
        api->action(id, uiText::get(uiText::Id::Log), uiText::get(uiText::Id::LogHelp), report,
                    nullptr, &toggle) != VISE_OK ||
        (settings::showVT && api->action(id, uiText::get(uiText::Id::ResetJob), uiText::get(uiText::Id::ResetHelp),
                                        resetTransport, nullptr, &toggle) != VISE_OK) ||
        (settings::showVT && api->action(id, uiText::get(uiText::Id::BankTest), uiText::get(uiText::Id::BankHelp),
                                        requestDeposit, nullptr, &toggle) != VISE_OK))
        detach();
    if (page)
        logLine("DeckWidth: both menu actions registered.");
    if (page)
        logLine(settings::externalSteel ? "External steel: menu registered, on." : "External steel: menu registered, off.");
    if (page) {
        const int percent = settings::warningVolume.load();
        const bool ok = api->number && api->number(id, uiText::get(uiText::Id::WarningVolume),
            uiText::get(uiText::Id::WarningVolumeHelp), percent, 0, 100, 5, changeVolume, nullptr, &toggle) == VISE_OK;
        char line[112];
        snprintf(line, sizeof line, "Enhanced Trucks warning: volume slider %s, level=%d%%.",
                 ok ? "registered" : "unavailable", percent);
        logLine(line);
    }
    if (page && settings::showVT) {
        logLine("Transport: debug reset action registered.");
        const char *help = uiText::get(uiText::Id::SurveyHelp);
        if (api->toggle(id, uiText::get(uiText::Id::SurveyToggle), help,
                        transport::mission::surveyEnabled(), toggleSurvey, nullptr, &toggle) == VISE_OK) {
            const char *options[64]{};
            const unsigned n = transport::mission::surveyOptions(options, 64);
            const bool filter = n && api->list && api->list(id, uiText::get(uiText::Id::SurveyFilter), help,
                options, n, transport::mission::surveyIndex(), selectPoint, nullptr, &toggle) == VISE_OK;
            if (!filter) transport::mission::selectSurvey(0);
            logLine(filter ? "Transport: survey toggle and point filter registered." :
                             "Transport: survey toggle registered without filter.");
        } else {
            transport::mission::enableSurvey(false);
            logLine("Transport: survey toggle unavailable.");
        }
        static unsigned actions[] = {0, 1, 2, 3, 4, 5};
        for (auto &index : actions) {
            const auto title = static_cast<uiText::Id>(unsigned(uiText::Id::SaveDispatch) + index);
            if (api->action(id, uiText::get(title), uiText::get(uiText::Id::RecordAll),
                            routeAction, &index, &toggle) != VISE_OK) {
                logLine("Transport: route editor actions unavailable.");
                break;
            }
        }
    }
}
} // namespace debugMenu
