#include "ui/ornaments.h"
#include "ui/rose_trace_data.h"
#include "ui/style.h"
#include <cmath>
namespace hanabi::ornament {
void Droplet(ImDrawList* dl,ImVec2 p,float r,ImU32 col){
    auto q=[&](float x,float y){return ImVec2{p.x+x*r,p.y+y*r};};
    dl->AddBezierCubic(q(0,-1),q(-.15f,-.43f),q(-.85f,-.08f),q(-.62f,.48f),col,.9f);
    dl->AddBezierCubic(q(-.62f,.48f),q(-.33f,1.08f),q(.33f,1.08f),q(.62f,.48f),col,.9f);
    dl->AddBezierCubic(q(.62f,.48f),q(.85f,-.08f),q(.15f,-.43f),q(0,-1),col,.9f);
    dl->AddBezierCubic(q(-.34f,.20f),q(-.42f,.47f),q(-.20f,.66f),q(-.06f,.61f),Fade(col,.7f),.8f);
}
void Rose(ImDrawList* dl,ImVec2 p,float r,ImU32 col,float time){
    const float a=sinf(time*.4f)*.018f;
    const float ca=cosf(a),sa=sinf(a);
    auto q=[&](float x,float y){const float nx=x*.001f,ny=y*.001f;return ImVec2{p.x+(nx*ca-ny*sa)*r,p.y+(nx*sa+ny*ca)*r};};
    int off=0;
    const int cnt=int(sizeof(kRoseLens)/sizeof(kRoseLens[0]));
    for(int i=0;i<cnt;++i){
        const int n=kRoseLens[i];
        if(n<4){off+=n;continue;}
        for(int j=0;j<n;++j){
            const int i0=(j+n-1)%n;
            const int i1=j;
            const int i2=(j+1)%n;
            const int i3=(j+2)%n;
            const ImVec2 p0=q(kRosePts[(off+i0)*2],kRosePts[(off+i0)*2+1]);
            const ImVec2 p1=q(kRosePts[(off+i1)*2],kRosePts[(off+i1)*2+1]);
            const ImVec2 p2=q(kRosePts[(off+i2)*2],kRosePts[(off+i2)*2+1]);
            const ImVec2 p3=q(kRosePts[(off+i3)*2],kRosePts[(off+i3)*2+1]);
            const ImVec2 c1{p1.x+(p2.x-p0.x)/6.f,p1.y+(p2.y-p0.y)/6.f};
            const ImVec2 c2{p2.x-(p3.x-p1.x)/6.f,p2.y-(p3.y-p1.y)/6.f};
            dl->AddBezierCubic(p1,c1,c2,p2,col,.85f);
        }
        off+=n;
    }
}
}
