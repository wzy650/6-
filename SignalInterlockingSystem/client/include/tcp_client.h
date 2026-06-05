/**
 * @file tcp_client.h
 * @brief TCP 客户端 — 模拟下位机（信号机控制器）
 *
 * === C/S 架构知识点 ===
 * 客户端负责：
 *   1. 连接到服务端
 *   2. 发送命令（设置进路、紧急停车等）
 *   3. 接收服务端的控制指令
 *   4. 上报状态（信号机显示、区段占用等）
 */

#ifndef TCP_CLIENT_H
#define TCP_CLIENT_H

#include <stdint.h>
#include "platform.h"

typedef struct {
    socket_t socket_fd;
    int  connected;
    char server_ip[32];
    int  server_port;
} TcpClient;

int  tcp_client_init(TcpClient* client, const char* ip, int port);
int  tcp_client_connect(TcpClient* client);
int  tcp_client_send(TcpClient* client, uint8_t msg_type,
                      const uint8_t* body, uint32_t body_len);
int  tcp_client_recv(TcpClient* client, uint8_t* buf, int buf_size);
void tcp_client_disconnect(TcpClient* client);

#endif /* TCP_CLIENT_H */
