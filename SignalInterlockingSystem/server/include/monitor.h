/**
 * @file monitor.h
 * @brief 监控逻辑 — 服务端联锁调度层
 *
 * 连接 TCP 通信层与联锁逻辑引擎。
 * 接收客户端的命令，调用联锁核心逻辑处理，
 * 并将结果广播给所有客户端。
 */

#ifndef MONITOR_H
#define MONITOR_H

#include "tcp_server.h"
#include "interlocking_core.h"

/** 监控系统上下文 */
typedef struct {
    TcpServer           server;         /* TCP 服务端 */
    InterlockingContext* engine;        /* 联锁引擎引用 */

    /* 监控界面刷新回调（Win32 UI 使用） */
    void (*on_ui_refresh)(void* user_data);
    void* ui_user_data;
} MonitorContext;

/**
 * @brief 初始化监控系统
 */
int monitor_init(MonitorContext* ctx, InterlockingContext* engine, int port);

/**
 * @brief 监控系统主循环
 */
void monitor_run(MonitorContext* ctx);

/**
 * @brief 处理从客户端收到的消息
 */
void monitor_handle_message(int client_id, uint8_t msg_type,
                             const uint8_t* body, uint32_t body_len,
                             MonitorContext* ctx);

/**
 * @brief 停止监控系统
 */
void monitor_shutdown(MonitorContext* ctx);

#endif /* MONITOR_H */
