// Crisis AI - visual design system: palette, metrics, fonts, ImGui style.
#pragma once
#include "imgui.h"

namespace crisis::theme {

// Palette (minimal dark; accent #7763CE used sparingly).
inline constexpr ImU32 Rgb(unsigned r, unsigned g, unsigned b, unsigned a = 255) {
    return (a << 24) | (b << 16) | (g << 8) | r;
}
inline const ImVec4 Vec(unsigned r, unsigned g, unsigned b, float a = 1.f) {
    return ImVec4(r / 255.f, g / 255.f, b / 255.f, a);
}

constexpr ImU32 kBg         = Rgb(0x0E, 0x0E, 0x10);   // app background
constexpr ImU32 kSidebar    = Rgb(0x14, 0x14, 0x17);   // sidebar
constexpr ImU32 kPanel      = Rgb(0x1A, 0x1A, 0x1E);   // cards / inputs
constexpr ImU32 kPanelHover = Rgb(0x22, 0x22, 0x27);
constexpr ImU32 kBorder     = Rgb(0x2A, 0x2A, 0x30);
constexpr ImU32 kText       = Rgb(0xF2, 0xF2, 0xF4);
constexpr ImU32 kTextDim    = Rgb(0x9A, 0x9A, 0xA3);
constexpr ImU32 kTextFaint  = Rgb(0x62, 0x62, 0x6B);
constexpr ImU32 kAccent     = Rgb(0x77, 0x63, 0xCE);   // #7763CE
constexpr ImU32 kAccentSoft = Rgb(0x77, 0x63, 0xCE, 0x33);
constexpr ImU32 kOk         = Rgb(0x4C, 0xC3, 0x8A);
constexpr ImU32 kWarn       = Rgb(0xE5, 0xB5, 0x4B);
constexpr ImU32 kError      = Rgb(0xE5, 0x5B, 0x5B);

// Metrics
constexpr float kSidebarWidth = 264.f;
constexpr float kRadius       = 10.f;
constexpr ImWchar kIconMin = 0xE700;
constexpr ImWchar kIconMax = 0xF8FF;

struct Fonts {
    ImFont* body     = nullptr;  // Segoe UI 16
    ImFont* bodyBold = nullptr;  // Segoe UI Semibold 16
    ImFont* italic   = nullptr;  // Segoe UI Italic 16
    ImFont* title    = nullptr;  // Segoe UI Semibold 26
    ImFont* caption  = nullptr;  // Segoe UI 13
    ImFont* mono     = nullptr;  // Cascadia/Consolas 15
    ImFont* icons    = nullptr;  // Segoe Fluent Icons / MDL2 18 (also merged into body)
};

Fonts& GetFonts();
// Push a font at the size it was loaded with (ImGui >= 1.92 dynamic fonts).
inline void PushFont(ImFont* f) { ImGui::PushFont(f, f ? f->LegacySize : 0.0f); }
inline void PopFont() { ImGui::PopFont(); }
void LoadFonts(float dpiScale);
void ApplyStyle(float dpiScale);

// Icon code points (Segoe Fluent Icons / Segoe MDL2 Assets share these).
namespace icon {
constexpr const char* Add      = "\xEE\x9C\x90"; // U+E710
constexpr const char* Chat     = "\xEE\xA2\xBD"; // U+E8BD
constexpr const char* Model    = "\xEE\xA5\x90"; // U+E950
constexpr const char* Book     = "\xEE\xA3\xB1"; // U+E8F1
constexpr const char* Settings = "\xEE\x9C\x93"; // U+E713
constexpr const char* Send     = "\xEE\x9C\xA4"; // U+E724
constexpr const char* Stop     = "\xEE\x9C\x9A"; // U+E71A
constexpr const char* Copy     = "\xEE\xA3\x88"; // U+E8C8
constexpr const char* Refresh  = "\xEE\x9C\xAC"; // U+E72C
constexpr const char* Edit     = "\xEE\x9C\x8F"; // U+E70F
constexpr const char* Delete   = "\xEE\x9D\x8D"; // U+E74D
constexpr const char* Search   = "\xEE\x9C\xA1"; // U+E721
constexpr const char* Tools    = "\xEE\xA4\x8F"; // U+E90F
constexpr const char* Download = "\xEE\xA2\x96"; // U+E896
constexpr const char* Doc      = "\xEE\xA2\xA5"; // U+E8A5
constexpr const char* Memory   = "\xEE\x9F\x83"; // U+E7C3
constexpr const char* Check    = "\xEE\x9C\xBE"; // U+E73E
constexpr const char* Warning  = "\xEE\x9E\xBA"; // U+E7BA
constexpr const char* Info     = "\xEE\xA5\x86"; // U+E946
constexpr const char* Folder   = "\xEE\xA2\xB7"; // U+E8B7
constexpr const char* Code     = "\xEE\xA5\x83"; // U+E943
constexpr const char* Close    = "\xEE\x9C\x91"; // U+E711
constexpr const char* Sidebar  = "\xEE\x9C\x80"; // U+E700
} // namespace icon

} // namespace crisis::theme
