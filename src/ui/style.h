#pragma once

#include "gfx/color.h"
#include "imgui.h"

namespace hanabi {

struct Skin {
    Rgba backdrop0, backdrop1;
    Rgba win0, win1;
    Rgba winStroke;
    Rgba winStroke2;
    Rgba sidebar0, sidebar1;
    Rgba hairline, divider;
    Rgba scrim;
    Rgba shadow;

    Rgba card0, card1;
    Rgba cardStroke, cardInnerHi, cardInnerLo;
    Rgba knob0, knob1;
    Rgba trackOff0, trackOff1, trackOn0, trackOn1;
    Rgba segTrack, segPill, segStroke;
    Rgba field0, field1, fieldStroke;

    Rgba text, text2, text3;
    Rgba accent, accent2, accentSoft, accentGlow;
    Rgba good, warn;

    float radius = 20.f;
    float cardRadius = 16.f;
    float shadowK = 1.f;
    float light = 0.f;
    float strokeW = 1.f;
};

const Skin& Style();

inline ImU32 Col(const Rgba& c) {
    const int r = int(c.r * 255.f + .5f), g = int(c.g * 255.f + .5f), b = int(c.b * 255.f + .5f);
    const int a = int(c.a * 255.f + .5f);
    return IM_COL32(r < 0 ? 0 : (r > 255 ? 255 : r), g < 0 ? 0 : (g > 255 ? 255 : g),
                    b < 0 ? 0 : (b > 255 ? 255 : b), a < 0 ? 0 : (a > 255 ? 255 : a));
}

inline ImU32 Fade(ImU32 c, float k) {
    const float a = float((c >> IM_COL32_A_SHIFT) & 0xFF) * (k < 0.f ? 0.f : (k > 1.f ? 1.f : k));
    return (c & ~IM_COL32_A_MASK) | (ImU32(a + .5f) << IM_COL32_A_SHIFT);
}

}
