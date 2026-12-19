#pragma once

#include "Renderer.h"

#include <algorithm>
#include <cstdio>
#include <string>

namespace ColorUtil {

inline Color parse(const std::string& value, Color fallback = Color{255, 255, 255}) {
    int r = 0;
    int g = 0;
    int b = 0;
    if (std::sscanf(value.c_str(), "%d,%d,%d", &r, &g, &b) != 3) {
        return fallback;
    }
    return Color{static_cast<unsigned char>(std::clamp(r, 0, 255)),
                 static_cast<unsigned char>(std::clamp(g, 0, 255)),
                 static_cast<unsigned char>(std::clamp(b, 0, 255))};
}

inline std::string toString(Color color) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%d,%d,%d",
                  static_cast<int>(color.r * 255.f + 0.5f),
                  static_cast<int>(color.g * 255.f + 0.5f),
                  static_cast<int>(color.b * 255.f + 0.5f));
    return buffer;
}

}  // namespace ColorUtil
