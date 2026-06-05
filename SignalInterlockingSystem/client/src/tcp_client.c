/**
 * @file tcp_client.c
 * @brief TCP 客户端实现
 */

#include "tcp_client.h"
#include "protocol.h"
#include "platform.h"
#include "logger.h"
#include <string.h>
#include <stdio.h>

int tcp_client_init(TcpClient* client, const char* ip, int port) {
    if (client == NULL) return -1;
    memset(client, 0, sizeof(TcpClient));
    strncpy(client->server_ip, ip, sizeof(client->server_ip) - 1);
    client->server_port = port;
    client->socket_fd = INVALID_SOCKET_VAL;
    client->connected = 0;

    SOCKET_INIT();

    return 0;
}

int tcp_client_connect(TcpClient* client) {
    if (client == NULL) return -1;

    client->socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (client->socket_fd == INVALID_SOCKET_VAL) {
        LOG_ERROR("客户端: 创建 socket 失败");
        return -1;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((uint16_t)client->server_port);
    addr.sin_addr.s_addr = inet_addr(client->server_ip);

    if (connect(client->socket_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        LOG_ERROR("客户端: 连接 %s:%d 失败", client->server_ip, client->server_port);
        CLOSE_SOCKET(client->socket_fd);
        client->socket_fd = INVALID_SOCKET_VAL;
        return -1;
    }

    client->connected = 1;
    LOG_INFO("客户端: 已连接到 %s:%d", client->server_ip, client->server_port);
    return 0;
}

int tcp_client_send(TcpClient* client, uint8_t msg_type,
                     const uint8_t* body, uint32_t body_len) {
    if (client == NULL || !client->connected) return -1;

    uint8_t buf[HEADER_SIZE + MAX_BODY_SIZE];
    int total_len = protocol_pack(buf, msg_type, body, body_len);
    if (total_len < 0) return -1;

    return (int)send(client->socket_fd, (const char*)buf, total_len, 0);
}

int tcp_client_recv(TcpClient* client, uint8_t* buf, int buf_size) {
    if (client == NULL || !client->connected) return -1;
    return (int)recv(client->socket_fd, (char*)buf, buf_size, 0);
}

void tcp_client_disconnect(TcpClient* client) {
    if (client == NULL) return;
    if (client->socket_fd != INVALID_SOCKET_VAL) {
        CLOSE_SOCKET(client->socket_fd);
    }
    client->connected = 0;
    SOCKET_CLEANUP();
    LOG_INFO("客户端: 已断开连接");
}
