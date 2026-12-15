// Background composition is image-space: one clean still plus a source-video
// crop decoded to a D3D11 texture. No PSD layer edges, skeletons, or mesh warps.
#include "gfx/background.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <d3dcompiler.h>

#include "core/easing.h"

#pragma comment(lib, "d3dcompiler.lib")

namespace hanabi {
namespace {

const char* kVS = R"(
struct Output { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
Output main(uint id : SV_VertexID) {
    Output o;
    float2 p = float2(id == 2 ? 3.0 : -1.0, id == 1 ? 3.0 : -1.0);
    o.pos = float4(p, 0, 1);
    o.uv = float2((p.x + 1) * .5, (1 - p.y) * .5);
    return o;
}
)";

const char* kPS = R"(
Texture2D baseImage : register(t0);
Texture2D motionAtlas : register(t1);
SamplerState linearClamp : register(s0);
cbuffer Params : register(b0) {
    float4 frame;
    float4 view;
    float4 source;
    float4 nature;
    float4 patchRect;
};
float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET {
    float outAspect = frame.x / max(frame.y, 1.0);
    float2 cover = outAspect > source.x ? float2(1, source.x / outAspect)
                                        : float2(outAspect / source.x, 1);
    float2 p = (uv - .5) * cover / max(view.y, .25) + view.zw;

    float3 c = baseImage.Sample(linearClamp, p).rgb;
    float patchRight = patchRect.x + patchRect.z;
    if (nature.y > 0.0001 && p.y >= 0.0 && p.y <= 1.0) {
        // The video is one synchronized atlas: [centre | left strip | right strip].
        // The atlas is a pure column permutation of the source frame, so the two
        // joins are content-continuous and must be sampled straight from the video.
        // Fading them towards the still base leaves a stale slice of the base frame
        // inside the moving wallpaper, which reads as a ghost along the join.
        if (p.x >= patchRect.x && p.x <= patchRight) {
            float2 centreUv = (p - patchRect.xy) / patchRect.zw;
            float2 atlasUv = float2(centreUv.x * (1280.0 / 1920.0), centreUv.y);
            float3 moving = motionAtlas.Sample(linearClamp, atlasUv).rgb;
            c = lerp(c, moving, saturate(nature.y));
        } else if (p.x >= 0.0 && p.x < patchRect.x) {
            // The left background strip is packed immediately after the centre.
            float atlasU = (1280.0 / 1920.0) + p.x;
            float3 moving = motionAtlas.Sample(linearClamp, float2(atlasU, p.y)).rgb;
            c = lerp(c, moving, saturate(nature.y));
        } else if (p.x > patchRight && p.x <= 1.0) {
            // The right strip follows the left strip and retains its screen-space U.
            float atlasU = p.x;
            float3 moving = motionAtlas.Sample(linearClamp, float2(atlasU, p.y)).rgb;
            c = lerp(c, moving, saturate(nature.y));
        }
    }

    c *= (1.0 - saturate(view.x));
    return float4(saturate(c), 1.0);
}
)";

void Particle(ImDrawList* dl, ImVec2 c, float radius, uint32_t rgb, float alpha) {
    if (alpha <= .004f) return;
    constexpr int n = 16;
    const auto col = [rgb](float a) {
        return IM_COL32((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255,
                        int(Clamp01(a) * 255.f));
    };
    dl->PrimReserve(n * 3, n + 1);
    const ImDrawIdx base = (ImDrawIdx)dl->_VtxCurrentIdx;
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    dl->PrimWriteVtx(c, uv, col(alpha));
    for (int i = 0; i < n; ++i) {
        const float a = i * 6.283185307f / n;
        dl->PrimWriteVtx(ImVec2(c.x + std::cos(a) * radius, c.y + std::sin(a) * radius),
                         uv, col(0.f));
    }
    for (int i = 0; i < n; ++i) {
        dl->PrimWriteIdx(base);
        dl->PrimWriteIdx((ImDrawIdx)(base + 1 + i));
        dl->PrimWriteIdx((ImDrawIdx)(base + 1 + (i + 1) % n));
    }
}

float Hash(int i, int j) {
    uint32_t v = uint32_t(i * 12539 + j * 8641 + 7937);
    v = (v ^ (v >> 16)) * 0x45d9f3bu;
    return float(v & 0xFFFFFF) / 16777216.f;
}

} // namespace

bool Background::Init(ID3D11Device* dev, ID3D11DeviceContext* ctx) {
    dev_ = dev;
    ctx_ = ctx;
    if (!motion_.Init(dev_)) {
        std::printf("[bg] video motion base init failed\n");
        Shutdown();
        return false;
    }
    valid_ = BuildPipeline();
    std::printf("[bg] source-video wallpaper %dx%d: %s\n", Width(), Height(), valid_ ? "ok" : "FAILED");
    if (!valid_) Shutdown();
    return valid_;
}

bool Background::BuildPipeline() {
    ID3DBlob* code = nullptr;
    ID3DBlob* errors = nullptr;
    auto compile = [&](const char* src, const char* profile) {
        const HRESULT hr = D3DCompile(src, strlen(src), "wallpaper", nullptr, nullptr,
            "main", profile, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
        if (errors) {
            std::printf("[bg] %s\n", (const char*)errors->GetBufferPointer());
            errors->Release();
            errors = nullptr;
        }
        return SUCCEEDED(hr);
    };
    if (!compile(kVS, "vs_5_0")) return false;
    HRESULT hr = dev_->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &vs_);
    code->Release();
    code = nullptr;
    if (FAILED(hr) || !compile(kPS, "ps_5_0")) return false;
    hr = dev_->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &ps_);
    code->Release();
    if (FAILED(hr)) return false;

    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = 80;
    cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(dev_->CreateBuffer(&cb, nullptr, &cb_))) return false;

    D3D11_SAMPLER_DESC s{};
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(dev_->CreateSamplerState(&s, &samp_))) return false;

    D3D11_RASTERIZER_DESC r{};
    r.FillMode = D3D11_FILL_SOLID;
    r.CullMode = D3D11_CULL_NONE;
    r.DepthClipEnable = TRUE;
    return SUCCEEDED(dev_->CreateRasterizerState(&r, &raster_));
}

void Background::Render(ID3D11RenderTargetView* rtv, float w, float h, float t, const View& v) {
    if (!valid_ || w <= 0 || h <= 0) return;

    const float requestedMotion = Clamp01(v.liveMix);
    motion_.Update(requestedMotion > .001f);
    const float patchMix = motion_.HasFrame() ? requestedMotion : 0.f;
    ctx_->RSSetState(raster_);
    ctx_->OMSetBlendState(nullptr, nullptr, 0xFFFFFFFF);
    ctx_->OMSetDepthStencilState(nullptr, 0);
    ctx_->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT viewport{0, 0, w, h, 0, 1};
    ctx_->RSSetViewports(1, &viewport);
    ctx_->IASetInputLayout(nullptr);
    ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx_->VSSetShader(vs_, nullptr, 0);
    ctx_->GSSetShader(nullptr, nullptr, 0);
    ctx_->PSSetShader(ps_, nullptr, 0);
    ctx_->PSSetConstantBuffers(0, 1, &cb_);
    ctx_->PSSetSamplers(0, 1, &samp_);

    const float params[] = {
        w, h, t, 0.f,
        v.dim, v.zoom, v.focusX, v.focusY,
        float(VideoMotionRig::CanvasW) / float(VideoMotionRig::CanvasH), 0.f, 0.f, 0.f,
        v.nanafeyMix, patchMix, v.liveTime, 0.f,
        float(VideoMotionRig::PatchX) / float(VideoMotionRig::CanvasW),
        float(VideoMotionRig::PatchY) / float(VideoMotionRig::CanvasH),
        float(VideoMotionRig::PatchW) / float(VideoMotionRig::CanvasW),
        float(VideoMotionRig::PatchH) / float(VideoMotionRig::CanvasH)
    };
    static_assert(sizeof(params) == 80);
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(ctx_->Map(cb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) return;
    std::memcpy(map.pData, params, sizeof(params));
    ctx_->Unmap(cb_, 0);

    ID3D11ShaderResourceView* views[2] = {motion_.BaseView(), motion_.MotionView()};
    ctx_->PSSetShaderResources(0, 2, views);
    ctx_->Draw(3, 0);
    ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};
    ctx_->PSSetShaderResources(0, 2, none);
}

void Background::DrawParticles(ImDrawList* dl, float w, float h, float t, const View& v) const {
    if (!valid_ || !dl) return;
    dl->PushClipRect(ImVec2(0, 0), ImVec2(w, h), true);

    // Only the quiet intro particles remain procedural. Once the source clip
    // fades in, its own star motion is authoritative and no extra particles
    // are drawn over the extracted pixels.
    const float live = Clamp01(v.liveMix);
    if (v.nanafeyMix > .001f && live < .999f) {
        for (int i = 0; i < 22; ++i) {
            const float life = 12 + Hash(i, 81) * 14;
            const float u = std::fmod(t + Hash(i, 82) * life, life) / life;
            const float depth = .3f + .7f * Hash(i, 83);
            const float r = (1 + depth * 3.3f) * w / 1600;
            const ImVec2 p{w * (Hash(i, 84) + sinf(t * .3f + i) * .012f), h * (1.06f - u * 1.18f)};
            const float a = Smoothstep(0, .1f, u) * (1 - Smoothstep(.88f, 1, u)) * v.nanafeyMix *
                            (1 - v.dim) * (.13f + .17f * depth) * (1 - live);
            Particle(dl, p, r * 3, 0x70D4F3, a * .18f);
            dl->AddCircle(p, r, IM_COL32(170, 236, 252, int(a * 255)), 20, std::max(.55f, r * .14f));
            dl->AddCircleFilled({p.x - r * .32f, p.y - r * .38f}, std::max(.5f, r * .22f),
                                IM_COL32(235, 255, 255, int(a * 255)), 8);
        }
    }
    dl->PopClipRect();
}

void Background::Shutdown() {
    motion_.Shutdown();
    if (cb_) { cb_->Release(); cb_ = nullptr; }
    if (samp_) { samp_->Release(); samp_ = nullptr; }
    if (raster_) { raster_->Release(); raster_ = nullptr; }
    if (ps_) { ps_->Release(); ps_ = nullptr; }
    if (vs_) { vs_->Release(); vs_ = nullptr; }
    dev_ = nullptr;
    ctx_ = nullptr;
    valid_ = false;
}

} // namespace hanabi
