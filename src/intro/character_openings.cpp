// 角色开场公共层：姿态插值、氛围层、徽记绘制与静态徽记缓存。
// 氛围层完全交给角色自带的 backdrop，不再叠加环境贴图、暗角与浮尘。
// 仅供库内部使用，宿主通过 hanabi.h 的公开接口驱动开场。
#include "characters/characters.h"
#include "intro/intro.h"
#include "intro/opening_draw.h"
#include "core/easing.h"
#include <algorithm>
#include <cmath>
#include "intro/beauty_geometry.h"
#include <cstdio>

namespace hanabi {
using namespace opening_draw;

Intro::MarkPose Intro::CharacterPose(ImVec2 o)const{
    const auto& def=CharacterOpening();const float size=def.radius,dock=HandoffK(),arc=sinf(pi*dock);
    return {{Lerp(o.x+W*.5f,dockCenter.x,dock),Lerp(o.y+H*.44f,dockCenter.y,dock)-H*.055f*arc*arc},Lerp(std::min(W,H)*size,dockRadius,dock),1};
}

void Intro::DrawCharacterAtmosphere(ImDrawList* dl,ImVec2 o){
    if(!dl||finished)return;
    dl->PushClipRect(o,{o.x+W,o.y+H},true);
    CharacterOpening().backdrop(*this,dl,o);
    dl->PopClipRect();
}

void Intro::DrawCharacterMark(ImDrawList* dl,ImVec2 o,float alpha){
    if(!dl||alpha<.001f||finished)return;
    const auto& def=CharacterOpening();
    const auto pose=CharacterPose(o);const auto p=pose.center;const float r=pose.radius,ceremony=(1-S(t,4.10f,kDockStart))*alpha;
    dl->PushClipRect(o,{o.x+W,o.y+H},true);def.scene(*this,dl,p,r,t,ceremony);
    std::vector<CrystalVertex> mesh=def.glyph(p,r,t);
    beautyMaterial.QueueFormation(dl,std::move(mesh),p,r,t,alpha,0.f,0.f);
    dl->PopClipRect();
}

void Intro::DrawStaticMark(ImDrawList* dl,ImVec2 center,float radius,float alpha){
    if(!dl||!finished||alpha<.001f)return;
    std::vector<CrystalVertex> mesh;
    if(!markMeshCache.empty()&&radius==markCacheRadius&&center.x==markCacheCenter.x&&center.y==markCacheCenter.y)mesh=markMeshCache;
    else {
        mesh=CharacterOpening().glyph(center,radius,kDuration);
        markMeshCache=mesh;markCacheCenter=center;markCacheRadius=radius;
    }
    beautyMaterial.QueueFormation(dl,std::move(mesh),center,radius,kDuration,alpha,0.f,0.f);
}
#if NANAFEY_ENABLE_OFFSCREEN_TESTS
bool CharacterIntroSelfTest(){
    bool meshOk=true,dockOk=true,finalOk=true;
    for(float t:{0.f,.5f,1.1f,1.8f,2.4f,3.2f,4.65f,6.2f}){
        const auto mesh=CharacterOpening().glyph({400,300},120,t);
        meshOk&=mesh.size()<16000&&mesh.size()%3==0;
        for(auto v:mesh)meshOk&=std::isfinite(v.x)&&std::isfinite(v.y)&&v.opacity>=0&&v.opacity<=1.00001f;
    }
    for(auto size:{ImVec2{840,544},ImVec2{1600,900},ImVec2{2560,1440}}){
        Intro intro;intro.Reset(size.x,size.y);intro.dockCenter={45,79};intro.dockRadius=16;
        for(float skip:{.1f,1.40f,2.7f,4.9f}){
            intro.Reset(size.x,size.y);intro.t=skip;intro.Skip();float previous=intro.t;
            for(int j=0;j<120;++j){intro.Update(1.f/120);dockOk&=intro.t>=previous;previous=intro.t;}
            const auto end=intro.CharacterPose({0,0});
            dockOk&=intro.finished&&std::abs(end.center.x-45)<.0001f&&std::abs(end.center.y-79)<.0001f&&std::abs(end.radius-16)<.0001f;
        }
    }
    const auto final=CharacterOpening().glyph({0,0},1,6.2f);
    for(auto v:final)finalOk&=v.opacity==1.f;
    const auto& reference=beauty::Mesh();finalOk&=final.size()==reference.size();for(size_t j=0;j<final.size();++j)finalOk&=std::abs(final[j].x-reference[j].x)<.00001f&&std::abs(final[j].y-reference[j].y)<.00001f;
    if(!meshOk||!dockOk||!finalOk)printf("character opening: mesh=%d dock=%d settled=%d vertices=%zu FAIL\n",meshOk,dockOk,finalOk,final.size());
    return meshOk&&dockOk&&finalOk;
}
#endif
}