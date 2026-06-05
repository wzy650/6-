/**
 * @file tcp_server.h
 * @brief TCP 服务端 — C/S 架构核心
 *
 * === 知识点 ===
 * 1. Socket 编程：socket() → bind() → listen() → accept()
 * 2. 多客户端管理：select() / 线程池
 * 3. 网络字节序与主机字节序转换
 * 4. 阻塞/非阻塞 I/O
 * 5. 粘包/半包处理（结合 protocol.h 的解析逻辑）
 *
 * === VS2015 环境说明 ===
 * 在 Windows 下需要用 Winsock2 (#include <winsock2.h>)，
 * 并链接 ws2_32.lib。
 * 本项目为了跨平台，在 Windows 条件编译。
 */

#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <stdint.h>
#include "platform.h"

/** 最大同时连接客户端数 */
#define MAX_CLIENTS 10

/** TCP 端口号 */
#define SERVER_PORT 8888

/** 接收缓冲区大小 */
#define BUF_SIZE 4096

/** 客户端连接信息 */
typedef struct {
    socket_t socket_fd;     /* socket 描述符 */
    int  is_connected;      /* 连接状态 */
    char remote_ip[32];     /* 客户端 IP */
    int  remote_port;       /* 客户端端口 */
    uint8_t recv_buf[BUF_SIZE];  /* 接收缓冲区 */
    int     recv_len;       /* 缓冲区有效数据长度 */
} ClientInfo;

/** 服务端上下文 */
typedef struct {
    socket_t   server_fd;   /* 服务端 socket */
    int        running;     /* 运行标志 */
    ClientInfo clients[MAX_CLIENTS];  /* 客户端列表 */
    int        client_count;

    /* 消息处理回调 */
    void (*on_message)(int client_id, uint8_t msg_type,
                       const uint8_t* body, uint32_t body_len);
    /* 客户端连接/断开回调 */
    void (*on_client_connect)(int client_id, const char* ip);
    void (*on_client_disconnect)(int client_id);
} TcpServer;

/* ======================== API ======================== */

/**
 * @brief 初始化并启动 TCP 服务端
 */
int tcp_server_init(TcpServer* server, int port);

/**
 * @brief 服务端主循环（处理连接和数据）
 * @return 0 正常，-1 出错
 *
 * 使用 select() 实现 I/O 多路复用，同时处理多个客户端。
 */
int tcp_server_poll(TcpServer* server);

/**
 * @brief 向指定客户端发送消息
 * @param client_id 客户端索引
 * @param msg_type  消息类型
 * @param body      包体数据
 * @param body_len  包体长度
 * @return 发送字节数，-1 失败
 */
int tcp_server_send(TcpServer* server, int client_id,
                     uint8_t msg_type, const uint8_t* body, uint32_t body_len);

/**
 * @brief 向所有客户端广播消息
 */
int tcp_server_broadcast(TcpServer* server,
                          uint8_t msg_type, const uint8_t* body, uint32_t body_len);

/**
 * @brief 停止服务端并释放资源
 */
void tcp_server_shutdown(TcpServer* server);

#endif /* TCP_SERVER_H */
