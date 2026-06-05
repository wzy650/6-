/**
 * @file route_table.h
 * @brief 联锁路由表 — 二级指针与动态分配核心训练区
 *
 * 铁路联锁表描述了进路（Route）与信号机、道岔、区段的逻辑关系。
 * 每条进路由一组信号机ID序列表示，长度可变。
 *
 * === 核心训练点：二级指针 ===
 *   二级指针在 C 语言中的三大典型用途：
 *   1. 在函数内修改指针本身（如链表头、动态数组）
 *   2. 模拟二维数组（每行长度可变）
 *   3. 字符串数组（char** argv）
 *
 *   本文件使用用途 #2：动态分配的二维数组。
 *   routes[row][col] 每行长度不同。
 */

#ifndef ROUTE_TABLE_H
#define ROUTE_TABLE_H

#include "signal_unit.h"

/** 进路最长的信号机数量 */
#define MAX_ROUTE_LENGTH 32

/** 最大可配置进路数量 */
#define MAX_ROUTES 64

/**
 * @brief 进路结构
 */
typedef struct {
    int  route_id;           /* 进路编号 */
    char name[32];           /* 进路名称，如 "S1→X3 接车进路" */
    int  signal_ids[MAX_ROUTE_LENGTH]; /* 进路上经过的信号机ID序列 */
    int  signal_count;       /* 实际信号机数量 */
    int  is_active;          /* 当前是否激活 */
} Route;

/**
 * @brief 进路表结构
 *
 * 关键字段：routes 是一个 Route 指针数组（指向 Route 结构体）
 * 这是二级指针的变体：Route* 指针的数组。
 */
typedef struct {
    Route routes[MAX_ROUTES];   /* 固定数组存放所有进路 */
    int   route_count;          /* 实际进路数 */
} RouteTable;

/* ======================== API ======================== */

/**
 * @brief 从配置文件解析并创建进路表
 * @param filepath 配置文件路径
 * @param table 输出参数—指向调用者分配的 RouteTable
 * @return 0 成功，-1 失败
 *
 * === 核心知识点 ===
 * 1. 文件 I/O 与字符串解析
 * 2. strtok 分割字符串（注意线程安全）
 * 3. atoi 转换 + 边界检查
 */
int route_table_load(const char* filepath, RouteTable* table);

/**
 * @brief 查找包含某个信号机的所有进路
 * @param table 进路表指针
 * @param signal_id 信号机 ID
 * @param result 输出数组（调用者提供，最多 MAX_ROUTES 条）
 * @return 找到的进路数量
 *
 * === 二级指针场景：输出数组 ===
 * result 是 Route* 数组，每个元素指向 table->routes[] 中的进路。
 * 调用者传入 Route* result[MAX_ROUTES]，本质是 Route**。
 */
int route_table_find_by_signal(const RouteTable* table,
                                int signal_id,
                                const Route** result);

/**
 * @brief 激活一条进路
 * @param table 进路表指针
 * @param route_id 进路编号
 * @param signals 信号机链表头
 * @return 0 成功，-1 进路不存在或已被占用
 *
 * 激活时依次遍历进路上的所有信号机，发送 EVT_ROUTE_SET 事件。
 */
int route_table_activate(RouteTable* table,
                          int route_id,
                          SignalUnit* signals);

/**
 * @brief 取消一条进路
 */
int route_table_deactivate(RouteTable* table,
                            int route_id,
                            SignalUnit* signals);

/**
 * @brief 打印进路表
 */
void route_table_dump(const RouteTable* table);

#endif /* ROUTE_TABLE_H */
