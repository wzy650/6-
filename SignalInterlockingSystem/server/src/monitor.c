/**
 * @file monitor.c
 * @brief 监控调度逻辑实现
 */

#include "monitor.h"
#include "protocol.h"
#include "logger.h"
#include <string.h>

/* 全局上下文指针（用于回调） */
static MonitorContext* g_ctx = NULL;

/* 客户端消息处理回调 */
static void on_message_callback(int client_id, uint8_t msg_type,
                                 const uint8_t* body, uint32_t body_len) {
    if (g_ctx) {
        monitor_handle_message(client_id, msg_type, body, body_len, g_ctx);
    }
}

static void on_connect_callback(int client_id, const char* ip) {
    LOG_INFO("监控: 客户端 %d (%s) 已连接", client_id, ip);
}

static void on_disconnect_callback(int client_id) {
    LOG_INFO("监控: 客户端 %d 已断开", client_id);
}

int monitor_init(MonitorContext* ctx, InterlockingContext* engine, int port) {
    if (ctx == NULL || engine == NULL) return -1;

    memset(ctx, 0, sizeof(MonitorContext));
    ctx->engine = engine;

    /* 配置服务端回调 */
    ctx->server.on_message = on_message_callback;
    ctx->server.on_client_connect = on_connect_callback;
    ctx->server.on_client_disconnect = on_disconnect_callback;

    g_ctx = ctx;

    return tcp_server_init(&ctx->server, port);
}

void monitor_run(MonitorContext* ctx) {
    if (ctx == NULL) return;

    LOG_INFO("监控系统开始运行");

    while (ctx->server.running) {
        /* TCP 事件轮循 */
        tcp_server_poll(&ctx->server);

        /* 联锁逻辑 tick */
        interlocking_tick(ctx->engine);

        /* 通知 UI 刷新 */
        if (ctx->on_ui_refresh) {
            ctx->on_ui_refresh(ctx->ui_user_data);
        }
    }
}

void monitor_handle_message(int client_id, uint8_t msg_type,
                             const uint8_t* body, uint32_t body_len,
                             MonitorContext* ctx) {
    if (ctx == NULL || ctx->engine == NULL) return;

    LOG_DEBUG("监控: 来自客户端 %d 的消息 type=0x%02X", client_id, msg_type);

    switch (msg_type) {
    case MSG_SET_ROUTE: {
        /* 包体包含进路 ID（4 bytes） */
        int route_id = -1;
        if (body_len >= sizeof(int)) {
            memcpy(&route_id, body, sizeof(int));
        }
        int ret = interlocking_request_route(ctx->engine, route_id);
        uint8_t ack_body[4];
        memcpy(ack_body, &ret, sizeof(ret));
        tcp_server_send(&ctx->server, client_id, MSG_SET_ROUTE, ack_body, 4);
        break;
    }

    case MSG_CANCEL_ROUTE: {
        int route_id = -1;
        if (body_len >= sizeof(int)) {
            memcpy(&route_id, body, sizeof(int));
        }
        interlocking_cancel_route(ctx->engine, route_id);
        break;
    }

    case MSG_SIGNAL_STATUS: {
        /* 客户端上报信号机状态 */
        LOG_INFO("监控: 收到信号机状态上报 (%u bytes)", body_len);
        break;
    }

    case MSG_EMERGENCY_STOP: {
        interlocking_emergency_stop(ctx->engine);
        /* 广播紧急状态给所有客户端 */
        tcp_server_broadcast(&ctx->server, MSG_EMERGENCY_STOP, NULL, 0);
        break;
    }

    case MSG_HEARTBEAT: {
        tcp_server_send(&ctx->server, client_id, MSG_HEARTBEAT_ACK, NULL, 0);
        break;
    }

    default:
        LOG_WARN("监控: 未知消息类型 0x%02X", msg_type);
        break;
    }
}

void monitor_shutdown(MonitorContext* ctx) {
    if (ctx == NULL) return;
    tcp_server_shutdown(&ctx->server);
    LOG_INFO("监控系统已停止");
}
