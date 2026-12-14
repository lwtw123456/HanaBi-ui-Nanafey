// HanaBi 资源 DLL 的链接锚点。
// 资源以 RCDATA 保存在模块中，启动器通过 LoadLibraryExW 数据文件方式读取。
// 该文件不承载运行逻辑。

#include <windows.h>

extern "C" BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
