#pragma once
#include <cstdint>
#include "imgui.h"
#include "intro/beauty_material.h"

namespace hanabi {
struct Intro {
    static constexpr float kDuration = 6.20f;
    static constexpr float kDockStart = 4.65f;
    float t = 0.f;
    bool finished = false, skipped = false;
    float W = 1600.f, H = 900.f;
    ImTextureID noiseTexture = 0;
    ImTextureID ambientTexture = 0;
    BeautyMaterial beautyMaterial;
    std::vector<CrystalVertex> markMeshCache;
    ImVec2 markCacheCenter{-1.f, -1.f};
    float markCacheRadius = -1.f;
    struct MarkPose { ImVec2 center; float radius, opacity; };
    ImVec2 dockCenter{45.f, 79.f};
    float dockRadius = 16.f;
    void Shutdown() { beautyMaterial.Shutdown(); }
    void Reset(float w, float h);
    void Update(float dt);
    void Draw(ImDrawList* dl, ImVec2 origin);
    void DrawBeautyEmblem(ImDrawList*, ImVec2, float, float, float);
    void DrawCharacterAtmosphere(ImDrawList*, ImVec2);
    void DrawCharacterMark(ImDrawList*, ImVec2, float alpha = 1.f);
    void DrawStaticMark(ImDrawList*, ImVec2, float, float alpha = 1.f);
    MarkPose CharacterPose(ImVec2) const;
    void Skip();
    float Progress() const;
    float HandoffK() const;
private:
    float skipElapsed = 0.f, skipStart = 0.f;
    float Opacity() const;
};
#if NANAFEY_ENABLE_OFFSCREEN_TESTS
bool IntroSelfTest(char* out, int cap);
#endif
}
