#include "ws_client.h"
#include "../core/log.h"
#include <windows.h>
#include <winhttp.h>
#include <vector>

namespace crisis::net {

bool WsClient::Connect(const std::wstring& host, unsigned short port, const std::wstring& path, std::string* error) {
    Close();
    auto fail = [&](const char* what) {
        if (error) *error = std::string(what) + " failed (" + std::to_string(GetLastError()) + ")";
        Close();
        return false;
    };
    m_session = WinHttpOpen(L"CrisisAI/0.1", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!m_session) return fail("WinHttpOpen");
    WinHttpSetTimeouts(m_session, 3000, 3000, 10000, 0);  // receive timeout 0 = infinite (streams can idle)
    m_connect = WinHttpConnect(m_session, host.c_str(), port, 0);
    if (!m_connect) return fail("WinHttpConnect");
    HINTERNET req = WinHttpOpenRequest(m_connect, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER,
                                       WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!req) return fail("WinHttpOpenRequest");
    if (!WinHttpSetOption(req, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) ||
        !WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, nullptr)) {
        WinHttpCloseHandle(req);
        return fail("WebSocket handshake");
    }
    m_socket = WinHttpWebSocketCompleteUpgrade(req, 0);
    WinHttpCloseHandle(req);
    if (!m_socket) return fail("WebSocket upgrade");
    m_connected = true;
    m_thread = std::thread(&WsClient::ReceiveLoop, this);
    CLOG_I("WebSocket connected");
    return true;
}

void WsClient::ReceiveLoop() {
    std::vector<char> buf(64 * 1024);
    std::string message;
    while (m_connected) {
        DWORD read = 0;
        WINHTTP_WEB_SOCKET_BUFFER_TYPE type{};
        DWORD rc = WinHttpWebSocketReceive(m_socket, buf.data(), (DWORD)buf.size(), &read, &type);
        if (rc != NO_ERROR) {
            if (m_connected) CLOG_W("WebSocket receive ended (%lu)", rc);
            break;
        }
        if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) break;
        message.append(buf.data(), read);
        if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_inbox.push_back(std::move(message));
            message.clear();
        }
    }
    m_connected = false;
}

bool WsClient::Send(const std::string& text) {
    if (!m_connected) return false;
    std::lock_guard<std::mutex> lock(m_sendMutex);
    DWORD rc = WinHttpWebSocketSend(m_socket, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
                                    (PVOID)text.data(), (DWORD)text.size());
    if (rc != NO_ERROR) { CLOG_W("WebSocket send failed (%lu)", rc); m_connected = false; }
    return rc == NO_ERROR;
}

bool WsClient::Poll(std::string& out) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_inbox.empty()) return false;
    out = std::move(m_inbox.front());
    m_inbox.pop_front();
    return true;
}

void WsClient::Close() {
    bool was = m_connected.exchange(false);
    if (m_socket) {
        if (was) WinHttpWebSocketClose(m_socket, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
        WinHttpCloseHandle(m_socket);  // unblocks the receive thread
    }
    if (m_thread.joinable()) m_thread.join();
    m_socket = nullptr;
    if (m_connect) { WinHttpCloseHandle(m_connect); m_connect = nullptr; }
    if (m_session) { WinHttpCloseHandle(m_session); m_session = nullptr; }
}

} // namespace crisis::net
