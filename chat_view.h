// Crisis AI - chat page: message list, actions, empty state and composer.
#pragma once
#include "texture.h"
#include "../core/backend.h"

namespace crisis {

class ChatView {
public:
    void Draw(Backend& be, const Texture& logo);

private:
    void DrawMessages(Backend& be, const Texture& logo, float width, float height);
    void DrawEmptyState(Backend& be, const Texture& logo);
    void DrawUserMessage(Backend& be, ChatMessage& m, size_t index, float colW);
    void DrawAssistantMessage(Backend& be, ChatMessage& m, size_t index, float colW, const Texture& logo, bool last);

    char m_input[16384] = {};
    long long m_editingId = -1;
    char m_editBuf[16384] = {};
    bool m_stickToBottom = true;
    size_t m_lastCount = 0;
    std::string m_lastConversation;
};

// Top-bar model picker shared by pages.
void ModelPicker(Backend& be);

} // namespace crisis
