/**
 * @file safety_check.c
 * @brief 安全校验实现
 */

#include "safety_check.h"
#include "logger.h"
#include <string.h>
#include <time.h>

void safety_check_consistency(const SignalUnit* signals,
                               const RouteTable* table,
                               SafetyCheckResult* result) {
    if (result == NULL) return;
    memset(result, 0, sizeof(SafetyCheckResult));

    if (signals == NULL || table == NULL) {
        result->has_error = 1;
        snprintf(result->error_msg, sizeof(result->error_msg),
                 "输入参数为空");
        return;
    }

    /* Check 1: 激活进路上的信号机是否都显示绿灯 */
    for (int r = 0; r < table->route_count; r++) {
        const Route* route = &table->routes[r];
        if (!route->is_active) continue;

        for (int s = 0; s < route->signal_count; s++) {
            int sig_id = route->signal_ids[s];
            const SignalUnit* su = signal_list_find(signals, sig_id);
            if (su == NULL) {
                result->has_error = 1;
                snprintf(result->error_msg, sizeof(result->error_msg),
                         "进路 %s 引用了不存在的信号机 #%d",
                         route->name, sig_id);
                return;
            }
            if (s == 0 && su->current_display != SIG_GREEN) {
                /* 进路首架信号机应显示绿灯（开放） */
                result->has_error = 1;
                snprintf(result->error_msg, sizeof(result->error_msg),
                         "进路 %s 首架信号机 #%d 显示异常（当前 %d）",
                         route->name, sig_id, su->current_display);
                return;
            }
        }
    }

    /* Check 2: 是否有激活进路外的信号机意外绿灯 */
    const SignalUnit* cur = signals;
    while (cur != NULL) {
        if (cur->current_display == SIG_GREEN) {
            /* 检查该信号机是否属于某个激活进路 */
            int found = 0;
            for (int r = 0; r < table->route_count; r++) {
                if (!table->routes[r].is_active) continue;
                for (int s = 0; s < table->routes[r].signal_count; s++) {
                    if (table->routes[r].signal_ids[s] == cur->id) {
                        found = 1;
                        break;
                    }
                }
                if (found) break;
            }
            if (!found) {
                result->has_error = 1;
                if (result->conflict_count < 16) {
                    result->conflicting_signals[result->conflict_count++] = cur->id;
                }
            }
        }
        cur = cur->next;
    }

    if (result->has_error) {
        LOG_ERROR("安全检查失败: %s", result->error_msg);
    } else {
        LOG_INFO("安全检查通过：系统状态一致");
    }
}

int safety_check_signal_timeout(const SignalUnit* su, int max_idle_seconds) {
    if (su == NULL) return -1;

    time_t now = time(NULL);
    double elapsed = difftime(now, su->last_change_time);

    if (elapsed > max_idle_seconds) {
        LOG_WARN("信号机 #%d 超时: %.0f 秒未变化", su->id, elapsed);
        return -1;
    }
    return 0;
}

int safety_check_route_integrity(const Route* route) {
    if (route == NULL) return -1;
    if (route->signal_count < 2) {
        LOG_WARN("进路 %s 信号机数量不足 (%d)", route->name, route->signal_count);
        return -1;
    }
    /* 首尾信号机不能相同 */
    if (route->signal_ids[0] == route->signal_ids[route->signal_count - 1]) {
        LOG_ERROR("进路 %s 首尾信号机相同 (#%d)，非法",
                  route->name, route->signal_ids[0]);
        return -1;
    }
    return 0;
}

void safety_check_print_result(const SafetyCheckResult* result) {
    if (result == NULL) return;
    printf("╔═══════════════════════════════════════╗\n");
    printf("║       安全检查结果                     ║\n");
    printf("╠═══════════════════════════════════════╣\n");
    if (result->has_error) {
        printf("║ 状态:  ❌ 安全异常                    ║\n");
        printf("║ 错误: %-32s║\n", result->error_msg);
        for (int i = 0; i < result->conflict_count; i++) {
            printf("║ 冲突信号机 #%-26d║\n", result->conflicting_signals[i]);
        }
    } else {
        printf("║ 状态:  ✅ 安全                        ║\n");
    }
    printf("╚═══════════════════════════════════════╝\n");
}
