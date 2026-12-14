# HanaBi-ui-Nanafey

基于 Dear ImGui 的 Windows 桌面 UI 库，为娜娜巫（Nanafey）主题定制：固定侧栏、自绘标题栏、开场动画、系统托盘、亚克力质感控件，开箱即用。

> 本项目修改自 [wj5403293/HanaBi-ui-Genshin](https://github.com/wj5403293/HanaBi-ui-Genshin)：移除了部分控件，新增了部分控件，修复了若干问题，主题改造为娜娜巫（Nanafey），并完成库化改造——对外只暴露 `include/hanabi/hanabi.h` 一个头文件。

## 环境要求

- Windows 10 / 11
- MSVC（Visual Studio 2022，C++20）
- CMake 3.24+

## 引入

将仓库放入宿主工程的第三方目录，然后：

```cmake
add_executable(YourApp WIN32 src/main.cpp)

add_subdirectory(third_party/HanaBi-ui-Nanafey)
target_link_libraries(YourApp PRIVATE HanaBi-ui-Nanafey)

nanafey_attach_resources(YourApp)
```

## 快速开始

```cpp
#include <windows.h>
#include "hanabi/hanabi.h"

void Layout(hanabi::Ui& ui, int page, hanabi::Rect content) {
    const hanabi::Rect body = ui.panel(ui.id("main"), {content.x, content.y, 480.f, 260.f},
                                       "常规设置", "GENERAL");
    ui.rowToggle(ui.id("auto-start"), body.x, body.y, body.w, "开机自动启动", true);
    ui.slider(ui.id("volume"), body.x, body.y + 48.f, body.w, "音量", 0.f, 100.f, "%", 0, 60.f);

    if (ui.button(ui.id("save"), {body.x, body.y + 96.f, 140.f, 34.f}, "保存"))
        ui.notify("设置已保存");
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    static const hanabi::Page pages[] = {
        {"概览", "OVERVIEW", "页面副标题。", hanabi::PageIcon::Eye},
        {"设置", "SETTINGS", "常用选项。", hanabi::PageIcon::Tune},
    };

    hanabi::Config config;
    config.windowTitle = "My App";
    config.sidebarName = "MyApp";
    config.sidebarSignature = "DESKTOP";
    config.footerLeft = "My App";
    config.footerRight = "v1.0";
    config.pages = pages;
    config.pageCount = 2;
    config.layout = Layout;

    return hanabi::Run(config);
}
```

## 主要接口

| 接口 | 说明 |
| --- | --- |
| `hanabi::Run(const Config&)` | 创建窗口并进入消息循环，退出时返回 |
| `hanabi::Quit()` | 退出应用 |
| `hanabi::Activate()` / `HideToTray()` / `IsTrayHidden()` | 唤醒窗口 / 隐藏到托盘 / 查询托盘状态 |
| `Ui::id(name)` | 由名称生成稳定的控件 id，跨帧、跨页面保持状态 |
| `Ui::panel(...)` | 卡片容器，返回已扣除内边距的内容区矩形 |
| `ui.<widget>(id, ...)` | 绘制控件，状态按 id 自动保存 |
| `Ui::openDialog` / `Ui::dialog` | 打开对话框并在每帧提交，返回 `Confirm` / `Cancel` |
| `Config::onCloseRequest` | 拦截关闭请求，自行决定退出流程 |
| `Config::tray` | 托盘标题、菜单项与回调 |

其余 `Config` 字段（`wallpaper`、`backgroundMotion`、`particles`、`animations`、`fontPercent`、`skipOpening`、`windowIcon` 等）见 `include/hanabi/hanabi.h`。

## 目录结构

```
include/hanabi/hanabi.h   公开接口
src/                      实现（core / gfx / ui / intro / characters / assets）
resources/                字体与贴图源文件，构建时打包进 resources.dll
third_party/imgui/        Dear ImGui
CMakeLists.txt
```

## 第三方

- [Dear ImGui](https://github.com/ocornut/imgui)（MIT License）
- 字体：YuanHei Lite，由寒蝉圆黑体 Medium（ChillRounded）子集化、补字并重命名而来，依 [SIL Open Font License 1.1](https://openfontlicense.org) 授权，许可证见 `resources/fonts/OFL.txt`。重新分发本库二进制时请一并附带该许可证文件。

原项目 [HanaBi-ui-Genshin](https://github.com/wj5403293/HanaBi-ui-Genshin) 及其素材版权归原作者所有，使用前请遵循原仓库的许可协议。
