#include "assets/fonts.h"

#include "assets/embedded.h"

#include <cstdio>
#include <string>

namespace hanabi {
namespace {

std::string P(const char* rel) { return std::string(rel); }

const char* kYuanHei = "fonts/YuanHei-Lite-Regular.ttf";

static ImVector<ImWchar> MakeRangeFromFont() {
    ImVector<ImWchar> r;
    r.push_back(0x20);  r.push_back(0x7E);
    r.push_back(0x3000); r.push_back(0x30FF);
    r.push_back(0x4E00); r.push_back(0x9FFF);
    r.push_back(0xFF00); r.push_back(0xFFEF);
    r.push_back(0);
    return r;
}

void* FontBytes(const char* rel, int* outSize) {
    AssetBlob b = LoadAsset(P(rel).c_str());
    if (!b.Valid()) {
        printf("[font] asset miss: %s\n", rel);
        *outSize = 0;
        return nullptr;
    }
    *outSize = (int)b.size;
    return const_cast<void*>(b.data);
}

Fonts g_fonts;

}

Fonts& LoadFonts(float scale) {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();
    g_fonts = Fonts{};

    ImFontConfig cfg;
    cfg.OversampleH = 2;
    cfg.OversampleV = 2;
    cfg.PixelSnapH = false;
    cfg.FontDataOwnedByAtlas = false;
    static ImVector<ImWchar> ranges = MakeRangeFromFont();

    int szYuan = 0;
    void* yuan = FontBytes(kYuanHei, &szYuan);
    printf("[font] asset: yuanhei %d bytes\n", szYuan);

    if (yuan && szYuan > 0) {
        g_fonts.ui = io.Fonts->AddFontFromMemoryTTF(yuan, szYuan, 14.5f * scale, &cfg, ranges.Data);
    }

    ImFontConfig fd = cfg;
    fd.GlyphMinAdvanceX = 0.f;
    if (yuan && szYuan > 0) {
        g_fonts.caps = io.Fonts->AddFontFromMemoryTTF(yuan, szYuan, 10.0f * scale, &fd);
    }

    if (!g_fonts.ui) g_fonts.ui = io.Fonts->AddFontDefault();
    if (!g_fonts.caps) g_fonts.caps = g_fonts.ui;

    io.FontDefault = g_fonts.ui;
    return g_fonts;
}

void ReloadFonts(float scale) {
    LoadFonts(scale);
}

}
