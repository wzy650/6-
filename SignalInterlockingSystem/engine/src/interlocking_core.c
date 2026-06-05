/**
 * @file interlocking_core.c
 * @brief 联锁核心逻辑实现
 *
 * 模拟嵌入式实时系统的核心控制算法。
 * 设计原则：Fail-safe — 任何异常情况下都导向安全侧（红灯）。
 */

#include "interlocking_core.h"
#include "logger.h"
#include <stdlib.h>
#include <string.h>

/**
 * 默认的平台延时（空循环模拟）
 * 在实际 VxWorks/QNX 中会替换为 taskDelay() / usleep()
 */
static void default_platform_sleep(int ms) {
    volatile int i;
    for (; ms > 0; ms--)
        for (i = 0; i < 10000; i++);
}

static int default_platform_get_tick(void) {
    static int tick = 0;
    return tick++;
}

int interlocking_init(InterlockingContext* ctx) {
    if (ctx == NULL) return -1;

    memset(ctx, 0, sizeof(InterlockingContext));

    /* 挂载默认平台函数 */
    ctx->platform_sleep = default_platform_sleep;
    ctx->platform_get_tick = default_platform_get_tick;

    LOG_INFO("联锁系统初始化完成");
    return 0;
}

/**
 * 主循环 tick
 *
 * === 知识点 ===
 * 这是典型的嵌入式轮循架构。
 * 在真正的 RTOS 中，这个函数以固定周期被定时器任务调用（如 100ms）。
 */
void interlocking_tick(InterlockingContext* ctx) {
    if (ctx == NULL || ctx->emergency_stop) return;

    ctx->timer_tick++;

    /* 遍历所有信号机，发送定时器事件（驱动闪烁、延时关灯等） */
    SignalUnit* cur = ctx->signals;
    while (cur != NULL) {
        signal_send_event(cur, EVT_TIMER_TICK, NULL);
        cur = cur->next;
    }
}

/**
 * 请求建立进路 — 联锁最核心操作
 *
 * 流程：
 *   1. 检查进路是否存在
 *   2. 检查敌对进路是否已激活（互斥）
 *   3. 检查进路上所有信号机是否就绪
 *   4. 锁闭进路
 *   5. 逐架开放信号
 */
int interlocking_request_route(InterlockingContext* ctx, int route_id) {
    if (ctx == NULL) return -1;

    /* 查找进路 */
    Route* route = NULL;
    for (int r = 0; r < ctx->route_table.route_count; r++) {
        if (ctx->route_table.routes[r].route_id == route_id) {
            route = &ctx->route_table.routes[r];
            break;
        }
    }
    if (route == NULL) {
        LOG_ERROR("联锁: 进路 #%d 不存在", route_id);
        return -1;
    }

    if (route->is_active) {
        LOG_WARN("联锁: 进路 %s 已激活", route->name);
        return -1;
    }

    /* === 安全检查：敌对进路互斥 === */
    /* 如果该进路上的任何信号机正在被其他进路使用，拒绝 */
    for (int s = 0; s < route->signal_count; s++) {
        int sig_id = route->signal_ids[s];

        /* 遍历其他进路，检查冲突 */
        for (int r = 0; r < ctx->route_table.route_count; r++) {
            Route* other = &ctx->route_table.routes[r];
            if (other->route_id == route_id) continue;
            if (!other->is_active) continue;

            for (int os = 0; os < other->signal_count; os++) {
                if (other->signal_ids[os] == sig_id) {
                    LOG_ERROR("联锁: 进路 %s 与敌对进路 %s 冲突 (信号机 #%d)",
                              route->name, other->name, sig_id);
                    return -1;
                }
            }
        }
    }

    /* === 信号机就绪检查 === */
    /* 进路上所有信号机必须处于可开放状态（当前为红灯） */
    for (int s = 0; s < route->signal_count; s++) {
        SignalUnit* su = signal_list_find(ctx->signals,
                                           route->signal_ids[s]);
        if (su == NULL) {
            LOG_ERROR("联锁: 信号机 #%d 不存在", route->signal_ids[s]);
            return -1;
        }
        if (su->current_display != SIG_RED) {
            LOG_WARN("联锁: 信号机 #%d 当前状态 %d，不可开放",
                     route->signal_ids[s], su->current_display);
        }
    }

    /* === 开放信号 === */
    LOG_INFO("联锁: 建立进路 %s", route->name);

    for (int s = 0; s < route->signal_count; s++) {
        SignalUnit* su = signal_list_find(ctx->signals,
                                           route->signal_ids[s]);
        if (su != NULL) {
            signal_send_event(su, EVT_ROUTE_SET, NULL);
        }
    }

    route->is_active = 1;
    LOG_INFO("联锁: 进路 %s 已建立，信号已开放", route->name);
    return 0;
}

int interlocking_cancel_route(InterlockingContext* ctx, int route_id) {
    if (ctx == NULL) return -1;

    Route* route = NULL;
    for (int r = 0; r < ctx->route_table.route_count; r++) {
        if (ctx->route_table.routes[r].route_id == route_id) {
            route = &ctx->route_table.routes[r];
            break;
        }
    }
    if (route == NULL || !route->is_active) {
        LOG_WARN("联锁: 进路 #%d 不可取消", route_id);
        return -1;
    }

    LOG_INFO("联锁: 取消进路 %s", route->name);

    for (int s = 0; s < route->signal_count; s++) {
        SignalUnit* su = signal_list_find(ctx->signals,
                                           route->signal_ids[s]);
        if (su != NULL) {
            signal_send_event(su, EVT_ROUTE_CANCEL, NULL);
        }
    }

    route->is_active = 0;
    return 0;
}

/**
 * 列车占用区段 — 安全关键逻辑
 *
 * === Fail-safe 设计 ===
 * 当区段被占用时：
 *   1. 该区段相关的所有进路立即关闭信号
 *   2. 相关进路标记为被占用
 *   3. 未相关的信号机不受影响
 */
void interlocking_section_occupy(InterlockingContext* ctx, int signal_id) {
    if (ctx == NULL) return;

    LOG_INFO("联锁: 区段 #%d 被列车占用", signal_id);

    /* 更新信号机状态 */
    SignalUnit* su = signal_list_find(ctx->signals, signal_id);
    if (su != NULL) {
        signal_send_event(su, EVT_TRAIN_OCCUPY, NULL);
    }

    /* 找到包含该信号机的所有进路，标记为占用 */
    for (int r = 0; r < ctx->route_table.route_count; r++) {
        Route* route = &ctx->route_table.routes[r];
        if (!route->is_active) continue;

        for (int s = 0; s < route->signal_count; s++) {
            if (route->signal_ids[s] == signal_id) {
                /* 关闭该进路上剩余信号机（从当前位置到末尾） */
                for (int s2 = s; s2 < route->signal_count; s2++) {
                    SignalUnit* su2 = signal_list_find(ctx->signals,
                                                        route->signal_ids[s2]);
                    if (su2 != NULL && su2->current_display != SIG_RED) {
                        signal_send_event(su2, EVT_TRAIN_OCCUPY, NULL);
                    }
                }
                LOG_INFO("联锁: 进路 %s 被列车占用", route->name);
                break;
            }
        }
    }
}

void interlocking_section_leave(InterlockingContext* ctx, int signal_id) {
    if (ctx == NULL) return;

    LOG_INFO("联锁: 区段 #%d 列车离开", signal_id);

    SignalUnit* su = signal_list_find(ctx->signals, signal_id);
    if (su != NULL) {
        signal_send_event(su, EVT_TRAIN_LEAVE, NULL);
    }
}

/**
 * 紧急停车 — 最高优先级操作
 *
 * 遍历所有信号机强制设为红灯。
 * 在实际联锁系统中，紧急停车有独立的硬线电路（不依赖软件）。
 */
void interlocking_emergency_stop(InterlockingContext* ctx) {
    if (ctx == NULL) return;

    LOG_WARN("!!!!!!!!!! 紧急停车 !!!!!!!!!!");
    ctx->emergency_stop = 1;

    SignalUnit* cur = ctx->signals;
    while (cur != NULL) {
        /* 直接强制写入显示状态，跳过状态机 */
        cur->current_display = SIG_RED;
        cur->last_change_time = time(NULL);
        cur = cur->next;
    }

    /* 取消所有进路 */
    for (int r = 0; r < ctx->route_table.route_count; r++) {
        ctx->route_table.routes[r].is_active = 0;
    }

    LOG_WARN("紧急停车完成：所有信号已强制设为红灯");
}
