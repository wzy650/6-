/**
 * @file signal_unit.h
 * @brief 信号机数据结构 — 核心指针训练区
 *
 * 知识点覆盖：
 *   - 结构体定义与嵌套
 *   - typedef 函数指针类型
 *   - 函数指针二维表（状态机核心）
 *   - 单向链表（动态管理信号机对象）
 *   - enum + 位域（嵌入式典型风格）
 */

#ifndef SIGNAL_UNIT_H
#define SIGNAL_UNIT_H

#include <stdint.h>
#include <time.h>

/* ======================== 枚举定义 ======================== */

/** 信号机颜色状态 */
typedef enum {
    SIG_RED    = 0,
    SIG_GREEN  = 1,
    SIG_YELLOW = 2,
    SIG_BLUE   = 3,
    SIG_WHITE  = 4,
    SIG_OFF    = 5,
    SIG_FLASH  = 6,   /* 闪烁态：需要叠加颜色 */
    SIG_COUNT         /* 状态总数占位 */
} SignalDisplay;

/** 事件类型 — 驱动状态机转移 */
typedef enum {
    EVT_NONE        = 0,
    EVT_TIMER_TICK  = 1,   /* 定时器滴答 */
    EVT_TRAIN_APPROACH = 2, /* 列车接近 */
    EVT_TRAIN_OCCUPY = 3,  /* 列车占用区段 */
    EVT_TRAIN_LEAVE = 4,   /* 列车离开区段 */
    EVT_ROUTE_SET   = 5,   /* 设置进路 */
    EVT_ROUTE_CANCEL = 6,  /* 取消进路 */
    EVT_EMERGENCY   = 7,   /* 紧急停车 */
    EVT_SELF_CHECK  = 8,   /* 自检 */
    EVT_COUNT
} SignalEvent;

/** 信号机类型 */
typedef enum {
    SIG_TYPE_MAIN    = 0,   /* 主信号机 */
    SIG_TYPE_DISTANT = 1,   /* 预告信号机 */
    SIG_TYPE_SHUNT   = 2,   /* 调车信号机 */
    SIG_TYPE_REPEAT  = 3,   /* 复示信号机 */
} SignalType;

/* ======================== 结构体定义 ======================== */

/** 信号机属性（位域示例 — 嵌入式节省内存的典型做法） */
typedef struct {
    uint32_t has_approach_lamp  : 1;  /* 是否有接近表示灯 */
    uint32_t has_route_lamp     : 1;  /* 是否有进路表示器 */
    uint32_t is_double_direction: 1;  /* 是否双向运行 */
    uint32_t is_dwarf           : 1;  /* 是否矮型信号机 */
    uint32_t auto_blink         : 1;  /* 是否自动闪烁 */
    uint32_t reserved           : 27;
} SignalFlags;

/* ========== 前向声明：状态处理函数指针 ========== */

/* 为了让 signal_unit.h 自包含，这里前向声明 SignalUnit，
   真正的定义在后面。状态处理函数需要 SignalUnit* 参数。 */

struct SignalUnit;

/**
 * @brief 状态处理函数原型
 * @param self 信号机对象指针
 * @param event 触发事件
 * @param param 可选参数（void* 泛型）
 * @return 新的显示状态
 *
 * === 知识点：函数指针类型 ===
 * 这是 C 语言高级特性之一，定义了状态处理器的"接口规范"。
 * 用 typedef 可以将复杂的函数指针类型命名，大幅提升可读性。
 */
typedef SignalDisplay (*StateHandler)(struct SignalUnit* self,
                                      SignalEvent event,
                                      void* param);

/**
 * @brief 信号机对象结构 — 核心数据结构
 *
 * === 知识点 ===
 * 1. 结构体自引用（链表节点）
 * 2. 函数指针二维表 [当前状态][事件] → 处理函数
 * 3. void* 泛型扩展字段（可挂载任意附加数据）
 * 4. 链表指针 next
 */
typedef struct SignalUnit {
    /* ---- 标识 ---- */
    int             id;             /* 信号机编号 */
    SignalType      type;           /* 信号机类型 */
    char            name[32];       /* 信号机名称 */

    /* ---- 状态 ---- */
    SignalDisplay   current_display;  /* 当前显示状态 */
    SignalFlags     flags;            /* 属性位域 */

    /* ---- 核心：函数指针状态转移表 ---- */
    /* state_table[current_state][event] → handler
       这是一个 静态二维数组，每个元素是函数指针。
       行数 = SIG_COUNT，列数 = EVT_COUNT */
    StateHandler    state_table[SIG_COUNT][EVT_COUNT];

    /* ---- 定时器相关 ---- */
    time_t          last_change_time; /* 上次状态变更时间 */
    int             blink_counter;    /* 闪烁计数器 */

    /* ---- 扩展字段 ---- */
    void*           extension_data;   /* 泛型指针：可指向任意扩展结构 */

    /* ---- 链表指针 ---- */
    struct SignalUnit* next;           /* 单向链表下一个节点 */

} SignalUnit;

/* ======================== 链表操作 API ======================== */

/**
 * @brief 创建新的信号机节点
 * @param id 信号机编号
 * @param type 信号机类型
 * @param name 名称字符串（内部会 strdup 拷贝）
 * @return 分配并初始化好的 SignalUnit 指针，失败返回 NULL
 *
 * === 知识点：malloc + 函数指针数组初始化 ===
 */
SignalUnit* signal_create(int id, SignalType type, const char* name);

/**
 * @brief 销毁单个信号机节点（释放内部 extension_data）
 */
void signal_destroy(SignalUnit* su);

/**
 * @brief 链表末尾追加节点
 * @param head 链表头指针的指针（二级指针！）
 * @param node 要追加的节点
 *
 * === 知识点：二级指针 ===
 * 当需要在函数内修改链表头时，必须传入头指针的地址（即二级指针）。
 * 这是 C 语言模拟"引用传递"的标准做法。
 */
void signal_list_append(SignalUnit** head, SignalUnit* node);

/**
 * @brief 从链表中移除并销毁指定 ID 的节点
 * @param head 链表头指针的指针（二级指针）
 * @param id 要删除的信号机编号
 * @return 0 成功，-1 未找到
 *
 * === 知识点：二级指针遍历链表删除 ===
 * 用二级指针遍历可以避免对头节点的特殊处理
 */
int signal_list_remove(SignalUnit** head, int id);

/**
 * @brief 根据 ID 查找信号机
 * @return 节点指针，NULL 表示未找到
 */
SignalUnit* signal_list_find(const SignalUnit* head, int id);

/**
 * @brief 遍历所有信号机，对每个节点调用 callback
 * @param head 链表头
 * @param callback 回调函数指针
 * @param user_data 传递给回调的用户数据
 *
 * === 知识点：回调函数 ===
 * 函数指针的经典应用场景——遍历时解耦业务逻辑
 */
typedef void (*SignalVisitCallback)(SignalUnit* node, void* user_data);
void signal_list_foreach(SignalUnit* head,
                         SignalVisitCallback callback,
                         void* user_data);

/**
 * @brief 释放整个链表
 * @param head 链表头指针的指针（二级指针）
 */
void signal_list_destroy_all(SignalUnit** head);

/**
 * @brief 发送事件到指定信号机（触发状态转移）
 * @param su 信号机对象
 * @param event 事件
 * @param param 可选参数
 * @return 转移后的显示状态
 *
 * === 知识点：函数指针调用 ===
 * 通过 state_table 查表找到处理函数并调用
 */
SignalDisplay signal_send_event(SignalUnit* su,
                                SignalEvent event,
                                void* param);

/**
 * @brief 打印信号机当前状态（调试用）
 */
void signal_dump(const SignalUnit* su);

#endif /* SIGNAL_UNIT_H */
