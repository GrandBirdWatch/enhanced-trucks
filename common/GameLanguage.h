// Language selection runs on the VISE script thread. UI callbacks only read the cached locale.
#pragma once
#include "Native.h"
#include <atomic>
#include <cstddef>

namespace uiText {
enum class Locale : unsigned { En, Fr, De, It, Es, Pt, Pl, Ru, Ko, ZhTw, Ja, EsMx, ZhCn, Count };

constexpr Hash code(const char *text, bool fold = true) {
    Hash h{};
    for (; *text; ++text) {
        unsigned char c = *text;
        if (fold && c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        h += c;
        h += h << 10;
        h ^= h >> 6;
    }
    h += h << 3;
    h ^= h >> 11;
    return h + (h << 15);
}

struct Language {
    const char *primary, *region, *archive;
};
inline constexpr Language languages[] = {
    {"en", "en-US", "american"}, {"fr", "fr-FR", "french"}, {"de", "de-DE", "german"},
    {"it", "it-IT", "italian"}, {"es", "es-ES", "spanish"}, {"pt", "pt-BR", "brazilian"},
    {"pl", "pl-PL", "polish"}, {"ru", "ru-RU", "russian"}, {"ko", "ko-KR", "korean"},
    {"zh-Hant", "zh-TW", "chinesetrad"}, {"ja", "ja-JP", "japanese"},
    {"es-419", "es-MX", "mexican"}, {"zh-Hans", "zh-CN", "chinesesimp"}
};
static_assert(sizeof languages / sizeof *languages == unsigned(Locale::Count));
constexpr bool is(Hash hash, const char *name) { return hash == code(name) || hash == code(name, false); }
constexpr Locale known(Hash hash) {
    if (is(hash, "zh") || is(hash, "zh-SG"))
        return Locale::ZhCn;
    if (is(hash, "zh-HK"))
        return Locale::ZhTw;
    for (unsigned i = 0; i < unsigned(Locale::Count); ++i) {
        const auto &language = languages[i];
        if (is(hash, language.primary) || is(hash, language.region) || is(hash, language.archive))
            return Locale(i);
    }
    return Locale::Count;
}
constexpr Locale resolve(Hash hash) {
    const auto language = known(hash);
    return language == Locale::Count ? Locale::En : language;
}

inline std::atomic<Locale> selected{Locale::En};
inline Locale current() { return selected.load(std::memory_order_relaxed); }
inline void refresh(uint64_t now) {
    static uint64_t next{};
    if (now < next)
        return;
    next = now + 500;
    selected.store(resolve(game::invoke<Hash>(vise::natives::LOCALIZATION::GET_CURRENT_LANGUAGE)),
                   std::memory_order_relaxed);
}

using Row = const char *[unsigned(Locale::Count)];
constexpr bool complete(const Row &row) {
    for (auto text : row)
        if (!text || !*text)
            return false;
    return true;
}
} // namespace uiText
