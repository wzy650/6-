/**
 * @file tcp_server.c
 * @brief TCP 服务端实现 — select 多路复用
 *
 * === 平台兼容 ===
 * 使用条件编译支持 Windows (Winsock2) 和 Linux/POSIX。
 * 在 VS2015 下编译时会使用 Winsock2 API。
 * 在 Linux/QNX 下编译时使用 POSIX socket API。
 *
 * === VS2015 特殊配置 ===
 * 项目属性 → 链接器 → 输入 → 附加依赖项: ws2_32.lib
 */

#include "tcp_server.h"
#include "protocol.h"
#include "platform.h"
#include "logger.h"
#include <string.h>
#include <stdio.h>

int tcp_server_init(TcpServer* server, int port) {
    if (server == NULL) return -1;
    memset(server, 0, sizeof(TcpServer));

    SOCKET_INIT();

    /* 创建 socket */
    server->server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server->server_fd == INVALID_SOCKET_VAL) {
        LOG_ERROR("创建 socket 失败: %d", GET_SOCKET_ERR());
        return -1;
    }

    /* 设置 SO_REUSEADDR — 允许地址重用 */
    int opt = 1;
    setsockopt(server->server_fd, SOL_SOCKET, SO_REUSEADDR,
               (const char*)&opt, sizeof(opt));

    /* 绑定地址和端口 */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);

    if (bind(server->server_fd, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERR) {
        LOG_ERROR("bind 失败 (端口 %d): %d", port, GET_SOCKET_ERR());
        CLOSE_SOCKET(server->server_fd);
        return -1;
    }

    /* 监听 */
    if (listen(server->server_fd, MAX_CLIENTS) == SOCKET_ERR) {
        LOG_ERROR("listen 失败: %d", GET_SOCKET_ERR());
        CLOSE_SOCKET(server->server_fd);
        return -1;
    }

    server->running = 1;
    LOG_INFO("TCP 服务端已启动，端口 %d", port);
    return 0;
}

int tcp_server_poll(TcpServer* server) {
    if (server == NULL || !server->running) return -1;

    fd_set read_fds;
    FD_ZERO(&read_fds);

    /* 监视服务端 socket */
    FD_SET(server->server_fd, &read_fds);
    socket_t max_fd = server->server_fd;

    /* 监视所有客户端 socket */
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].is_connected) {
            FD_SET(server->clients[i].socket_fd, &read_fds);
            if (server->clients[i].socket_fd > max_fd)
                max_fd = server->clients[i].socket_fd;
        }
    }

    struct timeval timeout;
    timeout.tv_sec = 0;
    timeout.tv_usec = 100000;  /* 100ms 超时 */

    /* === 知识点：select() I/O 多路复用 === */
    /* 同时监视多个 socket，有数据到达时唤醒 */
    /* select() 第一个参数在 POSIX 是最大 fd+1, Windows 忽略此参数 */
    int activity = select((int)max_fd + 1, &read_fds, NULL, NULL, &timeout);

    if (activity < 0) {
        LOG_ERROR("select 错误: %d", GET_SOCKET_ERR());
        return -1;
    }

    /* 新的连接请求 */
    if (FD_ISSET(server->server_fd, &read_fds)) {
        struct sockaddr_in client_addr;
        socklen_t addr_len = sizeof(client_addr);
        socket_t new_fd = accept(server->server_fd,
                                  (struct sockaddr*)&client_addr,
                                  &addr_len);
        if (new_fd != INVALID_SOCKET_VAL) {
            /* 找到一个空闲的客户端槽位 */
            int slot = -1;
            for (int i = 0; i < MAX_CLIENTS; i++) {
                if (!server->clients[i].is_connected) {
                    slot = i;
                    break;
                }
            }
            if (slot >= 0) {
                server->clients[slot].socket_fd = new_fd;
                server->clients[slot].is_connected = 1;
                strncpy(server->clients[slot].remote_ip,
                        inet_ntoa(client_addr.sin_addr),
                        sizeof(server->clients[slot].remote_ip) - 1);
                server->clients[slot].remote_port = ntohs(client_addr.sin_port);
                server->clients[slot].recv_len = 0;

                if (server->on_client_connect)
                    server->on_client_connect(slot, server->clients[slot].remote_ip);

                LOG_INFO("新客户端连接: %s:%d (slot=%d)",
                         server->clients[slot].remote_ip,
                         server->clients[slot].remote_port, slot);
                server->client_count++;
            } else {
                LOG_WARN("客户端已满，拒绝新连接");
                CLOSE_SOCKET(new_fd);
            }
        }
    }

    /* 处理客户端数据 */
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!server->clients[i].is_connected) continue;
        if (!FD_ISSET(server->clients[i].socket_fd, &read_fds)) continue;

        ClientInfo* client = &server->clients[i];
        uint8_t buf[RECV_BUF_SIZE];
        int n = recv(client->socket_fd, (char*)buf, sizeof(buf), 0);

        if (n <= 0) {
            /* 客户端断开或错误 */
            if (server->on_client_disconnect)
                server->on_client_disconnect(i);
            LOG_INFO("客户端断开: slot=%d", i);
            CLOSE_SOCKET(client->socket_fd);
            client->is_connected = 0;
            client->recv_len = 0;
            server->client_count--;
        } else {
            /* 处理接收到的数据（可能涉及粘包/半包处理） */
            /* 简化版：直接认为收到一个完整的包 */
            uint8_t msg_type;
            const uint8_t* body;
            uint32_t body_len;
            int consumed = protocol_parse(buf, n, &msg_type, &body, &body_len);
            if (consumed > 0 && server->on_message) {
                server->on_message(i, msg_type, body, body_len);
            }
        }
    }

    return 0;
}

int tcp_server_send(TcpServer* server, int client_id,
                     uint8_t msg_type, const uint8_t* body, uint32_t body_len) {
    if (server == NULL || client_id < 0 || client_id >= MAX_CLIENTS) return -1;
    if (!server->clients[client_id].is_connected) return -1;

    uint8_t send_buf[HEADER_SIZE + MAX_BODY_SIZE];
    int total_len = protocol_pack(send_buf, msg_type, body, body_len);
    if (total_len < 0) return -1;

    int ret = (int)send(server->clients[client_id].socket_fd,
                         (const char*)send_buf, total_len, 0);
    if (ret != total_len) {
        LOG_ERROR("发送数据到客户端 %d 失败", client_id);
    }
    return ret;
}

int tcp_server_broadcast(TcpServer* server,
                          uint8_t msg_type, const uint8_t* body, uint32_t body_len) {
    int total_sent = 0;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].is_connected) {
            int sent = tcp_server_send(server, i, msg_type, body, body_len);
            if (sent > 0) total_sent += sent;
        }
    }
    return total_sent;
}

void tcp_server_shutdown(TcpServer* server) {
    if (server == NULL) return;

    server->running = 0;

    /* 关闭所有客户端连接 */
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (server->clients[i].is_connected) {
            CLOSE_SOCKET(server->clients[i].socket_fd);
            server->clients[i].is_connected = 0;
        }
    }

    /* 关闭服务端 socket */
    if (server->server_fd != INVALID_SOCKET_VAL) {
        CLOSE_SOCKET(server->server_fd);
    }

    SOCKET_CLEANUP();

    LOG_INFO("TCP 服务端已关闭");
}
