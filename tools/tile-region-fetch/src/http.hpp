#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <mutex>
#include <map>

#include <winsock2.h>
#include <ws2tcpip.h>

struct HttpRes {
    bool ok;
    long status;
    std::vector<uint8_t> data;
};

class HttpClient {
public:
    explicit HttpClient(const std::string& proxy = "", const std::string& userAgent = "");
    ~HttpClient();
    HttpRes getFileBytes(const std::string& url, int retry);
private:
    struct PConn { SOCKET sock; std::string host; int port; };

    std::string m_ua;
    std::string m_proxy;
    std::map<std::string, PConn> m_pool;
    std::mutex m_mtx;
};
