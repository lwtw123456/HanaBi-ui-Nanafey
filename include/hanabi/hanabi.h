#pragma once

namespace hanabi {

struct Rect {
    float x = 0.f, y = 0.f, w = 0.f, h = 0.f;
    float Right() const { return x + w; }
    float Bottom() const { return y + h; }
};

enum Tone { ToneText = 0, ToneText2 = 1, ToneText3 = 2 };

struct Shell;

enum class DialogResult { None = 0, Confirm = 1, Cancel = 2 };

enum class PageIcon {
    Eye = 0,
    Tune,
    Grid,
    Palette,
    Check,
    Chevron,
    Bolt,
    Clock,
    Shield,
    Dot,
    Key,
};

struct TrayConfig {
    const char* title = nullptr;
    const char* subtitle = nullptr;
    const char* const* items = nullptr;
    int itemCount = 0;
    void (*onItem)(void* user, int index) = nullptr;
};

class Ui {
public:
    int id(const char* name) const;
    void label(float x, float y, const char* text, float size, Tone tone = ToneText);
    Rect panel(int id, Rect rect, const char* title, const char* subtitle = nullptr);
    void toggle(int id, Rect rect, bool defaultValue);
    void rowToggle(int id, float x, float y, float width, const char* label, bool defaultValue,
                   const char* detail = nullptr);
    void slider(int id, float x, float y, float width, const char* label, float lo, float hi,
                const char* unit, int precision, float defaultValue);
    void segment(int id, Rect rect, int defaultValue, const char* const* items, int count);
    void select(int id, Rect rect, int defaultValue, const char* const* items, int count);
    bool button(int id, Rect rect, const char* text, bool selected = false);
    bool textbox(int id, Rect rect, const char* hint = nullptr, const char* defaultValue = "",
                 bool secret = false);
    const char* text(int id) const;
    void setText(int id, const char* value);
    void openDialog(int id);
    void closeDialog(int id);
    DialogResult dialog(int id, float width, float height, const char* title, const char* message,
                        const char* confirmText = "确定", const char* cancelText = "取消");
    void separator(float x, float y, float width);
    void qrMatrix(Rect rect, const unsigned char* cells, int side);
    void scrollArea(int id, Rect rect, float contentHeight);
    void scrollEnd();
    float scrollOffset(int id) const;
    bool toggleValue(int id) const;
    void setToggle(int id, bool value);
    float sliderValue(int id) const;
    void setSlider(int id, float value);
    int segmentValue(int id) const;
    void setSegment(int id, int value);
    int selectValue(int id) const;
    void setSelect(int id, int value);
    bool selectOpen(int id) const;
    bool textEditing(int id) const;
    int page() const;
    int pageCount() const;
    void goToPage(int index);
    void* user() const;
    void notify(const char* message);

private:
    friend struct Shell;
    explicit Ui(Shell& shell) : shell_(&shell) {}
    Shell* shell_ = nullptr;
};

struct Page {
    const char* title = "";
    const char* caption = "";
    const char* description = "";
    PageIcon icon = PageIcon::Dot;
};

struct Config {
    const char* windowTitle = nullptr;
    const char* sidebarName = nullptr;
    const char* sidebarSignature = nullptr;
    const char* footerLeft = nullptr;
    const char* footerRight = nullptr;
    const Page* pages = nullptr;
    int pageCount = 0;
    void* user = nullptr;
    void (*layout)(Ui&, int page, Rect content) = nullptr;
    TrayConfig tray{};
    float fontPercent = 112.f;
    float wallpaper = .82f;
    bool backgroundMotion = true;
    bool particles = true;
    bool animations = true;
    bool skipOpening = false;
    void (*onCloseRequest)(void* user) = nullptr;
    void* windowIcon = nullptr;
};

int Run(const Config& config);

void Quit();

bool HideToTray();

bool IsTrayHidden();

bool Activate();

}
