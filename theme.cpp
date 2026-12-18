#include "theme.h"
#include "../core/log.h"
#include <windows.h>
#include <string>

namespace crisis::theme {
namespace {
Fonts g_fonts;

std::string FontsDir() {
    char win[MAX_PATH] = {};
    GetWindowsDirectoryA(win, MAX_PATH);
    return std::string(win) + "\\Fonts\\";
}
bool Exists(const std::string& p) {
    DWORD a = GetFileAttributesA(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
std::string FirstExisting(std::initializer_list<const char*> names) {
    std::string dir = FontsDir();
    for (const char* n : names) if (Exists(dir + n)) return dir + n;
    return {};
}

ImFont* AddFont(const std::string& path, float size, bool mergeIcons, const std::string& iconPath) {
    ImGuiIO& io = ImGui::GetIO();
    ImFont* f = nullptr;
    if (!path.empty()) {
        ImFontConfig cfg; cfg.OversampleH = 2; cfg.PixelSnapH = false;
        f = io.Fonts->AddFontFromFileTTF(path.c_str(), size, &cfg);
    }
    if (!f) {
        ImFontConfig cfg; cfg.SizePixels = size;
        f = io.Fonts->AddFontDefault(&cfg);
    }
    if (mergeIcons && !iconPath.empty()) {
        static const ImWchar ranges[] = { kIconMin, kIconMax, 0 };
        ImFontConfig ic; ic.MergeMode = true; ic.PixelSnapH = true;
        ic.GlyphOffset = ImVec2(0, size * 0.18f);
        ic.GlyphMinAdvanceX = size;
        io.Fonts->AddFontFromFileTTF(iconPath.c_str(), size * 0.95f, &ic, ranges);
    }
    return f;
}
} // namespace

Fonts& GetFonts() { return g_fonts; }

void LoadFonts(float dpi) {
    std::string ui     = FirstExisting({ "SegUIVar.ttf", "segoeui.ttf" });
    std::string uiBold = FirstExisting({ "seguisb.ttf", "segoeuib.ttf" });
    std::string ital   = FirstExisting({ "segoeuii.ttf" });
    std::string mono   = FirstExisting({ "CascadiaMono.ttf", "CascadiaCode.ttf", "consola.ttf" });
    std::string icons  = FirstExisting({ "SegoeIcons.ttf", "segmdl2.ttf" });
    if (uiBold.empty()) uiBold = ui;
    CLOG_I("Fonts: ui='%s' bold='%s' mono='%s' icons='%s'", ui.c_str(), uiBold.c_str(), mono.c_str(), icons.c_str());

    g_fonts.body     = AddFont(ui,     16.f * dpi, true,  icons);
    g_fonts.bodyBold = AddFont(uiBold, 16.f * dpi, true,  icons);
    g_fonts.italic   = ital.empty() ? g_fonts.body : AddFont(ital, 16.f * dpi, false, {});
    g_fonts.title    = AddFont(uiBold, 26.f * dpi, false, {});
    g_fonts.caption    = AddFont(ui,     13.f * dpi, true,  icons);
    g_fonts.mono     = AddFont(mono,   15.f * dpi, false, {});
    g_fonts.icons    = icons.empty() ? g_fonts.body : AddFont(icons, 18.f * dpi, false, {});
    ImGui::GetIO().FontDefault = g_fonts.body;
}

void ApplyStyle(float dpi) {
    ImGuiStyle& s = ImGui::GetStyle();
    s = ImGuiStyle();
    s.WindowPadding     = ImVec2(16, 16);
    s.FramePadding      = ImVec2(12, 8);
    s.ItemSpacing       = ImVec2(10, 8);
    s.ItemInnerSpacing  = ImVec2(8, 6);
    s.ScrollbarSize     = 10;
    s.GrabMinSize       = 10;
    s.WindowRounding    = 0;
    s.ChildRounding     = kRadius;
    s.FrameRounding     = 8;
    s.PopupRounding     = kRadius;
    s.ScrollbarRounding = 8;
    s.GrabRounding      = 8;
    s.TabRounding       = 8;
    s.WindowBorderSize  = 0;
    s.ChildBorderSize   = 0;
    s.FrameBorderSize   = 0;
    s.PopupBorderSize   = 1;
    s.SelectableTextAlign = ImVec2(0.0f, 0.5f);
    s.ScaleAllSizes(dpi);

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]                 = Vec(0xF2, 0xF2, 0xF4);
    c[ImGuiCol_TextDisabled]         = Vec(0x62, 0x62, 0x6B);
    c[ImGuiCol_WindowBg]             = Vec(0x0E, 0x0E, 0x10);
    c[ImGuiCol_ChildBg]              = Vec(0, 0, 0, 0);
    c[ImGuiCol_PopupBg]              = Vec(0x1A, 0x1A, 0x1E);
    c[ImGuiCol_Border]               = Vec(0x2A, 0x2A, 0x30);
    c[ImGuiCol_BorderShadow]         = Vec(0, 0, 0, 0);
    c[ImGuiCol_FrameBg]              = Vec(0x1A, 0x1A, 0x1E);
    c[ImGuiCol_FrameBgHovered]       = Vec(0x22, 0x22, 0x27);
    c[ImGuiCol_FrameBgActive]        = Vec(0x26, 0x26, 0x2C);
    c[ImGuiCol_TitleBg]              = Vec(0x14, 0x14, 0x17);
    c[ImGuiCol_TitleBgActive]        = Vec(0x14, 0x14, 0x17);
    c[ImGuiCol_MenuBarBg]            = Vec(0x14, 0x14, 0x17);
    c[ImGuiCol_ScrollbarBg]          = Vec(0, 0, 0, 0);
    c[ImGuiCol_ScrollbarGrab]        = Vec(0x2E, 0x2E, 0x35);
    c[ImGuiCol_ScrollbarGrabHovered] = Vec(0x3A, 0x3A, 0x42);
    c[ImGuiCol_ScrollbarGrabActive]  = Vec(0x77, 0x63, 0xCE);
    c[ImGuiCol_CheckMark]            = Vec(0x77, 0x63, 0xCE);
    c[ImGuiCol_SliderGrab]           = Vec(0x77, 0x63, 0xCE);
    c[ImGuiCol_SliderGrabActive]     = Vec(0x8A, 0x78, 0xDA);
    c[ImGuiCol_Button]               = Vec(0x1E, 0x1E, 0x23);
    c[ImGuiCol_ButtonHovered]        = Vec(0x28, 0x28, 0x2E);
    c[ImGuiCol_ButtonActive]         = Vec(0x30, 0x30, 0x37);
    c[ImGuiCol_Header]               = Vec(0x1E, 0x1E, 0x23);
    c[ImGuiCol_HeaderHovered]        = Vec(0x22, 0x22, 0x27);
    c[ImGuiCol_HeaderActive]         = Vec(0x26, 0x26, 0x2C);
    c[ImGuiCol_Separator]            = Vec(0x24, 0x24, 0x2A);
    c[ImGuiCol_SeparatorHovered]     = Vec(0x77, 0x63, 0xCE, 0.6f);
    c[ImGuiCol_SeparatorActive]      = Vec(0x77, 0x63, 0xCE);
    c[ImGuiCol_ResizeGrip]           = Vec(0, 0, 0, 0);
    c[ImGuiCol_ResizeGripHovered]    = Vec(0x77, 0x63, 0xCE, 0.4f);
    c[ImGuiCol_ResizeGripActive]     = Vec(0x77, 0x63, 0xCE);
    c[ImGuiCol_Tab]                  = Vec(0x1A, 0x1A, 0x1E);
    c[ImGuiCol_TabHovered]           = Vec(0x26, 0x26, 0x2C);
    c[ImGuiCol_TableHeaderBg]        = Vec(0x16, 0x16, 0x19);
    c[ImGuiCol_TableBorderStrong]    = Vec(0x2A, 0x2A, 0x30);
    c[ImGuiCol_TableBorderLight]     = Vec(0x22, 0x22, 0x27);
    c[ImGuiCol_TableRowBg]           = Vec(0, 0, 0, 0);
    c[ImGuiCol_TableRowBgAlt]        = Vec(0xFF, 0xFF, 0xFF, 0.02f);
    c[ImGuiCol_TextSelectedBg]       = Vec(0x77, 0x63, 0xCE, 0.35f);
    c[ImGuiCol_NavCursor]         = Vec(0x77, 0x63, 0xCE, 0.6f);
    c[ImGuiCol_ModalWindowDimBg]     = Vec(0, 0, 0, 0.6f);
}

} // namespace crisis::theme
