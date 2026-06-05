/**
 * @file main_client.c
 * @brief 客户端入口 — 模拟下位机（可运行在 Linux/QNX）
 *
 * 此程序模拟一个现场信号机控制器，它：
 *   1. 管理一组信号机（链表）
 *   2. 通过 TCP 连接到服务端
 *   3. 上报信号机状态 / 区段占用
 *   4. 接收服务端的进路控制命令
 *
 * === 交叉编译场景 ===
 * 在 Windows 上用 VS2015 编译服务端和界面，
 * 在 Linux/QNX 上编译客户端的纯 C 代码（不依赖界面库）。
 * 两者通过 TCP 通信，模拟真实系统。
 */

#include <stdio.h>
#include <stdlib.h>
#include "signal_controller.h"
#include "logger.h"

static void print_signal_callback(SignalUnit* node, void* data) {
    (void)data;
    printf("  #%d %s [%s]\n",
           node->id, node->name,
           node->current_display == SIG_RED ? "红灯" : "其他");
}

int main(int argc, char* argv[]) {
    const char* server_ip = "127.0.0.1";
    int server_port = 8888;
    int controller_id = 1;

    if (argc >= 2) server_ip = argv[1];
    if (argc >= 3) server_port = atoi(argv[2]);
    if (argc >= 4) controller_id = atoi(argv[3]);

    printf("╔══════════════════════════════════════╗\n");
    printf("║  信号机控制器 — 客户端                ║\n");
    printf("╚══════════════════════════════════════╝\n\n");
    printf("控制器 #%d\n", controller_id);
    printf("服务器: %s:%d\n\n", server_ip, server_port);

    SignalController ctrl;
    controller_init(&ctrl, controller_id, server_ip, server_port);

    /* 创建本地信号机链表（模拟现场实际管理的信号机） */
    signal_list_append(&ctrl.local_signals,
                        signal_create(101, SIG_TYPE_MAIN, "S1(本地)"));
    signal_list_append(&ctrl.local_signals,
                        signal_create(102, SIG_TYPE_MAIN, "S2(本地)"));
    signal_list_append(&ctrl.local_signals,
                        signal_create(103, SIG_TYPE_MAIN, "S3(本地)"));

    printf("本地管理 %d 架信号机:\n", 3);
    signal_list_foreach(ctrl.local_signals, print_signal_callback, NULL);
    printf("\n");

    controller_run(&ctrl);

    signal_list_destroy_all(&ctrl.local_signals);
    printf("控制器已退出\n");
    return 0;
}
