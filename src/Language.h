#pragma once
#include "Config.h"
#include <string>

// Centralized UI localization. Supported: "tr" (Turkish), "en" (English), "es" (Spanish).
// Unknown language values safely fall back to Turkish.
inline bool isEnglish(const Config& cfg) { return cfg.getString("language", "tr") == "en"; }
inline bool isSpanish(const Config& cfg) { return cfg.getString("language", "tr") == "es"; }
inline const char* tr(const Config& cfg, const char* turkish, const char* english, const char* spanish = nullptr) {
    if (isEnglish(cfg)) return english;
    if (isSpanish(cfg)) return spanish ? spanish : english;
    return turkish;
}
inline std::string trFormat(const Config& cfg, const char* turkish, const char* english, const char* spanish = nullptr) {
    return tr(cfg, turkish, english, spanish);
}
