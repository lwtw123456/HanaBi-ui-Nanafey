#pragma once

#include <d3d11.h>

#include "gfx/video_motion.h"
#include "imgui.h"

namespace hanabi {

class Background {
public:
    struct View {
        float zoom = 1.f, focusX = .5f, focusY = .5f;
        float dim = 0.f;
        float nanafeyMix = 0.f;
        float liveMix = 0.f, liveTime = 0.f;
    };

    bool Init(ID3D11Device* dev, ID3D11DeviceContext* ctx);
    void Shutdown();
    void Render(ID3D11RenderTargetView* rtv, float width, float height, float t, const View& view);
    void DrawParticles(ImDrawList* dl, float width, float height, float t, const View& view) const;
    bool Valid() const { return valid_; }
    int Width() const { return VideoMotionRig::CanvasW; }
    int Height() const { return VideoMotionRig::CanvasH; }

private:
    bool BuildPipeline();

    ID3D11Device* dev_ = nullptr;
    ID3D11DeviceContext* ctx_ = nullptr;
    ID3D11VertexShader* vs_ = nullptr;
    ID3D11PixelShader* ps_ = nullptr;
    ID3D11Buffer* cb_ = nullptr;
    ID3D11SamplerState* samp_ = nullptr;
    ID3D11RasterizerState* raster_ = nullptr;
    VideoMotionRig motion_;
    bool valid_ = false;
};

} // namespace hanabi
