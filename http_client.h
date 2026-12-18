// Crisis AI - minimal blocking HTTP client over WinHTTP (loopback backend only).
// Call from worker threads, never from the UI thread.
#pragma once
#include <string>

namespace crisis::net {

struct HttpResponse {
    int status = 0;          // 0 = transport failure (see error)
    std::string body;
    std::string error;
    bool ok() const { return status >= 200 && status < 300; }
};

class HttpClient {
public:
    HttpClient(std::wstring host, unsigned short port) : m_host(std::move(host)), m_port(port) {}
    HttpResponse Request(const char* method, const std::string& path, const std::string& body = {},
                         unsigned timeoutMs = 15000) const;
    HttpResponse Get(const std::string& path, unsigned timeoutMs = 15000) const { return Request("GET", path, {}, timeoutMs); }
    HttpResponse Post(const std::string& path, const std::string& body, unsigned timeoutMs = 15000) const { return Request("POST", path, body, timeoutMs); }
    HttpResponse Put(const std::string& path, const std::string& body) const { return Request("PUT", path, body); }
    HttpResponse Patch(const std::string& path, const std::string& body) const { return Request("PATCH", path, body); }
    HttpResponse Delete(const std::string& path) const { return Request("DELETE", path); }

    const std::wstring& Host() const { return m_host; }
    unsigned short Port() const { return m_port; }

private:
    std::wstring m_host;
    unsigned short m_port;
};

// Percent-encode a query-string component (UTF-8).
std::string UrlEncode(const std::string& s);

} // namespace crisis::net
