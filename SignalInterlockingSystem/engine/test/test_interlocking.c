/**
 * @file test_interlocking.c
 * @brief 联锁系统单元测试
 *
 * === 知识点 ===
 * 嵌入式软件一般没有 gtest 等框架可用。
 * 这里用 assert + 手动测试函数，模拟嵌入式环境的最小测试风格。
 */

#include "signal_unit.h"
#include "route_table.h"
#include "interlocking_core.h"
#include "safety_check.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>

static int test_passed = 0;
static int test_failed = 0;

/* 普通回调函数（代替 C++ lambda） */
static void count_callback(SignalUnit* node, void* data) {
    (void)node;
    if (data) (*(int*)data)++;
}

#define TEST(name) do { \
    printf("  TEST: %s ... ", #name); \
    if (test_##name()) { \
        printf("PASSED\n"); test_passed++; \
    } else { \
        printf("FAILED\n"); test_failed++; \
    } \
} while(0)

/* ==================== 测试用例 ==================== */

static int test_signal_create_and_destroy(void) {
    SignalUnit* su = signal_create(1, SIG_TYPE_MAIN, "测试信号机");
    assert(su != NULL);
    assert(su->id == 1);
    assert(su->current_display == SIG_RED);
    assert(su->next == NULL);

    signal_destroy(su);
    return 1;
}

static int test_signal_linked_list(void) {
    SignalUnit* head = NULL;

    SignalUnit* s1 = signal_create(1, SIG_TYPE_MAIN, "S1");
    SignalUnit* s2 = signal_create(2, SIG_TYPE_DISTANT, "S2");
    SignalUnit* s3 = signal_create(3, SIG_TYPE_SHUNT, "S3");
    assert(s1 && s2 && s3);

    /* === 二级指针测试 === */
    signal_list_append(&head, s1);
    assert(head == s1);
    assert(head->next == NULL);

    signal_list_append(&head, s2);
    assert(head->next == s2);

    signal_list_append(&head, s3);
    assert(head->next->next == s3);

    /* 查找测试 */
    SignalUnit* found = signal_list_find(head, 2);
    assert(found == s2);

    found = signal_list_find(head, 99);
    assert(found == NULL);

    /* 删除测试 */
    int ret = signal_list_remove(&head, 2);
    assert(ret == 0);
    assert(signal_list_find(head, 2) == NULL);
    assert(head->next == s3);   /* s1 → s3 */

    /* 删除头节点 */
    ret = signal_list_remove(&head, 1);
    assert(ret == 0);
    assert(head == s3);         /* 头变为 s3 */

    /* 遍历测试 */
    int count = 0;
    signal_list_foreach(head, count_callback, &count);
    assert(count == 1);

    signal_list_destroy_all(&head);
    assert(head == NULL);

    return 1;
}

static int test_signal_state_machine(void) {
    SignalUnit* su = signal_create(1, SIG_TYPE_MAIN, "状态机测试");
    assert(su != NULL);

    /* 初始为红灯 */
    assert(su->current_display == SIG_RED);

    /* 设置进路 → 绿灯 */
    signal_send_event(su, EVT_ROUTE_SET, NULL);
    assert(su->current_display == SIG_GREEN);

    /* 列车占用 → 红灯 */
    signal_send_event(su, EVT_TRAIN_OCCUPY, NULL);
    assert(su->current_display == SIG_RED);

    signal_destroy(su);
    return 1;
}

static int test_route_table_load(void) {
    /* 先写一个测试配置文件 */
    const char* test_file = "test_route_table.txt";
    FILE* fp = fopen(test_file, "w");
    assert(fp != NULL);
    fprintf(fp, "# 测试进路表\n");
    fprintf(fp, "1, 进路A, 101,102,103\n");
    fprintf(fp, "2, 进路B, 201,202,203,204\n");
    fprintf(fp, "3, 调车进路, 101,301\n");
    fclose(fp);

    RouteTable table;
    memset(&table, 0, sizeof(table));

    int ret = route_table_load(test_file, &table);
    assert(ret == 0);
    assert(table.route_count == 3);

    assert(table.routes[0].route_id == 1);
    assert(strcmp(table.routes[0].name, "进路A") == 0);
    assert(table.routes[0].signal_count == 3);
    assert(table.routes[0].signal_ids[0] == 101);
    assert(table.routes[0].signal_ids[2] == 103);

    assert(table.routes[1].signal_count == 4);
    assert(table.routes[2].signal_count == 2);

    /* 按信号机查找进路测试 */
    const Route* results[64];
    int found = route_table_find_by_signal(&table, 101, results);
    assert(found == 2);  /* 进路A和进路C都包含101 */

    /* 验证返回的两条进路不同 */
    assert(results[0]->route_id != results[1]->route_id);

    remove(test_file);
    return 1;
}

static int test_interlocking_core(void) {
    InterlockingContext ctx;
    interlocking_init(&ctx);

    /* 用二级指针创建信号机链表 */
    SignalUnit** pp = &ctx.signals;

    signal_list_append(pp, signal_create(101, SIG_TYPE_MAIN, "S1"));
    signal_list_append(pp, signal_create(102, SIG_TYPE_MAIN, "S2"));
    signal_list_append(pp, signal_create(103, SIG_TYPE_MAIN, "S3"));

    /* 手动构建进路表 */
    ctx.route_table.route_count = 1;
    Route* route = &ctx.route_table.routes[0];
    route->route_id = 1;
    strcpy(route->name, "主进路");
    route->signal_ids[0] = 101;
    route->signal_ids[1] = 102;
    route->signal_ids[2] = 103;
    route->signal_count = 3;
    route->is_active = 0;

    /* 请求建立进路 */
    int ret = interlocking_request_route(&ctx, 1);
    assert(ret == 0);
    assert(route->is_active == 1);

    /* 验证信号机变为绿灯 */
    assert(signal_list_find(ctx.signals, 101)->current_display == SIG_GREEN);
    assert(signal_list_find(ctx.signals, 102)->current_display == SIG_GREEN);

    /* 列车占用区段 */
    interlocking_section_occupy(&ctx, 102);
    assert(signal_list_find(ctx.signals, 102)->current_display == SIG_RED);

    /* 紧急停车 */
    interlocking_emergency_stop(&ctx);
    assert(ctx.emergency_stop == 1);
    assert(signal_list_find(ctx.signals, 101)->current_display == SIG_RED);
    assert(signal_list_find(ctx.signals, 103)->current_display == SIG_RED);

    signal_list_destroy_all(&ctx.signals);
    return 1;
}

static int test_safety_check(void) {
    /* 构建一个有意造成冲突的场景 */
    SignalUnit* s1 = signal_create(101, SIG_TYPE_MAIN, "S1");
    SignalUnit* s2 = signal_create(102, SIG_TYPE_MAIN, "S2");

    /* 把 s2 链入 s1 之后，否则遍历不到 */
    s1->next = s2;

    /* 手动设置 s2 为绿灯但不在任何进路中（模拟故障） */
    s2->current_display = SIG_GREEN;

    RouteTable table;
    memset(&table, 0, sizeof(table));
    table.route_count = 1;
    Route* route = &table.routes[0];
    route->route_id = 1;
    strcpy(route->name, "进路1");
    route->signal_ids[0] = 101;
    route->signal_count = 1;
    route->is_active = 1;     /* 激活进路1 */

    s1->current_display = SIG_GREEN;  /* 进路1首架信号机绿灯 */

    SafetyCheckResult result;
    safety_check_consistency(s1, &table, &result);

    /* 应该检测到 s2 是意外的绿灯信号机 */
    assert(result.has_error == 1);
    assert(result.conflict_count >= 1);

    signal_destroy(s1);
    signal_destroy(s2);
    return 1;
}

/* ==================== 主入口 ==================== */

int main(void) {
    printf("╔══════════════════════════════════════╗\n");
    printf("║  联锁系统单元测试                      ║\n");
    printf("╚══════════════════════════════════════╝\n\n");

    TEST(signal_create_and_destroy);
    TEST(signal_linked_list);
    TEST(signal_state_machine);
    TEST(route_table_load);
    TEST(interlocking_core);
    TEST(safety_check);

    printf("\n╔══════════════════════════════════════╗\n");
    printf("║  结果: %d/%d 通过, %d 失败            ║\n",
           test_passed, test_passed + test_failed, test_failed);
    printf("╚══════════════════════════════════════╝\n");

    return test_failed > 0 ? 1 : 0;
}
