#pragma once

#include <d3d11.h>
#include <string>

#include "gfx/texture.h"

struct IMFMediaEngine;
struct IMFMediaEngineNotify;
struct IMFDXGIDeviceManager;

namespace hanabi {

// A video-derived, image-space motion layer. The still is the base; a single
// synchronized atlas video contains the character centre and both background
// edge strips. Media Foundation decodes it into one D3D11 texture. No mesh,
// skeleton, or per-layer geometric deformation is applied.
class VideoMotionRig {
public:
    VideoMotionRig() = default;
    ~VideoMotionRig() { Shutdown(); }
    VideoMotionRig(const VideoMotionRig&) = delete;
    VideoMotionRig& operator=(const VideoMotionRig&) = delete;

    static constexpr int CanvasW = 1920;
    static constexpr int CanvasH = 1080;
    static constexpr int PatchX = 250;
    static constexpr int PatchY = 0;
    static constexpr int PatchW = 1280;
    static constexpr int PatchH = 1080;
    static constexpr int PatchRight = PatchX + PatchW;
    static constexpr int EdgeAtlasW = CanvasW - PatchW;

    bool Init(ID3D11Device* dev);
    void Update(bool active);
    void Shutdown();

    ID3D11ShaderResourceView* BaseView() const { return base_.srv; }
    ID3D11ShaderResourceView* MotionView() const { return motionSrv_; }
    bool HasFrame() const { return hasFrame_; }

private:
    bool ExtractMotionFile();
    bool CreateMediaEngine();
    bool CreateMotionTexture();

    ID3D11Device* dev_ = nullptr;
    Texture base_;
    ID3D11Texture2D* motionTexture_ = nullptr;
    ID3D11ShaderResourceView* motionSrv_ = nullptr;

    IMFMediaEngine* engine_ = nullptr;
    IMFMediaEngineNotify* notify_ = nullptr;
    IMFDXGIDeviceManager* dxgiManager_ = nullptr;

    std::wstring motionPath_;
    bool comInitialized_ = false;
    bool mfStarted_ = false;
    bool started_ = false;
    bool playFailed_ = false;
    bool transferErrorLogged_ = false;
    bool hasFrame_ = false;
};

} // namespace hanabi
