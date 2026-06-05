/**
 * @file log_analyzer.c
 * @brief 日志分析辅助工具
 *
 * 读取系统日志，分析：
 *   1. 每种消息类型的数量统计
 *   2. 信号机状态转移次数
 *   3. 异常/告警统计
 *   4. 输出统计报告
 *
 * === 知识点 ===
 * 文件 I/O, strtok 行解析, 结构体计数, qsort 排序
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#define MAX_LINE 1024
#define MAX_EVENTS 1000

typedef struct {
    int  signal_id;
    int  transition_count;
    int  red_count;
    int  green_count;
} SignalStats;

static int compare_stats(const void* a, const void* b) {
    return ((const SignalStats*)b)->transition_count -
           ((const SignalStats*)a)->transition_count;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("用法: %s <日志文件>\n", argv[0]);
        printf("分析系统日志并生成统计报告\n");
        return 1;
    }

    FILE* fp = fopen(argv[1], "r");
    if (fp == NULL) {
        fprintf(stderr, "无法打开文件: %s\n", argv[1]);
        return 1;
    }

    int total_lines = 0;
    int error_count = 0;
    int warn_count = 0;
    int info_count = 0;
    int debug_count = 0;

    /* 统计每条进路的激活次数 */
    typedef struct {
        int route_id;
        char name[32];
        int activate_count;
    } RouteStats;
    RouteStats route_stats[64];
    int route_count = 0;

    char line[MAX_LINE];
    while (fgets(line, sizeof(line), fp) != NULL) {
        total_lines++;

        /* 按日志级别统计 */
        if (strstr(line, "[ERROR]")) error_count++;
        else if (strstr(line, "[WARN]")) warn_count++;
        else if (strstr(line, "[INFO]")) info_count++;
        else if (strstr(line, "[DEBUG]")) debug_count++;

        /* 统计进路激活 */
        if (strstr(line, "进路") && strstr(line, "已激活")) {
            int rid = 0;
            char rname[32] = {0};

            /* 尝试提取进路编号 */
            const char* p = strstr(line, "进路");
            if (p) {
                /* 简化提取 */
                int found = 0;
                for (const char* q = line; *q; q++) {
                    if (*q == '#') {
                        rid = atoi(q + 1);
                        found = 1;
                        break;
                    }
                }
                if (!found) rid = route_count + 1;
            }

            /* 查找已有统计 */
            int idx = -1;
            for (int i = 0; i < route_count; i++) {
                if (route_stats[i].route_id == rid) {
                    idx = i;
                    break;
                }
            }
            if (idx < 0 && route_count < 64) {
                idx = route_count++;
                route_stats[idx].route_id = rid;
                strcpy(route_stats[idx].name, "未知进路");
                route_stats[idx].activate_count = 0;
            }
            if (idx >= 0) route_stats[idx].activate_count++;
        }
    }

    fclose(fp);

    /* 输出报告 */
    printf("╔══════════════════════════════════════╗\n");
    printf("║        日志分析报告                    ║\n");
    printf("╚══════════════════════════════════════╝\n\n");

    printf("总行数: %d\n", total_lines);
    printf("  [ERROR] %d 条\n", error_count);
    printf("  [WARN ] %d 条\n", warn_count);
    printf("  [INFO ] %d 条\n", info_count);
    printf("  [DEBUG] %d 条\n", debug_count);

    printf("\n进路激活统计:\n");
    for (int i = 0; i < route_count; i++) {
        printf("  进路 #%d: 激活 %d 次\n",
               route_stats[i].route_id,
               route_stats[i].activate_count);
    }

    printf("\n建议:\n");
    if (error_count > 0) {
        printf("  ⚠ 存在 %d 条错误，建议检查系统配置\n", error_count);
    }
    if (warn_count > 10) {
        printf("  ⚠ 告警较多 (%d)，建议检查系统稳定性\n", warn_count);
    }
    if (route_count == 0) {
        printf("  ℹ 未发现进路激活记录\n");
    }

    return 0;
}
