/**
 * @file signal_controller.h
 * @brief 信号机控制器 — 模拟下位机逻辑
 *
 * 模拟现场信号机控制器（下位机）的行为：
 *   1. 接收服务端的控制命令
 *   2. 驱动信号机显示（这里用打印模拟）
 *   3. 采集信号机状态并上报
 *   4. 检测区段占用并上报
 */

#ifndef SIGNAL_CONTROLLER_H
#define SIGNAL_CONTROLLER_H

#include "signal_unit.h"
#include "tcp_client.h"

typedef struct {
    TcpClient   tcp;            /* TCP 客户端 */
    SignalUnit* local_signals;  /* 本地管理的信号机链表 */
    int         controller_id;  /* 控制器编号 */
} SignalController;

/**
 * @brief 初始化信号机控制器
 */
int controller_init(SignalController* ctrl, int id,
                     const char* server_ip, int server_port);

/**
 * @brief 开始运行（连接服务器 + 主循环）
 */
void controller_run(SignalController* ctrl);

/**
 * @brief 上报所有信号机当前状态到服务端
 */
void controller_report_status(SignalController* ctrl);

/**
 * @brief 模拟区段占用（向服务端发送占用消息）
 */
void controller_report_occupy(SignalController* ctrl, int signal_id);

#endif /* SIGNAL_CONTROLLER_H */
