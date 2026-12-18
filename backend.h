// Crisis AI - frontend-side model of the backend: connection supervision, REST calls on worker
// threads, the chat WebSocket, and all state the UI renders. UI code calls Update() once per frame.
#pragma once
#include "process.h"
#include "../net/http_client.h"
#include "../net/ws_client.h"
#include <nlohmann/json.hpp>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

namespace crisis {

using json = nlohmann::json;

enum class Conn { Starting, BackendDown, EngineDown, Ready };

struct ModelEntry {
    std::string name, family, parameterSize, quantization;
    double sizeGB = 0;
};

struct ConversationEntry {
    std::string id, title, model, snippet;
    double updatedAt = 0;
    int messageCount = 0;
};

struct ChatMessage {
    long long id = 0;
    std::string role, content, model;
    bool stopped = false;
    bool streaming = false;
    json stats;
};

class Backend {
public:
    void Start();
    void Shutdown();
    void Update();  // UI thread: apply finished async results and streamed tokens

    // --- state (UI thread only) ---
    Conn conn = Conn::Starting;
    std::string statusText = "Starting backend...";
    std::string lastError;            // shown as a dismissible banner
    std::string engineVersion;
    std::vector<ModelEntry> models;
    std::string currentModel;
    std::vector<ConversationEntry> conversations;
    std::string searchQuery;
    std::string currentConversationId;
    std::string currentTitle = "New chat";
    std::vector<ChatMessage> messages;
    bool generating = false;
    bool loadingConversation = false;
    float lastTokensPerSecond = 0;

    // --- actions ---
    void RefreshModels();
    void RefreshConversations();
    void NewChat();
    void OpenConversation(const std::string& id);
    void DeleteConversation(const std::string& id);
    void RenameConversation(const std::string& id, const std::string& title);
    void SelectModel(const std::string& name);
    bool SendMessage(const std::string& text);
    bool Regenerate();
    bool EditMessage(long long messageId, const std::string& text);
    void StopGeneration();
    bool CanChat() const { return conn == Conn::Ready && !currentModel.empty() && !generating; }

    net::HttpClient& Http() { return m_http; }
    // Run `work` on a worker thread; the returned closure is executed on the UI thread in Update().
    void Async(std::function<std::function<void()>()> work);

private:
    void SupervisorLoop();
    void HandleWsMessage(const std::string& text);
    bool SendWs(const json& j);
    void Post(std::function<void()> fn);

    net::HttpClient m_http{ L"127.0.0.1", 8765 };
    net::WsClient m_ws;
    proc::ChildProcess m_backendProc;
    proc::ChildProcess m_ollamaProc;
    std::thread m_supervisor;
    std::atomic<bool> m_quit{ false };
    std::atomic<int> m_inflight{ 0 };
    std::atomic<bool> m_wsWanted{ false };
    std::mutex m_postMutex;
    std::vector<std::function<void()>> m_posted;
    bool m_modelsLoaded = false;
};

} // namespace crisis
