#include "intro/beauty_material.h"
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace hanabi {
namespace {
template<class T>void Release(T*& p){if(p){p->Release();p=nullptr;}}
constexpr UINT kMaxVertices=16000;
const char* shader=R"(cbuffer Params:register(b0){float4 frame;float4 mark;float4 state;};
Texture2D scene:register(t0);
SamplerState linearClamp:register(s0);
struct Vertex{float2 p:POSITION;float3 n:NORMAL;float2 local:TEXCOORD0;float2 surface:TEXCOORD1;float thickness:TEXCOORD2;float seed:TEXCOORD3;};
struct Pixel{float4 p:SV_POSITION;float3 n:NORMAL;float2 local:TEXCOORD0;float2 surface:TEXCOORD1;float thickness:TEXCOORD2;nointerpolation float seed:TEXCOORD3;};
Pixel VS(Vertex v){Pixel o;float2 p=(v.p-state.zw)*mark.w;o.p=float4(p.x/frame.x*2-1,1-p.y/frame.y*2,0,1);o.n=v.n;o.local=v.local;o.surface=v.surface;o.thickness=v.thickness;o.seed=v.seed;return o;}
float Hash(float2 p){return frac(sin(dot(p,float2(127.1,311.7)))*43758.5453);}
float Noise(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3-2*f);return lerp(lerp(Hash(i),Hash(i+float2(1,0)),f.x),lerp(Hash(i+float2(0,1)),Hash(i+1),f.x),f.y);}
float Fbm(float2 p){float v=0,w=.57;[unroll]for(int j=0;j<4;++j){v+=Noise(p)*w;p=p*2.03+float2(3.7,8.1);w*=.47;}return v;}
float Quintic(float a,float b,float t){float u=saturate((t-a)/(b-a));return u*u*u*(u*(u*6-15)+10);}
float4 PS(Pixel i):SV_TARGET{
    bool authored=frame.w<0;
    float t=authored?-frame.w-1:frame.w;
    float2 p=i.local;
    float2 screenUV=i.p.xy/frame.xy;
    if(i.surface.x>1.5){
        float rr=dot(p,p);
        float mask=1-smoothstep(.88,1,rr);
        float z=sqrt(saturate(1-rr));
        float rim=pow(1-z,2.2);
        float shine=exp(-dot(p+float2(.32,.36),p+float2(.32,.36))*32);
        float3 behind=scene.Sample(linearClamp,screenUV+p*mark.z/frame.xy*.055).rgb;
        float3 color=lerp(behind*.66+float3(.04,.25,.39),float3(.58,.94,1),rim*.85);
        color+=float3(.76,.94,1)*shine;
        float alpha=mask*(.24+.65*rim+shine*.35)*i.surface.y*state.x;
        if(state.y>.5)return float4(1,1,1,alpha*.32);
        return float4(saturate(color),alpha);
    }
    float growth=authored?1.2:Quintic(.42,3.08,t)*1.08;
    float reveal=(1-smoothstep(growth-.024,growth+.018,i.thickness))*(authored?1:smoothstep(.25,.48,t));
    if(state.y>.5)return float4(1,1,1,reveal*i.surface.y);
    float rim=1-smoothstep(.003,.045,i.n.z);
    float2 normal=i.n.xy*rim;
    normal+=float2(sin(p.y*14-t*2.4),cos(p.x*12+t*1.7))*.14;
    float3 transmitted=scene.Sample(linearClamp,screenUV+normal*mark.z/frame.xy*.045).rgb;
    float charge=Quintic(.85,3.15,t);
    float3 color=lerp(transmitted*.28+float3(.055,.46,.69),float3(.95,.995,1),charge);
    color=lerp(color,float3(.32,.79,.96),rim*(.17-.10*charge));
    float2 water=p+float2(sin(p.y*3-t*.8),cos(p.x*3+t*.65))*.055;
    float caustic=exp(-pow((sin(water.x*11+water.y*4-t*1.4)+sin(water.x*4-water.y*9+t*1.1))/.32,2));
    float flow=pow(saturate(.5+.5*sin(length(water-float2(.03,.29))*17-atan2(water.y-.29,water.x-.03)*2-t*3.2)),12);
    float active=1-smoothstep(3.3,4.45,t);
    color+=float3(.12,.20,.22)*(caustic*.25+flow*.30)*active;
    float head=exp(-pow((i.thickness-growth)/.04,2))*(1-smoothstep(3.0,3.5,t));
    color=lerp(color,float3(.91,1,1),head*.85);
    float crest=exp(-pow((t-3.28)/.30,2));
    color=lerp(color,float3(1,1,1),crest*.4);
    return float4(saturate(color),reveal*i.surface.y*state.x);
}
struct GlowPixel{float4 p:SV_POSITION;float2 uv:TEXCOORD0;};
GlowPixel GlowVS(uint id:SV_VertexID){
    GlowPixel o;o.uv=float2((id<<1)&2,id&2);
    if(state.y>4.5){float2 p=mark.xy+(o.uv-.5)*512/mark.w;p.y=state.z+(state.z-p.y)*state.w;o.p=float4(p.x/frame.x*2-1,1-p.y/frame.y*2,0,1);}
    else if(state.y>3.5){float2 p=mark.xy+(o.uv-.5)*512/mark.w;o.p=float4(p.x/frame.x*2-1,1-p.y/frame.y*2,0,1);}
    else o.p=float4(o.uv.x*2-1,1-o.uv.y*2,0,1);
    return o;
}
float4 GlowPS(GlowPixel i):SV_TARGET{
    if(state.y>4.5){
        float depth=(i.p.y-state.z)/mark.z;
        if(depth<0)return 0;
        float2 uv=i.uv;
        float wave=(sin(depth*24-frame.w*2.1)*.0014+sin(depth*49+frame.w*1.4)*.0007)*(1+depth*2);
        uv.x+=wave;
        uv.y+=sin(depth*38-frame.w*1.5)*.0008;
        float mask=scene.Sample(linearClamp,uv).r;
        float band=.88+.12*sin(depth*66-frame.w*1.2);
        float fade=exp(-depth*5.5)*smoothstep(0,.012,depth)*(1-smoothstep(.36,.48,depth));
        float3 water=lerp(float3(.22,.49,.67),float3(.67,.88,.94),saturate(mask));
        return float4(water,mask*fade*band*state.x);
    }
    if(state.y>3.5){
        float clock=frame.w<0?-frame.w-1:frame.w;
        float mask=scene.Sample(linearClamp,i.uv).r;
        float crest=exp(-pow((clock-3.28)/.34,2));
        float3 aqua=lerp(float3(.12,.75,1),float3(.57,.98,1),saturate(mask*1.6));
        return float4(aqua,(1-exp(-mask*3.5))*state.x*(.97+crest*.22));
    }
    float2 direction=state.y<2.5?float2(1,0):float2(0,1);
    float sigma=max(.8,mark.z*.052*mark.w);
    float result=0,weight=0;
    [unroll]for(int j=-6;j<=6;++j){float x=j*.5,w=exp(-x*x*.5);result+=scene.Sample(linearClamp,i.uv+direction*x*sigma/512).r*w;weight+=w;}
    return result/weight;
})";}
bool BeautyMaterial::Init(ID3D11Device* dev,ID3D11DeviceContext* ctx){
    device_=dev;context_=ctx;ID3DBlob *vs=nullptr,*ps=nullptr,*errors=nullptr;
    auto compile=[&](const char* entry,const char* profile,ID3DBlob** code){HRESULT hr=D3DCompile(shader,strlen(shader),"beauty-crystal",nullptr,nullptr,entry,profile,D3DCOMPILE_OPTIMIZATION_LEVEL3,0,code,&errors);if(errors){printf("[beauty] %s\n",(const char*)errors->GetBufferPointer());Release(errors);}return SUCCEEDED(hr);};
    if(!compile("VS","vs_5_0",&vs)||!compile("PS","ps_5_0",&ps)){Release(vs);Release(ps);Shutdown();return false;}
    bool ok=SUCCEEDED(dev->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&vs_));
    ok&=SUCCEEDED(dev->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&ps_));
    const D3D11_INPUT_ELEMENT_DESC elements[]={
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,8,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,20,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",1,DXGI_FORMAT_R32G32_FLOAT,0,28,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",2,DXGI_FORMAT_R32_FLOAT,0,36,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",3,DXGI_FORMAT_R32_FLOAT,0,40,D3D11_INPUT_PER_VERTEX_DATA,0}};
    ok&=SUCCEEDED(dev->CreateInputLayout(elements,6,vs->GetBufferPointer(),vs->GetBufferSize(),&layout_));Release(vs);Release(ps);
    if(!compile("GlowVS","vs_5_0",&vs)||!compile("GlowPS","ps_5_0",&ps)){Release(vs);Release(ps);Shutdown();return false;}
    ok&=SUCCEEDED(dev->CreateVertexShader(vs->GetBufferPointer(),vs->GetBufferSize(),nullptr,&glowVs_));
    ok&=SUCCEEDED(dev->CreatePixelShader(ps->GetBufferPointer(),ps->GetBufferSize(),nullptr,&glowPs_));Release(vs);Release(ps);
    D3D11_TEXTURE2D_DESC glow{};glow.Width=glow.Height=512;glow.MipLevels=glow.ArraySize=1;glow.Format=DXGI_FORMAT_R8G8B8A8_UNORM;glow.SampleDesc.Count=1;glow.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    for(int j=0;j<2;++j){
        ok&=SUCCEEDED(dev->CreateTexture2D(&glow,nullptr,&glowTextures_[j]));
        if(glowTextures_[j]){ok&=SUCCEEDED(dev->CreateRenderTargetView(glowTextures_[j],nullptr,&glowTargets_[j]));ok&=SUCCEEDED(dev->CreateShaderResourceView(glowTextures_[j],nullptr,&glowViews_[j]));}
    }
    D3D11_BUFFER_DESC buffer{};buffer.ByteWidth=kMaxVertices*sizeof(CrystalVertex);buffer.Usage=D3D11_USAGE_DYNAMIC;buffer.BindFlags=D3D11_BIND_VERTEX_BUFFER;buffer.CPUAccessFlags=D3D11_CPU_ACCESS_WRITE;
    ok&=SUCCEEDED(dev->CreateBuffer(&buffer,nullptr,&vertices_));buffer.ByteWidth=48;buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;ok&=SUCCEEDED(dev->CreateBuffer(&buffer,nullptr,&params_));
    D3D11_SAMPLER_DESC sampler{};sampler.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sampler.MaxLOD=D3D11_FLOAT32_MAX;ok&=SUCCEEDED(dev->CreateSamplerState(&sampler,&sampler_));
    D3D11_RASTERIZER_DESC raster{};raster.FillMode=D3D11_FILL_SOLID;raster.CullMode=D3D11_CULL_NONE;raster.DepthClipEnable=TRUE;raster.MultisampleEnable=TRUE;raster.ScissorEnable=TRUE;ok&=SUCCEEDED(dev->CreateRasterizerState(&raster,&raster_));
    D3D11_BLEND_DESC blend{};auto& rt=blend.RenderTarget[0];rt.BlendEnable=TRUE;rt.SrcBlend=D3D11_BLEND_SRC_ALPHA;rt.DestBlend=D3D11_BLEND_INV_SRC_ALPHA;rt.BlendOp=rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;rt.SrcBlendAlpha=D3D11_BLEND_ONE;rt.DestBlendAlpha=D3D11_BLEND_INV_SRC_ALPHA;rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
    ok&=SUCCEEDED(dev->CreateBlendState(&blend,&blend_));D3D11_DEPTH_STENCIL_DESC depth{};depth.DepthFunc=D3D11_COMPARISON_ALWAYS;ok&=SUCCEEDED(dev->CreateDepthStencilState(&depth,&depth_));
    printf("[beauty] vector mesh, animated material, Gaussian bloom: %s\n",ok?"ok":"FAILED");if(!ok)Shutdown();return ok;
}
void BeautyMaterial::Shutdown(){Release(vs_);Release(ps_);Release(glowVs_);Release(glowPs_);for(int j=0;j<2;++j){Release(glowViews_[j]);Release(glowTargets_[j]);Release(glowTextures_[j]);}Release(layout_);Release(vertices_);Release(params_);Release(sampler_);Release(raster_);Release(blend_);Release(depth_);Release(sceneView_);Release(scene_);requests_.clear();width_=height_=0;}
bool BeautyMaterial::Snapshot(ID3D11Texture2D* texture){
    D3D11_TEXTURE2D_DESC d{};texture->GetDesc(&d);
    if(width_!=d.Width||height_!=d.Height||!sceneView_){Release(sceneView_);Release(scene_);width_=d.Width;height_=d.Height;auto copy=d;copy.SampleDesc={1,0};copy.BindFlags=D3D11_BIND_SHADER_RESOURCE;copy.Usage=D3D11_USAGE_DEFAULT;copy.CPUAccessFlags=copy.MiscFlags=0;if(FAILED(device_->CreateTexture2D(&copy,nullptr,&scene_))||FAILED(device_->CreateShaderResourceView(scene_,nullptr,&sceneView_)))return false;}
    if(d.SampleDesc.Count>1)context_->ResolveSubresource(scene_,0,texture,0,d.Format);else context_->CopyResource(scene_,texture);return true;
}
void BeautyMaterial::Queue(ImDrawList* dl,std::vector<CrystalVertex>&& vertices,ImVec2 center,float radius,float time,float alpha,float reflection,float waterY,float motionTime){
    if(!ps_||vertices.empty()||alpha<.001f)return;
    const auto lo=dl->GetClipRectMin(),hi=dl->GetClipRectMax();
    requests_.push_back({this,std::move(vertices),center,radius,time,alpha,{lo.x,lo.y,hi.x,hi.y},reflection,waterY,motionTime});
    dl->AddCallback(Callback,&requests_.back());dl->AddCallback(ImDrawCallback_ResetRenderState,nullptr);
}
void BeautyMaterial::QueueFormation(ImDrawList* dl,std::vector<CrystalVertex>&& vertices,ImVec2 center,float radius,float time,float alpha,float reflection,float waterY){
    Queue(dl,std::move(vertices),center,radius,-1.f-time,alpha,reflection,waterY,time);
}
void BeautyMaterial::Callback(const ImDrawList*,const ImDrawCmd* cmd){const auto& request=*static_cast<const Request*>(cmd->UserCallbackData);request.owner->Render(request);}
bool BeautyMaterial::SetParams(const float* values){
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(context_->Map(params_,0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return false;
    memcpy(mapped.pData,values,48);context_->Unmap(params_,0);return true;
}
void BeautyMaterial::DrawGlow(const Request& r,ID3D11RenderTargetView* target,ID3D11DepthStencilView* depth){
    D3D11_VIEWPORT oldViewport{};UINT count=1;context_->RSGetViewports(&count,&oldViewport);
    D3D11_VIEWPORT viewport{0,0,512,512,0,1};context_->RSSetViewports(1,&viewport);
    const D3D11_RECT full{0,0,512,512};context_->RSSetScissorRects(1,&full);
    ID3D11ShaderResourceView* none=nullptr;context_->PSSetShaderResources(0,1,&none);
    context_->OMSetRenderTargets(1,&glowTargets_[0],nullptr);
    const float clear[]={0,0,0,0};context_->ClearRenderTargetView(glowTargets_[0],clear);
    const float scale=std::min(1.f,180.f/std::max(r.radius,1.f));
    float params[]={512,512,0.f,r.time,r.center.x,r.center.y,r.radius,scale,1,1,r.center.x-256/scale,r.center.y-256/scale};
    if(SetParams(params))context_->Draw(UINT(r.vertices.size()),0);
    context_->IASetInputLayout(nullptr);context_->VSSetShader(glowVs_,nullptr,0);context_->PSSetShader(glowPs_,nullptr,0);
    if(r.reflection>.001f){
        context_->OMSetRenderTargets(1,&target,depth);context_->RSSetViewports(1,&oldViewport);
        const D3D11_RECT clip{LONG(std::max(0.f,r.clip.x)),LONG(std::max(0.f,r.clip.y)),LONG(std::min(float(width_),r.clip.z)),LONG(std::min(float(height_),r.clip.w))};context_->RSSetScissorRects(1,&clip);
        context_->PSSetShaderResources(0,1,&glowViews_[0]);
        params[0]=float(width_);params[1]=float(height_);params[3]=r.motionTime;params[8]=r.opacity*r.reflection;params[9]=5;params[10]=r.waterY;params[11]=.22f;
        if(SetParams(params))context_->Draw(3,0);
        context_->PSSetShaderResources(0,1,&none);
        context_->RSSetViewports(1,&viewport);context_->RSSetScissorRects(1,&full);
        params[0]=params[1]=512;params[3]=r.time;params[8]=1;
    }
    context_->OMSetBlendState(nullptr,nullptr,0xffffffff);
    params[10]=params[11]=0;
    for(int pass=0;pass<2;++pass){
        context_->PSSetShaderResources(0,1,&none);
        context_->OMSetRenderTargets(1,&glowTargets_[1-pass],nullptr);
        context_->PSSetShaderResources(0,1,&glowViews_[pass]);
        params[9]=float(2+pass);
        if(SetParams(params))context_->Draw(3,0);
    }
    context_->PSSetShaderResources(0,1,&none);
    context_->OMSetRenderTargets(1,&target,depth);context_->RSSetViewports(1,&oldViewport);
    const D3D11_RECT clip{LONG(std::max(0.f,r.clip.x)),LONG(std::max(0.f,r.clip.y)),LONG(std::min(float(width_),r.clip.z)),LONG(std::min(float(height_),r.clip.w))};context_->RSSetScissorRects(1,&clip);
    params[0]=float(width_);params[1]=float(height_);params[8]=r.opacity;params[9]=4;
    context_->OMSetBlendState(blend_,nullptr,0xffffffff);
    context_->PSSetShaderResources(0,1,&glowViews_[0]);
    if(SetParams(params))context_->Draw(3,0);
    context_->PSSetShaderResources(0,1,&none);
}
void BeautyMaterial::Render(const Request& r){
    if(r.vertices.size()>kMaxVertices)return;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if(FAILED(context_->Map(vertices_,0,D3D11_MAP_WRITE_DISCARD,0,&mapped)))return;
    memcpy(mapped.pData,r.vertices.data(),r.vertices.size()*sizeof(CrystalVertex));context_->Unmap(vertices_,0);
    ID3D11RenderTargetView* target=nullptr;ID3D11DepthStencilView* depth=nullptr;context_->OMGetRenderTargets(1,&target,&depth);
    if(!target){Release(depth);return;}
    ID3D11Resource* resource=nullptr;ID3D11Texture2D* texture=nullptr;target->GetResource(&resource);resource->QueryInterface(IID_PPV_ARGS(&texture));Release(resource);
    context_->OMSetRenderTargets(0,nullptr,nullptr);bool ready=texture&&Snapshot(texture);context_->OMSetRenderTargets(1,&target,depth);Release(texture);
    if(!ready){Release(target);Release(depth);return;}
    UINT stride=sizeof(CrystalVertex),offset=0;
    context_->IASetInputLayout(layout_);context_->IASetVertexBuffers(0,1,&vertices_,&stride,&offset);context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context_->VSSetShader(vs_,nullptr,0);context_->VSSetConstantBuffers(0,1,&params_);context_->PSSetShader(ps_,nullptr,0);context_->PSSetConstantBuffers(0,1,&params_);
    context_->PSSetSamplers(0,1,&sampler_);context_->RSSetState(raster_);context_->OMSetDepthStencilState(depth_,0);context_->OMSetBlendState(blend_,nullptr,0xffffffff);
    DrawGlow(r,target,depth);Release(target);Release(depth);
    context_->IASetInputLayout(layout_);context_->VSSetShader(vs_,nullptr,0);context_->PSSetShader(ps_,nullptr,0);
    context_->PSSetShaderResources(0,1,&sceneView_);
    const float params[]={float(width_),float(height_),0.f,r.time,r.center.x,r.center.y,r.radius,1,r.opacity,0,0,0};
    if(SetParams(params))context_->Draw(UINT(r.vertices.size()),0);
    ID3D11ShaderResourceView* none=nullptr;context_->PSSetShaderResources(0,1,&none);
}
}
