// GET_CURRENT_LANGUAGE returns a game language hash, such as JOAAT("en").
namespace rampText {
struct Translation {
    const char *locale, *regional, *archive;
    const char *deckDown, *deckUp, *steelDown, *steelUp;
};

constexpr Translation translations[] = {
    {"en", "en-us", "american", "Lower sliding bed", "Stow sliding bed", "Deploy steel ramp", "Stow steel ramp"},
    {"fr", "fr-fr", "french", "Abaisser le plateau coulissant", "Rentrer le plateau coulissant", "Déployer la rampe en acier", "Ranger la rampe en acier"},
    {"de", "de-de", "german", "Schiebeplateau absenken", "Schiebeplateau einfahren", "Stahlrampe ausfahren", "Stahlrampe einfahren"},
    {"it", "it-it", "italian", "Abbassa il pianale scorrevole", "Ritrai il pianale scorrevole", "Estendi la rampa in acciaio", "Ritrai la rampa in acciaio"},
    {"es", "es-es", "spanish", "Bajar plataforma deslizante", "Recoger plataforma deslizante", "Desplegar rampa de acero", "Recoger rampa de acero"},
    {"pt", "pt-br", "brazilian", "Baixar plataforma deslizante", "Recolher plataforma deslizante", "Estender rampa de aço", "Recolher rampa de aço"},
    {"pl", "pl-pl", "polish", "Opuść platformę przesuwną", "Wsuń platformę przesuwną", "Rozłóż stalową rampę", "Złóż stalową rampę"},
    {"ru", "ru-ru", "russian", "Опустить сдвижную платформу", "Убрать сдвижную платформу", "Выдвинуть стальную рампу", "Убрать стальную рампу"},
    {"ko", "ko-kr", "korean", "슬라이딩 적재판 내리기", "슬라이딩 적재판 접기", "강철 경사로 펼치기", "강철 경사로 접기"},
    {"zh-hant", "zh-tw", "chinesetrad", "放下滑動載車板", "收起滑動載車板", "放下鋼板坡道", "收起鋼板坡道"},
    {"ja", "ja-jp", "japanese", "スライド荷台を下ろす", "スライド荷台を収納する", "鋼製ランプを展開する", "鋼製ランプを収納する"},
    {"es-419", "es-mx", "mexican", "Bajar plataforma deslizante", "Guardar plataforma deslizante", "Desplegar rampa de acero", "Guardar rampa de acero"},
    {"zh-hans", "zh-cn", "chinesesimp", "放下滑动载车板", "收起滑动载车板", "放下钢板坡道", "收起钢板坡道"},
};

static const Translation *find(Hash language) {
    const auto locale = uiText::known(language);
    return locale == uiText::Locale::Count ? nullptr : &translations[unsigned(locale)];
}

static const char *label(Station station, bool lower, Hash language) {
    const auto *text = find(language);
    if (!text)
        return nullptr;
    if (station == Station::Deck)
        return lower ? text->deckDown : text->deckUp;
    if (station == Station::SteelLever)
        return lower ? text->steelDown : text->steelUp;
    return nullptr;
}

constexpr uint64_t SetInteractionText = 0x5649534549505431ull; // VISE::_SET_INTERACTION_PROMPT_TEXT
} // namespace rampText
