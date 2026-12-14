#include "gfx/background.h"
#include <d3dcompiler.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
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
Texture2D scene : register(t0);
Texture2D wallpaperNoise : register(t1);
Texture2D nanafeyFlow : register(t2);
Texture2D nanafeyIris : register(t3);
Texture2D nanafeySway : register(t4);
SamplerState linearClamp : register(s0);
cbuffer Params : register(b0) {
    float4 frame;
    float4 view;
    float4 source;
    float4 nature;
};
float3 Nanafey(float2 p){
    float t=frame.z;
    p+=float2(sin(t*.83)+sin(t*.37)*.3,cos(t*.71)+sin(t*.43)*.3)*.00012;
    float noise=wallpaperNoise.SampleLevel(linearClamp,p*.05,0).g;
    float phase=(noise*6.2831853+p.x*10+p.y*5)*.5;
    float4 sines=sin(phase+t*1.5*float4(1,-.16161616,.0083333,-.00019841));
    float4 csines=sin(.4+phase+t*1.5*float4(-.5,.041666666,-.0013888889,.000024801587));
    float amp=.0008*nanafeySway.SampleLevel(linearClamp,p,0).r;
    float2 q=p+float2(1.875*dot(sines,amp.xxxx),.5333333*dot(csines,amp.xxxx));
    float clock=t*.5,cell=floor(clock),k=smoothstep(.8,1,-cos(frac(clock)*3.14159265)*.5+.5);
    float2 start=sin(cell*1.9)+sin(cell*2.5+float2(1,2));
    float2 end=sin((cell+1)*1.9)+sin((cell+1)*2.5+float2(1,2));
    float2 gaze=(lerp(start,end,k)+float2(sin(clock),cos(clock))*.5)*.001;
    q+=gaze*nanafeyIris.SampleLevel(linearClamp,q,0).r;
    q+=sin(t)*.00996*(nanafeyFlow.SampleLevel(linearClamp,q,0).rg-.498)*2;
    float3 color=scene.SampleLevel(linearClamp,q,0).rgb;
    float3 light=scene.SampleLevel(linearClamp,q,3).rgb;
    color+=light*saturate((max(light.r,max(light.g,light.b))-.75)/.25)*.1;
    return color;
}
float4 main(float4 pos : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET {
    float outAspect = frame.x / frame.y;
    float2 cover = outAspect > source.x ? float2(1, source.x / outAspect)
                                        : float2(outAspect / source.x, 1);
    float2 p = (uv - .5) * cover / max(view.y, .25) + view.zw;
    float3 base = scene.SampleLevel(linearClamp, p, 0).rgb;
    float3 water = Nanafey(p);
    float3 color = lerp(base, water, saturate(nature.x));
    color *= (1 - saturate(view.x));
    return float4(saturate(color), 1);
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
}

bool Background::Init(ID3D11Device* dev, ID3D11DeviceContext* ctx) {
    dev_ = dev; ctx_ = ctx;
    scene_ = LoadTexture(dev, "tex/nanafey-bg.jpg");
    ambient_ = LoadTexture(dev, "tex/nanafey-ambient.jpg");
    nanafeyFlow_ = LoadTexture(dev, "tex/nanafey-flow.png");
    nanafeyIris_ = LoadTexture(dev, "tex/nanafey-iris.png");
    nanafeySway_ = LoadTexture(dev, "tex/nanafey-sway.png");
    wallpaperNoise_ = LoadTexture(dev, "tex/wallpaper-noise.png");
    valid_ = scene_.Valid() && ambient_.Valid() && nanafeyFlow_.Valid() && nanafeyIris_.Valid() &&
             nanafeySway_.Valid() && wallpaperNoise_.Valid() && BuildPipeline();
    printf("[bg] nanafey %dx%d: %s\n", scene_.w, scene_.h, valid_ ? "ok" : "FAILED");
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
            printf("[bg] %s\n", (const char*)errors->GetBufferPointer());
            errors->Release(); errors = nullptr;
        }
        return SUCCEEDED(hr);
    };
    if (!compile(kVS, "vs_5_0")) return false;
    HRESULT hr = dev_->CreateVertexShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &vs_);
    code->Release(); code = nullptr;
    if (FAILED(hr) || !compile(kPS, "ps_5_0")) return false;
    hr = dev_->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &ps_);
    code->Release();
    if (FAILED(hr)) return false;
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = 64; cb.Usage = D3D11_USAGE_DYNAMIC;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER; cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(dev_->CreateBuffer(&cb, nullptr, &cb_))) return false;
    D3D11_SAMPLER_DESC s{};
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    s.ComparisonFunc = D3D11_COMPARISON_NEVER; s.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(dev_->CreateSamplerState(&s, &samp_))) return false;
    D3D11_RASTERIZER_DESC r{};
    r.FillMode = D3D11_FILL_SOLID; r.CullMode = D3D11_CULL_NONE; r.DepthClipEnable = TRUE;
    return SUCCEEDED(dev_->CreateRasterizerState(&r, &raster_));
}

void Background::Render(ID3D11RenderTargetView* rtv, float w, float h, float t, const View& v) {
    if (!valid_ || w <= 0 || h <= 0) return;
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
    const float params[] = {w, h, t, 0.f, v.dim, v.zoom, v.focusX, v.focusY,
                            float(scene_.w) / float(scene_.h), 1.f, 0.f, 0.f,
                            v.nanafeyMix, 0.f, 0.f, 0.f};
    D3D11_MAPPED_SUBRESOURCE map{};
    if (FAILED(ctx_->Map(cb_, 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) return;
    memcpy(map.pData, params, sizeof(params));
    ctx_->Unmap(cb_, 0);
    ID3D11ShaderResourceView* views[] = {scene_.srv, wallpaperNoise_.srv, nanafeyFlow_.srv,
                                         nanafeyIris_.srv, nanafeySway_.srv};
    ctx_->PSSetShaderResources(0, 5, views);
    ctx_->Draw(3, 0);
    ID3D11ShaderResourceView* empty[5]{};
    ctx_->PSSetShaderResources(0, 5, empty);
}

void Background::DrawParticles(ImDrawList* dl, float w, float h, float t, const View& v) const {
    if (!valid_ || !dl) return;
    dl->PushClipRect(ImVec2(0, 0), ImVec2(w, h), true);
    if(v.nanafeyMix>.001f)for(int i=0;i<22;++i){
        const float life=12+Hash(i,81)*14,u=std::fmod(t+Hash(i,82)*life,life)/life;
        const float depth=.3f+.7f*Hash(i,83),r=(1+depth*3.3f)*w/1600;
        const ImVec2 p{w*(Hash(i,84)+sinf(t*.3f+i)*.012f),h*(1.06f-u*1.18f)};
        const float a=Smoothstep(0,.1f,u)*(1-Smoothstep(.88f,1,u))*v.nanafeyMix*(1-v.dim)*(.13f+.17f*depth);
        Particle(dl,p,r*3,0x70D4F3,a*.18f);
        dl->AddCircle(p,r,IM_COL32(170,236,252,int(a*255)),20,std::max(.55f,r*.14f));
        dl->AddCircleFilled({p.x-r*.32f,p.y-r*.38f},std::max(.5f,r*.22f),IM_COL32(235,255,255,int(a*255)),8);
    }
    dl->PopClipRect();
}

void Background::Shutdown() {
    scene_.Release();ambient_.Release();nanafeyFlow_.Release();nanafeyIris_.Release();nanafeySway_.Release();wallpaperNoise_.Release();
    if (cb_) { cb_->Release(); cb_ = nullptr; }
    if (samp_) { samp_->Release(); samp_ = nullptr; }
    if (raster_) { raster_->Release(); raster_ = nullptr; }
    if (ps_) { ps_->Release(); ps_ = nullptr; }
    if (vs_) { vs_->Release(); vs_ = nullptr; }
    dev_ = nullptr; ctx_ = nullptr; valid_ = false;
}
}
