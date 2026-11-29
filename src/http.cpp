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

namespace {

#ifndef SO_CONNECT_TIMEOUT
#define SO_CONNECT_TIMEOUT 0x1206
#endif
#ifndef TCP_NODELAY
#define TCP_NODELAY 1
#endif

struct dns_entry { addrinfo* res; uint64_t expire_ms; };

std::map<std::string, dns_entry> g_dns_cache;
std::mutex g_dns_mutex;

void ensure_wsa() {
    static bool s_inited = false;
    if (s_inited) return;
    WSADATA d{};
    if (WSAStartup(MAKEWORD(2, 2), &d) == 0) s_inited = true;
}

addrinfo* dns_resolve(const std::string& host, const std::string& port_str) {
    std::lock_guard<std::mutex> lk(g_dns_mutex);
    std::string key = host + ":" + port_str;
    uint64_t now = GetTickCount64();
    auto it = g_dns_cache.find(key);
    if (it != g_dns_cache.end() && it->second.expire_ms > now) return it->second.res;
    if (it != g_dns_cache.end()) { freeaddrinfo(it->second.res); g_dns_cache.erase(it); }
    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* res = nullptr;
    if (getaddrinfo(host.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) return nullptr;
    g_dns_cache[key] = { res, now + 300000ULL };
    return res;
}

bool parse_url(const std::string& url, std::string& scheme, std::string& host, int& port, std::string& path) {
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

bool send_all(SOCKET sock, const std::string& data) {
    size_t sent = 0;
    while (sent < data.size()) {
        int n = send(sock, data.c_str() + sent, (int)(data.size() - sent), 0);
        if (n == SOCKET_ERROR) return false;
        sent += (size_t)n;
    }
    return true;
}

SOCKET connect_to(const std::string& host, int port, const std::string& proxy_host, int proxy_port, bool use_proxy) {
    ensure_wsa();
    std::string conn_host = use_proxy ? proxy_host : host;
    int conn_port = use_proxy ? proxy_port : port;
    addrinfo* res = dns_resolve(conn_host, std::to_string(conn_port));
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

std::string find_header(const std::string& header_block, const std::string& name) {
    size_t pos = 0;
    while (pos < header_block.size()) {
        size_t eol = header_block.find("\r\n", pos);
        if (eol == std::string::npos) eol = header_block.size();
        std::string line = header_block.substr(pos, eol - pos);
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

std::string resolve_url(const std::string& base, const std::string& loc) {
    if (loc.empty()) return "";
    if (loc.size() >= 2 && loc[0] == '/' && loc[1] == '/') return loc;
    if (loc.find("://") != std::string::npos) return loc;
    std::string scheme, host, path; int port = 80;
    parse_url(base, scheme, host, port, path);
    size_t slash = path.rfind('/');
    std::string dir = slash == std::string::npos ? "/" : path.substr(0, slash + 1);
    return scheme + "://" + host + dir + loc;
}

bool decode_chunked(SOCKET sock, std::vector<uint8_t>& initial, std::vector<uint8_t>& out) {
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
        std::string size_part = s.substr(pos, eol - pos);
        size_t semi = size_part.find(';');
        if (semi != std::string::npos) size_part = size_part.substr(0, semi);
        long chunk_size = 0;
        try { chunk_size = std::stoi(size_part, nullptr, 16); } catch (...) { return false; }
        if (chunk_size == 0) return true;
        size_t data_start = eol + 2;
        if (data_start + (size_t)chunk_size > s.size()) {
            char tmp[65536];
            size_t have = s.size() - data_start;
            while (have < (size_t)chunk_size) {
                int nread = (int)std::min<size_t>(chunk_size - have, sizeof(tmp));
                int n = recv(sock, tmp, nread, 0);
                if (n <= 0) return false;
                s.append(tmp, n); have += (size_t)n;
            }
        }
        out.insert(out.end(), s.begin() + data_start, s.begin() + data_start + (size_t)chunk_size);
        pos = data_start + (size_t)chunk_size + 2;
    }
}

bool read_response(SOCKET sock, long& status, std::string& header_block, std::vector<uint8_t>& body) {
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
    size_t header_end = raw.find("\r\n\r\n");
    if (header_end == std::string::npos) { status = 0; return false; }
    header_block = raw.substr(0, header_end);
    size_t sp1 = header_block.find(' ');
    if (sp1 != std::string::npos) {
        size_t sp2 = header_block.find(' ', sp1 + 1);
        std::string code_str = sp2 == std::string::npos ? header_block.substr(sp1 + 1) : header_block.substr(sp1 + 1, sp2 - sp1 - 1);
        try { status = std::stoi(code_str); } catch (...) { status = 0; }
    }
    std::string clen = find_header(header_block, "content-length");
    std::string te = find_header(header_block, "transfer-encoding");
    long content_length = -1;
    if (!clen.empty()) { try { content_length = std::stol(clen); } catch (...) { content_length = -1; } }
    bool chunked = (te.find("chunked") != std::string::npos);
    std::vector<uint8_t> buf(raw.begin() + (ptrdiff_t)header_end + 4, raw.end());
    if (chunked) {
        std::vector<uint8_t> decoded;
        if (!decode_chunked(sock, buf, decoded)) return false;
        body = std::move(decoded);
        return true;
    }
    if (content_length >= 0) {
        while ((long)buf.size() < content_length) {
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

std::string header_to_lower(const std::string& v) {
    std::string r = v;
    for (char& c : r) c = (char)tolower((unsigned char)c);
    return r;
}

}

http_client::http_client(const std::string& proxy, const std::string& user_agent)
: m_ua_(user_agent.empty() ? "Mozilla/5.0 (Windows 10; map-download)" : user_agent), m_proxy_(proxy) {
    ensure_wsa();
}

http_client::~http_client() {
    std::lock_guard<std::mutex> lk(m_mtx_);
    for (auto& kv : m_pool_) closesocket(kv.second.sock);
    m_pool_.clear();
}

http_res http_client::get_file_bytes(const std::string& url0, int retry) {
    const int max_attempts = retry + 1;
    for (int attempt = 0; attempt < max_attempts; ++attempt) {
        if (attempt > 0) Sleep(800 * (attempt == 1 ? 1 : attempt));
        std::string url = url0;
        bool ok_once = false;
        for (int redir = 0; redir < 8 && !url.empty(); ++redir) {
            std::string scheme, host, path; int port = 80;
            if (!parse_url(url, scheme, host, port, path)) break;
            bool use_proxy = !m_proxy_.empty();
            std::string proxy_host = m_proxy_; int proxy_port = 80;
            if (use_proxy) {
                size_t colon = proxy_host.rfind(':');
                if (colon != std::string::npos && colon + 1 < proxy_host.size()) {
                    try { proxy_port = std::stoi(proxy_host.substr(colon + 1)); } catch (...) {}
                    proxy_host = proxy_host.substr(0, colon);
                }
            }
            std::string conn_key = use_proxy ? (proxy_host + ":" + std::to_string(proxy_port)) : (host + ":" + std::to_string(port));

            SOCKET sock;
            {
                std::lock_guard<std::mutex> lk(m_mtx_);
                auto it = m_pool_.find(conn_key);
                if (it != m_pool_.end() && it->second.sock != INVALID_SOCKET) {
                    sock = it->second.sock;
                } else {
                    sock = connect_to(host, port, proxy_host, proxy_port, use_proxy);
                    if (sock == INVALID_SOCKET) break;
                    p_conn c{}; c.sock = sock; c.host = host; c.port = port;
                    m_pool_[conn_key] = c;
                }
            }

            std::string req;
            if (use_proxy) {
                req = "GET http://" + host + path + " HTTP/1.1\r\n";
                req += "Host: " + host + "\r\n";
            } else {
                req = "GET " + path + " HTTP/1.1\r\n";
                req += "Host: " + host + ":" + std::to_string(port) + "\r\n";
            }
            req += "User-Agent: " + m_ua_ + "\r\n";
            req += "Accept: */*\r\n";
            req += "Connection: keep-alive\r\n\r\n";
            long status = 0; std::string header_block; std::vector<uint8_t> body;
            bool got = send_all(sock, req) && read_response(sock, status, header_block, body);

            std::string conn_hdr = header_to_lower(find_header(header_block, "connection"));
            bool server_close = (conn_hdr == "close" || conn_hdr == "terminate");

            if (!got || server_close) {
                std::lock_guard<std::mutex> lk(m_mtx_);
                auto it = m_pool_.find(conn_key);
                if (it != m_pool_.end() && it->second.sock != INVALID_SOCKET) closesocket(it->second.sock);
                m_pool_.erase(conn_key);
            }

            if (!got) break;
            if (status >= 300 && status < 400) {
                std::string loc = find_header(header_block, "location");
                if (!loc.empty()) { url = resolve_url(url, loc); continue; }
            }
            res_status:;
            if ((status >= 200 && status < 400) || (status == 0 && !body.empty())) {
                http_res r; r.ok = true; r.status = status; r.data = std::move(body); return r;
            }
            break;
        }
        if (ok_once) {}
    }
    http_res res; res.ok = false; res.status = 0; return res;
}
