#include "queue.h"
#include "dsu.h"

#include <stdio.h>
#include <stdlib.h>

/* ==========================================================================
 * 成员 B 的 L1 单元测试：循环队列 + 并查集
 * 自写 CHECK（不依赖 assert，Release 下也生效）。失败打印行号并返回 1。
 * ========================================================================== */

static int g_fail = 0;

#define CHECK(cond, msg) \
    do { \
        if (!(cond)) { \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
            ++g_fail; \
        } \
    } while (0)

/* --------------------------- 循环队列 --------------------------- */

static void test_queue_basic(void) {
    IntQueue q;
    int v = 0;

    CHECK(queue_init(&q, 4) == 0, "queue_init(4)");
    CHECK(queue_empty(&q) == 1, "new queue is empty");
    CHECK(queue_size(&q) == 0, "new queue size == 0");
    CHECK(queue_pop(&q, &v) == -1, "pop on empty returns -1");
    CHECK(queue_front(&q, &v) == -1, "front on empty returns -1");

    CHECK(queue_push(&q, 10) == 0, "push 10");
    CHECK(queue_push(&q, 20) == 0, "push 20");
    CHECK(queue_push(&q, 30) == 0, "push 30");
    CHECK(queue_size(&q) == 3, "size == 3");
    CHECK(queue_front(&q, &v) == 0 && v == 10, "front == 10");
    CHECK(queue_pop(&q, &v) == 0 && v == 10, "pop 10");
    CHECK(queue_front(&q, &v) == 0 && v == 20, "front == 20");
    CHECK(queue_pop(&q, &v) == 0 && v == 20, "pop 20");
    CHECK(queue_pop(&q, &v) == 0 && v == 30, "pop 30");
    CHECK(queue_empty(&q) == 1, "empty after drain");

    /* clear 后容量保留、可重新使用 */
    CHECK(queue_push(&q, 7) == 0, "push after drain");
    queue_clear(&q);
    CHECK(queue_empty(&q) == 1 && queue_size(&q) == 0, "clear empties");
    CHECK(queue_push(&q, 8) == 0, "push after clear");
    CHECK(queue_pop(&q, &v) == 0 && v == 8, "pop after clear == 8");
    queue_destroy(&q);
    CHECK(q.data == NULL && q.capacity == 0 && q.size == 0, "destroy zeroes");
    queue_destroy(&q); /* 幂等 */

    /* initial_cap == 0 使用默认容量 */
    CHECK(queue_init(&q, 0) == 0, "queue_init(0) uses default cap");
    for (int i = 0; i < 100; ++i) CHECK(queue_push(&q, i) == 0, "push to default queue");
    for (int i = 0; i < 100; ++i) {
        CHECK(queue_pop(&q, &v) == 0 && v == i, "FIFO order after default growth");
    }
    queue_destroy(&q);
}

static void test_queue_wrap_then_grow(void) {
    IntQueue q;
    int v = 0;
    CHECK(queue_init(&q, 4) == 0, "init cap 4");
    CHECK(queue_push(&q, 0) == 0, "push 0");
    CHECK(queue_push(&q, 1) == 0, "push 1");
    CHECK(queue_push(&q, 2) == 0, "push 2");
    CHECK(queue_pop(&q, &v) == 0 && v == 0, "pop 0");
    CHECK(queue_pop(&q, &v) == 0 && v == 1, "pop 1");
    /* head=2, tail=3, size=1：队首已绕回数组中段 */
    CHECK(queue_push(&q, 3) == 0, "push 3 (wrap tail to 0)");
    CHECK(queue_push(&q, 4) == 0, "push 4");
    CHECK(queue_push(&q, 5) == 0, "push 5 -> size == cap, triggers grow while wrapped");
    CHECK(queue_size(&q) == 4, "size 4 after growth");
    CHECK(queue_push(&q, 6) == 0, "push 6 after growth");
    CHECK(queue_push(&q, 7) == 0, "push 7 after growth");
    for (int expect = 2; expect <= 7; ++expect) {
        CHECK(queue_pop(&q, &v) == 0 && v == expect, "wrapped growth preserves FIFO order");
    }
    CHECK(queue_empty(&q) == 1, "empty after wrapped growth drain");
    queue_destroy(&q);
}

static void test_queue_model_stress(void) {
    enum { MODEL_CAP = 50000, STEPS = 10000 };
    static int model[MODEL_CAP];
    size_t mh = 0, mt = 0, ms = 0;
    unsigned int seed = 0x12345678u;
    IntQueue q;
    CHECK(queue_init(&q, 3) == 0, "stress init cap 3");

    for (int step = 0; step < STEPS; ++step) {
        int v = 0;
        seed = seed * 1103515245u + 12345u;
        if ((seed >> 16) % 3u == 0u && ms > 0) {
            CHECK(queue_pop(&q, &v) == 0, "stress pop returns 0");
            CHECK(v == model[mh], "stress model value == queue value");
            mh = (mh + 1) % MODEL_CAP;
            --ms;
        } else {
            int val = (int)(seed % 1000003u);
            CHECK(queue_push(&q, val) == 0, "stress push returns 0");
            model[mt] = val;
            mt = (mt + 1) % MODEL_CAP;
            ++ms;
        }
        CHECK(queue_size(&q) == ms, "stress size matches model");
        CHECK(queue_empty(&q) == (ms == 0 ? 1 : 0), "stress empty matches model");
    }

    while (ms > 0) {
        int v = 0;
        CHECK(queue_pop(&q, &v) == 0, "stress drain pop");
        CHECK(v == model[mh], "stress drain order");
        mh = (mh + 1) % MODEL_CAP;
        --ms;
    }
    CHECK(queue_empty(&q) == 1, "stress queue empty after drain");
    queue_destroy(&q);
}

/* --------------------------- 并查集 --------------------------- */

static void test_dsu_basic(void) {
    DSU d;
    CHECK(dsu_init(&d, 4) == 0, "dsu_init(4)");
    for (int i = 0; i < 4; ++i) {
        CHECK(dsu_find(&d, i) == i, "initial root is self");
        CHECK(dsu_component_size(&d, i) == 1, "initial component size 1");
        CHECK(dsu_connected(&d, i, i) == 1, "self connected");
    }
    CHECK(dsu_connected(&d, 0, 1) == 0, "0/1 not connected initially");
    CHECK(dsu_union(&d, 0, 1) == 1, "union(0,1) returns 1");
    CHECK(dsu_connected(&d, 0, 1) == 1, "0/1 connected after union");
    CHECK(dsu_component_size(&d, 0) == 2 && dsu_component_size(&d, 1) == 2, "size 2 after union");
    CHECK(dsu_union(&d, 0, 1) == 0, "union(0,1) again returns 0");
    CHECK(dsu_union(&d, 2, 3) == 1, "union(2,3) returns 1");
    CHECK(dsu_union(&d, 1, 2) == 1, "union(1,2) returns 1");
    CHECK(dsu_component_size(&d, 0) == 4, "full component size 4");

    CHECK(dsu_find(&d, -1) == -1, "find(-1) == -1");
    CHECK(dsu_find(&d, 4) == -1, "find(out of range) == -1");
    CHECK(dsu_union(&d, -1, 0) == -1, "union invalid index == -1");
    CHECK(dsu_union(&d, 0, 99) == -1, "union out-of-range == -1");
    CHECK(dsu_component_size(&d, 99) == 0, "component_size out-of-range == 0");
    dsu_destroy(&d);
    CHECK(d.capacity == 0 && d.parent == NULL, "dsu_destroy zeroes");
    dsu_destroy(&d);
}

static void test_dsu_10000(void) {
    DSU d;
    const int N = 10000;
    CHECK(dsu_init(&d, 16) == 0, "dsu_init small");
    CHECK(dsu_reset(&d, (size_t)N) == 0, "dsu_reset(10000) grows");
    CHECK(d.capacity >= (size_t)N, "capacity >= 10000");
    for (int i = 0; i < N; ++i) CHECK(dsu_component_size(&d, i) == 1, "after reset every size 1");

    for (int i = 1; i < N; ++i) {
        int r = dsu_union(&d, 0, i);
        if (r != 1) { CHECK(0, "union(0,i) should return 1"); break; }
    }
    CHECK(dsu_component_size(&d, 0) == N, "merged 10000 component size");
    for (int i = 0; i < N; ++i) CHECK(dsu_connected(&d, i, 0) == 1, "all connected after 10000 merges");
    CHECK(dsu_find(&d, N - 1) == dsu_find(&d, 0), "same root");

    /* reset 后旧连通性必须消失 */
    CHECK(dsu_reset(&d, 5) == 0, "dsu_reset(5)");
    for (int i = 0; i < 5; ++i) CHECK(dsu_component_size(&d, i) == 1, "after shrink-reset size 1");
    CHECK(dsu_connected(&d, 0, 1) == 0, "old connectivity cleared by reset");
    CHECK(dsu_union(&d, 0, 1) == 1, "union works again after reset");
    CHECK(dsu_component_size(&d, 0) == 2, "size 2 after post-reset union");
    dsu_destroy(&d);
}

int main(void) {
    test_queue_basic();
    test_queue_wrap_then_grow();
    test_queue_model_stress();
    test_dsu_basic();
    test_dsu_10000();
    if (g_fail != 0) {
        printf("[test_ds_b] FAILED: %d check(s) failed\n", g_fail);
        return 1;
    }
    printf("[test_ds_b] ALL PASSED\n");
    return 0;
}
