// Crisis AI - top-level UI: layout, navigation, pages.
#pragma once
#include "texture.h"
#include "chat_view.h"
#include "../core/backend.h"
#include <string>

namespace crisis {

enum class Page { Chat, Models, Knowledge, Settings };

class App {
public:
    void Init(ID3D11Device* device);
    void Shutdown();
    void Frame(float width, float height);
    void SetPage(int index);      // used by --selftest
    Backend& GetBackend() { return m_backend; }

private:
    void DrawSidebar(float height);
    void DrawHistory();
    void DrawMain(float width, float height);
    void DrawPlaceholderPage(const char* title, const char* subtitle);

    Page     m_page = Page::Chat;
    Texture  m_logo;
    Backend  m_backend;
    ChatView m_chat;
    char     m_search[256] = {};
    std::string m_renamingId;
    char     m_renameBuf[256] = {};
    std::string m_confirmDeleteId;
};

} // namespace crisis
