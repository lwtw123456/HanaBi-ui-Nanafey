#pragma once

#include <cstdint>

namespace hanabi {

struct Rgba {
    float r, g, b, a;
};

inline Rgba Hex(uint32_t hex, float a = 1.f) {
    return Rgba{((hex >> 16) & 0xFF) / 255.f, ((hex >> 8) & 0xFF) / 255.f, (hex & 0xFF) / 255.f, a};
}

}
