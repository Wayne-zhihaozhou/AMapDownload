#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <mutex>
#include <map>

// SOCKET type (kept after windows.h in translation units that include both).
#include <winsock2.h>
#include <ws2tcpip.h>

// HTTP response result: ok=request success, status=HTTP code, data=raw bytes.
struct HttpRes {
    bool ok;
    long status;
    std::vector<uint8_t> data;
};

// HTTP/1.1 GET client with per-host persistent connection pool (keep-alive),
// DNS result caching, and TCP_NODELAY. Reusing a socket across tiles removes the
// per-request TCP handshake + slow-start overhead that dominates for the small
// tile payloads this tool downloads. Self-contained on ws2_32 only.
class HttpClient {
public:
    explicit HttpClient(const std::string& proxy = "", const std::string& userAgent = "");
    ~HttpClient();
    HttpRes getFileBytes(const std::string& url, int retry);
private:
    struct PConn { SOCKET sock; std::string host; int port; };

    std::string m_ua;
    std::string m_proxy;   // "host:port" HTTP-proxy target, "" => direct connect
    std::map<std::string, PConn> m_pool;  // key "host:port" -> persistent socket
    std::mutex m_mtx;
};
