#define NOMINMAX
#include "http.hpp"
#include <windows.h>
#include <wininet.h>
#pragma comment(lib, "wininet.lib")

#ifndef INTERNET_INFO_HTTP_STATUS_CODE
#define INTERNET_INFO_HTTP_STATUS_CODE 12
#endif
#ifndef INTERNET_FLAG_NO_READ_CONTROL
#define INTERNET_FLAG_NO_READ_CONTROL 0x80000000
#endif
#ifndef INTERNET_OPTION_RECV_TIMEOUT
#define INTERNET_OPTION_RECV_TIMEOUT 30
#endif

// Direct by default; pass a non-empty proxy string to route through an HTTP proxy.
HttpClient::HttpClient(const std::string& proxy, const std::string& userAgent)
: m_ua(userAgent.empty() ? "Mozilla/5.0 (Windows 10; map-download)" : userAgent){
    m_proxy = proxy;
    DWORD kind = proxy.empty() ? INTERNET_OPEN_TYPE_DIRECT : INTERNET_OPEN_TYPE_PROXY;
    m_hOpen = (void*)InternetOpen(m_ua.c_str(), kind,
                           proxy.empty() ? NULL : (LPSTR)(LPCTSTR)proxy.c_str(), NULL, 0);
    if (m_hOpen){
        DWORD tConnect=15000, tSend=15000, tRecv=15000;
        InternetSetOption((HINTERNET)m_hOpen, INTERNET_OPTION_CONNECT_TIMEOUT,&tConnect,sizeof(tConnect));
        InternetSetOption((HINTERNET)m_hOpen, INTERNET_OPTION_SEND_TIMEOUT,&tSend,sizeof(tSend));
        InternetSetOption((HINTERNET)m_hOpen, INTERNET_OPTION_RECV_TIMEOUT,&tRecv,sizeof(tRecv));
    }
}

HttpClient::~HttpClient(){ if (m_hOpen) InternetCloseHandle((HINTERNET)m_hOpen); }

HttpRes HttpClient::getFileBytes(const std::string& url, int retry){
    HttpRes res; res.ok = false; res.status = 0;
    for (int attempt = 0; attempt <= retry; ++attempt){
        if (attempt > 0) Sleep(1000 * (attempt == 1 ? 1 : attempt));
        if (m_hOpen == NULL){ return res; }
        HINTERNET hUrl = InternetOpenUrl((HINTERNET)m_hOpen, url.c_str(), NULL, 0,
            INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_READ_CONTROL | INTERNET_FLAG_NO_COOKIES, 0);
        if (hUrl){
            DWORD code = 0, sz = sizeof(DWORD);
            bool haveStatus = HttpQueryInfo(hUrl, INTERNET_INFO_HTTP_STATUS_CODE, &code, &sz, 0);
            std::vector<uint8_t> buf;
            while (true){
                uint8_t tmp[65536]; DWORD n = 0;
                if (!InternetReadFile(hUrl, tmp, sizeof(tmp), &n) || n == 0) break;
                buf.insert(buf.end(), tmp, tmp + n);
            }
            InternetCloseHandle(hUrl);
            res.status = haveStatus ? (long)code : 0;
            if ((haveStatus && code >= 200 && code < 400) || (!haveStatus && !buf.empty())){
                res.data = std::move(buf); res.ok = true; return res;
            }
        }
    }
    res.ok = false;
    return res;
}
