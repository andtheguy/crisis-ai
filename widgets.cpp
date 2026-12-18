#include "widgets.h"
#include "theme.h"
#include "imgui_internal.h"
#include <cstring>

namespace crisis::widgets {
using namespace theme;

static ImU32 Lerp(ImU32 a, ImU32 b, float t) {
    ImVec4 va = ImGui::ColorConvertU32ToFloat4(a), vb = ImGui::ColorConvertU32ToFloat4(b);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(va.x + (vb.x - va.x) * t, va.y + (vb.y - va.y) * t,
                                                 va.z + (vb.z - va.z) * t, va.w + (vb.w - va.w) * t));
}

float Animate(ImGuiID id, bool target, float speed) {
    ImGuiStorage* st = ImGui::GetStateStorage();
    float v = st->GetFloat(id, target ? 1.f : 0.f);
    float goal = target ? 1.f : 0.f;
    float dt = ImGui::GetIO().DeltaTime;
    v += (goal - v) * ImMin(1.f, dt * speed);
    if (ImFabs(goal - v) < 0.001f) v = goal;
    st->SetFloat(id, v);
    return v;
}

bool SidebarItem(const char* icon, const char* label, bool selected, const char* idSuffix) {
    ImGui::PushID(idSuffix ? idSuffix : label);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 size(w, 36.f);
    bool pressed = ImGui::InvisibleButton("##item", size);
    bool hovered = ImGui::IsItemHovered();
    float t = Animate(ImGui::GetID("##anim"), hovered || selected);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 bg = selected ? kPanelHover : Lerp(Rgb(0x14, 0x14, 0x17, 0), kPanel, t);
    dl->AddRectFilled(pos, ImVec2(pos.x + w, pos.y + size.y), bg, 8.f);
    if (selected)
        dl->AddRectFilled(ImVec2(pos.x, pos.y + 9), ImVec2(pos.x + 3, pos.y + size.y - 9), kAccent, 2.f);

    float x = pos.x + 12.f;
    float ty = pos.y + (size.y - ImGui::GetFontSize()) * 0.5f;
    ImU32 col = Lerp(kTextDim, kText, selected ? 1.f : t);
    if (icon && *icon) {
        dl->AddText(ImVec2(x, ty), selected ? kAccent : col, icon);
        x += 28.f;
    }
    // Clip long labels
    ImVec4 clip(pos.x, pos.y, pos.x + w - 8.f, pos.y + size.y);
    dl->AddText(nullptr, 0.f, ImVec2(x, ty), col, label, nullptr, 0.f, &clip);
    ImGui::PopID();
    return pressed;
}

bool AccentButton(const char* icon, const char* label, ImVec2 size) {
    ImGui::PushID(label);
    if (size.x < 0) size.x = ImGui::GetContentRegionAvail().x;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##btn", size);
    float t = Animate(ImGui::GetID("##anim"), ImGui::IsItemHovered());
    bool active = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 base = kAccent, hi = Rgb(0x87, 0x74, 0xD8);
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), active ? Rgb(0x6A, 0x57, 0xBE) : Lerp(base, hi, t), 9.f);
    char text[256];
    snprintf(text, sizeof(text), "%s%s%s", icon ? icon : "", icon ? "  " : "", label);
    ImVec2 ts = ImGui::CalcTextSize(text);
    dl->AddText(ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f), kText, text);
    ImGui::PopID();
    return pressed;
}

bool GhostButton(const char* icon, const char* label, ImVec2 size) {
    ImGui::PushID(label);
    char text[256];
    snprintf(text, sizeof(text), "%s%s%s", icon ? icon : "", icon ? "  " : "", label);
    ImVec2 ts = ImGui::CalcTextSize(text);
    if (size.x <= 0) size.x = ts.x + 28.f;
    if (size.y <= 0) size.y = 34.f;
    ImVec2 pos = ImGui::GetCursorScreenPos();
    bool pressed = ImGui::InvisibleButton("##btn", size);
    float t = Animate(ImGui::GetID("##anim"), ImGui::IsItemHovered());
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), Lerp(kPanel, kPanelHover, t), 8.f);
    dl->AddRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), kBorder, 8.f);
    dl->AddText(ImVec2(pos.x + (size.x - ts.x) * 0.5f, pos.y + (size.y - ts.y) * 0.5f), kText, text);
    ImGui::PopID();
    return pressed;
}

bool IconButton(const char* icon, const char* tooltip, float size, bool enabled) {
    ImGui::PushID(tooltip);
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::BeginDisabled(!enabled);
    bool pressed = ImGui::InvisibleButton("##ib", ImVec2(size, size));
    ImGui::EndDisabled();
    bool hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
    float t = Animate(ImGui::GetID("##anim"), hovered && enabled);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (t > 0.f) dl->AddRectFilled(pos, ImVec2(pos.x + size, pos.y + size), Lerp(Rgb(0x22, 0x22, 0x27, 0), kPanelHover, t), 7.f);
    ImVec2 ts = ImGui::CalcTextSize(icon);
    dl->AddText(ImVec2(pos.x + (size - ts.x) * 0.5f, pos.y + (size - ts.y) * 0.5f),
                enabled ? Lerp(kTextDim, kText, t) : kTextFaint, icon);
    if (hovered && tooltip) ImGui::SetItemTooltip("%s", tooltip);
    ImGui::PopID();
    return pressed && enabled;
}

void SectionLabel(const char* text) {
    PushFont(GetFonts().caption);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kTextFaint));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
    PopFont();
}

void EmptyHint(const char* text) {
    PushFont(GetFonts().caption);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kTextDim));
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 4);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - 4);
    ImGui::TextWrapped("%s", text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    PopFont();
}

void StatusDot(unsigned color) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    float r = 4.f;
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + r, p.y + ImGui::GetFontSize() * 0.5f + 1), r, color);
    ImGui::Dummy(ImVec2(r * 2 + 4, ImGui::GetFontSize()));
}

void TopBar(const char* title, const char* status, unsigned statusColor) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();
    float w = ImGui::GetWindowWidth();
    const float h = 56.f;
    dl->AddLine(ImVec2(wp.x, wp.y + h), ImVec2(wp.x + w, wp.y + h), kBorder);
    ImGui::SetCursorPos(ImVec2(24, (h - ImGui::GetFontSize()) * 0.5f));
    PushFont(GetFonts().bodyBold);
    ImGui::TextUnformatted(title);
    PopFont();
    if (status) {
        PushFont(GetFonts().caption);
        ImVec2 ts = ImGui::CalcTextSize(status);
        ImGui::SetCursorPos(ImVec2(w - ts.x - 40, (h - ImGui::GetFontSize()) * 0.5f));
        StatusDot(statusColor ? statusColor : kTextFaint);
        ImGui::SameLine(0, 2);
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kTextDim));
        ImGui::TextUnformatted(status);
        ImGui::PopStyleColor();
        PopFont();
    }
    ImGui::SetCursorPos(ImVec2(0, h + 1));
}

void CenteredText(float cx, float y, const char* text, unsigned color) {
    ImVec2 ts = ImGui::CalcTextSize(text);
    ImGui::GetWindowDrawList()->AddText(ImVec2(cx - ts.x * 0.5f, y), color, text);
}

bool Composer(char* buf, size_t bufSize, bool enabled, bool generating, bool* stopClicked, const char* placeholder) {
    bool submit = false;
    ImVec2 wp = ImGui::GetWindowPos();
    float w = ImGui::GetWindowWidth(), h = ImGui::GetWindowHeight();
    float maxW = ImMin(w - 64.f, 820.f);
    float boxH = 96.f;
    ImVec2 boxMin(wp.x + (w - maxW) * 0.5f, wp.y + h - boxH - 28.f);
    ImVec2 boxMax(boxMin.x + maxW, boxMin.y + boxH);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    bool focused = ImGui::GetStateStorage()->GetBool(ImGui::GetID("##composer_focus"), false);
    float t = Animate(ImGui::GetID("##composer_anim"), focused);
    dl->AddRectFilled(boxMin, boxMax, kPanel, 14.f);
    dl->AddRect(boxMin, boxMax, Lerp(kBorder, Rgb(0x77, 0x63, 0xCE, 0xB0), t), 14.f, 0, 1.2f);

    ImGui::SetCursorScreenPos(ImVec2(boxMin.x + 14, boxMin.y + 10));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBgActive, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(4, 4));
    ImGui::BeginDisabled(!enabled);
    ImGuiInputTextFlags f = ImGuiInputTextFlags_CtrlEnterForNewLine | ImGuiInputTextFlags_EnterReturnsTrue;
    ImVec2 inSize(maxW - 28 - 44, boxH - 20);
    if (ImGui::InputTextMultiline("##composer", buf, bufSize, inSize, f) && enabled && !generating && buf[0])
        submit = true;
    bool isFocused = ImGui::IsItemActive();
    if (buf[0] == 0 && !isFocused) {
        ImVec2 r = ImGui::GetItemRectMin();
        dl->AddText(ImVec2(r.x + 4, r.y + 4), kTextFaint,
            enabled ? placeholder : "Backend offline - chat unavailable");
    }
    ImGui::EndDisabled();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    ImGui::GetStateStorage()->SetBool(ImGui::GetID("##composer_focus"), isFocused);

    // Send / Stop button
    float bs = 36.f;
    ImVec2 bpos(boxMax.x - bs - 12, boxMax.y - bs - 12);
    ImGui::SetCursorScreenPos(bpos);
    ImGui::PushID("composer_btn");
    bool can = enabled && (generating || buf[0] != 0);
    ImGui::BeginDisabled(!can);
    bool pressed = ImGui::InvisibleButton("##send", ImVec2(bs, bs));
    ImGui::EndDisabled();
    float ht = Animate(ImGui::GetID("##send_anim"), ImGui::IsItemHovered() && can);
    ImU32 bcol = can ? Lerp(kAccent, Rgb(0x87, 0x74, 0xD8), ht) : kPanelHover;
    dl->AddRectFilled(bpos, ImVec2(bpos.x + bs, bpos.y + bs), bcol, 10.f);
    const char* ic = generating ? icon::Stop : icon::Send;
    ImVec2 ts = ImGui::CalcTextSize(ic);
    dl->AddText(ImVec2(bpos.x + (bs - ts.x) * 0.5f, bpos.y + (bs - ts.y) * 0.5f), can ? kText : kTextFaint, ic);
    ImGui::PopID();
    if (pressed) {
        if (generating) { if (stopClicked) *stopClicked = true; }
        else submit = true;
    }

    // Footer hint
    PushFont(GetFonts().caption);
    CenteredText(wp.x + w * 0.5f, boxMax.y + 7, "Enter to send  \xC2\xB7  Ctrl+Enter for a new line  \xC2\xB7  runs fully on this PC", kTextFaint);
    PopFont();
    return submit;
}

} // namespace crisis::widgets
