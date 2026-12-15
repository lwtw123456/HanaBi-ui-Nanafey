#pragma once

#include "imgui.h"

namespace hanabi {

struct Fonts {
    ImFont* ui = nullptr;
    ImFont* caps = nullptr;
};

Fonts& LoadFonts(float scale);

void ReloadFonts(float scale);

}
