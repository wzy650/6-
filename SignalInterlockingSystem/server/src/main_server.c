/**
 * @file main_server.c
 * @brief 服务端入口 — VS2015 下编译运行
 *
 * === VS2015 编译步骤 ===
 * 1. 新建 Win32 控制台应用程序
 * 2. 项目属性 → C/C++ → 附加包含目录: 添加 common/include, engine/include, server/include
 * 3. 项目属性 → 链接器 → 输入 → 附加依赖项: ws2_32.lib
 * 4. 将所有 .c 文件添加到项目
 * 5. Ctrl+F5 编译运行
 *
 * === Linux 编译 ===
 * gcc -o server main_server.c ../../common/src/*.c ../../server/src/*.c \
 *         ../../engine/src/*.c -I../../common/include -I../../engine/include \
 *         -I../../server/include -lpthread
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "monitor.h"
#include "interlocking_core.h"
#include "logger.h"
#include "safety_check.h"

static void dump_signal_callback(SignalUnit* node, void* data) {
    (void)data;
    signal_dump(node);
}

int main(void) {
    printf("╔══════════════════════════════════════╗\n");
    printf("║  轨道交通联锁控制仿真系统 — 服务端     ║\n");
    printf("╚══════════════════════════════════════╝\n\n");

    /* 初始化联锁引擎 */
    InterlockingContext engine;
    if (interlocking_init(&engine) != 0) {
        fprintf(stderr, "联锁引擎初始化失败\n");
        return 1;
    }

    /* 创建信号机链表 */
    /* 使用二级指针！signal_list_append(&head, ...) */
    signal_list_append(&engine.signals,
                        signal_create(101, SIG_TYPE_MAIN, "S1-主信号机"));
    signal_list_append(&engine.signals,
                        signal_create(102, SIG_TYPE_MAIN, "S2-主信号机"));
    signal_list_append(&engine.signals,
                        signal_create(103, SIG_TYPE_MAIN, "S3-主信号机"));
    signal_list_append(&engine.signals,
                        signal_create(201, SIG_TYPE_DISTANT, "X1-预告"));
    signal_list_append(&engine.signals,
                        signal_create(202, SIG_TYPE_SHUNT, "D1-调车"));

    printf("\n=== 信号机列表 ===\n");
    signal_list_foreach(engine.signals, dump_signal_callback, NULL);

    /* 加载进路表 */
    int ret = route_table_load("../../client/config/route_table.txt",
                                &engine.route_table);
    if (ret != 0) {
        printf("警告: 进路表加载失败（可以手动构建测试进路）\n");

        /* 手动构建一条测试进路 */
        engine.route_table.route_count = 1;
        Route* route = &engine.route_table.routes[0];
        route->route_id = 1;
        strcpy(route->name, "S1→S3 主进路");
        route->signal_ids[0] = 101;
        route->signal_ids[1] = 102;
        route->signal_ids[2] = 103;
        route->signal_count = 3;
        route->is_active = 0;
    }

    route_table_dump(&engine.route_table);

    /* 安全检查：进路完整性 */
    for (int r = 0; r < engine.route_table.route_count; r++) {
        safety_check_route_integrity(&engine.route_table.routes[r]);
    }

    printf("\n=== 启动监控服务 (端口 %d) ===\n", SERVER_PORT);

    /* 初始化并启动监控系统 */
    MonitorContext monitor;
    if (monitor_init(&monitor, &engine, SERVER_PORT) != 0) {
        fprintf(stderr, "监控系统初始化失败\n");
        signal_list_destroy_all(&engine.signals);
        return 1;
    }

    printf("服务端已启动，按 Ctrl+C 停止\n");
    printf("等待客户端连接...\n\n");

    /* 进入主循环 */
    monitor_run(&monitor);

    /* 清理 */
    monitor_shutdown(&monitor);
    signal_list_destroy_all(&engine.signals);

    printf("服务端已退出\n");
    return 0;
}
