#include "chat_view.h"
#include "markdown.h"
#include "theme.h"
#include "widgets.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <cstring>

namespace crisis {
using namespace theme;

void ModelPicker(Backend& be) {
    const char* label = be.currentModel.empty() ? "Select a model" : be.currentModel.c_str();
    char preview[160];
    snprintf(preview, sizeof(preview), "%s  %s", icon::Model, label);
    float w = ImGui::CalcTextSize(preview).x + 48.f;
    ImGui::SetNextItemWidth(ImMin(w, 340.f));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12, 7));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(kPanel));
    bool disabled = be.conn != Conn::Ready || be.generating;
    ImGui::BeginDisabled(disabled);
    if (ImGui::BeginCombo("##model", preview, ImGuiComboFlags_HeightLarge)) {
        bool any = false;
        for (auto& m : be.models) {
            if (m.name.find("embed") != std::string::npos) continue;  // embedding models can't chat
            any = true;
            bool sel = m.name == be.currentModel;
            char row[256];
            snprintf(row, sizeof(row), "%s##%s", m.name.c_str(), m.name.c_str());
            if (ImGui::Selectable(row, sel, 0, ImVec2(300, 0))) be.SelectModel(m.name);
            ImGui::SameLine(200);
            PushFont(GetFonts().caption);
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kTextFaint), "%s  %.1f GB", m.parameterSize.c_str(), m.sizeGB);
            PopFont();
        }
        if (!any) ImGui::TextDisabled("No chat models installed - open the Models page.");
        ImGui::EndCombo();
    }
    ImGui::EndDisabled();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
}

static void StatusPill(Backend& be) {
    ImU32 col = be.conn == Conn::Ready ? kOk : be.conn == Conn::Starting ? kWarn : kError;
    PushFont(GetFonts().caption);
    widgets::StatusDot(col);
    ImGui::SameLine(0, 2);
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kTextDim));
    ImGui::TextUnformatted(be.statusText.c_str());
    ImGui::PopStyleColor();
    PopFont();
}

void ChatView::Draw(Backend& be, const Texture& logo) {
    float w = ImGui::GetWindowWidth(), h = ImGui::GetWindowHeight();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 wp = ImGui::GetWindowPos();

    // ---- top bar
    const float barH = 56.f;
    dl->AddLine(ImVec2(wp.x, wp.y + barH), ImVec2(wp.x + w, wp.y + barH), kBorder);
    ImGui::SetCursorPos(ImVec2(20, 12));
    ModelPicker(be);
    {
        PushFont(GetFonts().bodyBold);
        std::string title = be.currentTitle;
        if (title.size() > 60) title = title.substr(0, 57) + "...";
        ImVec2 ts = ImGui::CalcTextSize(title.c_str());
        PopFont();
        float tx = ImMax((w - ts.x) * 0.5f, 380.f);
        if (tx + ts.x < w - 220) {
            ImGui::SetCursorPos(ImVec2(tx, (barH - ts.y) * 0.5f));
            PushFont(GetFonts().bodyBold);
            ImGui::TextUnformatted(title.c_str());
            PopFont();
        }
    }
    {
        PushFont(GetFonts().caption);
        float sw = ImGui::CalcTextSize(be.statusText.c_str()).x + 18;
        PopFont();
        ImGui::SetCursorPos(ImVec2(w - sw - 24, (barH - 14) * 0.5f));
        StatusPill(be);
    }

    // ---- error banner
    float top = barH + 1;
    if (!be.lastError.empty()) {
        ImVec2 bmin(wp.x + 24, wp.y + top + 10), bmax(wp.x + w - 24, wp.y + top + 46);
        dl->AddRectFilled(bmin, bmax, Rgb(0x3A, 0x1D, 0x22), 8.f);
        dl->AddRect(bmin, bmax, Rgb(0x6B, 0x2C, 0x35), 8.f);
        ImGui::SetCursorScreenPos(ImVec2(bmin.x + 12, bmin.y + 9));
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(Rgb(0xF4, 0xB8, 0xBF)));
        std::string e = std::string(icon::Warning) + "  " + be.lastError;
        ImGui::PushClipRect(bmin, ImVec2(bmax.x - 40, bmax.y), true);
        ImGui::TextUnformatted(e.c_str());
        ImGui::PopClipRect();
        ImGui::PopStyleColor();
        ImGui::SetCursorScreenPos(ImVec2(bmax.x - 34, bmin.y + 4));
        if (widgets::IconButton(icon::Close, "Dismiss", 28)) be.lastError.clear();
        if (!be.lastError.empty() && ImGui::IsMouseHoveringRect(bmin, bmax)) ImGui::SetTooltip("%s", be.lastError.c_str());
        top += 46;
    }

    // ---- messages
    const float composerH = 150.f;
    ImGui::SetCursorPos(ImVec2(0, top));
    if (be.messages.empty() && !be.loadingConversation) DrawEmptyState(be, logo);
    else DrawMessages(be, logo, w, h - top - composerH);

    // ---- composer
    bool stop = false;
    bool enabled = be.conn == Conn::Ready && !be.currentModel.empty();
    const char* ph = be.conn != Conn::Ready ? "Waiting for the backend..." :
                     be.currentModel.empty() ? "Select a model to start chatting" : "Message Crisis AI...";
    if (widgets::Composer(m_input, sizeof(m_input), enabled, be.generating, &stop, ph)) {
        std::string text = m_input;
        while (!text.empty() && (text.back() == '\n' || text.back() == ' ')) text.pop_back();
        if (!text.empty() && be.SendMessage(text)) { m_input[0] = 0; m_stickToBottom = true; }
    }
    if (stop) be.StopGeneration();
}

void ChatView::DrawEmptyState(Backend& be, const Texture& logo) {
    float w = ImGui::GetWindowWidth(), h = ImGui::GetWindowHeight();
    ImVec2 wp = ImGui::GetWindowPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cy = wp.y + h * 0.33f;
    float s = 56.f;
    if (logo.srv) dl->AddImage((ImTextureID)(intptr_t)logo.srv, ImVec2(wp.x + w * 0.5f - s * 0.5f, cy - s), ImVec2(wp.x + w * 0.5f + s * 0.5f, cy));
    PushFont(GetFonts().title);
    widgets::CenteredText(wp.x + w * 0.5f, cy + 20, "How can I help today?", kText);
    PopFont();
    const char* sub = be.conn != Conn::Ready ? "Connecting to your local AI engine..." :
                      be.currentModel.empty() ? "No chat model selected yet." :
                      "Running locally - nothing leaves this PC.";
    widgets::CenteredText(wp.x + w * 0.5f, cy + 62, sub, kTextDim);

    // suggestion cards
    static const char* kSuggest[4][2] = {
        { "Explain a C++ concept", "Explain move semantics in C++ with a short example." },
        { "Review Python code", "What are common pitfalls with Python asyncio and how do I avoid them?" },
        { "Windows driver basics", "Walk me through the structure of a minimal KMDF driver (DriverEntry, EvtDeviceAdd)." },
        { "Debug a build error", "How do I fix LNK2019 unresolved external symbol errors in Visual Studio?" },
    };
    float cardW = ImMin(300.f, (w - 120.f) / 2.f), cardH = 64.f, gap = 12.f;
    float gx = wp.x + (w - (cardW * 2 + gap)) * 0.5f, gy = cy + 104;
    bool can = be.CanChat();
    for (int i = 0; i < 4; ++i) {
        ImVec2 p(gx + (i % 2) * (cardW + gap), gy + (i / 2) * (cardH + gap));
        ImGui::SetCursorScreenPos(p);
        ImGui::PushID(i);
        bool clicked = ImGui::InvisibleButton("##sug", ImVec2(cardW, cardH));
        float t = widgets::Animate(ImGui::GetID("##a"), ImGui::IsItemHovered() && can);
        ImU32 bg = ImGui::ColorConvertFloat4ToU32(ImLerp(ImGui::ColorConvertU32ToFloat4(kPanel), ImGui::ColorConvertU32ToFloat4(kPanelHover), t));
        dl->AddRectFilled(p, ImVec2(p.x + cardW, p.y + cardH), bg, 10.f);
        dl->AddRect(p, ImVec2(p.x + cardW, p.y + cardH), kBorder, 10.f);
        PushFont(GetFonts().bodyBold);
        dl->AddText(ImVec2(p.x + 14, p.y + 12), can ? kText : kTextFaint, kSuggest[i][0]);
        PopFont();
        PushFont(GetFonts().caption);
        ImVec4 clip(p.x + 14, p.y, p.x + cardW - 12, p.y + cardH);
        dl->AddText(nullptr, 0, ImVec2(p.x + 14, p.y + 36), kTextDim, kSuggest[i][1], nullptr, 0, &clip);
        PopFont();
        if (clicked && can) { be.SendMessage(kSuggest[i][1]); m_stickToBottom = true; }
        ImGui::PopID();
    }
}

void ChatView::DrawMessages(Backend& be, const Texture& logo, float width, float height) {
    if (m_lastConversation != be.currentConversationId) {
        m_lastConversation = be.currentConversationId;
        m_stickToBottom = true;
        m_editingId = -1;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 16));
    ImGui::BeginChild("##messages", ImVec2(width, height), ImGuiChildFlags_AlwaysUseWindowPadding);
    float colW = ImMin(width - 64.f, 820.f);
    float x0 = (width - colW) * 0.5f;

    if (be.loadingConversation) {
        ImGui::SetCursorPosX(x0);
        ImGui::TextDisabled("Loading conversation...");
    }
    for (size_t i = 0; i < be.messages.size(); ++i) {
        ChatMessage& m = be.messages[i];
        ImGui::SetCursorPosX(x0);
        ImGui::PushID((int)i);
        ImGui::BeginGroup();
        if (m.role == "user") DrawUserMessage(be, m, i, colW);
        else DrawAssistantMessage(be, m, i, colW, logo, i + 1 == be.messages.size());
        ImGui::EndGroup();
        ImGui::PopID();
        ImGui::Dummy(ImVec2(0, 14));
    }
    // waiting indicator before first token
    if (be.generating && (be.messages.empty() || be.messages.back().role == "user")) {
        ImGui::SetCursorPosX(x0 + 40);
        float t = (float)ImGui::GetTime();
        ImVec2 p = ImGui::GetCursorScreenPos();
        for (int d = 0; d < 3; ++d) {
            float a = 0.35f + 0.65f * (0.5f + 0.5f * sinf(t * 5.f - d * 0.8f));
            ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + 6 + d * 14, p.y + 10), 4.f,
                ImGui::GetColorU32(ImVec4(0.47f, 0.39f, 0.81f, a)));
        }
        ImGui::Dummy(ImVec2(60, 24));
    }

    // auto-scroll: follow the stream unless the user scrolled up
    float maxY = ImGui::GetScrollMaxY();
    bool atBottom = ImGui::GetScrollY() >= maxY - 40.f;
    if (ImGui::IsWindowHovered() && ImGui::GetIO().MouseWheel > 0) m_stickToBottom = false;
    if (atBottom) m_stickToBottom = true;
    if (m_stickToBottom && (be.generating || be.messages.size() != m_lastCount)) ImGui::SetScrollHereY(1.0f);
    m_lastCount = be.messages.size();

    bool showJump = !atBottom && maxY > 0;
    ImVec2 childPos = ImGui::GetWindowPos();
    ImGui::EndChild();
    ImGui::PopStyleVar();
    if (showJump) {  // drawn in the parent so it does not extend the scroll region
        ImVec2 bp(childPos.x + width * 0.5f - 18, childPos.y + height - 48);
        ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(bp.x + 18, bp.y + 18), 18, kPanelHover);
        ImGui::GetWindowDrawList()->AddCircle(ImVec2(bp.x + 18, bp.y + 18), 18, kBorder);
        ImGui::SetCursorScreenPos(bp);
        if (widgets::IconButton("\xEE\x9D\x8B" /*E74B down arrow*/, "Jump to latest", 36)) m_stickToBottom = true;
    }
}

void ChatView::DrawUserMessage(Backend& be, ChatMessage& m, size_t index, float colW) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float maxBubble = colW * 0.78f;
    if (m_editingId == m.id && m.id > 0) {
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImGui::ColorConvertU32ToFloat4(kPanel));
        ImGui::InputTextMultiline("##edit", m_editBuf, sizeof(m_editBuf), ImVec2(colW, 120));
        ImGui::PopStyleColor();
        dl->AddRect(p, ImVec2(p.x + colW, p.y + 120), Rgb(0x77, 0x63, 0xCE, 0xB0), 8.f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + colW - 200);
        if (widgets::GhostButton(nullptr, "Cancel", ImVec2(90, 32))) m_editingId = -1;
        ImGui::SameLine();
        ImGui::BeginDisabled(!be.CanChat());
        if (widgets::AccentButton(nullptr, "Save & send", ImVec2(100, 32))) {
            std::string t = m_editBuf;
            if (be.EditMessage(m.id, t)) { m_editingId = -1; m_stickToBottom = true; }
        }
        ImGui::EndDisabled();
        return;
    }
    // measure wrapped text
    ImVec2 ts = ImGui::CalcTextSize(m.content.c_str(), nullptr, false, maxBubble - 28);
    float bw = ImMin(maxBubble, ts.x + 28), bh = ts.y + 20;
    float startX = ImGui::GetCursorPosX() + colW - bw;
    ImGui::SetCursorPosX(startX);
    ImVec2 p = ImGui::GetCursorScreenPos();
    dl->AddRectFilled(p, ImVec2(p.x + bw, p.y + bh), Rgb(0x23, 0x21, 0x2E), 14.f);
    ImGui::SetCursorScreenPos(ImVec2(p.x + 14, p.y + 10));
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + bw - 28);
    ImGui::TextUnformatted(m.content.c_str());
    ImGui::PopTextWrapPos();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + bh));
    ImGui::Dummy(ImVec2(bw, 2));
    // hover actions
    bool hovered = ImGui::IsMouseHoveringRect(ImVec2(p.x - 80, p.y), ImVec2(p.x + bw, p.y + bh + 34));
    ImGui::SetCursorScreenPos(ImVec2(p.x + bw - 64, p.y + bh + 2));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, hovered ? 1.f : 0.0f);
    if (widgets::IconButton(icon::Copy, "Copy", 28)) ImGui::SetClipboardText(m.content.c_str());
    ImGui::SameLine(0, 4);
    if (widgets::IconButton(icon::Edit, "Edit message", 28, be.CanChat() && m.id > 0)) {
        m_editingId = m.id;
        snprintf(m_editBuf, sizeof(m_editBuf), "%s", m.content.c_str());
    }
    ImGui::PopStyleVar();
    (void)index;
}

void ChatView::DrawAssistantMessage(Backend& be, ChatMessage& m, size_t index, float colW, const Texture& logo, bool last) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    // avatar
    dl->AddCircleFilled(ImVec2(p.x + 14, p.y + 14), 14, kPanelHover);
    if (logo.srv) dl->AddImage((ImTextureID)(intptr_t)logo.srv, ImVec2(p.x + 6, p.y + 6), ImVec2(p.x + 22, p.y + 22));
    ImGui::SetCursorScreenPos(ImVec2(p.x + 40, p.y + 2));
    ImGui::BeginGroup();
    ImGui::PushItemWidth(colW - 40);
    float avail = colW - 40;
    ImGui::BeginChild("##ans", ImVec2(avail, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    char id[32]; snprintf(id, sizeof(id), "m%lld_%zu", m.id, index);
    if (m.content.empty() && m.streaming) ImGui::TextDisabled("Thinking...");
    else md::Render(m.content, id, m.streaming);
    ImGui::EndChild();
    ImGui::PopItemWidth();
    if (!m.streaming) {
        // action row
        if (widgets::IconButton(icon::Copy, "Copy answer", 28)) ImGui::SetClipboardText(m.content.c_str());
        if (last) {
            ImGui::SameLine(0, 4);
            if (widgets::IconButton(icon::Refresh, "Regenerate", 28, be.CanChat())) { be.Regenerate(); m_stickToBottom = true; }
        }
        ImGui::SameLine(0, 12);
        PushFont(GetFonts().caption);
        std::string meta = m.model;
        if (m.stats.is_object()) {
            if (m.stats.contains("tokens_per_s") && m.stats["tokens_per_s"].is_number()) {
                char b[64]; snprintf(b, sizeof(b), "  \xC2\xB7  %.1f tok/s", m.stats["tokens_per_s"].get<double>()); meta += b;
            }
            if (m.stats.contains("completion_tokens") && m.stats["completion_tokens"].is_number()) {
                char b[64]; snprintf(b, sizeof(b), "  \xC2\xB7  %d tokens", m.stats["completion_tokens"].get<int>()); meta += b;
            }
        }
        if (m.stopped) meta += "  \xC2\xB7  stopped";
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 6);
        ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kTextFaint), "%s", meta.c_str());
        PopFont();
    }
    ImGui::EndGroup();
}

} // namespace crisis
