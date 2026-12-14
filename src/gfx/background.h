#pragma once
#include <d3d11.h>
#include "gfx/texture.h"
#include "imgui.h"

namespace hanabi {
class Background {
public:
    struct View {
        float zoom = 1.f, focusX = .5f, focusY = .5f;
        float dim = 0.f;
        float nanafeyMix = 0.f;
    };
    bool Init(ID3D11Device* dev, ID3D11DeviceContext* ctx);
    void Shutdown();
    void Render(ID3D11RenderTargetView* rtv, float width, float height, float t, const View& view);
    void DrawParticles(ImDrawList* dl, float width, float height, float t, const View& view) const;
    bool Valid() const { return valid_; }
    bool HasMips() const { return true; }
    int Width() const { return scene_.w; }
    int Height() const { return scene_.h; }
    ImTextureID NoiseTexture() const { return (ImTextureID)(intptr_t)wallpaperNoise_.srv; }
    ImTextureID AmbientTexture() const { return (ImTextureID)(intptr_t)ambient_.srv; }
private:
    bool BuildPipeline();
    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    ID3D11VertexShader* vs_ = nullptr;
    ID3D11PixelShader* ps_ = nullptr;
    ID3D11Buffer* cb_ = nullptr;
    ID3D11SamplerState* samp_ = nullptr;
    ID3D11RasterizerState* raster_ = nullptr;
    Texture scene_;
    Texture ambient_;
    Texture nanafeyFlow_, nanafeyIris_, nanafeySway_, wallpaperNoise_;
    bool valid_ = false;
};
}
