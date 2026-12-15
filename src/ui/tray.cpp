// HanaBi 托盘实现：系统托盘图标、窗口隐藏/恢复与 GDI+ 自绘菜单。
// 菜单沿用 HanaBi 的深蓝玻璃、圆角、青色强调与内置元黑字体。
// 仅在 HanaBi 库内部使用，启动器通过 hanabi::HideToTray 调用。

#include "ui/tray.h"

#include "assets/embedded.h"
#include "hanabi/hanabi.h"

#include <objidl.h>
#include <propidl.h>
#include <gdiplus.h>
#include <shellapi.h>
#include <windowsx.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <iterator>
#include <string>
#include <vector>

namespace hanabi::tray {
namespace {

using namespace Gdiplus;

constexpr UINT kTrayCallback = WM_APP + 0x4E;
constexpr UINT kTrayId = 1;
constexpr int kMenuWidth = 210;
constexpr int kShadow = 10;
constexpr int kHeader = 40;
constexpr int kRowTop = 44;
constexpr int kRowHeight = 33;
constexpr int kRowGap = 2;
constexpr int kPanelBottom = 6;
constexpr float kRadius = 11.f;

HWND g_owner = nullptr;
HICON g_icon = nullptr;
bool g_iconAdded = false;
bool g_hidden = false;
std::wstring g_tip;
std::wstring g_title;
std::wstring g_subtitle;
std::vector<std::wstring> g_items;
void (*g_on_item)(void*, int) = nullptr;
void* g_user = nullptr;
UINT g_taskbarCreated = 0;
ULONG_PTR g_gdiToken = 0;
bool g_gdiReady = false;
PrivateFontCollection* g_fonts = nullptr;
FontFamily* g_fontFamily = nullptr;
float g_uiScale = 1.f;

UINT DpiFor(HWND hwnd) {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    static auto get_dpi = reinterpret_cast<GetDpiForWindowFn>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    const UINT dpi = get_dpi && hwnd ? get_dpi(hwnd) : 96;
    return dpi ? dpi : 96;
}

int Px(int value, float scale) {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(value) * scale)));
}

void MakeRoundRect(GraphicsPath& path, const RectF& rect, float radius) {
    const float diameter = std::min(radius * 2.f, std::min(rect.Width, rect.Height));
    const float x = rect.X;
    const float y = rect.Y;
    const float right = rect.X + rect.Width;
    const float bottom = rect.Y + rect.Height;
    path.AddArc(x, y, diameter, diameter, 180.f, 90.f);
    path.AddArc(right - diameter, y, diameter, diameter, 270.f, 90.f);
    path.AddArc(right - diameter, bottom - diameter, diameter, diameter, 0.f, 90.f);
    path.AddArc(x, bottom - diameter, diameter, diameter, 90.f, 90.f);
    path.CloseFigure();
}

void LoadFont() {
    g_fonts = new PrivateFontCollection();
    const AssetBlob asset = LoadAsset("fonts/YuanHei-Lite-Regular.ttf");
    if (asset.Valid() && asset.size <= INT_MAX) {
        g_fonts->AddMemoryFont(asset.data, static_cast<INT>(asset.size));
    }
    const INT count = g_fonts->GetFamilyCount();
    if (count > 0) {
        FontFamily* families = new FontFamily[count];
        INT found = 0;
        if (g_fonts->GetFamilies(count, families, &found) == Ok && found > 0) {
            wchar_t name[LF_FACESIZE]{};
            if (families[0].GetFamilyName(name) == Ok && name[0] != L'\0') {
                g_fontFamily = new FontFamily(name, g_fonts);
                if (g_fontFamily->GetLastStatus() != Ok) {
                    delete g_fontFamily;
                    g_fontFamily = nullptr;
                }
            }
        }
        delete[] families;
    }
    if (g_fontFamily == nullptr) {
        g_fontFamily = new FontFamily(L"Microsoft YaHei UI");
        if (g_fontFamily->GetLastStatus() != Ok) {
            delete g_fontFamily;
            g_fontFamily = nullptr;
        }
    }
}

void FillText(Graphics& graphics, const wchar_t* text, Font& font, const RectF& rect,
              StringAlignment alignment, const Color& color) {
    SolidBrush brush(color);
    StringFormat format;
    format.SetAlignment(alignment);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetTrimming(StringTrimmingEllipsisCharacter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    graphics.DrawString(text, -1, &font, rect, &format, &brush);
}

class TrayMenu {
public:
    bool Create(HINSTANCE instance);
    void Destroy();
    bool Ready() const { return hwnd_ != nullptr; }
    void ShowMenu(HWND owner);
    void HideMenu();
    bool Visible() const { return visible_; }

private:
    static LRESULT CALLBACK Proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT HandleMessage(UINT message, WPARAM wparam, LPARAM lparam);
    void Layout(HWND owner);
    int HitRow(int x, int y) const;
    void SetHover(int row);
    void Render();
    void Paint(Graphics& graphics, float scale);

    HWND hwnd_ = nullptr;
    bool visible_ = false;
    bool tracking_ = false;
    int hover_ = -1;
    int width_ = 0;
    int height_ = 0;
    int panel_width_ = 0;
    int panel_height_ = 0;
    int shadow_ = 0;
    int row_top_ = 0;
    int row_height_ = 0;
    int row_gap_ = 0;
    int item_count_ = 0;
    float scale_ = 1.f;
};

bool TrayMenu::Create(HINSTANCE instance) {
    WNDCLASSEXW wc{sizeof(wc)};
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = Proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"HanaBiTrayMenu";
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                            L"HanaBiTrayMenu", L"", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                            instance, this);
    return hwnd_ != nullptr;
}

void TrayMenu::Destroy() {
    if (hwnd_ != nullptr) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
    visible_ = false;
    tracking_ = false;
    hover_ = -1;
}

void TrayMenu::Layout(HWND owner) {
    scale_ = g_uiScale > 0.f ? g_uiScale : std::max(1.f, static_cast<float>(DpiFor(owner)) / 96.f);
    item_count_ = static_cast<int>(g_items.size());
    panel_width_ = Px(kMenuWidth, scale_);
    panel_height_ = Px(kHeader + item_count_ * (kRowHeight + kRowGap) + kPanelBottom, scale_);
    shadow_ = Px(kShadow, scale_);
    row_top_ = Px(kRowTop, scale_);
    row_height_ = Px(kRowHeight, scale_);
    row_gap_ = Px(kRowGap, scale_);
    width_ = panel_width_ + shadow_ * 2;
    height_ = panel_height_ + shadow_ * 2;
}

void TrayMenu::ShowMenu(HWND owner) {
    if (hwnd_ == nullptr) return;
    if (visible_) {
        HideMenu();
        return;
    }

    Layout(owner);
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor);
    const RECT work = monitor.rcWork;

    int panel_x = cursor.x - panel_width_ + Px(10, scale_);
    int panel_y = cursor.y - panel_height_ - Px(10, scale_);
    if (panel_x < work.left) panel_x = work.left;
    if (panel_x + panel_width_ > work.right) panel_x = work.right - panel_width_;
    if (panel_y < work.top) panel_y = cursor.y + Px(10, scale_);
    if (panel_y + panel_height_ > work.bottom) panel_y = work.bottom - panel_height_;

    SetWindowPos(hwnd_, HWND_TOPMOST, panel_x - shadow_, panel_y - shadow_, width_, height_,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
    SetFocus(hwnd_);
    SetCapture(hwnd_);
    visible_ = true;
    tracking_ = false;
    hover_ = -1;
    Render();
}

void TrayMenu::HideMenu() {
    if (hwnd_ == nullptr || !visible_) return;
    visible_ = false;
    tracking_ = false;
    hover_ = -1;
    if (GetCapture() == hwnd_) ReleaseCapture();
    ShowWindow(hwnd_, SW_HIDE);
}

int TrayMenu::HitRow(int x, int y) const {
    const int px = x - shadow_;
    const int py = y - shadow_;
    if (px < 0 || px >= panel_width_ || py < 0 || py >= panel_height_) return -1;
    for (int row = 0; row < item_count_; ++row) {
        const int top = row_top_ + row * (row_height_ + row_gap_);
        if (py >= top && py < top + row_height_) return row;
    }
    return -1;
}

void TrayMenu::SetHover(int row) {
    if (hover_ == row) return;
    hover_ = row;
    Render();
}

LRESULT CALLBACK TrayMenu::Proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    TrayMenu* self = reinterpret_cast<TrayMenu*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = static_cast<TrayMenu*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    }
    if (self == nullptr) return DefWindowProcW(hwnd, message, wparam, lparam);
    return self->HandleMessage(message, wparam, lparam);
}

LRESULT TrayMenu::HandleMessage(UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_MOUSEMOVE: {
            const int row = HitRow(GET_X_LPARAM(lparam), GET_Y_LPARAM(lparam));
            SetHover(row);
            if (!tracking_) {
                TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, hwnd_, 0};
                TrackMouseEvent(&track);
                tracking_ = true;
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            tracking_ = false;
            SetHover(-1);
            return 0;
        case WM_LBUTTONUP: {
            const int x = GET_X_LPARAM(lparam);
            const int y = GET_Y_LPARAM(lparam);
            const int row = HitRow(x, y);
            HideMenu();
            if (row >= 0 && row < item_count_) {
                if (g_on_item != nullptr) {
                    g_on_item(g_user, row);
                } else if (row == 0) {
                    Restore();
                } else if (row == 1) {
                    hanabi::Quit();
                }
            }
            return 0;
        }
        case WM_RBUTTONUP:
            HideMenu();
            return 0;
        case WM_KEYDOWN:
            if (wparam == VK_ESCAPE) HideMenu();
            return 0;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lparam) != hwnd_) HideMenu();
            return 0;
        case WM_SETCURSOR: {
            POINT point{};
            GetCursorPos(&point);
            ScreenToClient(hwnd_, &point);
            SetCursor(LoadCursorW(nullptr, HitRow(point.x, point.y) >= 0 ? IDC_HAND : IDC_ARROW));
            return TRUE;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            ValidateRect(hwnd_, nullptr);
            return 0;
        case WM_DESTROY:
            hwnd_ = nullptr;
            visible_ = false;
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wparam, lparam);
    }
}

void TrayMenu::Render() {
    if (hwnd_ == nullptr || !visible_ || width_ <= 0 || height_ <= 0) return;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width_;
    info.bmiHeader.biHeight = -height_;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    HDC screen = GetDC(nullptr);
    HDC memory = CreateCompatibleDC(screen);
    void* pixels = nullptr;
    HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
    if (bitmap == nullptr || pixels == nullptr) {
        if (bitmap != nullptr) DeleteObject(bitmap);
        DeleteDC(memory);
        ReleaseDC(nullptr, screen);
        return;
    }

    HGDIOBJ previous = SelectObject(memory, bitmap);
    std::fill_n(static_cast<unsigned char*>(pixels), static_cast<std::size_t>(width_) * height_ * 4, 0);

    {
        Bitmap canvas(width_, height_, width_ * 4, PixelFormat32bppARGB,
                      static_cast<BYTE*>(pixels));
        Graphics graphics(&canvas);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        graphics.SetTextRenderingHint(TextRenderingHintAntiAlias);
        Paint(graphics, scale_);
    }

    auto* bytes = static_cast<unsigned char*>(pixels);
    for (int index = 0; index < width_ * height_; ++index) {
        unsigned char* pixel = bytes + static_cast<std::size_t>(index) * 4;
        const unsigned int alpha = pixel[3];
        if (alpha == 0) {
            pixel[0] = pixel[1] = pixel[2] = 0;
        } else {
            pixel[0] = static_cast<unsigned char>(pixel[0] * alpha / 255);
            pixel[1] = static_cast<unsigned char>(pixel[1] * alpha / 255);
            pixel[2] = static_cast<unsigned char>(pixel[2] * alpha / 255);
        }
    }

    RECT window{};
    GetWindowRect(hwnd_, &window);
    POINT destination{window.left, window.top};
    SIZE size{width_, height_};
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    UpdateLayeredWindow(hwnd_, screen, &destination, &size, memory, &source, 0, &blend, ULW_ALPHA);

    SelectObject(memory, previous);
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
}

void TrayMenu::Paint(Graphics& graphics, float scale) {
    const float panel_x = static_cast<float>(shadow_);
    const float panel_y = static_cast<float>(shadow_);
    const float panel_w = static_cast<float>(panel_width_);
    const float panel_h = static_cast<float>(panel_height_);
    const RectF panel(panel_x, panel_y, panel_w, panel_h);

    for (int layer = 6; layer >= 1; --layer) {
        const float spread = static_cast<float>(layer) * 2.f * scale;
        const RectF shadow(panel.X - spread, panel.Y - spread + 4.f * scale,
                           panel.Width + spread * 2.f, panel.Height + spread * 2.f);
        GraphicsPath path;
        MakeRoundRect(path, shadow, (kRadius + spread) * scale);
        SolidBrush brush(Color(static_cast<BYTE>(4 + layer * 2), 2, 6, 14));
        graphics.FillPath(&brush, &path);
    }

    GraphicsPath panel_path;
    MakeRoundRect(panel_path, panel, kRadius * scale);
    LinearGradientBrush background(PointF(panel.X, panel.Y),
                                   PointF(panel.X, panel.Y + panel.Height),
                                   Color(250, 23, 53, 84), Color(250, 16, 37, 63));
    graphics.FillPath(&background, &panel_path);

    Pen highlight(Color(24, 237, 248, 255), 1.f * scale);
    graphics.DrawPath(&highlight, &panel_path);
    Pen border(Color(64, 184, 217, 242), 1.f * scale);
    graphics.DrawPath(&border, &panel_path);
    Pen hairline(Color(38, 217, 211, 185), 1.f * scale);
    graphics.DrawLine(&hairline, panel.X + 14.f * scale, panel.Y + 1.5f * scale,
                      panel.X + panel.Width - 14.f * scale, panel.Y + 1.5f * scale);

    FontFamily fallback(L"Microsoft YaHei UI");
    FontFamily* family = g_fontFamily ? g_fontFamily : &fallback;
    Font title_font(family, 15.f * scale, FontStyleBold, UnitPixel);
    Font subtitle_font(family, 9.5f * scale, FontStyleRegular, UnitPixel);
    Font label_font(family, 13.f * scale, FontStyleRegular, UnitPixel);

    FillText(graphics, g_title.c_str(), title_font,
             RectF(panel.X + 16.f * scale, panel.Y + 5.f * scale, 110.f * scale, 20.f * scale),
             StringAlignmentNear, Color(255, 243, 249, 255));
    FillText(graphics, g_subtitle.c_str(), subtitle_font,
             RectF(panel.X + 16.f * scale, panel.Y + 24.f * scale, 150.f * scale, 12.f * scale),
             StringAlignmentNear, Color(255, 155, 183, 212));

    Pen divider(Color(28, 234, 244, 255), 1.f * scale);
    graphics.DrawLine(&divider, panel.X + 12.f * scale, panel.Y + static_cast<float>(kHeader) * scale,
                      panel.X + panel.Width - 12.f * scale,
                      panel.Y + static_cast<float>(kHeader) * scale);

    const float row_x = panel.X + 8.f * scale;
    const float row_w = panel.Width - 16.f * scale;
    for (int row = 0; row < item_count_; ++row) {
        const float row_y = panel.Y + static_cast<float>(row_top_ + row * (row_height_ + row_gap_));
        const RectF item(row_x, row_y, row_w, static_cast<float>(row_height_));
        if (hover_ == row) {
            GraphicsPath item_path;
            MakeRoundRect(item_path, item, 8.f * scale);
            SolidBrush fill(Color(42, 157, 221, 247));
            graphics.FillPath(&fill, &item_path);
            Pen item_border(Color(56, 190, 231, 252), 1.f * scale);
            graphics.DrawPath(&item_border, &item_path);
            SolidBrush marker(Color(235, 166, 226, 250));
            GraphicsPath marker_path;
            MakeRoundRect(marker_path,
                          RectF(item.X + 3.f * scale, item.Y + 10.f * scale, 3.f * scale,
                                item.Height - 20.f * scale),
                          1.5f * scale);
            graphics.FillPath(&marker, &marker_path);
        }

        const std::wstring& label = g_items[static_cast<std::size_t>(row)];
        const Color text_color = hover_ == row
                                     ? Color(255, 166, 226, 250)
                                     : Color(255, 201, 222, 243);
        FillText(graphics, label.c_str(), label_font,
                 RectF(item.X + 16.f * scale, item.Y, item.Width - 28.f * scale, item.Height),
                 StringAlignmentNear, text_color);
    }
}

TrayMenu g_menu;

bool AddIcon() {
    if (g_owner == nullptr) return false;
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = g_owner;
    data.uID = kTrayId;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = kTrayCallback;
    data.hIcon = g_icon ? g_icon : LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy_s(data.szTip, std::size(data.szTip), g_tip.c_str(), _TRUNCATE);
    if (!Shell_NotifyIconW(NIM_ADD, &data)) return false;
    g_iconAdded = true;
    return true;
}

void RemoveIcon() {
    if (g_owner == nullptr || !g_iconAdded) return;
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = g_owner;
    data.uID = kTrayId;
    Shell_NotifyIconW(NIM_DELETE, &data);
    g_iconAdded = false;
}

}

bool Init(HWND owner, HINSTANCE instance, HICON icon, const Labels& labels, float ui_scale,
          void (*on_item)(void*, int), void* user) {
    if (g_owner != nullptr) return true;
    if (owner == nullptr) return false;

    g_owner = owner;
    g_icon = icon;
    g_tip = labels.tip ? labels.tip : L"";
    g_title = labels.title ? labels.title : L"";
    g_subtitle = labels.subtitle ? labels.subtitle : L"";
    g_items.clear();
    if (labels.items != nullptr && labels.itemCount > 0) {
        g_items.assign(labels.items, labels.items + labels.itemCount);
    }
    g_on_item = on_item;
    g_user = user;
    g_uiScale = ui_scale > 0.f ? ui_scale : 1.f;

    GdiplusStartupInput input;
    if (GdiplusStartup(&g_gdiToken, &input, nullptr) != Ok) {
        g_owner = nullptr;
        return false;
    }
    g_gdiReady = true;
    LoadFont();
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    if (!g_menu.Create(instance)) {
        Shutdown();
        return false;
    }
    return true;
}

void Shutdown() {
    g_menu.Destroy();
    RemoveIcon();
    delete g_fontFamily;
    g_fontFamily = nullptr;
    delete g_fonts;
    g_fonts = nullptr;
    if (g_gdiReady) {
        GdiplusShutdown(g_gdiToken);
        g_gdiReady = false;
        g_gdiToken = 0;
    }
    g_owner = nullptr;
    g_icon = nullptr;
    g_hidden = false;
    g_tip.clear();
    g_title.clear();
    g_subtitle.clear();
    g_items.clear();
    g_on_item = nullptr;
    g_user = nullptr;
}

bool Hide() {
    if (g_owner == nullptr || !g_gdiReady || !g_menu.Ready()) return false;
    if (g_hidden) return true;
    if (!AddIcon()) return false;
    g_hidden = true;
    g_menu.HideMenu();
    ShowWindow(g_owner, SW_HIDE);
    return true;
}

bool Restore() {
    if (g_owner == nullptr) return false;
    g_menu.HideMenu();
    RemoveIcon();
    g_hidden = false;
    if (IsIconic(g_owner)) ShowWindow(g_owner, SW_RESTORE);
    else ShowWindow(g_owner, SW_SHOW);
    SetForegroundWindow(g_owner);
    return true;
}

bool IsHidden() { return g_hidden; }

void PrepareQuit() {
    g_menu.HideMenu();
    RemoveIcon();
    g_hidden = false;
}

bool HandleMessage(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam) {
    if (hwnd != g_owner) return false;
    if (message == kTrayCallback) {
        const UINT event = LOWORD(lparam);
        if (event == WM_LBUTTONUP || event == WM_LBUTTONDBLCLK) {
            Restore();
            return true;
        }
        if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
            g_menu.ShowMenu(g_owner);
            return true;
        }
        return true;
    }
    if (g_taskbarCreated != 0 && message == g_taskbarCreated) {
        if (g_hidden) {
            g_iconAdded = false;
            AddIcon();
        }
        return true;
    }
    return false;
}

}
