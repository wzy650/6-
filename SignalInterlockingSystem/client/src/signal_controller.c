/**
 * @file signal_controller.c
 * @brief 信号机控制器实现
 */

#include "signal_controller.h"
#include "protocol.h"
#include "platform.h"
#include "logger.h"
#include <string.h>
#include <stdio.h>

int controller_init(SignalController* ctrl, int id,
                     const char* server_ip, int server_port) {
    if (ctrl == NULL) return -1;
    memset(ctrl, 0, sizeof(SignalController));
    ctrl->controller_id = id;
    ctrl->local_signals = NULL;
    tcp_client_init(&ctrl->tcp, server_ip, server_port);
    return 0;
}

void controller_report_status(SignalController* ctrl) {
    if (ctrl == NULL || !ctrl->tcp.connected) return;

    /* 遍历所有本地信号机，逐个上报 */
    SignalUnit* cur = ctrl->local_signals;
    while (cur != NULL) {
        SignalStatusMsg msg;
        msg.signal_id = cur->id;
        msg.display = (uint8_t)cur->current_display;
        msg.timestamp = (uint32_t)time(NULL);

        uint8_t body[64];
        int body_len = protocol_pack_signal_status(body, &msg);
        if (body_len > 0) {
            tcp_client_send(&ctrl->tcp, MSG_SIGNAL_STATUS, body, body_len);
        }

        cur = cur->next;
    }
}

void controller_report_occupy(SignalController* ctrl, int signal_id) {
    if (ctrl == NULL || !ctrl->tcp.connected) return;

    uint8_t body[4];
    memcpy(body, &signal_id, sizeof(signal_id));
    tcp_client_send(&ctrl->tcp, MSG_SECTION_OCCUPY, body, sizeof(body));
    LOG_INFO("控制器 #%d: 上报区段 #%d 占用", ctrl->controller_id, signal_id);
}

void controller_run(SignalController* ctrl) {
    if (ctrl == NULL) return;

    LOG_INFO("控制器 #%d: 正在连接服务器 %s:%d ...",
             ctrl->controller_id, ctrl->tcp.server_ip, ctrl->tcp.server_port);

    if (tcp_client_connect(&ctrl->tcp) != 0) {
        LOG_ERROR("控制器 #%d: 连接失败", ctrl->controller_id);
        return;
    }

    LOG_INFO("控制器 #%d: 已连接，开始运行", ctrl->controller_id);

    /* 模拟主循环 */
    int tick = 0;
    while (ctrl->tcp.connected) {
        tick++;

        /* 模拟区段占用（每 5 个 tick 占用一个随机区段） */
        if (tick % 5 == 0) {
            int sig_id = 101 + (tick / 5) % 3;
            controller_report_occupy(ctrl, sig_id);
        }

        /* 定期上报状态 */
        if (tick % 3 == 0) {
            controller_report_status(ctrl);
        }

        SLEEP_MS(1000);
    }

    tcp_client_disconnect(&ctrl->tcp);
}
