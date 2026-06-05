/**
 * @file traffic_sim.c
 * @brief 交通流模拟工具 — 自动发送进路请求和列车占用事件
 *
 * 模拟列车在轨道上运行的全过程：
 *   1. 按设定的时间间隔请求进路
 *   2. 模拟列车从进路起点到终点的运行
 *   3. 逐个区段占用/释放
 *   4. 循环执行
 *
 * 通过 TCP 与服务端通信，无需人工操作即可测试系统。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tcp_client.h"
#include "protocol.h"
#include "platform.h"
#include "logger.h"

typedef struct {
    int  route_id;
    const char* name;
    int  signal_ids[8];   /* 经过的信号机(区段)序列 */
    int  signal_count;
    int  interval_seconds; /* 发车间隔(秒) */
} SimulatedTrain;

int main(int argc, char* argv[]) {
    const char* server_ip = "127.0.0.1";
    int server_port = 8888;

    if (argc >= 2) server_ip = argv[1];
    if (argc >= 3) server_port = atoi(argv[2]);

    printf("╔══════════════════════════════════════╗\n");
    printf("║  交通流模拟器                          ║\n");
    printf("╚══════════════════════════════════════╝\n\n");

    /* 连接服务端 */
    TcpClient client;
    tcp_client_init(&client, server_ip, server_port);
    if (tcp_client_connect(&client) != 0) {
        fprintf(stderr, "无法连接到服务端 %s:%d\n", server_ip, server_port);
        return 1;
    }
    printf("已连接到服务端\n\n");

    /* 模拟列车时刻表 */
    SimulatedTrain trains[] = {
        {1, "上行列车A", {101, 102, 103}, 3, 8},
        {3, "下行列车B", {103, 102, 101}, 3, 12},
        {4, "调车C",     {301, 101},       2, 15},
    };
    int train_count = sizeof(trains) / sizeof(trains[0]);

    printf("列车时刻表:\n");
    for (int i = 0; i < train_count; i++) {
        printf("  %s (进路 #%d) 发车间隔 %ds\n",
               trains[i].name, trains[i].route_id,
               trains[i].interval_seconds);
    }

    printf("\n开始模拟 (按 Ctrl+C 停止)...\n\n");

    int global_tick = 0;
    while (client.connected) {
        global_tick++;

        for (int t = 0; t < train_count; t++) {
            if (global_tick % trains[t].interval_seconds == 0) {
                SimulatedTrain* train = &trains[t];

                /* 1. 请求进路 */
                printf("[%ds] %s 请求进路 #%d\n",
                       global_tick, train->name, train->route_id);
                uint8_t body[4];
                memcpy(body, &train->route_id, sizeof(int));
                tcp_client_send(&client, MSG_SET_ROUTE, body, sizeof(body));

                SLEEP_MS(500);

                /* 2. 模拟列车经过各区段 */
                for (int s = 0; s < train->signal_count; s++) {
                    printf("[%ds] %s 占用区段 #%d\n",
                           global_tick, train->name,
                           train->signal_ids[s]);

                    uint8_t occupy_body[4];
                    memcpy(occupy_body, &train->signal_ids[s], sizeof(int));
                    tcp_client_send(&client, MSG_SECTION_OCCUPY,
                                     occupy_body, sizeof(occupy_body));
                    SLEEP_MS(1500);
                }

                printf("[%ds] %s 运行完成\n\n", global_tick, train->name);
            }
        }

        SLEEP_MS(1000);
    }

    tcp_client_disconnect(&client);
    return 0;
}
