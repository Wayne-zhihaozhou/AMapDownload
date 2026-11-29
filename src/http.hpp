#pragma once
#include <string>
#include <vector>
#include <cstdint>

// HTTP response result: ok=request success, status=HTTP code, data=raw bytes.
struct HttpRes {
    bool ok;
    long status;
    std::vector<uint8_t> data;
};

// Winsock-based HTTP/1.1 GET client with proxy support. No external DLL beyond the
// core Windows socket library (ws2_32); fully self-contained C++ implementation.
class HttpClient {
public:
    explicit HttpClient(const std::string& proxy = "", const std::string& userAgent = "");
    ~HttpClient();
    HttpRes getFileBytes(const std::string& url, int retry);
private:
    std::string m_ua;
    std::string m_proxy;   // "host:port" HTTP-proxy target, "" => direct connect
};