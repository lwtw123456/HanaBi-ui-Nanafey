#include "ui/shell.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include "core/easing.h"
#include "imgui_internal.h"
#include "ui/paint.h"
#include "ui/widgets.h"

namespace hanabi {
int VtxBegin(ImDrawList* dl) { return dl->VtxBuffer.Size; }
void VtxApply(ImDrawList* dl,int start,ImVec2 pivot,float scale,ImVec2 shift,float alpha) {
    alpha=std::clamp(alpha,0.f,1.f);
    for(int i=start;i<dl->VtxBuffer.Size;i++) {
        auto& vertex=dl->VtxBuffer[i];
        vertex.pos.x=pivot.x+(vertex.pos.x-pivot.x)*scale+shift.x;
        vertex.pos.y=pivot.y+(vertex.pos.y-pivot.y)*scale+shift.y;
        const int a=int(((vertex.col>>IM_COL32_A_SHIFT)&255)*alpha+.5f);
        vertex.col=(vertex.col&~IM_COL32_A_MASK)|(ImU32(a)<<IM_COL32_A_SHIFT);
    }
}
namespace {
constexpr float pi=3.14159265359f;
constexpr float kTextBoost=1.08f;
constexpr int kWindowControlId=-1000;
constexpr int kNavControlId=-2000;
constexpr int kDialogConfirmId=-3000;
constexpr int kDialogCancelId=-3001;
static_assert(static_cast<int>(PageIcon::Key)==paint::ICON_KEY,"PageIcon must match paint::Icon.");
float Clamp(float v){return std::clamp(v,0.f,1.f);}

}
bool& Shell::BoolAt(int id,bool def){if(id<0){static bool dummy=false;dummy=def;return dummy;}Value& v=values[id];if(!v.on){v.b=def;v.on=true;}return v.b;}
int& Shell::IntAt(int id,int def){if(id<0){static int dummy=0;dummy=def;return dummy;}Value& v=values[id];if(!v.on){v.i=def;v.on=true;}return v.i;}
float& Shell::FloatAt(int id,float def){if(id<0){static float dummy=0.f;dummy=def;return dummy;}Value& v=values[id];if(!v.on){v.f=def;v.on=true;}return v.f;}
bool Shell::BoolOf(int id) const{auto it=values.find(id);return it!=values.end()&&it->second.on&&it->second.b;}
int Shell::IntOf(int id) const{auto it=values.find(id);return it!=values.end()&&it->second.on?it->second.i:0;}
float Shell::FloatOf(int id) const{auto it=values.find(id);return it!=values.end()&&it->second.on?it->second.f:0.f;}
char* Shell::TextAt(int id,const char* def){
    static char dummy[128]{};
    if(id<0){snprintf(dummy,sizeof(dummy),"%s",def?def:"");return dummy;}
    Value& v=values[id];
    if(!v.textOn){snprintf(v.text,sizeof(v.text),"%s",def?def:"");v.textOn=true;}
    return v.text;
}
const char* Shell::TextOf(int id) const{
    auto it=values.find(id);
    return it!=values.end()&&it->second.textOn?it->second.text:"";
}
void Shell::SetText(int id,const char* value){
    char* text=TextAt(id,"");
    snprintf(text,128,"%s",value?value:"");
}
void Shell::ApplyFonts(ImFont* ui,ImFont* caps) {
    cx.fUi=cx.fSm=cx.fXs=cx.fLg=cx.fXl=ui;cx.fCaps=caps?caps:ui;
}
void Shell::Layout(float sw,float sh,float uiScale) {
    screenW=sw;screenH=sh;
    scale=std::max(.1f,std::min({uiScale,sw/980.f,sh/650.f}));
    W=sw/scale;H=sh/scale;originX=originY=0;centerX=sw*.5f;centerY=sh*.5f;pageOriginX=pageOriginY=0.f;
    cx.sc=scale;
    SyncPages();
}
int Shell::PageCount() const{return config?config->pageCount:0;}
void Shell::SyncPages(){
    const int count=PageCount();
    if(static_cast<int>(pageWeight.size())!=count)
        pageWeight.assign(static_cast<std::size_t>(count),Smooth{});
    navSel=count>0?std::clamp(navSel,0,count-1):0;
}
void Shell::ReplayEnter() {
    SyncPages();
    entering=true;enterT=0;
    for(int i=0;i<PageCount();i++)pageWeight[i].Snap(navSel==i?1.f:0.f);
    navPosition.Snap(float(navSel));nanafeyMix.Snap(1.f);wallpaperMix.Snap(wallpaper);
    cx.pool.clear();
    cx.rects.clear();
    cx.activeId=UiCtx::kNoId;
    CloseSelect(cx);
}
void Shell::Begin(float dt) {
    SyncPages();
    cx.dt=std::clamp(dt,0.f,.05f);t+=cx.dt;cx.t=t;
    fontPercent=std::clamp(fontPercent,100.f,125.f);
    const int pages=PageCount();
    navSel=pages>0?std::clamp(navSel,0,pages-1):0;
    cx.textScale=fontPercent*.01f*kTextBoost;
    enterT+=cx.dt;entering=enterT<.85f;
    for(int i=0;i<pages;i++) {pageWeight[i].Target(navSel==i?1.f:0.f);if(animations)pageWeight[i].Update(cx.dt,springs::S_CRIT);else pageWeight[i].Snap(navSel==i?1.f:0.f);}
    navPosition.Target(float(navSel));navPosition.Update(cx.dt,springs::S_UI);
    nanafeyMix.Target(1.f);nanafeyMix.Update(cx.dt,springs::S_CRIT);sceneMix=Clamp(nanafeyMix.V(1));
    wallpaperMix.Target(wallpaper);wallpaperMix.Update(cx.dt,springs::S_CRIT);
    toastTime=std::max(0.f,toastTime-cx.dt);
}
void Shell::Notify(const char* message){snprintf(toast,sizeof(toast),"%s",message);toastTime=2.8f;}
void Shell::Label(float x,float y,const char* text,float size,int tone){
    paint::Text(cx.dl,cx.fUi,Fs(size),L(x,y,x,y).a,cx.C(tone==0?cx.sk.text:(tone==1?cx.sk.text2:cx.sk.text3)),text);
}
int Shell::IdHash(const char* name) const {
    unsigned h=2166136261u;
    if(name)for(const unsigned char* p=reinterpret_cast<const unsigned char*>(name);*p;++p){h^=*p;h*=16777619u;}
    return int(h&0x3fffffffu);
}
bool Shell::Button(int id,Rc r,const char* text,bool selected) {
    auto& st=cx.St(id);bool hit=cx.Claim(id,r);bool active=cx.IsActive(id)&&cx.down;
    st.hov.Target(cx.Hover(r)?1.f:0.f);st.hov.Update(cx.dt);st.prs.Target(active?1.f:0.f);st.prs.Update(cx.dt,springs::S_SNAP);
    st.act.Target(selected?1.f:0.f);st.act.Update(cx.dt);
    float hv=st.hov.V(),sel=Clamp(st.act.V()),pv=st.prs.V();
    Rc box=r.In(Px(.7f)*pv);
    paint::Fill(cx.dl,box.a,box.b,Px(9),paint::MixI(cx.C(cx.sk.field0),cx.C(cx.sk.accentSoft),Clamp(sel+hv*.25f)));
    paint::Stroke(cx.dl,box.a,box.b,Px(9),paint::MixI(cx.C(cx.sk.fieldStroke),Fade(cx.C(cx.sk.accent),.65f),Clamp(sel+hv*.25f)),1);
    paint::TextC(cx.dl,cx.fUi,Fs(12.5f),box.c(),cx.C(selected?cx.sk.accent:cx.sk.text2),text);
    if(cx.Hover(r))ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return hit;
}
bool Shell::Textbox(int id,Rc box,const char* hint,const char* def,bool secret) {
    if(id<0||box.w()<=1.f||box.h()<=1.f)return false;
    cx.rects[id]=box;
    char* text=TextAt(id,def);
    const float page_alpha=(navSel>=0&&navSel<static_cast<int>(pageWeight.size()))?pageWeight[navSel].V(0.f):1.f;
    const bool usable=cx.interactive&&!dialogOpen&&!entering&&page_alpha>=.999f&&cx.HitClipHas(cx.mouse)&&cx.openSelectId==UiCtx::kNoId;
    bool active=false,changed=false;
    if(usable){
        const float fs=Fs(12.5f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,0.f);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,ImVec2(0,0));
        ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_FrameBg,IM_COL32(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_FrameBgHovered,IM_COL32(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_FrameBgActive,IM_COL32(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_Text,cx.C(cx.sk.text));
        ImGui::PushStyleColor(ImGuiCol_TextDisabled,cx.C(cx.sk.text3));
        ImGui::PushStyleColor(ImGuiCol_TextSelectedBg,Fade(cx.C(cx.sk.accent),.26f));
        ImGui::PushStyleColor(ImGuiCol_Border,IM_COL32(0,0,0,0));
        ImGui::SetNextWindowPos(box.a);
        ImGui::SetNextWindowSize(box.size());
        char win[64];
        snprintf(win,sizeof(win),"##hanabi_textbox_%d",id);
        bool opened=ImGui::Begin(win,nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoBackground|
                ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNav|
                ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoBringToFrontOnFocus|
                ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse);
        if(opened){
            ImGui::PushFont(cx.fSm,fs);
            const float fh=ImGui::GetFontSize();
            const float padY=std::max(0.f,(box.h()-fh)*.5f);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,ImVec2(Px(12),padY));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0.f);
            ImGui::SetCursorScreenPos(box.a);
            ImGui::SetNextItemWidth(box.w());
            char buf[128];
            snprintf(buf,sizeof(buf),"%s",text);
            const bool edited=ImGui::InputTextWithHint("##value",hint?hint:"",buf,sizeof(buf),secret?ImGuiInputTextFlags_Password:0);
            active=ImGui::IsItemActive();
            if(edited){snprintf(text,128,"%s",buf);changed=true;}
            ImGui::PopStyleVar(2);
            ImGui::PopFont();
        }
        ImGui::End();
        ImGui::PopStyleColor(8);
        ImGui::PopStyleVar(4);
    }
    if(active)inputFocus=id;
    else if(inputFocus==id){ImGui::ClearActiveID();inputFocus=-1;}
    const bool hover=cx.Hover(box);
    const bool focus=active||inputFocus==id;
    const float rad=Px(10);
    const ImU32 accent=cx.C(cx.sk.accent);
    const ImU32 fill0=focus?paint::MixI(cx.C(cx.sk.field0),cx.C(cx.sk.accentSoft),.55f):
        (hover?paint::MixI(cx.C(cx.sk.field0),cx.C(cx.sk.accentSoft),.28f):cx.C(cx.sk.field0));
    const ImU32 fill1=focus?paint::MixI(cx.C(cx.sk.field1),cx.C(cx.sk.accentSoft),.45f):
        (hover?paint::MixI(cx.C(cx.sk.field1),cx.C(cx.sk.accentSoft),.20f):cx.C(cx.sk.field1));
    paint::Shadow(cx.dl,box.a,box.b,rad,Fade(cx.C(cx.sk.shadow),.12f),Px(2),Px(8),.5f);
    paint::FillGrad(cx.dl,box.a,box.b,rad,fill0,fill1);
    const ImU32 edge=focus?accent:(hover?Fade(accent,.55f):cx.C(cx.sk.fieldStroke));
    paint::Stroke(cx.dl,box.a,box.b,rad,edge,1);
    if(focus)paint::GlowEllipse(cx.dl,box.c(),box.w()*.52f,box.h()*.72f,Fade(accent,.12f),3);
    if(!usable){
        char masked[128];
        const char* shown=hint?hint:"";
        if(text[0]){
            if(secret){
                size_t n=std::strlen(text);
                if(n>=sizeof(masked))n=sizeof(masked)-1;
                memset(masked,'*',n);masked[n]='\0';shown=masked;
            }else shown=text;
        }
        if(shown&&shown[0])paint::TextClip(cx.dl,cx.fSm,Fs(12.5f),ImVec2(box.a.x+Px(12),box.c().y+Px(.5f)),
            box.w()-Px(24),cx.C(text[0]?cx.sk.text:cx.sk.text3),shown);
    }
    if(hover&&!focus)ImGui::SetMouseCursor(ImGuiMouseCursor_TextInput);
    return changed;
}
void Shell::OpenDialog(int id){
    if(id<0)return;
    dialogs[id]=true;
    if(ImGui::GetActiveID()!=0)ImGui::ClearActiveID();
    inputFocus=-1;
    CloseSelect(cx);
}
void Shell::CloseDialog(int id){
    if(id<0)return;
    dialogs[id]=false;
    if(dialogSpec.id==id)dialogSpec.active=false;
    dialogOpen=false;
}
DialogResult Shell::Dialog(int id,float w,float h,const char* title,const char* message,const char* confirm,const char* cancel){
    if(dialogResultId==id){
        const DialogResult result=dialogResult;
        dialogResult=DialogResult::None;
        dialogResultId=-1;
        return result;
    }
    auto it=dialogs.find(id);
    if(id<0||it==dialogs.end()||!it->second)return DialogResult::None;
    if(!dialogOpen&&!cx.interactive)return DialogResult::None;
    dialogSpec={true,id,w,h,title,message,confirm,cancel};
    dialogOpen=true;
    return DialogResult::None;
}
void Shell::DrawDialog(){
    if(!dialogSpec.active)return;
    const float savedPageOriginX=pageOriginX,savedPageOriginY=pageOriginY;
    pageOriginX=pageOriginY=0.f;
    ImDrawList* prev=cx.dl;
    cx.dl=ImGui::GetForegroundDrawList();
    auto* dl=cx.dl;
    const DialogSpec& s=dialogSpec;
    paint::Fill(dl,L(0,0,W,H).a,L(0,0,W,H).b,0,paint::SetA(cx.C(cx.sk.scrim),128));
    const float x=(W-s.w)*.5f,y=(H-s.h)*.5f;
    Panel(s.id,x,y,s.w,s.h,s.title?s.title:"");
    const ImVec2 bodyPos=L(x+22,y+57,0,0).a;
    const float bodyW=Px(s.w-44);
    dl->PushClipRect(L(x+22,y+57,0,0).a,L(x+s.w-22,y+s.h-70,0,0).a,true);
    dl->AddText(cx.fSm,Fs(12.5f),bodyPos,cx.C(cx.sk.text2),s.message?s.message:"",nullptr,bodyW);
    dl->PopClipRect();
    dl->AddLine(L(x+22,y+s.h-58,0,0).a,L(x+s.w-22,y+s.h-58,0,0).a,Fade(cx.C(cx.sk.divider),.8f),1);
    const float bw=96.f,bh=30.f,gap=10.f;
    bool hasConfirm=s.confirm&&s.confirm[0];
    bool hasCancel=s.cancel&&s.cancel[0];
    Rc confirmBox=L(x+s.w-22-bw,y+s.h-22-bh,x+s.w-22,y+s.h-22);
    Rc cancelBox=L(x+s.w-22-bw*2-gap,y+s.h-22-bh,x+s.w-22-bw-gap,y+s.h-22);
    if(!hasConfirm)cancelBox=L(x+s.w-22-bw,y+s.h-22-bh,x+s.w-22,y+s.h-22);
    if(hasConfirm&&Button(kDialogConfirmId,confirmBox,s.confirm,true)){
        dialogResult=DialogResult::Confirm;dialogResultId=s.id;CloseDialog(s.id);
    }
    if(hasCancel&&Button(kDialogCancelId,cancelBox,s.cancel,false)){
        dialogResult=DialogResult::Cancel;dialogResultId=s.id;CloseDialog(s.id);
    }
    pageOriginX=savedPageOriginX;pageOriginY=savedPageOriginY;
    cx.dl=prev;
}
Rect Shell::Panel(int id,float x,float y,float w,float h,const char* title,const char* sub) {
    Card(cx,id,L(x,y,x+w,y+h),false);
    if(sceneMix>.001f) {

        auto* dl=cx.dl;
        const float end=x+std::min(w-38.f,112.f);
        dl->AddBezierCubic(L(x+20,y+1,0,0).a,L(x+48,y+1,0,0).a,
            L(end-16,y+4,0,0).a,L(end,y+1,0,0).a,
            Fade(cx.C(cx.sk.accent),.26f*sceneMix),Px(.8f));
        dl->AddCircleFilled(L(x+w-14,y+14,0,0).a,Px(1.3f),IM_COL32(209,178,126,int(100*sceneMix)),12);
    }
    Label(x+20,y+18,title,15);
    if(sub)Label(x+20,y+41,sub,11.5f,2);
    const float body_y=y+(sub?62.f:54.f);
    return Rect{x+20.f,body_y,std::max(0.f,w-40.f),std::max(0.f,h-(body_y-y)-20.f)};
}
void Shell::RowToggle(int id,float x,float y,float w,const char* label,bool& value,const char* detail) {
    Label(x,y+(detail?0:3),label,13,1);if(detail)Label(x,y+21,detail,10.5f,2);
    Toggle(cx,id,L(x+w-38,y+3,x+w,y+24),value);
}
void Shell::Range(int id,float x,float y,float w,const char* label,float& value,float lo,float hi,const char* unit,int precision) {
    Slider(cx,id,L(x,y,x+w,y+20),L(x,y+30,x+w,y+34),value,lo,hi,label,unit,precision);
}
void Shell::DrawChrome() {
    auto* dl=cx.dl;

    paint::FillGrad(dl,L(0,0,W,H).a,L(0,0,W,H).b,0,cx.C(cx.sk.win0),cx.C(cx.sk.win1));
    ImU32 dark=IM_COL32(6,16,32,64),clear=dark&~IM_COL32_A_MASK;
    dl->AddRectFilledMultiColor(L(176,0,176,0).a,L(W,0,W,H).b,dark,clear,clear,dark);
    DrawNanafeyUi(CharacterUiPart::Chrome);

    for(int i=0;i<3;i++) {
        Rc r=L(W-132+i*44,0,W-88+i*44,38);
        auto& s=cx.St(kWindowControlId+i);s.hov.Target(cx.Hover(r)?1.f:0.f);s.hov.Update(cx.dt);
        const float hover=Clamp(s.hov.V());
        DrawNanafeyUi(CharacterUiPart::WindowControl,{r,hover,i});
        if(cx.Claim(kWindowControlId+i,r))windowAction=i+1;
        if(cx.Hover(r))ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    dl->AddLine(L(176,H-30,176,H-30).a,L(W,H-30,W,H-30).a,cx.C(cx.sk.divider));
    Label(204,H-22,config->footerLeft,9,2);
    Label(W-155,H-22,config->footerRight,10,2);
}
void Shell::DrawSidebar() {
    auto* dl=cx.dl;
    paint::FillGrad(dl,L(0,0,176,H).a,L(0,0,176,H).b,0,cx.C(cx.sk.sidebar0),cx.C(cx.sk.sidebar1));
    dl->AddLine(L(176,46,176,46).a,L(176,H-20,176,H-20).a,cx.C(cx.sk.divider));
    Label(78,59,config->sidebarName,23);Label(79,87,config->sidebarSignature,10.5f,2);
    const int pages=PageCount();
    if(pages<=0)return;
    const float nav_top=125.f;
    const float pitch=std::min(54.f,std::max(1.f,(H-30.f-nav_top)/float(pages)));
    const float item_h=std::min(46.f,std::max(1.f,pitch-2.f));
    const float mark_y=nav_top+navPosition.V()*pitch;
    Rc mark=L(14,mark_y,162,mark_y+item_h);
    paint::Fill(dl,mark.a,mark.b,Px(11),cx.C(cx.sk.accentSoft));
    dl->AddLine(L(15,mark.a.y/scale+item_h*.26f,15,mark.a.y/scale+item_h*.26f).a,
                L(15,mark.a.y/scale+item_h*.70f,15,mark.a.y/scale+item_h*.70f).a,cx.C(cx.sk.accent),Px(2));
    DrawNanafeyUi(CharacterUiPart::Nav,{mark});
    for(int i=0;i<pages;i++) {
        Rc r=L(14,nav_top+float(i)*pitch,162,nav_top+float(i)*pitch+item_h);auto& s=cx.St(kNavControlId+i);
        bool over=cx.Hover(r);s.hov.Target(over?1.f:0.f);s.hov.Update(cx.dt);
        paint::Fill(dl,r.a,r.b,Px(11),Fade(cx.C(cx.sk.field0),s.hov.V()*.8f));
        ImU32 col=cx.C(navSel==i?cx.sk.accent:cx.sk.text2);
        const int icon=std::clamp(static_cast<int>(config->pages[i].icon),0,static_cast<int>(paint::ICON_KEY));
        const float icon_y=nav_top+float(i)*pitch+item_h*.5f;
        paint::DrawIcon(dl,icon,L(36,icon_y,36,icon_y).a,Px(17),col,Px(1.4f));
        Label(57.f,nav_top+float(i)*pitch+item_h*.26f,config->pages[i].title,14,navSel==i?0:1);
        if(cx.Claim(kNavControlId+i,r)){navSel=i;}
        if(over)ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    DrawNanafeyUi(CharacterUiPart::Sidebar);
}
void Shell::QrMatrix(Rc box,const unsigned char* cells,int side) {
    if(cells==nullptr||side<=0)return;
    auto* dl=cx.dl;
    const float pad=Px(9);
    paint::Fill(dl,box.a,box.b,Px(10),IM_COL32(244,245,249,255));
    paint::Stroke(dl,box.a,box.b,Px(10),cx.C(cx.sk.cardStroke),1);
    const int total=side+4;
    const float cell=std::min((box.w()-pad*2)/float(total),(box.h()-pad*2)/float(total));
    const float x0=box.c().x-cell*float(total)*.5f,y0=box.c().y-cell*float(total)*.5f;
    const ImU32 ink=IM_COL32(16,18,26,255);
    for(int y=0;y<side;y++)for(int x=0;x<side;x++) {
        if(!cells[y*side+x])continue;
        const ImVec2 a(x0+float(x+2)*cell,y0+float(y+2)*cell);
        const ImVec2 b(a.x+cell,a.y+cell);
        dl->AddRectFilled(a,b,ink);
    }
}
void Shell::ScrollBegin(int id,Rc view,float contentH) {
    if(id<0)return;
    WState& st=cx.St(id);
    const float maxScroll=std::max(0.f,contentH-view.h());
    st.scroll=std::clamp(st.scroll,0.f,maxScroll);
    const float parentShift=scrollShift;
    if(scrollDepth<kMaxScrollViews) {
        scrollClip[scrollDepth]=cx.hitClip;
        scrollClipOn[scrollDepth]=cx.hitClipOn;
        scrollShiftStack[scrollDepth]=parentShift;
    }
    scrollShift=parentShift+st.scroll;
    cx.hitClip=cx.hitClipOn?cx.hitClip.Clip(view):view;
    cx.hitClipOn=true;
    cx.dl->PushClipRect(view.a,view.b,true);
    if(scrollDepth<kMaxScrollViews) {
        ScrollView& v=scrollViews[scrollDepth];
        v.id=id;v.rect=view;v.contentH=contentH;v.maxScroll=maxScroll;v.scroll=st.scroll;
        if(scrollCount<scrollDepth+1)scrollCount=scrollDepth+1;
    }
    ++scrollDepth;
}
void Shell::ScrollEnd() {
    if(scrollDepth<=0)return;
    const int idx=scrollDepth-1;
    const bool recorded=idx<kMaxScrollViews;
    const ScrollView v=recorded?scrollViews[idx]:ScrollView{};
    --scrollDepth;
    if(recorded) {
        cx.hitClip=scrollClip[idx];
        cx.hitClipOn=scrollClipOn[idx];
        scrollShift=scrollShiftStack[idx];
    } else {
        scrollShift=0.f;
    }
    cx.dl->PopClipRect();
    if(!recorded||v.maxScroll<=0.f)return;
    auto* dl=cx.dl;
    const float bar_w=Px(3),bar_x=v.rect.b.x-bar_w-Px(4);
    const float top=v.rect.a.y+Px(4),bottom=v.rect.b.y-Px(4);
    paint::Fill(dl,ImVec2(bar_x,top),ImVec2(bar_x+bar_w,bottom),bar_w*.5f,Fade(cx.C(cx.sk.text3),.16f));
    const float frac=v.rect.h()/v.contentH;
    const float thumb=std::max(Px(22),(bottom-top)*frac);
    const float travel=bottom-top-thumb;
    const float y=top+(v.maxScroll>0.f?travel*(v.scroll/v.maxScroll):0.f);
    paint::Fill(dl,ImVec2(bar_x,y),ImVec2(bar_x+bar_w,y+thumb),bar_w*.5f,Fade(cx.C(cx.sk.accent),.62f));
}
float Shell::ScrollOffset(int id) const {
    if(id<0)return 0.f;
    return cx.StOf(id).scroll;
}
void Shell::DrawPage(int page) {
    if(!config||!config->pages||page<0||page>=config->pageCount)return;
    const Page& p=config->pages[page];
    Label(204,57,p.title,29);
    float titleWidth=paint::TextSize(cx.fUi,Fs(29),p.title).x/scale;
    paint::TextTracked(cx.dl,cx.fCaps,Fs(9.5f),L(204+titleWidth+16,70,0,0).a,cx.C(cx.sk.text3),p.caption,Px(1.5f));
    Label(205,100,p.description,12,1);
    Ui ui(*this);
    if(config->layout){
        const Rect content{0.f,0.f,W-232.f,H-184.f};
        pageOriginX=204.f;pageOriginY=136.f;
        config->layout(ui,page,content);
        pageOriginX=pageOriginY=0.f;
    }
}
void Shell::Draw(ImDrawList* dl) {
    cx.dl=dl;auto& io=ImGui::GetIO();cx.mouse=io.MousePos;cx.screenW=io.DisplaySize.x;cx.screenH=io.DisplaySize.y;cx.down=ImGui::IsMouseDown(0);cx.pressed=ImGui::IsMouseClicked(0);cx.released=ImGui::IsMouseReleased(0);cx.hotId=-1;cx.selectSeen=false;
    cx.wheel=io.MouseWheel;scrollCount=0;scrollDepth=0;scrollShift=0.f;cx.hitClipOn=false;cx.hitClip=Rc{};
    if(cx.pressed&&inputFocus>=0&&!RectOf(inputFocus).Has(cx.mouse)){ImGui::ClearActiveID();inputFocus=-1;}
    if(cx.pressed)cx.activeId=UiCtx::kNoId;
    cx.sk=Style();
    cx.interactive=!dialogOpen;
    int base=VtxBegin(dl);DrawChrome();DrawSidebar();

    const int pages=PageCount();
    for(int i=0;i<pages;i++) {
        float a=Clamp(pageWeight[i].V(navSel==i?1.f:0.f));if(a<.002f)continue;
        cx.interactive=!dialogOpen&&i==navSel&&a>.65f;
        dl->PushClipRect(L(185,43,0,0).a,L(W-12,H-32,0,0).a,true);
        int mark=VtxBegin(dl);DrawPage(i);
        VtxApply(dl,mark,L(204,136,W-28,H-48).c(),1,ImVec2(0,Px(10)*(1-a)),a);
        dl->PopClipRect();
    }
    cx.interactive=true;
    if(!dialogOpen&&cx.openSelectId==UiCtx::kNoId&&cx.wheel!=0.f){
        for(int i=scrollCount-1;i>=0;--i){
            const ScrollView& v=scrollViews[i];
            if(!v.rect.Has(cx.mouse)||v.maxScroll<=0.f)continue;
            WState& st=cx.St(v.id);
            st.scroll=std::clamp(st.scroll-cx.wheel*Px(46),0.f,v.maxScroll);
            break;
        }
    }
    if(cx.openSelectId!=UiCtx::kNoId){
        if(dialogOpen||entering)CloseSelect(cx);
        else SelectOverlay(cx);
    }
    if(dialogSpec.active)DrawDialog();
    if(!cx.down)cx.activeId=UiCtx::kNoId;
    if(toastTime>0){
        float alpha=std::min(Clamp((2.8f-toastTime)/.15f),Clamp(toastTime/.25f));
        int mark=VtxBegin(dl);Rc r=L(W*.5f-140,H-77,W*.5f+140,H-38);
        paint::Shadow(dl,r.a,r.b,Px(12),cx.C(cx.sk.shadow),Px(4),Px(12),.5f);
        paint::Fill(dl,r.a,r.b,Px(12),paint::MixI(cx.C(cx.sk.sidebar0),cx.C(cx.sk.text),.06f));
        paint::Stroke(dl,r.a,r.b,Px(12),cx.C(cx.sk.cardStroke),1);
        paint::TextC(dl,cx.fUi,Fs(12.5f),r.c(),cx.C(cx.sk.text),toast);
        VtxApply(dl,mark,r.c(),1,ImVec2(0,Px(5)*(1-alpha)),alpha);
    }
    if(entering){float k=Ease(E_PAGE,Clamp(enterT/.8f));VtxApply(dl,base,L(0,0,W,H).c(),1,ImVec2(0,Px(12)*(1-k)),k);}
}
int Ui::id(const char* name) const{return shell_->IdHash(name);}
void Ui::label(float x,float y,const char* text,float size,Tone tone){shell_->Label(x,y,text,size,int(tone));}
Rect Ui::panel(int id,Rect r,const char* title,const char* subtitle){return shell_->Panel(id,r.x,r.y,r.w,r.h,title,subtitle);}
void Ui::toggle(int id,Rect r,bool def){if(id<0)return;Toggle(shell_->cx,id,shell_->L(r.x,r.y,r.Right(),r.Bottom()),shell_->BoolAt(id,def));}
void Ui::rowToggle(int id,float x,float y,float width,const char* label,bool def,const char* detail){if(id<0)return;shell_->RowToggle(id,x,y,width,label,shell_->BoolAt(id,def),detail);}
void Ui::slider(int id,float x,float y,float width,const char* label,float lo,float hi,const char* unit,int precision,float def){if(id<0)return;shell_->Range(id,x,y,width,label,shell_->FloatAt(id,def),lo,hi,unit,precision);}
void Ui::segment(int id,Rect r,int def,const char* const* items,int count){if(id<0)return;Segment(shell_->cx,id,shell_->L(r.x,r.y,r.Right(),r.Bottom()),shell_->IntAt(id,def),items,count);}
void Ui::select(int id,Rect r,int def,const char* const* items,int count){if(id<0)return;Select(shell_->cx,id,shell_->L(r.x,r.y,r.Right(),r.Bottom()),shell_->IntAt(id,def),items,count);}
bool Ui::button(int id,Rect r,const char* text,bool selected){if(id<0)return false;return shell_->Button(id,shell_->L(r.x,r.y,r.Right(),r.Bottom()),text,selected);}
bool Ui::textbox(int id,Rect r,const char* hint,const char* def,bool secret){if(id<0)return false;return shell_->Textbox(id,shell_->L(r.x,r.y,r.Right(),r.Bottom()),hint,def,secret);}
const char* Ui::text(int id) const{if(id<0)return "";return shell_->TextOf(id);}
void Ui::setText(int id,const char* value){if(id<0)return;shell_->SetText(id,value);}
void Ui::openDialog(int id){if(id<0)return;shell_->OpenDialog(id);}
void Ui::closeDialog(int id){if(id<0)return;shell_->CloseDialog(id);}
DialogResult Ui::dialog(int id,float width,float height,const char* title,const char* message,const char* confirmText,const char* cancelText){
    if(id<0)return DialogResult::None;
    return shell_->Dialog(id,width,height,title,message,confirmText,cancelText);
}
void Ui::separator(float x,float y,float width){auto* dl=shell_->cx.dl;ImU32 col=Fade(shell_->cx.C(shell_->cx.sk.divider),.65f);dl->AddLine(shell_->L(x,y,x,y).a,shell_->L(x+width,y,x+width,y).a,col);}
void Ui::qrMatrix(Rect r,const unsigned char* cells,int side){shell_->QrMatrix(shell_->L(r.x,r.y,r.Right(),r.Bottom()),cells,side);}
void Ui::scrollArea(int id,Rect r,float contentH){if(id<0)return;shell_->ScrollBegin(id,shell_->L(r.x,r.y,r.Right(),r.Bottom()),shell_->Px(contentH));}
void Ui::scrollEnd(){shell_->ScrollEnd();}
float Ui::scrollOffset(int id) const{if(id<0)return 0.f;return shell_->ScrollOffset(id)/shell_->scale;}
bool Ui::toggleValue(int id) const{if(id<0)return false;return shell_->BoolOf(id);}
void Ui::setToggle(int id,bool value){if(id<0)return;shell_->BoolAt(id,false)=value;}
float Ui::sliderValue(int id) const{if(id<0)return 0.f;return shell_->FloatOf(id);}
void Ui::setSlider(int id,float value){if(id<0)return;shell_->FloatAt(id,0.f)=value;}
int Ui::segmentValue(int id) const{if(id<0)return 0;return shell_->IntOf(id);}
void Ui::setSegment(int id,int value){if(id<0)return;shell_->IntAt(id,0)=value;}
int Ui::selectValue(int id) const{if(id<0)return 0;return shell_->IntOf(id);}
void Ui::setSelect(int id,int value){if(id<0)return;shell_->IntAt(id,0)=value;}
bool Ui::selectOpen(int id) const{return id>=0&&shell_->cx.openSelectId==id;}
bool Ui::textEditing(int id) const{return id>=0&&shell_->inputFocus==id;}
int Ui::page() const{return shell_->navSel;}
int Ui::pageCount() const{return shell_->PageCount();}
void Ui::goToPage(int index){
    const int count=shell_->PageCount();
    if(index<0||index>=count)return;
    CloseSelect(shell_->cx);
    shell_->navSel=index;
}
void* Ui::user() const{return shell_->user;}
void Ui::notify(const char* message){shell_->Notify(message);}
}
