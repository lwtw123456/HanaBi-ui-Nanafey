// Nanafey 开场：虹彩浮梦。气泡聚合、破裂弧光与原徽记出场衔接，背景直接沿用宿主壁纸。
// 仅替换娜娜巫专属场景，原 Beauty 徽记几何、上升曲线与显现条件保持原样。
// 全部特效由 Intro::t 驱动，无新贴图、无新增 DX11 Shader 依赖。
#include "characters/characters.h"
#include "intro/intro.h"
#include "intro/opening_draw.h"
#include "core/easing.h"
#include "intro/beauty_geometry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace hanabi::nanafey {
using namespace opening_draw;
namespace {

constexpr float kPop = 3.06f;
constexpr float kCrest = 3.28f;
constexpr unsigned kAqua = 0xA9E8F5;
constexpr unsigned kMist = 0xC9EEFB;
constexpr unsigned kIce = 0xEAF7FF;
constexpr unsigned kWhite = 0xF5FFFF;

struct Rgb { float r,g,b; };
Rgb R(unsigned c) { return {float((c>>16)&255),float((c>>8)&255),float(c&255)}; }
Rgb Mix(Rgb a,Rgb b,float k) {
    return {a.r+(b.r-a.r)*k,a.g+(b.g-a.g)*k,a.b+(b.b-a.b)*k};
}
unsigned Pack(Rgb c) {
    auto byte=[](float v){return unsigned(std::clamp(v,0.f,255.f)+.5f);};
    return (byte(c.r)<<16)|(byte(c.g)<<8)|byte(c.b);
}
float Bell(float x) {return std::exp(-x*x);}
float MixF(float a,float b,float u) {return a+(b-a)*u;}

unsigned Film(float angle,float t,float phase) {
    const float x=angle + t*.38f + phase;
    constexpr unsigned stops[]={0x8FD4F5,0xAFE4FA,0xD8F1FE,0x9BD8F0};
    const float u=(x/tau-std::floor(x/tau))*4.f;
    const int i=std::min(3,int(u));
    const float f=u-i,k=f*f*(3.f-2.f*f);
    return Pack(Mix(R(stops[i]),R(stops[(i+1)%4]),k));
}

void Bubble(ImDrawList* dl,ImVec2 p,float r,float t,float a,float phase,bool hero=false) {
    if(a<.004f || r<.7f) return;
    const int n=hero?80:(r>22.f?40:24);
    constexpr int bands=7;
    constexpr std::array<float,bands+1> rr={0.f,.44f,.72f,.88f,.945f,.977f,.995f,1.015f};
    constexpr std::array<float,bands+1> aa={.018f,.025f,.050f,.095f,.24f,.68f,.30f,0.f};
    const float wobble=.018f*std::sin(t*2.65f+phase);
    const float rx=r*(1+wobble),ry=r*(1-wobble);
    const auto uv=ImGui::GetFontTexUvWhitePixel();
    dl->PrimReserve(bands*n*6,(bands+1)*(n+1));
    const unsigned base=dl->_VtxCurrentIdx;
    for(int k=0;k<=bands;++k) {
        for(int j=0;j<=n;++j) {
            const float q=tau*float(j%n)/n;
            const float sx=std::cos(q),sy=std::sin(q);
            const float d=rr[k]*(1+.006f*std::sin(3*q+t*1.4f+phase));
            const float light=.62f+.38f*Bell((std::cos(q+2.25f)-1.f)/.48f);
            const float ir=.5f+.5f*std::sin(q*2.f+t*.42f+phase);
            const unsigned col=Pack(Mix(R(Film(q,t,phase)),R(kWhite),.06f+.18f*ir));
            dl->PrimWriteVtx({p.x+rx*d*sx,p.y+ry*d*sy},uv,C(col,a*aa[k]*light));
        }
    }
    for(int k=0;k<bands;++k) for(int j=0;j<n;++j) {
        const unsigned i=base+k*(n+1)+j;
        for(unsigned ix:{i,i+1,i+unsigned(n+1),i+1,i+unsigned(n+2),i+unsigned(n+1)})
            dl->PrimWriteIdx(ImDrawIdx(ix));
    }
    auto highlight=[&](float start,float span,float radius,float width,unsigned col,float opacity) {
        constexpr int m=24;
        dl->PrimReserve(m*6,(m+1)*2);
        const unsigned b=dl->_VtxCurrentIdx;
        for(int i=0;i<=m;++i) {
            const float u=float(i)/m,q=start+span*u;
            const float k=std::sin(pi*u),w=width*std::max(0.f,k);
            const float alpha=a*opacity*std::max(0.f,k);
            for(int side:{-1,1}) {
                const float d=radius+w*side;
                dl->PrimWriteVtx({p.x+rx*d*std::cos(q),p.y+ry*d*std::sin(q)},uv,C(col,alpha));
            }
        }
        for(int i=0;i<m;++i) {
            const unsigned v=b+i*2;
            for(unsigned ix:{v,v+1,v+2,v+1,v+3,v+2}) dl->PrimWriteIdx(ImDrawIdx(ix));
        }
    };
    highlight(3.66f+.04f*std::sin(t+phase),.94f,.86f,hero?.014f:.022f,kWhite,.88f);
    highlight(.68f,.57f,.90f,.010f,kMist,.40f);
    if(hero) {
        Halo(dl,{p.x-rx*.49f,p.y-ry*.57f},r*.17f,r*.08f,kWhite,a*.10f);
    }
}

void Orbit(ImDrawList* dl,ImVec2 p,float r,float t,float a,int lane) {
    if(a<.004f||r<1.f)return;
    constexpr int n=64;
    const float tilt=lane?-.31f:.29f;
    const float co=std::cos(tilt),si=std::sin(tilt);
    const float start=t*(lane?-.85f:.92f)+lane*2.4f;
    const float span=lane?2.45f:2.9f;
    const auto uv=ImGui::GetFontTexUvWhitePixel();
    dl->PrimReserve(n*12,(n+1)*3);
    const unsigned base=dl->_VtxCurrentIdx;
    for(int i=0;i<=n;++i) {
        const float u=float(i)/n,q=start+u*span;
        const float taper=std::pow(std::max(0.f,std::sin(pi*u)),1.2f);
        const float x=std::cos(q)*r*(1.42f+.045f*std::sin(q*3.f+t*.85f));
        const float y=r*(std::sin(q)*(lane?.56f:.64f)+.105f*std::sin(q*2.f+t*1.2f+lane));
        const float nx=std::cos(q),ny=std::sin(q);
        const float w=r*(lane?.026f:.043f)*taper;
        const unsigned col=Pack(Mix(R(Film(q,t,lane*2.f)),R(lane?kMist:kAqua),.35f));
        for(int j=-1;j<=1;++j) {
            const float xx=x+nx*w*j,yy=y+ny*w*j;
            dl->PrimWriteVtx({p.x+xx*co-yy*si,p.y+xx*si+yy*co},uv,C(col,j?0.f:a*taper));
        }
    }
    for(int i=0;i<n;++i)for(int j=0;j<2;++j) {
        const unsigned v=base+i*3+j;
        for(unsigned ix:{v,v+1,v+3,v+1,v+4,v+3})dl->PrimWriteIdx(ImDrawIdx(ix));
    }
}

void AmbientBubbles(ImDrawList* dl,ImVec2 o,float W,float H,float t,float a) {
    if(a<.004f)return;
    const float s=std::min(W,H);
    const float life=a*(.30f+.70f*S(t,0.f,.72f))*(1-S(t,4.12f,Intro::kDockStart));
    for(int j=0;j<15;++j) {
        const float u=std::fmod(Hash(j+401)+t*(.035f+.022f*Hash(j+77)),1.f);
        const float x=Hash(j+124)*.43f + (j%2?.57f:0.f);
        const float y=1.11f-1.22f*u;
        const float r=s*(.013f+.041f*Hash(j+211));
        const ImVec2 p={o.x+W*x+s*.022f*std::sin(t*.95f+j*1.7f),o.y+H*y};
        const float edge=S(u,0.f,.11f)*(1-S(u,.89f,1.f));
        const float dx=(p.x-o.x-W*.5f)/s,dy=(p.y-o.y-H*.44f)/s;
        const float offCentre=S(dx*dx+dy*dy,.08f,.19f);
        Bubble(dl,p,r,t,life*edge*(.24f+.36f*Hash(j+501))*(.18f+.82f*offCentre),j*1.81f);
    }
    for(int j=0;j<7;++j) {
        const float x=(j%2?.67f:.12f)+Hash(j+861)*.21f;
        const float y=.13f+.68f*Hash(j+988);
        const float twinkle=Bell((std::sin(t*.9f+j*1.8f)-1.f)/.46f);
        Star(dl,{o.x+W*x,o.y+H*y},s*(.004f+.003f*Hash(j+715)),j%2?kIce:kWhite,life*twinkle*.55f,0.f);
    }
}

void PopWave(ImDrawList* dl,ImVec2 p,float r,float t,float a) {
    const float u=S(t,kPop,4.18f);
    const float life=a*Window(t,kPop,kCrest,3.48f,4.18f);
    if(life<.004f)return;
    const float waveR=r*(1.13f+.78f*u);
    const float rx=waveR,ry=waveR*.83f;
    for(int arc=0;arc<3;++arc) {
        constexpr int n=36;
        ImVec2 pts[n+1];
        const float start=arc*tau/3.f+t*.18f;
        for(int j=0;j<=n;++j){const float q=start+float(j)/n*1.55f;pts[j]={p.x+rx*std::cos(q),p.y+ry*std::sin(q)};}
        dl->AddPolyline(pts,n+1,C(Film(start,t,0.f),life*.55f),ImDrawFlags_None,std::max(.7f,r*.009f*(1-u*.6f)));
    }
    for(int i=0;i<16;++i) {
        const float birth=kPop+.18f*Hash(i+936);
        if(t<birth)continue;
        const float age=t-birth;
        const float q=i*tau/16.f+(Hash(i+800)-.5f)*.24f;
        const float travel=1.14f+(1-std::exp(-age*1.65f))*(.28f+.48f*Hash(i+809));
        const ImVec2 b=P(p,r,std::cos(q)*travel,std::sin(q)*travel*.87f-.15f*age);
        const float opacity=a*S(age,0.f,.12f)*(1-S(age,.30f,1.02f));
        const float size=r*(.016f+.035f*Hash(i+850))*(1-.40f*S(age,.1f,1.02f));
        if(i%4==0)Star(dl,b,size*1.35f,i%8?kIce:kWhite,opacity*.82f,0.f);
        else Bubble(dl,b,size,t,opacity*.75f,i*.8f);
    }
}

}

void DrawScene(Intro&,ImDrawList* dl,ImVec2 p,float r,float t,float a) {
    if(!dl||a<.004f||r<1.f)return;
    const float rise=S(t,.18f,2.35f);
    const float inflate=S(t,.20f,2.66f);
    const float pop=S(t,kPop,3.46f);
    const float shell=Window(t,.10f,.62f,kPop,3.46f)*a;
    const float pulse=Bell((t-kCrest)/.31f);
    const ImVec2 centre=P(p,r,0.f,MixF(.98f,0.f,rise));
    const float radius=r*MixF(.15f,1.27f,inflate)*(1+.065f*pop);

    for(int j=0;j<7;++j) {
        const float start=.17f+j*.075f,end=1.36f+j*.145f;
        const float k=S(t,start,end);
        const float angle=j*tau/7.f+.32f+t*.62f*(1-k);
        const float dist=MixF(1.92f+.20f*Hash(j+721),radius/r*.94f,k);
        const ImVec2 q=P(centre,r,std::cos(angle)*dist,std::sin(angle)*dist*.78f);
        const float life=Window(t,start,start+.25f,end-.12f,end+.14f)*a;
        Bubble(dl,q,r*(.065f+.045f*Hash(j+922))*(1-.45f*k),t,life*.82f,j*1.77f);
    }

    const float ribbon=Window(t,.62f,1.55f,2.94f,3.60f)*a;
    Orbit(dl,centre,r*MixF(.54f,1.f,inflate),t,ribbon*.37f,1);
    Halo(dl,centre,radius*1.48f,radius*1.38f,kAqua,shell*.095f);
    Bubble(dl,centre,radius,t,shell,0.f,true);
    Orbit(dl,centre,r*MixF(.56f,1.f,inflate),t,ribbon*.57f,0);

    const float veil=Window(t,.98f,1.35f,2.22f,2.94f)*a;
    if(veil>.004f) {
        const auto q=P(p,r,0.f,1.08f);
        Halo(dl,q,r*.94f,r*.10f,kAqua,veil*.13f);
        Ribbon(dl,P(q,r,-.83f,0.f),P(q,r,-.38f,.12f),P(q,r,.38f,.12f),P(q,r,.83f,0.f),r*.027f,kMist,veil*.34f);
    }

    PopWave(dl,p,r,t,a);
    Halo(dl,p,r*1.64f,r*1.46f,kAqua,a*pulse*.18f);
    const float glint=Window(t,3.45f,3.67f,3.87f,4.12f)*a;
    const float q=MixF(3.8f,5.45f,S(t,3.45f,4.12f));
    Star(dl,P(p,r,1.13f*std::cos(q),.94f*std::sin(q)),r*.048f,kIce,glint*.74f,0.f);
}

std::vector<CrystalVertex> BuildGlyph(ImVec2 p,float r,float t){
    std::vector<CrystalVertex> mesh;
    mesh.reserve(beauty::Mesh().size());
    // 圆环到 2.66s 才完全张开，徽记在此之后才开始浮现，避免"抢跑"。
    const float rise=S(t,2.64f,3.18f);
    for(auto v:beauty::Mesh()){
        const float y=v.y+(1-rise)*1.92f,x=v.x+sinf(v.y*6-t*3)*.065f*(1-rise);
        const float show=(1-S(y,1.02f,1.14f))*S(t,2.66f,2.98f);
        mesh.push_back({p.x+x*r,p.y+y*r,v.nx,v.ny,v.edge,v.x,v.y,.5f,show,v.travel,0});
    }
    return mesh;
}

void DrawBackdrop(Intro& intro,ImDrawList* dl,ImVec2 o) {
    if(!dl)return;
    // 与上游 HanaBi-ui-Genshin 的 DrawElectroAtmosphere 对齐：暗幕是固定的四角渐变
    // （.94/.91/.84/.94），只在归位阶段淡出，不随时间变亮，也不叠加侧边压暗。
    const float fade=1-S(intro.t,Intro::kDockStart,5.60f);
    if(fade<.004f)return;
    const ImVec2 hi{o.x+intro.W,o.y+intro.H};
    dl->AddRectFilledMultiColor(o,hi,
        C(0x07121E,.94f*fade),C(0x0A1A28,.91f*fade),C(0x0F2536,.84f*fade),C(0x081420,.94f*fade));
    AmbientBubbles(dl,o,intro.W,intro.H,intro.t,fade);
}

CharacterOpeningDef OpeningInfo() {
    return {.215f,DrawScene,BuildGlyph,DrawBackdrop};
}
}