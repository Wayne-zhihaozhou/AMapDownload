#include "platform.hpp"
#include <thread>
#include <chrono>

#if !defined(_WIN32)
#  include <signal.h>
#endif

namespace platform {

void init_network() {
#if defined(_WIN32)
    static bool inited = false;
    if (inited) return;
    WSADATA d{};
    if (WSAStartup(MAKEWORD(2, 2), &d) == 0) inited = true;
#else
    static bool done = false;
    if (done) return;
    done = true;
    std::signal(SIGPIPE, SIG_IGN);
#endif
}

void sleep_ms(int ms) {
    if (ms <= 0) return;
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

bool make_dirs(const std::string& path) {
    if (path.empty()) return true;
#if defined(_WIN32)
    for (size_t i = 1; i <= path.size(); ++i) {
        char c = path[i - 1];
        if (c == '/' || c == 92) {
            std::string sub = path.substr(0, i);
            if (sub.size() > 2 && sub[1] == ':') CreateDirectoryA(sub.c_str(), nullptr);
            else if (sub != "." && sub != "/") CreateDirectoryA(sub.c_str(), nullptr);
        }
    }
    return true;
#else
    std::string cur;
    for (size_t i = 0; i < path.size(); ++i) {
        char c = path[i];
        cur.push_back(c);
        if (c == '/') mkdir(cur.c_str(), 0755);
    }
    mkdir(path.c_str(), 0755);
    return true;
#endif
}

int cpu_count() {
#if defined(_WIN32)
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    if (si.dwNumberOfProcessors > 0) return (int)si.dwNumberOfProcessors;
#else
    long n = sysconf(_SC_NPROCESSORS_ONLN);
    if (n > 0) return (int)n;
#endif
    unsigned int hc = std::thread::hardware_concurrency();
    return hc > 0 ? (int)hc : 4;
}

plat_socket_t socket_close(plat_socket_t s) {
#if defined(_WIN32)
    if (s == PLAT_SOCKET_INVALID) return s;
    closesocket(s);
#else
    if (s < 0) return s;
    close(s);
#endif
    return s;
}

int plat_send(plat_socket_t s, const char* buf, size_t len) {
#if defined(_WIN32)
    size_t sent = 0;
    while (sent < len) {
        int n = send(s, buf + sent, (int)(len - sent), 0);
        if (n == SOCKET_ERROR) return -1;
        sent += (size_t)n;
    }
    return (int)sent;
#else
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(s, buf + sent, len - sent, 0);
        if (n == -1) {
            if (errno == EINTR) continue;
            return -1;
        }
        sent += (size_t)n;
    }
    return (int)sent;
#endif
}

int plat_recv(plat_socket_t s, char* buf, size_t len) {
#if defined(_WIN32)
    int n = recv(s, buf, (int)len, 0);
    if (n == SOCKET_ERROR) return -1;
    return n;
#else
    for (;;) {
        ssize_t n = recv(s, buf, len, 0);
        if (n == -1) {
            if (errno == EINTR) continue;
            return -1;
        }
        return (int)n;
    }
#endif
}

bool set_timeout(plat_socket_t s, int ms_rcv, int ms_snd) {
#if defined(_WIN32)
    int v = ms_rcv;
    if (setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&v, sizeof(v)) != 0) return false;
    v = ms_snd;
    if (setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char*)&v, sizeof(v)) != 0) return false;
    return true;
#else
    struct timeval tv;
    tv.tv_sec = ms_rcv / 1000;
    tv.tv_usec = (ms_rcv % 1000) * 1000;
    if (setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) != 0) return false;
    tv.tv_sec = ms_snd / 1000;
    tv.tv_usec = (ms_snd % 1000) * 1000;
    if (setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) != 0) return false;
    return true;
#endif
}

}