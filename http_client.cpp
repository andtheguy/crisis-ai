#include "http_client.h"
#include "../core/paths.h"
#include <windows.h>
#include <winhttp.h>
#include <vector>

namespace crisis::net {

namespace {
struct Handle {
    HINTERNET h = nullptr;
    Handle(HINTERNET x = nullptr) : h(x) {}
    ~Handle() { if (h) WinHttpCloseHandle(h); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    operator HINTERNET() const { return h; }
};
std::string LastError(const char* what) {
    return std::string(what) + " failed (WinHTTP error " + std::to_string(GetLastError()) + ")";
}
} // namespace

HttpResponse HttpClient::Request(const char* method, const std::string& path, const std::string& body,
                                 unsigned timeoutMs) const {
    HttpResponse res;
    Handle session(WinHttpOpen(L"CrisisAI/0.1", WINHTTP_ACCESS_TYPE_NO_PROXY, WINHTTP_NO_PROXY_NAME,
                               WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session) { res.error = LastError("WinHttpOpen"); return res; }
    WinHttpSetTimeouts(session, (int)timeoutMs, (int)timeoutMs, (int)timeoutMs, (int)timeoutMs);
    Handle conn(WinHttpConnect(session, m_host.c_str(), m_port, 0));
    if (!conn) { res.error = LastError("WinHttpConnect"); return res; }
    std::wstring wmethod = paths::FromUtf8(method), wpath = paths::FromUtf8(path);
    Handle req(WinHttpOpenRequest(conn, wmethod.c_str(), wpath.c_str(), nullptr, WINHTTP_NO_REFERER,
                                  WINHTTP_DEFAULT_ACCEPT_TYPES, 0));
    if (!req) { res.error = LastError("WinHttpOpenRequest"); return res; }
    const wchar_t* headers = L"Content-Type: application/json\r\nAccept: application/json\r\n";
    BOOL sent = WinHttpSendRequest(req, headers, (DWORD)-1L,
        body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(), (DWORD)body.size(), (DWORD)body.size(), 0);
    if (!sent || !WinHttpReceiveResponse(req, nullptr)) {
        DWORD e = GetLastError();
        res.error = (e == ERROR_WINHTTP_CANNOT_CONNECT || e == ERROR_WINHTTP_CONNECTION_ERROR)
                    ? "backend not reachable" : (e == ERROR_WINHTTP_TIMEOUT ? "request timed out" : LastError("request"));
        return res;
    }
    DWORD status = 0, len = sizeof(status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &len, WINHTTP_NO_HEADER_INDEX);
    res.status = (int)status;
    for (;;) {
        DWORD avail = 0;
        if (!WinHttpQueryDataAvailable(req, &avail) || avail == 0) break;
        size_t old = res.body.size();
        res.body.resize(old + avail);
        DWORD read = 0;
        if (!WinHttpReadData(req, res.body.data() + old, avail, &read)) { res.body.resize(old); break; }
        res.body.resize(old + read);
    }
    return res;
}

std::string UrlEncode(const std::string& s) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : s) {
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out += (char)c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

} // namespace crisis::net
