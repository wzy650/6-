/**
 * @file route_table.c
 * @brief 进路表实现 — 二级指针与文件解析
 *
 * 配置文件格式示例 (route_table.txt):
 *   # 进路编号, 进路名称, 信号机ID序列(逗号分隔)
 *   1, S1→X3接车, 101,102,103,201,202
 *   2, X3→S1发车, 202,201,103,102,101
 *   3, 调车进路1,  101,301,302
 */

#include "route_table.h"
#include "logger.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

/* 最大行长度 */
#define LINE_BUF_SIZE 512

/**
 * 去除字符串首尾空白（原地修改）
 */
static char* trim_whitespace(char* str) {
    if (str == NULL) return NULL;
    char* end;
    while (isspace((unsigned char)*str)) str++;
    if (*str == '\0') return str;
    end = str + strlen(str) - 1;
    while (end > str && isspace((unsigned char)*end)) end--;
    *(end + 1) = '\0';
    return str;
}

int route_table_load(const char* filepath, RouteTable* table) {
    if (table == NULL || filepath == NULL) return -1;

    FILE* fp = fopen(filepath, "r");
    if (fp == NULL) {
        LOG_ERROR("无法打开进路表文件: %s", filepath);
        return -1;
    }

    table->route_count = 0;
    char line[LINE_BUF_SIZE];
    int line_num = 0;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line_num++;
        char* p = trim_whitespace(line);

        /* 跳过空行和注释 */
        if (*p == '\0' || *p == '#') continue;

        if (table->route_count >= MAX_ROUTES) {
            LOG_WARN("进路表行 %d: 超过最大进路数 %d，忽略", line_num, MAX_ROUTES);
            break;
        }

        /* 使用 strtok 分割行：以逗号为分隔符 */
        /* 注意：strtok 会修改原字符串，这也是为什么不直接操作 line 缓冲，
           而是通过 p 指针操作的。 */

        /* === 知识点：strtok 字符串分割 === */
        /* 第一次调用传字符串，后续传 NULL */

        /* 第1字段：进路编号 */
        char* token = strtok(p, ",\n\r");
        if (token == NULL) {
            LOG_WARN("进路表行 %d: 格式错误，跳过", line_num);
            continue;
        }
        token = trim_whitespace(token);
        int route_id = atoi(token);

        /* 第2字段：进路名称（可能包含中文/逗号以外的字符） */
        token = strtok(NULL, ",\n\r");
        if (token == NULL) continue;
        token = trim_whitespace(token);
        strncpy(table->routes[table->route_count].name, token,
                sizeof(table->routes[table->route_count].name) - 1);

        /* 第3字段及以后：信号机 ID 序列 */
        int sig_idx = 0;
        while ((token = strtok(NULL, ",\n\r")) != NULL) {
            token = trim_whitespace(token);
            if (*token == '\0') continue;
            if (sig_idx >= MAX_ROUTE_LENGTH) {
                LOG_WARN("进路 %d: 信号机数量超过 %d，截断",
                         route_id, MAX_ROUTE_LENGTH);
                break;
            }
            int sig_id = atoi(token);
            table->routes[table->route_count].signal_ids[sig_idx++] = sig_id;
        }

        /* 填充当前进路 */
        Route* route = &table->routes[table->route_count];
        route->route_id = route_id;
        route->signal_count = sig_idx;
        route->is_active = 0;

        table->route_count++;

        LOG_INFO("加载进路 #%d [%s] (%d 架信号机)",
                 route_id, route->name, sig_idx);
    }

    fclose(fp);
    LOG_INFO("进路表加载完成：共 %d 条进路", table->route_count);
    return 0;
}

int route_table_find_by_signal(const RouteTable* table,
                                int signal_id,
                                const Route** result) {
    if (table == NULL || result == NULL) return 0;

    int found = 0;
    for (int r = 0; r < table->route_count; r++) {
        const Route* route = &table->routes[r];
        for (int s = 0; s < route->signal_count; s++) {
            if (route->signal_ids[s] == signal_id) {
                /* === 知识点：通过二级指针输出 === */
                /* result 是 const Route**，即调用者传入了指针数组，
                   我们用 result[found++] = route 填充数组。
                   调用者通过 result[i] 读取结果。 */
                result[found++] = route;
                break;  /* 一条进路只记录一次 */
            }
        }
    }
    return found;
}

int route_table_activate(RouteTable* table,
                          int route_id,
                          SignalUnit* signals) {
    if (table == NULL) return -1;

    /* 查找进路 */
    Route* route = NULL;
    for (int r = 0; r < table->route_count; r++) {
        if (table->routes[r].route_id == route_id) {
            route = &table->routes[r];
            break;
        }
    }
    if (route == NULL) {
        LOG_ERROR("进路 #%d 不存在", route_id);
        return -1;
    }
    if (route->is_active) {
        LOG_WARN("进路 %s 已激活，不能重复激活", route->name);
        return -1;
    }

    /* 遍历进路上所有信号机，发送 EVT_ROUTE_SET */
    for (int s = 0; s < route->signal_count; s++) {
        SignalUnit* su = signal_list_find(signals, route->signal_ids[s]);
        if (su != NULL) {
            signal_send_event(su, EVT_ROUTE_SET, NULL);
        } else {
            LOG_WARN("进路 #%d: 信号机 #%d 不存在", route_id, route->signal_ids[s]);
        }
    }

    route->is_active = 1;
    LOG_INFO("进路 %s 已激活", route->name);
    return 0;
}

int route_table_deactivate(RouteTable* table,
                            int route_id,
                            SignalUnit* signals) {
    if (table == NULL) return -1;

    Route* route = NULL;
    for (int r = 0; r < table->route_count; r++) {
        if (table->routes[r].route_id == route_id) {
            route = &table->routes[r];
            break;
        }
    }
    if (route == NULL) {
        LOG_ERROR("进路 #%d 不存在", route_id);
        return -1;
    }
    if (!route->is_active) {
        LOG_WARN("进路 %s 未激活", route->name);
        return -1;
    }

    /* 遍历进路上所有信号机，发送 EVT_ROUTE_CANCEL */
    for (int s = 0; s < route->signal_count; s++) {
        SignalUnit* su = signal_list_find(signals, route->signal_ids[s]);
        if (su != NULL) {
            signal_send_event(su, EVT_ROUTE_CANCEL, NULL);
        }
    }

    route->is_active = 0;
    LOG_INFO("进路 %s 已取消", route->name);
    return 0;
}

void route_table_dump(const RouteTable* table) {
    if (table == NULL) return;
    printf("╔══════════════════════════════════════════╗\n");
    printf("║          进 路 表 总 览                  ║\n");
    printf("╠══════════════════════════════════════════╣\n");
    printf("║ 共 %d 条进路                            ║\n", table->route_count);
    printf("╚══════════════════════════════════════════╝\n");

    for (int r = 0; r < table->route_count; r++) {
        const Route* route = &table->routes[r];
        printf("进路 #%d [%s] %s\n  信号机序列: ",
               route->route_id, route->name,
               route->is_active ? "[激活]" : "[未激活]");
        for (int s = 0; s < route->signal_count; s++) {
            printf("%d", route->signal_ids[s]);
            if (s < route->signal_count - 1) printf(" → ");
        }
        printf("\n");
    }
}
