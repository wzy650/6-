/**
 * @file interlocking_core.h
 * @brief 联锁核心逻辑 — 嵌入式实时控制核心
 *
 * 本模块模拟铁路联锁系统的最核心逻辑：
 *   1. 进路建立与锁闭
 *   2. 信号机开放条件检查
 *   3. 敌对进路互斥
 *   4. 区段占用逻辑
 *
 * === 嵌入式系统知识点 ===
 *   1. 定时器驱动的轮循架构
 *   2. 状态机嵌套（进路状态机 × 信号机状态机）
 *   3. 加解锁逻辑
 *   4. 安全侧原则（Fail-safe）：所有默认值取最安全状态
 */

#ifndef INTERLOCKING_CORE_H
#define INTERLOCKING_CORE_H

#include "signal_unit.h"
#include "route_table.h"

/** 进路锁闭状态机 */
typedef enum {
    ROUTE_IDLE     = 0,   /* 空闲 */
    ROUTE_LOCKING  = 1,   /* 锁闭中 */
    ROUTE_LOCKED   = 2,   /* 已锁闭（信号已开放） */
    ROUTE_OCCUPIED = 3,   /* 被列车占用 */
    ROUTE_RELEASING = 4,  /* 解锁中 */
} RouteLockState;

/** 联锁系统上下文 */
typedef struct {
    SignalUnit* signals;        /* 信号机链表头 */
    RouteTable  route_table;    /* 进路表 */
    int         timer_tick;     /* 全局计数 */
    int         emergency_stop; /* 紧急停车标志 */

    /* === 知识点：函数指针 === */
    /* 平台抽象层：让核心联锁逻辑不依赖具体平台 */
    void (*platform_sleep)(int ms);      /* 平台延时函数 */
    int  (*platform_get_tick)(void);     /* 平台获取 tick */

    /* === 知识点：void* 扩展 === */
    void* platform_data;                 /* 平台特定数据 */
} InterlockingContext;

/* ======================== API ======================== */

/**
 * @brief 初始化联锁系统上下文
 * @param ctx 上下文指针
 * @return 0 成功，-1 失败
 */
int interlocking_init(InterlockingContext* ctx);

/**
 * @brief 联锁系统主循环（一次 tick）
 * @param ctx 上下文指针
 *
 * === 嵌入式知识点 ===
 * 这是嵌入式系统的典型主循环结构：
 *   1. 获取输入（信号机状态、区段占用等）
 *   2. 联锁逻辑运算
 *   3. 输出控制命令
 * 在 VxWorks/QNX 中，这个函数由定时器任务周期性调用。
 */
void interlocking_tick(InterlockingContext* ctx);

/**
 * @brief 请求建立进路
 * @param ctx 上下文指针
 * @param route_id 进路编号
 * @return 0 成功，-1 失败
 *
 * 联锁核心操作：检查条件→锁闭进路→开放信号
 */
int interlocking_request_route(InterlockingContext* ctx, int route_id);

/**
 * @brief 请求取消进路
 */
int interlocking_cancel_route(InterlockingContext* ctx, int route_id);

/**
 * @brief 模拟列车占用区段（联锁最核心的安全逻辑）
 * @param ctx 上下文指针
 * @param signal_id 被占用的信号机（假设每个信号机对应一个区段）
 *
 * === 安全侧设计 ===
 * 区段被占用时，所有相关进路必须立即关闭信号
 */
void interlocking_section_occupy(InterlockingContext* ctx, int signal_id);

/**
 * @brief 模拟列车离开区段
 */
void interlocking_section_leave(InterlockingContext* ctx, int signal_id);

/**
 * @brief 紧急停车（所有信号立即变红）
 */
void interlocking_emergency_stop(InterlockingContext* ctx);

#endif /* INTERLOCKING_CORE_H */
