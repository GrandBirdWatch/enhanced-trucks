#pragma once
#include "GameLanguage.h"

namespace uiText {
enum class Id : unsigned {
#define ET_TEXT(key, ...) key,
#include "GameTextCatalog.inc"
#undef ET_TEXT
    Count
};

inline constexpr Row catalog[] = {
#define ET_TEXT(key, ...) {__VA_ARGS__},
#include "GameTextCatalog.inc"
#undef ET_TEXT
};
static_assert(sizeof catalog / sizeof *catalog == unsigned(Id::Count));
constexpr bool allTranslated() {
    for (const auto &row : catalog)
        if (!complete(row))
            return false;
    return true;
}
static_assert(allTranslated(), "Each player-facing message must cover all game languages");

inline const char *get(Id id, Locale language = current()) {
    return catalog[unsigned(id)][unsigned(language)];
}
} // namespace uiText
