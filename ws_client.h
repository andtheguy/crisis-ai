// Crisis AI - WebSocket client over WinHTTP with a background receive thread.
// Incoming text messages are queued; the UI thread drains them each frame with Poll().
#pragma once
#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

namespace crisis::net {

class WsClient {
public:
    ~WsClient() { Close(); }
    // Blocking connect (call from a worker thread or accept a short UI stall on localhost).
    bool Connect(const std::wstring& host, unsigned short port, const std::wstring& path, std::string* error);
    bool Send(const std::string& text);
    // Pops one received message; returns false if none pending.
    bool Poll(std::string& out);
    void Close();
    bool Connected() const { return m_connected.load(); }

private:
    void ReceiveLoop();

    void* m_session = nullptr;
    void* m_connect = nullptr;
    void* m_socket = nullptr;
    std::thread m_thread;
    std::atomic<bool> m_connected{ false };
    std::mutex m_mutex;           // guards m_inbox
    std::mutex m_sendMutex;
    std::deque<std::string> m_inbox;
};

} // namespace crisis::net
