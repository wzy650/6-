/**
 * @file signal_unit.c
 * @brief 信号机数据结构实现 — 指针操作密集区
 */

#include "signal_unit.h"
#include "logger.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ====================== 默认状态处理函数 ====================== */

/* 前向声明所有状态处理函数 */
static SignalDisplay handle_red_event(struct SignalUnit* self,
                                       SignalEvent event, void* param);
static SignalDisplay handle_green_event(struct SignalUnit* self,
                                         SignalEvent event, void* param);
static SignalDisplay handle_yellow_event(struct SignalUnit* self,
                                          SignalEvent event, void* param);
static SignalDisplay handle_off_event(struct SignalUnit* self,
                                       SignalEvent event, void* param);

/**
 * @brief 默认处理函数（未注册的状态处理）
 */
static SignalDisplay default_handler(struct SignalUnit* self,
                                      SignalEvent event, void* param) {
    (void)self; (void)event; (void)param;
    LOG_WARN("信号机 #%d: 未处理事件 %d (保持当前状态)", self->id, event);
    return self->current_display;
}

/* ====================== 各状态处理函数实现 ====================== */

static SignalDisplay handle_red_event(struct SignalUnit* self,
                                       SignalEvent event, void* param) {
    (void)param;
    switch (event) {
    case EVT_ROUTE_SET:
        if (self->type == SIG_TYPE_MAIN) {
            LOG_INFO("信号机 #%d: 红灯→绿灯 (进路设置)", self->id);
            return SIG_GREEN;
        }
        return SIG_RED;
    case EVT_TIMER_TICK:
        if (self->flags.auto_blink) {
            self->blink_counter++;
            if (self->blink_counter % 2 == 0)
                return SIG_OFF;     /* 闪烁灭灯效果 */
        }
        return SIG_RED;
    case EVT_EMERGENCY:
        LOG_WARN("信号机 #%d: 紧急状态，维持红灯", self->id);
        return SIG_RED;
    default:
        return default_handler(self, event, param);
    }
}

static SignalDisplay handle_green_event(struct SignalUnit* self,
                                         SignalEvent event, void* param) {
    (void)param;
    switch (event) {
    case EVT_TRAIN_OCCUPY:
        LOG_INFO("信号机 #%d: 绿灯→红灯 (列车占用)", self->id);
        return SIG_RED;
    case EVT_ROUTE_CANCEL:
        LOG_INFO("信号机 #%d: 绿灯→黄灯 (进路取消)", self->id);
        return SIG_YELLOW;
    case EVT_TIMER_TICK:
        /* 绿灯即将结束 → 黄灯预告 */
        if (self->blink_counter++ > 10) {
            LOG_INFO("信号机 #%d: 绿灯→黄灯 (时间到)", self->id);
            return SIG_YELLOW;
        }
        return SIG_GREEN;
    default:
        return default_handler(self, event, param);
    }
}

static SignalDisplay handle_yellow_event(struct SignalUnit* self,
                                          SignalEvent event, void* param) {
    (void)param;
    switch (event) {
    case EVT_TIMER_TICK:
        if (self->blink_counter++ > 5) {
            LOG_INFO("信号机 #%d: 黄灯→红灯 (延时)", self->id);
            return SIG_RED;
        }
        return SIG_YELLOW;
    case EVT_TRAIN_APPROACH:
        LOG_INFO("信号机 #%d: 黄灯→红灯 (列车接近防护)", self->id);
        return SIG_RED;
    default:
        return default_handler(self, event, param);
    }
}

static SignalDisplay handle_off_event(struct SignalUnit* self,
                                       SignalEvent event, void* param) {
    (void)param;
    if (event == EVT_TIMER_TICK && self->flags.auto_blink) {
        self->blink_counter++;
        if (self->blink_counter % 2 == 1)
            return SIG_RED;         /* 闪烁亮灯效果 */
    }
    return default_handler(self, event, param);
}

/* ====================== 初始化 ====================== */

/**
 * 初始化函数指针状态转移表
 *
 * === 核心知识点：函数指针数组的初始化 ===
 * 每一行对应一个源状态，每个元素是 (事件 → 处理函数) 的映射。
 * 未显式赋值的位置默认填 NULL，后续用 default_handler 补齐。
 */
static void init_state_table(SignalUnit* su) {
    int s, e;

    /* 1. 先将整个表清零 */
    for (s = 0; s < SIG_COUNT; s++) {
        for (e = 0; e < EVT_COUNT; e++) {
            su->state_table[s][e] = NULL;
        }
    }

    /* 2. 注册红灯状态的处理函数 */
    su->state_table[SIG_RED][EVT_ROUTE_SET]    = handle_red_event;
    su->state_table[SIG_RED][EVT_TIMER_TICK]   = handle_red_event;
    su->state_table[SIG_RED][EVT_EMERGENCY]    = handle_red_event;

    /* 3. 注册绿灯状态的处理函数 */
    su->state_table[SIG_GREEN][EVT_TRAIN_OCCUPY]  = handle_green_event;
    su->state_table[SIG_GREEN][EVT_ROUTE_CANCEL]  = handle_green_event;
    su->state_table[SIG_GREEN][EVT_TIMER_TICK]    = handle_green_event;

    /* 4. 注册黄灯状态的处理函数 */
    su->state_table[SIG_YELLOW][EVT_TIMER_TICK]      = handle_yellow_event;
    su->state_table[SIG_YELLOW][EVT_TRAIN_APPROACH]  = handle_yellow_event;

    /* 5. 注册灭灯状态的处理函数（闪烁用） */
    su->state_table[SIG_OFF][EVT_TIMER_TICK] = handle_off_event;
}

/* ====================== API 实现 ====================== */

SignalUnit* signal_create(int id, SignalType type, const char* name) {
    SignalUnit* su = (SignalUnit*)malloc(sizeof(SignalUnit));
    if (su == NULL) {
        LOG_ERROR("malloc failed for SignalUnit #%d", id);
        return NULL;
    }

    /* 清零所有字段（确保未显式初始化的字段为 0） */
    memset(su, 0, sizeof(SignalUnit));

    su->id = id;
    su->type = type;
    strncpy(su->name, name, sizeof(su->name) - 1);
    su->name[sizeof(su->name) - 1] = '\0';

    su->current_display = SIG_RED;  /* 默认红灯（最安全的状态） */
    su->last_change_time = time(NULL);
    su->blink_counter = 0;
    su->extension_data = NULL;
    su->next = NULL;

    /* 初始化函数指针状态转移表 */
    init_state_table(su);

    LOG_INFO("信号机 #%d [%s] 创建完成", id, name);
    return su;
}

void signal_destroy(SignalUnit* su) {
    if (su == NULL) return;

    /* 释放扩展数据（由使用者保证类型匹配） */
    if (su->extension_data != NULL) {
        free(su->extension_data);
        su->extension_data = NULL;
    }
    free(su);
}

void signal_list_append(SignalUnit** head, SignalUnit* node) {
    if (head == NULL || node == NULL) return;

    /* 二级指针技巧：pp 始终指向"当前节点的 next 字段的地址"
       这样可以统一处理 head 为空和尾节点追加两种情况 */
    SignalUnit** pp = head;
    while (*pp != NULL) {
        pp = &((*pp)->next);
    }
    *pp = node;
    LOG_INFO("信号机 #%d 追加到链表末尾", node->id);
}

int signal_list_remove(SignalUnit** head, int id) {
    if (head == NULL || *head == NULL) return -1;

    /* 二级指针遍历：pp 指向当前节点的 prev->next 或 head */
    SignalUnit** pp = head;
    while (*pp != NULL) {
        if ((*pp)->id == id) {
            SignalUnit* to_remove = *pp;
            *pp = (*pp)->next;          /* 将 prev->next 跳过当前节点 */
            LOG_INFO("信号机 #%d 已从链表移除", id);
            signal_destroy(to_remove);
            return 0;
        }
        pp = &((*pp)->next);
    }
    LOG_WARN("信号机 #%d 未在链表中找到", id);
    return -1;
}

SignalUnit* signal_list_find(const SignalUnit* head, int id) {
    const SignalUnit* cur = head;
    while (cur != NULL) {
        if (cur->id == id)
            return (SignalUnit*)cur;  /* 去掉 const，保持接口灵活 */
        cur = cur->next;
    }
    return NULL;
}

void signal_list_foreach(SignalUnit* head,
                          SignalVisitCallback callback,
                          void* user_data) {
    SignalUnit* cur = head;
    while (cur != NULL) {
        callback(cur, user_data);
        cur = cur->next;
    }
}

void signal_list_destroy_all(SignalUnit** head) {
    if (head == NULL) return;

    SignalUnit* cur = *head;
    while (cur != NULL) {
        SignalUnit* next = cur->next;
        signal_destroy(cur);
        cur = next;
    }
    *head = NULL;
    LOG_INFO("整个信号机链表已销毁");
}

SignalDisplay signal_send_event(SignalUnit* su,
                                 SignalEvent event,
                                 void* param) {
    if (su == NULL) return SIG_RED;

    int state_idx = (int)su->current_display;
    int event_idx = (int)event;

    /* 越界保护 */
    if (state_idx < 0 || state_idx >= SIG_COUNT ||
        event_idx < 0 || event_idx >= EVT_COUNT) {
        LOG_ERROR("信号机 #%d: 状态或事件索引越界", su->id);
        return su->current_display;
    }

    /* 查找处理函数，找不到用默认 */
    StateHandler handler = su->state_table[state_idx][event_idx];
    if (handler == NULL) {
        handler = default_handler;
    }

    /* 调用函数指针！ */
    SignalDisplay new_display = handler(su, event, param);

    if (new_display != su->current_display) {
        LOG_INFO("信号机 #%d: %d → %d (事件:%d)",
                 su->id, su->current_display, new_display, event);
        su->current_display = new_display;
        su->last_change_time = time(NULL);
        su->blink_counter = 0;
    }

    return new_display;
}

void signal_dump(const SignalUnit* su) {
    if (su == NULL) {
        printf("[NULL SignalUnit]\n");
        return;
    }
    static const char* display_names[] = {
        "红灯", "绿灯", "黄灯", "蓝灯", "白灯", "灭灯", "闪烁"
    };
    static const char* type_names[] = {
        "主信号机", "预告信号机", "调车信号机", "复示信号机"
    };

    const char* disp_name = (su->current_display < SIG_COUNT)
                            ? display_names[su->current_display] : "未知";
    const char* type_name = (su->type < SIG_TYPE_REPEAT + 1)
                            ? type_names[su->type] : "未知";

    printf("┌─ 信号机 #%d ──────────────────────┐\n", su->id);
    printf("│ 名称: %-28s │\n", su->name);
    printf("│ 类型: %-28s │\n", type_name);
    printf("│ 当前显示: %-24s │\n", disp_name);
    printf("│ 闪烁计数: %-26d │\n", su->blink_counter);
    printf("│ 扩展数据: %-26p │\n", (void*)su->extension_data);
    printf("│ 下一节点: %-26p │\n", (void*)su->next);
    printf("└──────────────────────────────────┘\n");
}
