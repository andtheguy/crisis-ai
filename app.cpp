#include "app.h"
#include "theme.h"
#include "widgets.h"
#include "../../res/resource.h"
#include "../core/log.h"
#include "imgui.h"
#include "imgui_internal.h"
#include <ctime>

namespace crisis {
using namespace theme;

void App::Init(ID3D11Device* device) {
    if (!LoadTextureFromResource(device, IDR_LOGO_PNG, m_logo))
        CLOG_W("Logo texture could not be loaded");
    m_backend.Start();
}

void App::Shutdown() {
    m_backend.Shutdown();
    m_logo.Release();
}

void App::SetPage(int index) {
    if (index >= 0 && index <= (int)Page::Settings) m_page = (Page)index;
}

void App::Frame(float width, float height) {
    m_backend.Update();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(width, height));
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##root", nullptr, flags);
    ImGui::PopStyleVar();
    DrawSidebar(height);
    ImGui::SameLine(0, 0);
    DrawMain(width - kSidebarWidth, height);
    ImGui::End();
}

static const char* AgeBucket(double ts) {
    time_t now = time(nullptr);
    tm lt{}; localtime_s(&lt, &now);
    lt.tm_hour = lt.tm_min = lt.tm_sec = 0;
    double today = (double)mktime(&lt);
    if (ts >= today) return "TODAY";
    if (ts >= today - 86400) return "YESTERDAY";
    if (ts >= today - 7 * 86400) return "PREVIOUS 7 DAYS";
    if (ts >= today - 30 * 86400) return "PREVIOUS 30 DAYS";
    return "OLDER";
}

void App::DrawHistory() {
    Backend& be = m_backend;
    // search box
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(34, 8));
    ImGui::SetNextItemWidth(-1);
    ImVec2 sp = ImGui::GetCursorScreenPos();
    if (ImGui::InputTextWithHint("##search", "Search chats", m_search, sizeof(m_search))) {
        be.searchQuery = m_search;
        be.RefreshConversations();
    }
    ImGui::PopStyleVar();
    ImGui::GetWindowDrawList()->AddText(ImVec2(sp.x + 11, sp.y + 8), kTextFaint, icon::Search);
    ImGui::Dummy(ImVec2(0, 4));

    float listH = ImGui::GetContentRegionAvail().y - (3 * 44.f + 26.f);
    ImGui::BeginChild("##history", ImVec2(0, listH), ImGuiChildFlags_None);
    if (be.conversations.empty()) {
        widgets::EmptyHint(be.searchQuery.empty() ? (be.conn == Conn::Ready ? "No conversations yet." : "Connecting...")
                                                  : "No chats match your search.");
    }
    const char* lastBucket = "";
    for (auto& c : be.conversations) {
        const char* bucket = be.searchQuery.empty() ? AgeBucket(c.updatedAt) : "RESULTS";
        if (strcmp(bucket, lastBucket) != 0) {
            ImGui::Dummy(ImVec2(0, 4));
            widgets::SectionLabel(bucket);
            lastBucket = bucket;
        }
        ImGui::PushID(c.id.c_str());
        if (m_renamingId == c.id) {
            ImGui::SetNextItemWidth(-1);
            ImGui::SetKeyboardFocusHere();
            if (ImGui::InputText("##rename", m_renameBuf, sizeof(m_renameBuf),
                                 ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll)) {
                if (m_renameBuf[0]) be.RenameConversation(c.id, m_renameBuf);
                m_renamingId.clear();
            } else if (ImGui::IsKeyPressed(ImGuiKey_Escape) || (!ImGui::IsItemActive() && ImGui::IsMouseClicked(0) && !ImGui::IsItemHovered())) {
                m_renamingId.clear();
            }
            ImGui::PopID();
            continue;
        }
        ImVec2 rowPos = ImGui::GetCursorScreenPos();
        float rowW = ImGui::GetContentRegionAvail().x;
        bool selected = c.id == be.currentConversationId;
        if (widgets::SidebarItem(nullptr, c.title.c_str(), selected, c.id.c_str())) {
            m_page = Page::Chat;
            be.OpenConversation(c.id);
        }
        bool rowHovered = ImGui::IsItemHovered();
        if (rowHovered && ImGui::IsMouseDoubleClicked(0)) {
            m_renamingId = c.id;
            snprintf(m_renameBuf, sizeof(m_renameBuf), "%s", c.title.c_str());
        }
        if (rowHovered && !c.snippet.empty()) ImGui::SetTooltip("%s", c.snippet.c_str());
        // hover actions: rename + delete (two-step confirm)
        bool confirm = m_confirmDeleteId == c.id;
        if (rowHovered || confirm || ImGui::IsMouseHoveringRect(rowPos, ImVec2(rowPos.x + rowW, rowPos.y + 36))) {
            ImGui::SetCursorScreenPos(ImVec2(rowPos.x + rowW - (confirm ? 66 : 58), rowPos.y + 4));
            ImDrawList* dl = ImGui::GetWindowDrawList();
            dl->AddRectFilled(ImVec2(rowPos.x + rowW - (confirm ? 74 : 64), rowPos.y + 2), ImVec2(rowPos.x + rowW - 2, rowPos.y + 34),
                              selected ? kPanelHover : kPanel, 6.f);
            if (confirm) {
                PushFont(GetFonts().caption);
                if (ImGui::InvisibleButton("##del2", ImVec2(62, 28))) { be.DeleteConversation(c.id); m_confirmDeleteId.clear(); }
                ImVec2 r = ImGui::GetItemRectMin();
                dl->AddText(ImVec2(r.x + 4, r.y + 7), kError, "Delete?");
                if (!ImGui::IsItemHovered() && ImGui::IsMouseClicked(0)) m_confirmDeleteId.clear();
                PopFont();
            } else {
                if (widgets::IconButton(icon::Edit, "Rename", 26)) {
                    m_renamingId = c.id;
                    snprintf(m_renameBuf, sizeof(m_renameBuf), "%s", c.title.c_str());
                }
                ImGui::SameLine(0, 2);
                if (widgets::IconButton(icon::Delete, "Delete chat", 26)) m_confirmDeleteId = c.id;
            }
            ImGui::SetCursorScreenPos(ImVec2(rowPos.x, rowPos.y + 36 + ImGui::GetStyle().ItemSpacing.y));
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void App::DrawSidebar(float height) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kSidebar);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14, 16));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 0);
    ImGui::BeginChild("##sidebar", ImVec2(kSidebarWidth, height), ImGuiChildFlags_AlwaysUseWindowPadding,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float logo = 28.f;
    if (m_logo.srv) dl->AddImage((ImTextureID)(intptr_t)m_logo.srv, p, ImVec2(p.x + logo, p.y + logo));
    ImGui::SetCursorScreenPos(ImVec2(p.x + logo + 10, p.y + 4));
    PushFont(GetFonts().bodyBold);
    ImGui::TextUnformatted("Crisis AI");
    PopFont();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + logo + 18));

    ImGui::BeginDisabled(m_backend.generating);
    if (widgets::AccentButton(icon::Add, "New chat", ImVec2(-1, 38))) {
        m_page = Page::Chat;
        m_backend.NewChat();
    }
    ImGui::EndDisabled();
    ImGui::Dummy(ImVec2(0, 8));
    DrawHistory();

    const ImGuiStyle& st = ImGui::GetStyle();
    float navH = 3 * (36.f + st.ItemSpacing.y) + 4.f + 2 * st.ItemSpacing.y + 1.f;
    ImGui::SetCursorPosY(ImGui::GetWindowHeight() - st.WindowPadding.y - navH);
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 4));
    if (widgets::SidebarItem(icon::Model, "Models", m_page == Page::Models)) m_page = Page::Models;
    if (widgets::SidebarItem(icon::Book, "Knowledge base", m_page == Page::Knowledge)) m_page = Page::Knowledge;
    if (widgets::SidebarItem(icon::Settings, "Settings", m_page == Page::Settings)) m_page = Page::Settings;

    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

void App::DrawMain(float width, float height) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("##main", ImVec2(width, height), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    switch (m_page) {
    case Page::Chat:      m_chat.Draw(m_backend, m_logo); break;
    case Page::Models:    DrawPlaceholderPage("Models", "Local model management connects in Phase 6."); break;
    case Page::Knowledge: DrawPlaceholderPage("Knowledge base", "Document import and RAG connect in Phase 7."); break;
    case Page::Settings:  DrawPlaceholderPage("Settings", "Personality and behaviour settings connect in Phase 5."); break;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
}

void App::DrawPlaceholderPage(const char* title, const char* subtitle) {
    widgets::TopBar(title, nullptr);
    ImGui::SetCursorPos(ImVec2(32, 84));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::ColorConvertU32ToFloat4(kTextDim));
    ImGui::TextUnformatted(subtitle);
    ImGui::PopStyleColor();
}

} // namespace crisis
