#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <windows.h>

// HTTP response result: ok=request success, status=HTTP code, data=raw bytes.
struct HttpRes {
    bool ok;
    long status;
    std::vector<uint8_t> data;
};

// Wininet-based HTTP GET client with proxy support.
class HttpClient {
public:
    HttpClient(const std::string& proxy = "", const std::string& userAgent = "");
    ~HttpClient();
    HttpRes getFileBytes(const std::string& url, int retry);
private:
    std::string m_ua;
    std::string m_proxy;
    void* m_hOpen;
};