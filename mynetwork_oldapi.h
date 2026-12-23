#ifndef MYNETWORK
#define MYNETWORK

#include <stdio.h>
#include <string.h>

#ifdef _WIN32

#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET my_socket;
typedef int socklen_t;

#else

#include <sys/types.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
typedef int my_socket;
#define INVALID_SOCKET -1

#endif

typedef my_socket my_tcp_socket;
typedef my_socket my_tcp_server;
typedef my_socket my_udp_socket;

void init_network() {
#ifdef _WIN32
	WSADATA wsa;
	WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
}

void quit_network() {
#ifdef _WIN32
	WSACleanup();
#endif
}

void socket_close(my_socket* sock) {
#ifdef _WIN32
	closesocket(*sock);
#else
	close(*sock);
#endif
	*sock = INVALID_SOCKET;
}

static void static_format_addr(const struct sockaddr_in* addr, char* ip_buf, int ip_buf_len);
static void static_fill_addr(my_socket sock, int peer, char* ip_buf, int ip_buf_len);
static my_socket static_make(const char* ip_buf, int passive, int sock_type);

void socket_info(my_socket sock, char* ip_buf, int ip_buf_len) {
	static_fill_addr(sock, 0, ip_buf, ip_buf_len);
}

int socket_available(my_socket sock) {
	fd_set r = {0};
	FD_SET(sock, &r);
	struct timeval tv = {0, 0};
#ifdef _WIN32
	return select(0, &r, NULL, NULL, &tv);
#else
	return select((int)sock + 1, &r, NULL, NULL, &tv);
#endif
}

my_tcp_server tcp_listen(const char* ip_buf) {
	return static_make(ip_buf, 1, 1);
}

my_tcp_socket tcp_accept(my_tcp_server server) {
	return accept(server, NULL, NULL);
}

my_tcp_socket tcp_connect(const char* ip_buf) {
	return static_make(ip_buf, 0, 1);
}

int tcp_write(my_tcp_socket sock, const char* byte_buf, int byte_len) {
	return send(sock, byte_buf, byte_len, 0);
}

int tcp_read(my_tcp_socket sock, char* byte_buf, int byte_len) {
	int n = recv(sock, byte_buf, byte_len, 0);
	if(n <= 0) return -1;
	return n;
}

void tcp_peer(my_tcp_socket sock, char* ip_buf, int ip_buf_len) {
	static_fill_addr(sock, 1, ip_buf, ip_buf_len);
}

my_udp_socket udp_bind(const char* ip_buf) {
	return static_make(ip_buf, 1, 2);
}

int udp_write(my_udp_socket sock, const char* byte_buf, int byte_len, const char* ip_buf) {
	int temp_port = -1;
	char temp_ip[64] = {0};
	if(sscanf(ip_buf, "%63[^:]:%d", temp_ip, &temp_port) != 2) return -1;
	struct sockaddr_in to = {0};
	to.sin_family = AF_INET;
	to.sin_port = htons((unsigned short)temp_port);
	if(inet_pton(AF_INET, temp_ip, &to.sin_addr) != 1) return -1;
	return sendto(sock, byte_buf, byte_len, 0, (struct sockaddr*)&to, sizeof to);
}

int udp_read(my_udp_socket sock, char* byte_buf, int byte_len, char* ip_buf, int ip_buf_len) {
	struct sockaddr_in from = {0};
	socklen_t from_len = sizeof from;
	int n = recvfrom(sock, byte_buf, byte_len, 0, (struct sockaddr*)&from, &from_len);
	memset(ip_buf, 0, ip_buf_len);
	if(n < 0) return -1;
	static_format_addr(&from, ip_buf, ip_buf_len);
	return n;
}

static void static_format_addr(const struct sockaddr_in* addr, char* ip_buf, int ip_buf_len) {
	char temp_ip[INET_ADDRSTRLEN] = {0};
	if(!inet_ntop(AF_INET, &addr->sin_addr, temp_ip, sizeof temp_ip)) return;
	snprintf(ip_buf, ip_buf_len, "%s:%d", temp_ip, ntohs(addr->sin_port));
}

static void static_fill_addr(my_socket sock, int peer, char* ip_buf, int ip_buf_len) {
	struct sockaddr_in addr;
	socklen_t len = sizeof addr;
	memset(ip_buf, 0, ip_buf_len);
	int(*get_name)(my_socket, struct sockaddr*, socklen_t*) = peer ? getpeername : getsockname;
	if(get_name(sock, (struct sockaddr*)&addr, &len)) return;
	static_format_addr(&addr, ip_buf, ip_buf_len);
}

static my_socket static_make(const char* ip_buf, int passive, int sock_type) {
	char temp_ip[64] = {0}, temp_port[8] = {0};
	if(sscanf(ip_buf, "%63[^:]:%7s", temp_ip, temp_port) != 2) return INVALID_SOCKET;
	struct addrinfo hints = {0}, * res = NULL;
	hints.ai_family = AF_INET;
	hints.ai_socktype = sock_type;
	hints.ai_flags = passive;
	if(getaddrinfo(temp_ip, temp_port, &hints, &res)) return INVALID_SOCKET;
	my_socket s = INVALID_SOCKET;
	for(struct addrinfo* p = res; p; p = p->ai_next) {
		s = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
		if(s == INVALID_SOCKET) continue;
		if(passive) {
			int opt = 1;
			setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof opt);
			if(!bind(s, p->ai_addr, p->ai_addrlen)) {
				if(sock_type == 2 || !listen(s, SOMAXCONN)) break;
			}
		}
		else if(!connect(s, p->ai_addr, p->ai_addrlen)) break;
		socket_close(&s);
	}
	freeaddrinfo(res);
	return s;
}

#endif
