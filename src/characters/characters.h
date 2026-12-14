#pragma once
#include <vector>
#include "imgui.h"
#include "intro/element_vertex.h"
namespace hanabi {
struct Intro;
struct CharacterOpeningDef {
    float radius;
    unsigned dark,base,glow;
    void (*scene)(Intro&,ImDrawList*,ImVec2,float,float,float);
    std::vector<CrystalVertex> (*glyph)(ImVec2,float,float);
    void (*backdrop)(Intro&,ImDrawList*,ImVec2);
};
const CharacterOpeningDef& CharacterOpening();
namespace nanafey { CharacterOpeningDef OpeningInfo(); }
}
