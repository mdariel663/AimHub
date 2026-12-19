#include "CrosshairCode.h"
#include "ColorUtil.h"

#include <algorithm>
#include <iterator>
#include <random>
#include <string>

namespace {

const char kPrefix[] = "AH1-";
const char kAlphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string base64Encode(const unsigned char* data, size_t size) {
    std::string out;
    out.reserve((size + 2) / 3 * 4);
    for (size_t i = 0; i < size; i += 3) {
        const unsigned int chunk = static_cast<unsigned int>(data[i]) << 16 |
                                   (i + 1 < size ? static_cast<unsigned int>(data[i + 1]) << 8 : 0u) |
                                   (i + 2 < size ? static_cast<unsigned int>(data[i + 2]) : 0u);
        out.push_back(kAlphabet[(chunk >> 18) & 63]);
        out.push_back(kAlphabet[(chunk >> 12) & 63]);
        out.push_back(i + 1 < size ? kAlphabet[(chunk >> 6) & 63] : '=');
        out.push_back(i + 2 < size ? kAlphabet[chunk & 63] : '=');
    }
    return out;
}

bool base64Decode(const std::string& text, unsigned char* out, size_t capacity,
                  size_t& written) {
    written = 0;
    unsigned int buffer = 0;
    int bits = 0;
    for (char c : text) {
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') {
            continue;
        }
        if (c == '=') {
            break;
        }
        const auto it = std::find(std::begin(kAlphabet), std::end(kAlphabet), c);
        if (it == std::end(kAlphabet)) {
            return false;
        }
        buffer = (buffer << 6) | static_cast<unsigned int>(it - std::begin(kAlphabet));
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (written >= capacity) {
                return false;
            }
            out[written++] = static_cast<unsigned char>((buffer >> bits) & 0xFFu);
        }
    }
    return true;
}

unsigned char checksum(const unsigned char* data) {
    unsigned char value = 0x5A;
    for (int i = 0; i < 7; ++i) {
        value ^= data[i];
    }
    return value;
}

}  // namespace

std::string encodeCrosshair(const Config& config) {
    const Color color = ColorUtil::parse(config.getString("crosshair_color", "0,255,170"));
    unsigned char bytes[8]{};
    bytes[0] = static_cast<unsigned char>(color.r * 255.f + 0.5f);
    bytes[1] = static_cast<unsigned char>(color.g * 255.f + 0.5f);
    bytes[2] = static_cast<unsigned char>(color.b * 255.f + 0.5f);
    bytes[3] = static_cast<unsigned char>(std::clamp(config.getInt("crosshair_gap", 6), 0, 255));
    bytes[4] = static_cast<unsigned char>(std::clamp(config.getInt("crosshair_len", 10), 0, 255));
    bytes[5] = static_cast<unsigned char>(std::clamp(config.getInt("crosshair_thickness", 2), 0, 255));
    bytes[6] = static_cast<unsigned char>((config.getBool("crosshair_dot", true) ? 1 : 0) |
                                          (config.getBool("crosshair_ring", true) ? 2 : 0) |
                                          (config.getBool("crosshair_outline", false) ? 4 : 0));
    bytes[7] = checksum(bytes);
    return kPrefix + base64Encode(bytes, sizeof(bytes));
}

bool decodeCrosshair(Config& config, const std::string& input) {
    std::string code;
    for (char c : input) {
        if (c != ' ' && c != '\r' && c != '\n' && c != '\t') {
            code.push_back(c);
        }
    }
    if (code.compare(0, sizeof(kPrefix) - 1, kPrefix) != 0) {
        return false;
    }

    unsigned char decoded[12]{};
    size_t written = 0;
    if (!base64Decode(code.substr(sizeof(kPrefix) - 1), decoded, sizeof(decoded), written) ||
        written != 8) {
        return false;
    }
    if (decoded[7] != checksum(decoded)) {
        return false;
    }

    config.setString("crosshair_color", ColorUtil::toString(
        Color{decoded[0], decoded[1], decoded[2]}));
    config.setInt("crosshair_gap", decoded[3]);
    config.setInt("crosshair_len", decoded[4]);
    config.setInt("crosshair_thickness", decoded[5]);
    config.setBool("crosshair_dot", (decoded[6] & 1) != 0);
    config.setBool("crosshair_ring", (decoded[6] & 2) != 0);
    config.setBool("crosshair_outline", (decoded[6] & 4) != 0);
    return true;
}

void randomizeCrosshair(Config& config) {
    std::random_device device;
    std::mt19937 rng(device());
    const Color palette[] = {
        Color{79, 227, 193}, Color{255, 255, 255}, Color{255, 105, 105},
        Color{167, 139, 250}, Color{251, 191, 36}, Color{120, 200, 255}
    };
    const Color color = palette[rng() % (sizeof(palette) / sizeof(palette[0]))];
    config.setString("crosshair_color", ColorUtil::toString(color));
    config.setInt("crosshair_gap", 2 + static_cast<int>(rng() % 12));
    config.setInt("crosshair_len", 4 + static_cast<int>(rng() % 18));
    config.setInt("crosshair_thickness", 1 + static_cast<int>(rng() % 4));
    config.setBool("crosshair_dot", (rng() % 2) != 0);
    config.setBool("crosshair_ring", (rng() % 2) != 0);
    config.setBool("crosshair_outline", (rng() % 2) != 0);
}
