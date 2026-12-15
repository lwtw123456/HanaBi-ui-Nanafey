// HanaBi 托盘内部接口：系统托盘图标、隐藏/恢复主窗口与自绘菜单。
// 仅在 HanaBi 库内部使用，不对启动器暴露实现细节。

#pragma once

#include <windows.h>

#include <string>

namespace hanabi::tray {

struct Labels {
    const wchar_t* tip = nullptr;
    const wchar_t* title = nullptr;
    const wchar_t* subtitle = nullptr;
    const std::wstring* items = nullptr;
    int itemCount = 0;
};

bool Init(HWND owner, HINSTANCE instance, HICON icon, const Labels& labels, float ui_scale,
          void (*on_item)(void*, int), void* user);

void Shutdown();

bool Hide();

bool Restore();

bool IsHidden();

void PrepareQuit();

bool HandleMessage(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam);

}
