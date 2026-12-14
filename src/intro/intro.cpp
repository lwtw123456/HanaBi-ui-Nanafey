#include "intro/intro.h"
#include "intro/beauty_geometry.h"
#include "intro/opening_draw.h"
#include "core/easing.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cfloat>

namespace hanabi {
#if NANAFEY_ENABLE_OFFSCREEN_TESTS
bool CharacterIntroSelfTest();
#endif
namespace {
constexpr float pi=3.14159265359f,tau=pi*2.f;
using opening_draw::Window;
float S(float t,float a,float b) {
    const double x=Win(t,a,b);
    return float(x*x*x*(x*(x*6.-15.)+10.));
}
ImU32 Color(uint32_t rgb,float a=1.f) {
    return IM_COL32((rgb>>16)&255,(rgb>>8)&255,rgb&255,int(Clamp01(a)*255.f+.5f));
}
}
void Intro::Reset(float w,float h) {
    t=0;finished=false;skipped=false;skipElapsed=0;W=std::max(w,1.f);H=std::max(h,1.f);
}
void Intro::Skip(){if(finished||skipped)return;skipped=true;skipStart=t;skipElapsed=0;}
void Intro::Update(float dt) {
    if(finished)return;dt=std::clamp(dt,0.f,.20f);
    if(skipped){
        const float duration=std::min(.9f,kDuration-skipStart);
        skipElapsed+=dt;
        t=std::min(kDuration,skipStart+skipElapsed+(kDuration-skipStart-duration)*S(skipElapsed,0,duration));
        finished=t>=kDuration;
    }
    else{t=std::min(kDuration,t+dt);finished=t>=kDuration;}
}
float Intro::Opacity()const{return 1.f-S(t,kDockStart,5.55f);}
float Intro::HandoffK()const{return S(t,kDockStart,kDuration);}
float Intro::Progress()const{return Clamp01(t/kDuration);}
void Intro::Draw(ImDrawList* dl,ImVec2 o) {
    if(!dl||finished)return;
    DrawCharacterAtmosphere(dl,o);
}
#if NANAFEY_ENABLE_OFFSCREEN_TESTS
bool IntroSelfTest(char* out,int cap) {
    bool ok=beauty::SelfTest()&&CharacterIntroSelfTest();
    for(float at:{.2f,1.8f,3.8f,5.4f}) {
        Intro test;test.Reset(1600,900);
        for(int i=0;i<int(at*120);++i)test.Update(1.f/120);
        test.Skip();float previous=test.HandoffK();
        for(int i=0;i<140;++i){test.Update(1.f/120);const float a=test.HandoffK();ok&=a>=previous-.00001f;previous=a;}
        ok&=test.finished;
    }
    for(ImVec2 size:{ImVec2(840,544),ImVec2(1050,680),ImVec2(1600,900)}) {
        Intro test;test.Reset(size.x,size.y);
        const float scale=std::min(size.x/1050.f,size.y/680.f);
        test.dockCenter={45.f*scale,79.f*scale};test.dockRadius=16.f*scale;
        float previousX=size.x*.5f,previousRadius=std::min(size.x,size.y)*.215f;
        for(int i=0;i<=240;++i) {
            test.t=Lerp(Intro::kDockStart,Intro::kDuration,i/240.f);
            const auto pose=test.CharacterPose({0,0});
            ok&=std::isfinite(pose.center.x)&&std::isfinite(pose.center.y);
            ok&=pose.center.x<=previousX+.0001f&&pose.radius<=previousRadius+.0001f;
            previousX=pose.center.x;previousRadius=pose.radius;
        }
        const auto end=test.CharacterPose({0,0});
        test.finished=true;
        const auto settled=test.CharacterPose({0,0});
        ok&=std::abs(end.center.x-test.dockCenter.x)<.0001f&&std::abs(end.center.y-test.dockCenter.y)<.0001f;
        ok&=std::abs(end.radius-test.dockRadius)<.0001f&&settled.radius==end.radius;
    }
    const float eps=.0001f;
    ok&=std::abs(S(eps,0,1)/eps)<.001f;
    ok&=std::abs((1.f-S(1.f-eps,0,1))/eps)<.01f;
    snprintf(out,cap,"intro %.2fs beauty mesh=%zu skip<=900ms dock continuous %s",
             Intro::kDuration,beauty::Mesh().size(),ok?"PASS":"FAIL");
    return ok;
}
#endif
}




















