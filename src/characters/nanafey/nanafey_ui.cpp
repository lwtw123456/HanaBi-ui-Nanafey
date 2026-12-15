#include "ui/shell.h"
#include "ui/paint.h"
#include "ui/ornaments.h"
#include "core/easing.h"
#include "intro/intro.h"
#include <algorithm>
#include <cmath>

namespace hanabi {
void Shell::DrawNanafeyUi(CharacterUiPart part,const CharacterUiArgs& args) {
    using namespace ornament;
    constexpr float pi=3.14159265359f;
    const auto Clamp=[](float v){return std::clamp(v,0.f,1.f);};
    switch(part) {
    case CharacterUiPart::Chrome: {
        auto* dl=cx.dl; const float g=sceneMix;
        Rose(dl,L(W-70,H-80,0,0).a,Px(32),IM_COL32(195,222,241,int(90*g)),t);
        for(int j=0;j<3;++j)dl->AddBezierCubic(L(W-270,H-35-j*10,0,0).a,L(W-160,H-10-j*12,0,0).a,L(W-170,H-90-j*12,0,0).a,L(W-25,H-56-j*8,0,0).a,IM_COL32(164,213,243,int(24*g)),Px(.7f));
        break;
    }
    case CharacterUiPart::WindowControl: {
        auto* dl=cx.dl; const float g=sceneMix; const Rc r=args.box; const float hover=args.hover; const int i=args.index; const ImVec2 p=r.c(); const float z=Px(4.5f); ImU32 col=cx.C(cx.sk.text2);
        const auto inset=r.In(Px(7),Px(5));
        paint::Fill(dl,inset.a,inset.b,Px(7),IM_COL32(18,42,78,int((125+hover*70)*g)));
        paint::Stroke(dl,inset.a,inset.b,Px(7),IM_COL32(191,221,244,int((85+hover*110)*g)),Px(.8f));
        const ImU32 silver=IM_COL32(224,233,228,int((135+hover*90)*g));
        dl->AddBezierCubic({p.x-Px(11),p.y-Px(8)},{p.x-Px(3),p.y-Px(12)},{p.x+Px(3),p.y-Px(12)},{p.x+Px(11),p.y-Px(8)},silver,Px(.7f));
        col=Fade(paint::MixI(cx.C(cx.sk.accent),i==2?IM_COL32(251,186,207,255):IM_COL32(240,253,255,255),hover),g);
        if(i==0){dl->AddBezierCubic({p.x-z,p.y},{p.x-z*.3f,p.y+Px(1.4f)},{p.x+z*.3f,p.y+Px(1.4f)},{p.x+z,p.y},col,Px(1.2f));dl->AddCircleFilled({p.x,p.y+Px(4.2f)},Px(.7f),silver);}
        if(i==1){dl->AddRect({p.x-z,p.y-z},{p.x+z,p.y+z},col,Px(1.6f),0,Px(1.1f));dl->AddLine({p.x-z*.5f,p.y-z-Px(2)},{p.x+z*.5f,p.y-z-Px(2)},silver,Px(.8f));}
        if(i==2){dl->AddLine({p.x-z,p.y-z},{p.x+z,p.y+z},col,Px(1.2f));dl->AddLine({p.x-z,p.y+z},{p.x+z,p.y-z},col,Px(1.2f));}
        break;
    }
    case CharacterUiPart::Nav: {
        auto* dl=cx.dl; const float g=sceneMix; const Rc mark=args.box;
        Droplet(dl,L(140,mark.c().y/scale,0,0).a,Px(7.5f),Fade(cx.C(cx.sk.accent),.55f*g));
        break;
    }
    case CharacterUiPart::Sidebar: {
        if(!emblemIntro)break;
        emblemIntro->DrawStaticMark(cx.dl,LogoCenter(),LogoRadius(),sceneMix);
        break;
    }
    }
}
}
