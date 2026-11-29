#define NOMINMAX
#include "http.hpp"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <string>
#include <vector>
#include <cctype>
#include <algorithm>
#include <utility>
#pragma comment(lib, "ws2_32.lib")

// Self-contained HTTP/1.1 GET over raw Winsock sockets (no Wininet dependency).
// Keeps a per-host persistent connection (keep-alive) and caches DNS results so
// that many small tile requests reuse one TCP stream instead of paying a handshake
// + slow-start for every request. SO_CONNECT_TIMEOUT makes an unroutable address
// (e.g. blackholed IPv6) fail fast; honors Content-Length / chunked framing.

namespace {

#ifndef SO_CONNECT_TIMEOUT
#define SO_CONNECT_TIMEOUT 0x1206
#endif
#ifndef TCP_NODELAY
#define TCP_NODELAY 1
#endif

struct DnsEntry { addrinfo* res; uint64_t expireMs; };

std::map<std::string, DnsEntry> g_dnsCache;
std::mutex g_dnsMutex;

void ensureWSA() {
    static bool inited = false;
    if (inited) return;
    WSADATA d{};
    if (WSAStartup(MAKEWORD(2, 2), &d) == 0) inited = true;
}

addrinfo* dnsResolve(const std::string& host, const std::string& portStr) {
    std::lock_guard<std::mutex> lk(g_dnsMutex);
    std::string key = host + ":" + portStr;
    uint64_t now = GetTickCount64();
    auto it = g_dnsCache.find(key);
    if (it != g_dnsCache.end() && it->second.expireMs > now) return it->second.res;
    if (it != g_dnsCache.end()) { freeaddrinfo(it->second.res); g_dnsCache.erase(it); }
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), portStr.c_str(), &hints, &res) != 0 || !res) return nullptr;
    g_dnsCache[key] = { res, now + 300000ULL };
    return res;
}

bool parseUrl(const std::string& url, std::string& scheme, std::string& host, int& port, std::string& path) {
    scheme.clear(); host.clear(); path.clear(); port = 80;
    if (url.empty()) return false;
    size_t i = 0;
    if (url[0] == '/' && url.size() > 1 && url[1] == '/') i = 2;
    size_t ps = url.find("://", i);
    std::string authority;
    if (ps != std::string::npos) {
        scheme = url.substr(i, ps - i);
        size_t slash = url.find('/', ps + 3);
        authority = slash == std::string::npos ? url.substr(ps + 3) : url.substr(ps + 3, slash - (ps + 3));
        path = slash == std::string::npos ? "/" : url.substr(slash);
    } else {
        size_t slash = url.find('/', i);
        authority = slash == std::string::npos ? url.substr(i) : url.substr(i, slash - i);
        path = slash == std::string::npos ? "/" : url.substr(slash);
    }
    if (scheme.empty()) scheme = "http";
    size_t at = authority.find('@');
    if (at != std::string::npos) authority = authority.substr(at + 1);
    if (authority.empty()) return false;
    host = authority;
    size_t colon = host.rfind(':');
    if (colon != std::string::npos && colon + 1 < host.size()) {
        std::string pstr = host.substr(colon + 1);
        bool digits = true;
        for (char c : pstr) if (!isdigit((unsigned char)c)) { digits = false; break; }
        if (digits) { try { port = std::stoi(pstr); } catch (...) {} }
        host = host.substr(0, colon);
    }
    return !host.empty();
}

bool sendAll(SOCKET sock, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        int n = send(sock, data.c_str() + sent, (int)(data.size() - sent), 0);
        if (n == SOCKET_ERROR) return false;
        sent += (size_t)n;
    }
    return true;
}

SOCKET connectTo(const std::string& host, int port, const std::string& proxyHost, int proxyPort, bool useProxy) {
    ensureWSA();
    std::string connHost = useProxy ? proxyHost : host;
    int connPort = useProxy ? proxyPort : port;
    addrinfo* res = dnsResolve(connHost, std::to_string(connPort));
    if (!res) return INVALID_SOCKET;
    SOCKET sock = INVALID_SOCKET;
    for (addrinfo* p = res; p; p = p->ai_next) {
        SOCKET s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (s != INVALID_SOCKET) {
            int flag = 1;
            setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char*)&flag, sizeof(flag));
            int ct = 5000;
            setsockopt(s, SOL_SOCKET, SO_CONNECT_TIMEOUT, (const char*)&ct, sizeof(ct));
            if (connect(s, p->ai_addr, (int)p->ai_addrlen) == 0) { sock = s; break; }
            closesocket(s);
        }
    }
    return sock;
}

std::string findHeader(const std::string& headerBlock, const std::string& name) {
    size_t pos = 0;
    while (pos < headerBlock.size()) {
        size_t eol = headerBlock.find("\r\n", pos);
        if (eol == std::string::npos) eol = headerBlock.size();
        std::string line = headerBlock.substr(pos, eol - pos);
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string key = line.substr(0, colon);
            std::transform(key.begin(), key.end(), key.begin(), [](char c){ return (char)tolower((unsigned char)c); });
            size_t a = 0, b = key.size();
            while (a < b && isspace((unsigned char)key[a])) a++;
            while (b > a && isspace((unsigned char)key[b - 1])) b--;
            key = key.substr(a, b - a);
            if (key == name) {
                std::string val = line.substr(colon + 1);
                a = 0, b = val.size();
                while (a < b && isspace((unsigned char)val[a])) a++;
                while (b > a && isspace((unsigned char)val[b - 1])) b--;
                return val.substr(a, b - a);
            }
        }
        pos = eol + 2;
    }
    return "";
}

std::string resolveUrl(const std::string& base, const std::string& loc) {
    if (loc.empty()) return "";
    if (loc.size() >= 2 && loc[0] == '/' && loc[1] == '/') return loc;
    if (loc.find("://") != std::string::npos) return loc;
    std::string scheme, host, path; int port = 80;
    parseUrl(base, scheme, host, port, path);
    size_t slash = path.rfind('/');
    std::string dir = slash == std::string::npos ? "/" : path.substr(0, slash + 1);
    return scheme + "://" + host + dir + loc;
}

bool decodeChunked(SOCKET sock, std::vector<uint8_t>& initial, std::vector<uint8_t>& out) {
    std::string s((const char*)initial.data(), initial.size());
    size_t pos = 0;
    while (true) {
        size_t eol = s.find("\r\n", pos);
        if (eol == std::string::npos) {
            char tmp[16384];
            int n = recv(sock, tmp, sizeof(tmp), 0);
            if (n <= 0) return false;
            s.append(tmp, n);
            eol = s.find("\r\n", pos);
            if (eol == std::string::npos) continue;
        }
        std::string sizePart = s.substr(pos, eol - pos);
        size_t semi = sizePart.find(';');
        if (semi != std::string::npos) sizePart = sizePart.substr(0, semi);
        long chunkSize = 0;
        try { chunkSize = std::stoi(sizePart, nullptr, 16); } catch (...) { return false; }
        if (chunkSize == 0) return true;
        size_t dataStart = eol + 2;
        if (dataStart + (size_t)chunkSize > s.size()) {
            char tmp[65536];
            size_t have = s.size() - dataStart;
            while (have < (size_t)chunkSize) {
                int nread = (int)std::min<size_t>(chunkSize - have, sizeof(tmp));
                int n = recv(sock, tmp, nread, 0);
                if (n <= 0) return false;
                s.append(tmp, n); have += (size_t)n;
            }
        }
        out.insert(out.end(), s.begin() + dataStart, s.begin() + dataStart + (size_t)chunkSize);
        pos = dataStart + (size_t)chunkSize + 2;
    }
}

bool readResponse(SOCKET sock, long& status, std::string& headerBlock, std::vector<uint8_t>& body) {
    std::string raw;
    char tmp[16384];
    while (true) {
        int n = recv(sock, tmp, sizeof(tmp), 0);
        if (n <= 0) return false;
        raw.append(tmp, n);
        size_t b = raw.find("\r\n\r\n");
        if (b != std::string::npos) break;
        if (raw.size() > 65536) break;
    }
    size_t headerEnd = raw.find("\r\n\r\n");
    if (headerEnd == std::string::npos) { status = 0; return false; }
    headerBlock = raw.substr(0, headerEnd);
    size_t sp1 = headerBlock.find(' ');
    if (sp1 != std::string::npos) {
        size_t sp2 = headerBlock.find(' ', sp1 + 1);
        std::string codeStr = sp2 == std::string::npos ? headerBlock.substr(sp1 + 1) : headerBlock.substr(sp1 + 1, sp2 - sp1 - 1);
        try { status = std::stoi(codeStr); } catch (...) { status = 0; }
    }
    std::string clen = findHeader(headerBlock, "content-length");
    std::string te = findHeader(headerBlock, "transfer-encoding");
    long contentLength = -1;
    if (!clen.empty()) { try { contentLength = std::stol(clen); } catch (...) { contentLength = -1; } }
    bool chunked = (te.find("chunked") != std::string::npos);
    std::vector<uint8_t> buf(raw.begin() + (ptrdiff_t)headerEnd + 4, raw.end());
    if (chunked) {
        std::vector<uint8_t> decoded;
        if (!decodeChunked(sock, buf, decoded)) return false;
        body = std::move(decoded);
        return true;
    }
    if (contentLength >= 0) {
        while ((long)buf.size() < contentLength) {
            int n = recv(sock, tmp, sizeof(tmp), 0);
            if (n <= 0) break;
            buf.insert(buf.end(), tmp, tmp + n);
        }
    } else {
        while (true) {
            int n = recv(sock, tmp, sizeof(tmp), 0);
            if (n <= 0) break;
            buf.insert(buf.end(), tmp, tmp + n);
        }
    }
    body = std::move(buf);
    return true;
}

std::string headerToLower(const std::string& v) {
    std::string r = v;
    for (char& c : r) c = (char)tolower((unsigned char)c);
    return r;
}

} // namespace

HttpClient::HttpClient(const std::string& proxy, const std::string& userAgent)
: m_ua(userAgent.empty() ? "Mozilla/5.0 (Windows 10; map-download)" : userAgent), m_proxy(proxy) {
    ensureWSA();
}

HttpClient::~HttpClient() {
    std::lock_guard<std::mutex> lk(m_mtx);
    for (auto& kv : m_pool) closesocket(kv.second.sock);
    m_pool.clear();
}

HttpRes HttpClient::getFileBytes(const std::string& url0, int retry) {
    const int maxAttempts = retry + 1;
    for (int attempt = 0; attempt < maxAttempts; ++attempt) {
        if (attempt > 0) Sleep(800 * (attempt == 1 ? 1 : attempt));
        std::string url = url0;
        bool okOnce = false;
        for (int redir = 0; redir < 8 && !url.empty(); ++redir) {
            std::string scheme, host, path; int port = 80;
            if (!parseUrl(url, scheme, host, port, path)) break;
            bool useProxy = !m_proxy.empty();
            std::string proxyHost = m_proxy; int proxyPort = 80;
            if (useProxy) {
                size_t colon = proxyHost.rfind(':');
                if (colon != std::string::npos && colon + 1 < proxyHost.size()) {
                    try { proxyPort = std::stoi(proxyHost.substr(colon + 1)); } catch (...) {}
                    proxyHost = proxyHost.substr(0, colon);
                }
            }
            std::string connKey = useProxy ? (proxyHost + ":" + std::to_string(proxyPort)) : (host + ":" + std::to_string(port));

            SOCKET sock;
            {
                std::lock_guard<std::mutex> lk(m_mtx);
                auto it = m_pool.find(connKey);
                if (it != m_pool.end() && it->second.sock != INVALID_SOCKET) {
                    sock = it->second.sock;
                } else {
                    sock = connectTo(host, port, proxyHost, proxyPort, useProxy);
                    if (sock == INVALID_SOCKET) break;
                    PConn c{}; c.sock = sock; c.host = host; c.port = port;
                    m_pool[connKey] = c;
                }
            }

            std::string req;
            if (useProxy) {
                req = "GET http://" + host + path + " HTTP/1.1\r\n";
                req += "Host: " + host + "\r\n";
            } else {
                req = "GET " + path + " HTTP/1.1\r\n";
                req += "Host: " + host + ":" + std::to_string(port) + "\r\n";
            }
            req += "User-Agent: " + m_ua + "\r\n";
            req += "Accept: */*\r\n";
            req += "Connection: keep-alive\r\n\r\n";
            long status = 0; std::string headerBlock; std::vector<uint8_t> body;
            bool got = sendAll(sock, req) && readResponse(sock, status, headerBlock, body);

            std::string connHdr = headerToLower(findHeader(headerBlock, "connection"));
            bool serverClose = (connHdr == "close" || connHdr == "terminate");

            if (!got || serverClose) {
                std::lock_guard<std::mutex> lk(m_mtx);
                auto it = m_pool.find(connKey);
                if (it != m_pool.end() && it->second.sock != INVALID_SOCKET) closesocket(it->second.sock);
                m_pool.erase(connKey);
            }

            if (!got) break;
            if (status >= 300 && status < 400) {
                std::string loc = findHeader(headerBlock, "location");
                if (!loc.empty()) { url = resolveUrl(url, loc); continue; }
            }
            res_status:;
            if ((status >= 200 && status < 400) || (status == 0 && !body.empty())) {
                HttpRes r; r.ok = true; r.status = status; r.data = std::move(body); return r;
            }
            break;
        }
        if (okOnce) { /* reserved */ }
    }
    HttpRes res; res.ok = false; res.status = 0; return res;
}
