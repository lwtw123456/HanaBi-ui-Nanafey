#include "assets/embedded.h"

#include <windows.h>

#include <cstdio>
#include <string>

namespace hanabi {
namespace {

struct Entry {
    const char* key;
    int id;
};

const Entry kEntries[] = {
    {"fonts/YuanHei-Lite-Regular.ttf", 101},
    {"tex/nanafey-bg.jpg", 102},
    {"tex/nanafey-ambient.jpg", 103},
    {"tex/nanafey-flow.png", 104},
    {"tex/nanafey-iris.png", 105},
    {"tex/nanafey-sway.png", 106},
    {"tex/wallpaper-noise.png", 107},
};

const int kCount = (int)(sizeof(kEntries) / sizeof(kEntries[0]));

std::wstring ToWide(const char* s) {
    if (!s || !*s) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 0) {
        n = MultiByteToWideChar(CP_ACP, 0, s, -1, nullptr, 0);
        if (n <= 0) return std::wstring();
        std::wstring w(n, L'\0');
        MultiByteToWideChar(CP_ACP, 0, s, -1, &w[0], n);
        if (!w.empty() && w.back() == L'\0') w.pop_back();
        return w;
    }
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

std::wstring Normalize(std::wstring s) {
    for (auto& c : s) if (c == L'\\') c = L'/';
    while (!s.empty() && s.front() == L'/') s.erase(s.begin());
    return s;
}

std::wstring ModuleDir() {
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        const DWORD n = GetModuleFileNameW(nullptr, buf.data(), (DWORD)buf.size());
        if (n == 0) return std::wstring();
        if (n < buf.size()) {
            buf.resize(n);
            break;
        }
        buf.resize(buf.size() * 2);
    }
    const size_t slash = buf.find_last_of(L"\\/");
    if (slash != std::wstring::npos) buf.resize(slash);
    return buf;
}

HMODULE ResourceModule() {
    static HMODULE module = [] {
        const std::wstring dir = ModuleDir();
        if (dir.empty()) return HMODULE{};
        const std::wstring file = dir + L"\\resources.dll";
        return LoadLibraryExW(file.c_str(), nullptr, LOAD_LIBRARY_AS_DATAFILE);
    }();
    return module;
}

const Entry* FindEntry(const std::wstring& want) {
    for (int i = 0; i < kCount; ++i) {
        if (want == ToWide(kEntries[i].key)) return &kEntries[i];
    }
    for (int i = 0; i < kCount; ++i) {
        const std::wstring key = ToWide(kEntries[i].key);
        if (want.size() > key.size() &&
            want.compare(want.size() - key.size(), key.size(), key) == 0) {
            return &kEntries[i];
        }
    }
    return nullptr;
}

}

int AssetCount() { return kCount; }

AssetBlob LoadAsset(const char* path) {
    AssetBlob out;
    if (!path || !*path) return out;

    const std::wstring want = Normalize(ToWide(path));
    if (want.empty()) return out;

    const Entry* hit = FindEntry(want);
    if (!hit) return out;

    const HMODULE module = ResourceModule();
    if (!module) {
        printf("[asset] missing: resources.dll\n");
        return out;
    }

    const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(hit->id), RT_RCDATA);
    if (!resource) {
        printf("[asset] missing: %s\n", hit->key);
        return out;
    }

    const HGLOBAL loaded = LoadResource(module, resource);
    if (!loaded) {
        printf("[asset] load failed: %s\n", hit->key);
        return out;
    }

    out.data = LockResource(loaded);
    out.size = SizeofResource(module, resource);
    return out;
}

}
