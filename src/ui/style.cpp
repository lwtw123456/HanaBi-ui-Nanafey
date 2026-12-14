#include "ui/style.h"

namespace hanabi {
namespace {

Rgba C(uint32_t hex, int a) { return Hex(hex, float(a) / 255.f); }

Skin MakeStyle() {
    Skin s;
    s.backdrop0 = C(0x08172C, 30);
    s.backdrop1 = C(0x132D4D, 44);
    s.win0 = C(0x0D2140, 22);
    s.win1 = C(0x0B1B35, 42);
    s.winStroke = C(0xBDDFF7, 70);
    s.winStroke2 = C(0x000000, 60);
    s.sidebar0 = C(0x102543, 169);
    s.sidebar1 = C(0x0C1934, 202);
    s.hairline = C(0xD9D3B9, 42);
    s.divider = C(0xEAF4FF, 16);
    s.scrim = C(0x000000, 70);
    s.shadow = C(0x02060E, 90);
    s.card0 = C(0x173554, 134);
    s.card1 = C(0x10253F, 171);
    s.cardStroke = C(0xB8D9F2, 55);
    s.cardInnerHi = C(0xEDF8FF, 30);
    s.cardInnerLo = C(0x000000, 44);
    s.knob0 = C(0xFFFFFF, 255);
    s.knob1 = C(0xE3F3FA, 255);
    s.trackOff0 = C(0xFFFFFF, 34);
    s.trackOff1 = C(0xFFFFFF, 22);
    s.trackOn0 = C(0xA6E2FA, 255);
    s.trackOn1 = C(0x80A9EB, 255);
    s.segTrack = C(0x08162D, 82);
    s.segPill = C(0xC8E9FB, 33);
    s.segStroke = C(0xFFFFFF, 34);
    s.field0 = C(0xE3F5FF, 14);
    s.field1 = C(0xFFFFFF, 5);
    s.fieldStroke = C(0xBFD9F2, 32);
    s.text = C(0xF3F9FF, 255);
    s.text2 = C(0xC9DEF3, 255);
    s.text3 = C(0x9BB7D4, 255);
    s.accent = C(0xA6E2FA, 255);
    s.accent2 = C(0xAABCF4, 255);
    s.accentSoft = C(0x9DDDF7, 36);
    s.accentGlow = C(0x72CFF5, 118);
    s.good = C(0xADDDD9, 255);
    s.warn = C(0xE9D4A4, 255);
    s.radius = 18.f;
    s.cardRadius = 13.f;
    s.shadowK = 1.f;
    s.light = 0.f;
    s.strokeW = 1.f;
    return s;
}

}

const Skin& Style() {
    static const Skin style = MakeStyle();
    return style;
}

}
