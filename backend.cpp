#include "backend.h"
#include "log.h"
#include "paths.h"
#include <chrono>

namespace crisis {

static std::string ErrorFrom(const net::HttpResponse& r) {
    if (!r.status) return r.error;
    try {
        auto j = json::parse(r.body);
        if (j.contains("detail")) return j["detail"].is_string() ? j["detail"].get<std::string>() : j["detail"].dump();
    } catch (...) {}
    return "HTTP " + std::to_string(r.status);
}

void Backend::Post(std::function<void()> fn) {
    std::lock_guard<std::mutex> lock(m_postMutex);
    m_posted.push_back(std::move(fn));
}

void Backend::Async(std::function<std::function<void()>()> work) {
    ++m_inflight;
    std::thread([this, work = std::move(work)] {
        std::function<void()> apply;
        try { apply = work(); } catch (const std::exception& e) { CLOG_E("async task threw: %s", e.what()); }
        if (apply && !m_quit) Post(std::move(apply));
        --m_inflight;
    }).detach();
}

void Backend::Start() {
    m_supervisor = std::thread(&Backend::SupervisorLoop, this);
}

void Backend::Shutdown() {
    m_quit = true;
    if (generating) SendWs({ {"type", "stop"} });
    m_ws.Close();
    if (m_supervisor.joinable()) m_supervisor.join();
    for (int i = 0; i < 100 && m_inflight > 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    m_backendProc.Terminate();   // job object -> backend exits with us
    m_ollamaProc.Terminate();    // just releases handles; Ollama keeps serving like its tray app does
}

// Background thread: make sure Ollama and the backend are running, keep health + WS fresh.
void Backend::SupervisorLoop() {
    bool spawnedBackend = false, spawnedOllama = false;
    auto lastHealth = std::chrono::steady_clock::now() - std::chrono::seconds(10);
    while (!m_quit) {
        auto now = std::chrono::steady_clock::now();
        if (now - lastHealth < std::chrono::seconds(2)) { std::this_thread::sleep_for(std::chrono::milliseconds(100)); continue; }
        lastHealth = now;

        auto r = m_http.Get("/api/health", 2500);
        if (!r.ok()) {
            if (!spawnedBackend) {
                spawnedBackend = true;
                std::wstring dir = proc::FindBackendDir();
                std::wstring py = proc::FindBackendPython(dir);
                if (py.empty()) {
                    Post([this, dir] {
                        conn = Conn::BackendDown;
                        statusText = "Backend not installed";
                        lastError = dir.empty() ? "Could not find the 'backend' folder next to CrisisAI.exe."
                                                : "Python environment missing: run tools\\setup_env.bat once.";
                    });
                } else {
                    m_backendProc.Start(py, L"-m crisis_backend", dir, paths::LogDir() + L"\\backend_stdout.log", true);
                    Post([this] { conn = Conn::Starting; statusText = "Starting backend..."; });
                }
            } else if (spawnedBackend && !m_backendProc.Running() && m_backendProc.Pid()) {
                DWORD code = m_backendProc.ExitCode();
                Post([this, code] {
                    conn = Conn::BackendDown;
                    statusText = "Backend stopped";
                    lastError = "The backend exited (code " + std::to_string(code) + "). See %LOCALAPPDATA%\\CrisisAI\\logs\\backend_stdout.log";
                });
            }
            if (m_ws.Connected()) m_ws.Close();
            continue;
        }

        json h;
        try { h = json::parse(r.body); } catch (...) { continue; }
        bool engineUp = h["engine"].value("reachable", false);
        std::string ver = h["engine"]["version"].is_string() ? h["engine"]["version"].get<std::string>() : "";
        if (!engineUp && !spawnedOllama) {
            spawnedOllama = true;
            std::wstring ollama = proc::FindOllama();
            if (!ollama.empty()) {
                std::wstring models = proc::UserEnvVar(L"OLLAMA_MODELS");
                m_ollamaProc.Start(ollama, L"serve", L"", paths::LogDir() + L"\\ollama_serve.log", false,
                                   models.empty() ? nullptr : L"OLLAMA_MODELS", models);
            }
        }
        if (m_quit) break;
        if (engineUp && !m_ws.Connected()) {
            std::string err;
            if (!m_ws.Connect(L"127.0.0.1", 8765, L"/ws/chat", &err)) CLOG_W("WS connect: %s", err.c_str());
        }
        Post([this, engineUp, ver] {
            Conn prev = conn;
            conn = engineUp ? Conn::Ready : Conn::EngineDown;
            engineVersion = ver;
            statusText = engineUp ? ("Ollama " + ver) : "Starting Ollama...";
            if (engineUp && (prev != Conn::Ready || !m_modelsLoaded)) {
                if (lastError.rfind("The backend exited", 0) == 0) lastError.clear();
                RefreshModels();
                RefreshConversations();
            }
            if (!engineUp && prev == Conn::Ready) lastError = "Lost connection to Ollama.";
        });
    }
}

void Backend::Update() {
    std::vector<std::function<void()>> todo;
    {
        std::lock_guard<std::mutex> lock(m_postMutex);
        todo.swap(m_posted);
    }
    for (auto& f : todo) f();
    std::string msg;
    while (m_ws.Poll(msg)) HandleWsMessage(msg);
    if (generating && !m_ws.Connected() && conn != Conn::Ready) {
        generating = false;
        if (!messages.empty()) messages.back().streaming = false;
        lastError = "Connection lost while generating.";
    }
}

// ---- REST actions -------------------------------------------------------------------------
void Backend::RefreshModels() {
    Async([this]() -> std::function<void()> {
        auto r = m_http.Get("/api/models", 10000);
        if (!r.ok()) { std::string e = ErrorFrom(r); return [this, e] { lastError = "Could not list models: " + e; }; }
        json j = json::parse(r.body, nullptr, false);
        std::vector<ModelEntry> list;
        for (auto& m : j["models"]) {
            ModelEntry e;
            e.name = m.value("name", "");
            e.family = m.value("family", "");
            e.parameterSize = m.value("parameter_size", "");
            e.quantization = m.value("quantization", "");
            e.sizeGB = m.value("size_bytes", 0.0) / 1e9;
            list.push_back(e);
        }
        std::string def = j.value("default_model", "");
        return [this, list, def] {
            models = list;
            m_modelsLoaded = true;
            auto isChat = [](const ModelEntry& m) { return m.name.find("embed") == std::string::npos; };
            bool found = false;
            for (auto& m : models) if (m.name == def) found = true;
            if (found) currentModel = def;
            else {
                currentModel.clear();
                for (auto& m : models) if (isChat(m)) { SelectModel(m.name); break; }
            }
        };
    });
}

void Backend::SelectModel(const std::string& name) {
    currentModel = name;
    std::string body = json{ {"name", name} }.dump();
    Async([this, body]() -> std::function<void()> {
        auto r = m_http.Put("/api/models/default", body);
        if (!r.ok()) { std::string e = ErrorFrom(r); return [this, e] { lastError = "Could not select model: " + e; }; }
        return nullptr;
    });
}

void Backend::RefreshConversations() {
    std::string q = searchQuery;
    Async([this, q]() -> std::function<void()> {
        auto r = m_http.Get("/api/conversations?limit=300&q=" + net::UrlEncode(q));
        if (!r.ok()) return nullptr;
        json j = json::parse(r.body, nullptr, false);
        std::vector<ConversationEntry> list;
        for (auto& c : j["conversations"]) {
            ConversationEntry e;
            e.id = c.value("id", ""); e.title = c.value("title", ""); e.model = c.value("model", "");
            e.updatedAt = c.value("updated_at", 0.0);
            e.messageCount = c.value("message_count", 0);
            e.snippet = c.value("snippet", "");
            list.push_back(e);
        }
        return [this, list, q] { if (q == searchQuery) conversations = list; };
    });
}

void Backend::NewChat() {
    if (generating) return;
    currentConversationId.clear();
    currentTitle = "New chat";
    messages.clear();
}

static ChatMessage ParseMessage(const json& m) {
    ChatMessage c;
    c.id = m.value("id", 0LL);
    c.role = m.value("role", "");
    c.content = m.value("content", "");
    c.model = m.value("model", "");
    c.stopped = m.value("stopped", false);
    if (m.contains("stats")) c.stats = m["stats"];
    return c;
}

void Backend::OpenConversation(const std::string& id) {
    if (generating || id == currentConversationId) return;
    loadingConversation = true;
    Async([this, id]() -> std::function<void()> {
        auto r = m_http.Get("/api/conversations/" + id);
        if (!r.ok()) { std::string e = ErrorFrom(r); return [this, e] { loadingConversation = false; lastError = e; }; }
        json j = json::parse(r.body, nullptr, false);
        std::vector<ChatMessage> list;
        for (auto& m : j["messages"]) list.push_back(ParseMessage(m));
        std::string title = j.value("title", "Chat");
        return [this, id, list, title] {
            loadingConversation = false;
            currentConversationId = id;
            currentTitle = title;
            messages = list;
        };
    });
}

void Backend::DeleteConversation(const std::string& id) {
    Async([this, id]() -> std::function<void()> {
        auto r = m_http.Delete("/api/conversations/" + id);
        if (!r.ok()) { std::string e = ErrorFrom(r); return [this, e] { lastError = "Delete failed: " + e; }; }
        return [this, id] {
            if (currentConversationId == id) NewChat();
            RefreshConversations();
        };
    });
}

void Backend::RenameConversation(const std::string& id, const std::string& title) {
    std::string body = json{ {"title", title} }.dump();
    Async([this, id, body, title]() -> std::function<void()> {
        auto r = m_http.Patch("/api/conversations/" + id, body);
        if (!r.ok()) { std::string e = ErrorFrom(r); return [this, e] { lastError = "Rename failed: " + e; }; }
        return [this, id, title] { if (currentConversationId == id) currentTitle = title; RefreshConversations(); };
    });
}

// ---- streaming chat -----------------------------------------------------------------------
bool Backend::SendWs(const json& j) {
    if (!m_ws.Connected()) { lastError = "Not connected to the backend."; return false; }
    return m_ws.Send(j.dump());
}

bool Backend::SendMessage(const std::string& text) {
    if (!CanChat() || text.empty()) return false;
    json req = { {"type", "chat"}, {"content", text}, {"model", currentModel} };
    req["conversation_id"] = currentConversationId.empty() ? json(nullptr) : json(currentConversationId);
    if (!SendWs(req)) return false;
    ChatMessage u; u.role = "user"; u.content = text;
    messages.push_back(u);
    generating = true;
    return true;
}

bool Backend::Regenerate() {
    if (!CanChat() || currentConversationId.empty()) return false;
    if (!SendWs({ {"type", "regenerate"}, {"conversation_id", currentConversationId}, {"model", currentModel} })) return false;
    while (!messages.empty() && messages.back().role == "assistant") messages.pop_back();
    generating = true;
    return true;
}

bool Backend::EditMessage(long long messageId, const std::string& text) {
    if (!CanChat() || currentConversationId.empty() || text.empty()) return false;
    if (!SendWs({ {"type", "edit"}, {"conversation_id", currentConversationId}, {"message_id", messageId},
                  {"content", text}, {"model", currentModel} })) return false;
    for (size_t i = 0; i < messages.size(); ++i) {
        if (messages[i].id == messageId) {
            messages[i].content = text;
            messages.resize(i + 1);
            break;
        }
    }
    generating = true;
    return true;
}

void Backend::StopGeneration() {
    if (generating) SendWs({ {"type", "stop"} });
}

void Backend::HandleWsMessage(const std::string& text) {
    json j = json::parse(text, nullptr, false);
    if (j.is_discarded()) return;
    std::string type = j.value("type", "");
    if (type == "conversation") {
        auto& c = j["conversation"];
        currentConversationId = c.value("id", "");
        currentTitle = c.value("title", "Chat");
        RefreshConversations();
    } else if (type == "start") {
        long long uid = j.value("user_message_id", 0LL);
        for (auto it = messages.rbegin(); it != messages.rend(); ++it)
            if (it->role == "user") { it->id = uid; break; }
        ChatMessage a; a.role = "assistant"; a.streaming = true; a.model = j.value("model", "");
        messages.push_back(a);
    } else if (type == "token") {
        if (!messages.empty() && messages.back().streaming) messages.back().content += j.value("text", "");
    } else if (type == "done") {
        generating = false;
        if (!messages.empty() && messages.back().role == "assistant") {
            auto& m = messages.back();
            m.streaming = false;
            m.id = j.value("message_id", 0LL);
            m.stopped = j.value("stopped", false);
            m.stats = j["stats"];
            if (m.stats.contains("tokens_per_s") && m.stats["tokens_per_s"].is_number())
                lastTokensPerSecond = m.stats["tokens_per_s"].get<float>();
        }
        RefreshConversations();
    } else if (type == "error") {
        generating = false;
        if (!messages.empty() && messages.back().streaming) {
            if (messages.back().content.empty()) messages.pop_back();
            else messages.back().streaming = false;
        }
        lastError = j.value("message", "Unknown error");
        // Resync with the server (the user message may or may not have been stored).
        if (!currentConversationId.empty()) {
            std::string id = currentConversationId;
            currentConversationId.clear();
            OpenConversation(id);
        } else if (!messages.empty() && messages.back().role == "user" && messages.back().id == 0) {
            messages.pop_back();
        }
    }
}

} // namespace crisis
