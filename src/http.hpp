#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <mutex>
#include <map>

#include <winsock2.h>
#include <ws2tcpip.h>

struct http_res {
    bool ok;
    long status;
    std::vector<uint8_t> data;
};

class http_client {
public:
    explicit http_client(const std::string& proxy = "", const std::string& user_agent = "");
    ~http_client();
    http_res get_file_bytes(const std::string& url, int retry);
private:
    struct p_conn { SOCKET sock; std::string host; int port; };

    std::string m_ua_;
    std::string m_proxy_;
    std::map<std::string, p_conn> m_pool_;
    std::mutex m_mtx_;
};
