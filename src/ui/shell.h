#pragma once
#include <unordered_map>
#include <vector>

#include "hanabi/hanabi.h"
#include "imgui.h"
#include "ui/style.h"
#include "characters/character_ui.h"
#include "ui/ui_ctx.h"

namespace hanabi {
struct Intro;
struct Value {
    float f = 0.f;
    int i = 0;
    bool b = false;
    bool on = false;
    bool textOn = false;
    char text[128]{};
};

struct Shell {
    struct DialogSpec {
        bool active=false;
        int id=-1;
        float w=0.f,h=0.f;
        const char* title=nullptr;
        const char* message=nullptr;
        const char* confirm=nullptr;
        const char* cancel=nullptr;
    };
    bool entering=true; float enterT=0.f,t=0.f;
    float W=1050,H=680,scale=1,originX=0,originY=0,screenW=1050,screenH=680,centerX=525,centerY=340;
    float pageOriginX=0,pageOriginY=0;
    const Config* config=nullptr;
    Intro* emblemIntro=nullptr;
    void* user=nullptr;
    std::unordered_map<int,Value> values;
    std::unordered_map<int,bool> dialogs;
    int navSel=0;
    bool backgroundMotion=true,particles=true,animations=true;
    float wallpaper=.82f,fontPercent=112.f;
    UiCtx cx;
    struct ScrollView {
        int id = -1;
        Rc rect;
        float contentH = 0.f;
        float maxScroll = 0.f;
        float scroll = 0.f;
    };
    static constexpr int kMaxScrollViews = 12;
    ScrollView scrollViews[kMaxScrollViews];
    Rc scrollClip[kMaxScrollViews];
    bool scrollClipOn[kMaxScrollViews];
    float scrollShift = 0.f;
    float scrollShiftStack[kMaxScrollViews]{};
    int scrollCount = 0, scrollDepth = 0;
    Smooth navPosition,nanafeyMix,wallpaperMix;
    std::vector<Smooth> pageWeight;
    float sceneMix=1.f;
    int windowAction=0;
    char toast[128]{}; float toastTime=0.f;
    DialogSpec dialogSpec;
    DialogResult dialogResult=DialogResult::None;
    int dialogResultId=-1,inputFocus=-1;
    bool dialogOpen=false;
    void Layout(float sw,float sh,float uiScale);
    int PageCount() const;
    void SyncPages();
    void ApplyFonts(ImFont* ui,ImFont* caps=nullptr);
    void Begin(float dt); void Draw(ImDrawList* dl); void ReplayEnter();
    Rc L(float x0,float y0,float x1,float y1) const {return Rc(originX+(pageOriginX+x0)*scale,originY+(pageOriginY+y0)*scale-scrollShift,originX+(pageOriginX+x1)*scale,originY+(pageOriginY+y1)*scale-scrollShift);}
    float Px(float v) const {return v*scale;}
    float Fs(float v) const {return cx.Fs(v);}
    ImVec2 LogoCenter() const {return L(45,79,45,79).a;}
    float LogoRadius() const {return Px(16);}
    Rc RectOf(int id) const {
        auto it=cx.rects.find(id);
        return it==cx.rects.end()?Rc{}:it->second;
    }
    bool& BoolAt(int id,bool def);
    int& IntAt(int id,int def);
    float& FloatAt(int id,float def);
    bool BoolOf(int id) const;
    int IntOf(int id) const;
    float FloatOf(int id) const;
    char* TextAt(int id,const char* def);
    const char* TextOf(int id) const;
    void SetText(int id,const char* value);
    void Notify(const char* message);
    void Label(float x,float y,const char* text,float size=13.5f,int tone=0);
    int IdHash(const char* name) const;
    bool Button(int id,Rc box,const char* text,bool selected=false);
    bool Textbox(int id,Rc box,const char* hint,const char* def,bool secret=false);
    void OpenDialog(int id); void CloseDialog(int id);
    DialogResult Dialog(int id,float w,float h,const char* title,const char* message,const char* confirm,const char* cancel);
    void DrawDialog();
    Rect Panel(int id,float x,float y,float w,float h,const char* title,const char* subtitle=nullptr);
    void RowToggle(int id,float x,float y,float w,const char* label,bool& value,const char* detail=nullptr);
    void Range(int id,float x,float y,float w,const char* label,float& value,float lo,float hi,const char* unit="",int precision=0);
    void DrawNanafeyUi(CharacterUiPart part,const CharacterUiArgs& args={});
    void DrawChrome(); void DrawSidebar(); void DrawPage(int page);
    void QrMatrix(Rc box,const unsigned char* cells,int side);
    void ScrollBegin(int id,Rc view,float contentH);
    void ScrollEnd();
    float ScrollOffset(int id) const;
};
}
