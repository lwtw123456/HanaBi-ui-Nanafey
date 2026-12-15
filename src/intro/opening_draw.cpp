#include "characters/characters.h"
#include "intro/intro.h"
#include "intro/opening_draw.h"
#include "core/easing.h"
#include <algorithm>
#include <cmath>

namespace hanabi::opening_draw {
float S(float t,float a,float b){const float u=Clamp01((t-a)/(b-a));return Clamp01(u*u*u*(u*(u*6-15)+10));}
float Window(float t,float a,float b,float c,float d){return S(t,a,b)*(1-S(t,c,d));}
float Hash(int i){uint32_t x=uint32_t(i)*747796405u+2891336453u;x=((x>>((x>>28)+4))^x)*277803737u;return float((x>>22^x)&0xffffff)/16777216.f;}
ImU32 C(unsigned rgb,float a){return IM_COL32(rgb>>16&255,rgb>>8&255,rgb&255,int(Clamp01(a)*255+.5f));}
ImVec2 P(ImVec2 c,float r,float x,float y){return {c.x+r*x,c.y+r*y};}
void Halo(ImDrawList* dl,ImVec2 p,float rx,float ry,unsigned rgb,float alpha){
    if(alpha<.002f||rx<.1f||ry<.1f)return;
    constexpr int n=64;const auto uv=ImGui::GetFontTexUvWhitePixel();const auto base=dl->_VtxCurrentIdx;
    dl->PrimReserve(n*3,n+1);dl->PrimWriteVtx(p,uv,C(rgb,alpha));
    for(int j=0;j<n;++j){const float a=j*tau/n;dl->PrimWriteVtx({p.x+cosf(a)*rx,p.y+sinf(a)*ry},uv,C(rgb,0));}
    for(int j=0;j<n;++j)for(auto i:{base,base+1+j,base+1+(j+1)%n})dl->PrimWriteIdx(ImDrawIdx(i));
}
void Halo(ImDrawList* dl,ImVec2 p,float r,unsigned rgb,float alpha){Halo(dl,p,r,r,rgb,alpha);}
void Star(ImDrawList* dl,ImVec2 p,float r,unsigned rgb,float a,float rotation){
    Halo(dl,p,r*3,rgb,a*.15f);
    ImVec2 v[8];for(int j=0;j<8;++j){const float angle=j*tau/8+rotation,d=j%2?r*.17f:r;v[j]={p.x+cosf(angle)*d,p.y+sinf(angle)*d};}
    for(int j=0;j<8;++j)dl->AddTriangleFilled(p,v[j],v[(j+1)%8],C(rgb,a));
}
ImVec2 Bezier(ImVec2 a,ImVec2 b,ImVec2 c,ImVec2 d,float t){const float u=1-t;return {a.x*u*u*u+3*b.x*u*u*t+3*c.x*u*t*t+d.x*t*t*t,a.y*u*u*u+3*b.y*u*u*t+3*c.y*u*t*t+d.y*t*t*t};}
void Ribbon(ImDrawList* dl,ImVec2 a,ImVec2 b,ImVec2 c,ImVec2 d,float width,unsigned rgb,float alpha){
    if(alpha<.002f)return;constexpr int n=72;const auto uv=ImGui::GetFontTexUvWhitePixel();
    const auto base=dl->_VtxCurrentIdx;dl->PrimReserve(n*12,(n+1)*3);
    for(int j=0;j<=n;++j){const float u=j/float(n);const auto p=Bezier(a,b,c,d,u),q=Bezier(a,b,c,d,std::min(.99999f,u+.0001f));
        const float dx=q.x-p.x,dy=q.y-p.y,len=std::max(.001f,std::hypot(dx,dy)),k=powf(std::max(0.f,sinf(u*pi)),.7f);
        for(int side=-1;side<=1;++side)dl->PrimWriteVtx({p.x-dy/len*width*side*k,p.y+dx/len*width*side*k},uv,C(rgb,side?0:alpha*k));
    }
    for(int j=0;j<n;++j)for(int k=0;k<2;++k){const auto v=base+j*3+k;for(auto i:{v,v+1,v+3,v+1,v+4,v+3})dl->PrimWriteIdx(ImDrawIdx(i));}
}

}
