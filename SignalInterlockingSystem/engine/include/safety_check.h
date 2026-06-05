/**
 * @file safety_check.h
 * @brief 安全校验模块 — 铁路信号安全完整性（SIL）概念
 *
 * === 安全概念 ===
 * 铁路信号系统要求 SIL4（安全完整性等级最高级）。
 * 软件层面需要实现：
 *   1. 输入校验：拒绝任何非法输入
 *   2. 冗余校验：相同数据用不同路径校验两次
 *   3. 看门狗：系统是否在正常运行
 *   4. 一致性检查：信号机状态与进路状态是否矛盾
 */

#ifndef SAFETY_CHECK_H
#define SAFETY_CHECK_H

#include "signal_unit.h"
#include "route_table.h"

/** 安全检查结果 */
typedef struct {
    int has_error;                  /* 是否有错误 */
    char error_msg[256];           /* 错误描述 */
    int conflicting_signals[16];   /* 冲突的信号机ID列表 */
    int conflict_count;            /* 冲突数量 */
} SafetyCheckResult;

/**
 * @brief 全系统一致性检查
 * @param signals 信号机链表
 * @param table 进路表
 * @param result 输出检查结果
 *
 * 检查内容：
 *   1. 所有激活进路上的信号机是否都是绿灯（一致）
 *   2. 是否有进路外的信号机意外绿灯（入侵）
 *   3. 是否有多条进路共享同一信号机（冲突）
 */
void safety_check_consistency(const SignalUnit* signals,
                               const RouteTable* table,
                               SafetyCheckResult* result);

/**
 * @brief 信号机看门狗检查
 * @param su 信号机对象
 * @param max_idle_seconds 最大允许空闲秒数
 * @return 0 正常，-1 超时异常
 *
 * 如果信号机长时间未改变状态（超过 max_idle_seconds），
 * 认为系统可能出现故障，发出告警。
 */
int safety_check_signal_timeout(const SignalUnit* su, int max_idle_seconds);

/**
 * @brief 进路安全锁闭检查
 * @param route 进路对象
 * @return 0 安全，-1 不安全
 *
 * 检查进路上的信号机序列是否与进路方向一致。
 * 简单的安全检查：首尾信号机不能是同一个。
 */
int safety_check_route_integrity(const Route* route);

/**
 * @brief 安全校验结果打印
 */
void safety_check_print_result(const SafetyCheckResult* result);

#endif /* SAFETY_CHECK_H */
