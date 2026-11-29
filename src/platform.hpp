#pragma once
#include <string>
#include <cstddef>

#if defined(_WIN32)
#  include <winsock2.h>
#  include <ws2tcpip.h>
   typedef SOCKET plat_socket_t;
#  define PLAT_SOCKET_INVALID INVALID_SOCKET
#else
#  include <unistd.h>
#  include <sys/socket.h>
#  include <sys/types.h>
#  include <sys/stat.h>
#  include <sys/select.h>
#  include <sys/time.h>
#  include <netinet/in.h>
#  include <netinet/tcp.h>
#  include <fcntl.h>
#  include <netdb.h>
#  include <arpa/inet.h>
#  include <cerrno>
   typedef int plat_socket_t;
#  define PLAT_SOCKET_INVALID (-1)
#endif

namespace platform {

void init_network();
void sleep_ms(int ms);
bool make_dirs(const std::string& path);
int cpu_count();

plat_socket_t socket_close(plat_socket_t s);
int plat_send(plat_socket_t s, const char* buf, size_t len);
int plat_recv(plat_socket_t s, char* buf, size_t len);
bool set_timeout(plat_socket_t s, int ms_rcv, int ms_snd);

}