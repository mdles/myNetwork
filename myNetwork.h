#ifndef MYNETWORK_H
#define MYNETWORK_H

#include <winsock2.h>
#include <ws2tcpip.h>
#include <string>
#include <cstdio>

/* ==================== 声明 ==================== */

void init_network();
void quit_network();

/* 本机绑定地址 "ip:port"，失败返回空串 */
std::string sock_local(SOCKET sock);
/* 对端地址 "ip:port"，失败返回空串 */
std::string tcp_peer(SOCKET sock);
/* 关闭并置为 INVALID_SOCKET；传 INVALID_SOCKET 或已关闭的句柄也安全 */
void sock_close(SOCKET& sock);

/* 绑定 UDP 地址，失败返回 INVALID_SOCKET */
SOCKET udp_bind(const std::string& local_addr);
/* 成功返回字节数（0 = 空数据报），失败 -1；成功时覆盖 peer_addr 和 bytes */
long udp_read(SOCKET sock, std::string& peer_addr, std::string& bytes);
/* 成功返回发送字节数；地址非法或超过 65507 返回 -1 */
long udp_write(SOCKET sock, const std::string& peer_addr, const std::string& bytes);

/* 监听并等待一个连接，返回连接 socket（监听 socket 已关闭），失败 INVALID_SOCKET */
SOCKET tcp_listen(const std::string& local_addr);
/* 创建并连接，失败返回 INVALID_SOCKET */
SOCKET tcp_connect(const std::string& peer_addr);
/* 一次 recv：>0 本次字节数（覆盖 bytes），0 对端关闭，-1 出错 */
long tcp_read(SOCKET sock, std::string& bytes);
/* 循环发送直到发完：成功返回发送总字节数，失败 -1 */
long tcp_write(SOCKET sock, const std::string& bytes);

/* ==================== 实现 ==================== */

inline void init_network() {
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
}

inline void quit_network() {
    WSACleanup();
}

/* "ip:port" -> sockaddr_in，只支持数字 IPv4 */
static inline bool parse_addr(const std::string& str, sockaddr_in& addr) {
    char ip[64] = {};
    unsigned short port = 0;
    if (sscanf(str.c_str(), "%63[^:]:%hu", ip, &port) != 2) return false;
    addr = {};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    return inet_pton(AF_INET, ip, &addr.sin_addr) == 1;
}

static inline std::string format_addr(const sockaddr_in& addr) {
    char ip[INET_ADDRSTRLEN] = {};
    if (!inet_ntop(AF_INET, &addr.sin_addr, ip, sizeof ip)) return {};
    char buf[64] = {};
    snprintf(buf, sizeof buf, "%s:%u", ip, (unsigned)ntohs(addr.sin_port));
    return buf;
}

inline std::string sock_local(SOCKET sock) {
    sockaddr_in addr;
    int len = sizeof addr;
    if (sock == INVALID_SOCKET || getsockname(sock, (sockaddr*)&addr, &len) == SOCKET_ERROR)
        return {};
    return format_addr(addr);
}

inline std::string tcp_peer(SOCKET sock) {
    sockaddr_in addr;
    int len = sizeof addr;
    if (sock == INVALID_SOCKET || getpeername(sock, (sockaddr*)&addr, &len) == SOCKET_ERROR)
        return {};
    return format_addr(addr);
}

inline void sock_close(SOCKET& sock) {
    if (sock != INVALID_SOCKET) closesocket(sock);
    sock = INVALID_SOCKET;
}

inline SOCKET udp_bind(const std::string& local_addr) {
    sockaddr_in addr;
    if (!parse_addr(local_addr, addr)) return INVALID_SOCKET;
    SOCKET s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;
    if (bind(s, (sockaddr*)&addr, sizeof addr) == SOCKET_ERROR) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

inline long udp_read(SOCKET sock, std::string& peer_addr, std::string& bytes) {
    if (sock == INVALID_SOCKET) return -1;
    char buf[65536];
    sockaddr_in from;
    int from_len = sizeof from;
    int n = recvfrom(sock, buf, sizeof buf, 0, (sockaddr*)&from, &from_len);
    if (n < 0) return -1;
    bytes.assign(buf, n);
    peer_addr = format_addr(from);
    return n;
}

inline long udp_write(SOCKET sock, const std::string& peer_addr, const std::string& bytes) {
    sockaddr_in addr;
    if (sock == INVALID_SOCKET || !parse_addr(peer_addr, addr) || bytes.size() > 65507)
        return -1;
    int n = sendto(sock, bytes.data(), (int)bytes.size(), 0,
                   (sockaddr*)&addr, sizeof addr);
    return n < 0 ? -1 : n;
}

inline SOCKET tcp_listen(const std::string& local_addr) {
    sockaddr_in addr;
    if (!parse_addr(local_addr, addr)) return INVALID_SOCKET;
    SOCKET l = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (l == INVALID_SOCKET) return INVALID_SOCKET;
    if (bind(l, (sockaddr*)&addr, sizeof addr) == SOCKET_ERROR ||
        listen(l, SOMAXCONN) == SOCKET_ERROR) {
        closesocket(l);
        return INVALID_SOCKET;
    }
    SOCKET c = accept(l, nullptr, nullptr);
    closesocket(l);
    return c;
}

inline SOCKET tcp_connect(const std::string& peer_addr) {
    sockaddr_in addr;
    if (!parse_addr(peer_addr, addr)) return INVALID_SOCKET;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return INVALID_SOCKET;
    if (connect(s, (sockaddr*)&addr, sizeof addr) == SOCKET_ERROR) {
        closesocket(s);
        return INVALID_SOCKET;
    }
    return s;
}

inline long tcp_read(SOCKET sock, std::string& bytes) {
    if (sock == INVALID_SOCKET) return -1;
    char buf[65536];
    int n = recv(sock, buf, sizeof buf, 0);
    if (n < 0) return -1;
    bytes.assign(buf, n);
    return n;
}

inline long tcp_write(SOCKET sock, const std::string& bytes) {
    if (sock == INVALID_SOCKET) return -1;
    long total = 0;
    while ((size_t)total < bytes.size()) {
        int n = send(sock, bytes.data() + total, (int)(bytes.size() - total), 0);
        if (n <= 0) return -1;
        total += n;
    }
    return total;
}

#endif
