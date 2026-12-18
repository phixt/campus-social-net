#include "hash_table.h"
#include "adj_list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_ASSERT(cond) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            exit(1); \
        } \
    } while (0)

static void test_hash_table_basic(void) {
    HashTable ht;
    TEST_ASSERT(ht_init(&ht, 4) == 0);
    TEST_ASSERT(ht_size(&ht) == 0);
    TEST_ASSERT(ht.bucket_count >= 16);

    /* 1. 空表查找与删除 */
    int val = -1;
    TEST_ASSERT(ht_get(&ht, "26281001", &val) == 0);
    TEST_ASSERT(ht_remove(&ht, "26281001") == 0);

    /* 2. 插入 + 外部缓冲改写验证深拷贝 */
    char key_buf[32] = "26281001";
    TEST_ASSERT(ht_put(&ht, key_buf, 100) == 0);
    strcpy(key_buf, "MODIFIED");
    TEST_ASSERT(ht_size(&ht) == 1);
    TEST_ASSERT(ht_get(&ht, "26281001", &val) == 1 && val == 100);
    TEST_ASSERT(ht_get(&ht, "MODIFIED", &val) == 0);

    /* 3. 覆盖已有键：值更新且 size 不变 */
    TEST_ASSERT(ht_put(&ht, "26281001", 200) == 0);
    TEST_ASSERT(ht_size(&ht) == 1);
    TEST_ASSERT(ht_get(&ht, "26281001", &val) == 1 && val == 200);

    /* 4. 删除已有键与重复删除 */
    TEST_ASSERT(ht_remove(&ht, "26281001") == 1);
    TEST_ASSERT(ht_size(&ht) == 0);
    TEST_ASSERT(ht_get(&ht, "26281001", &val) == 0);
    TEST_ASSERT(ht_remove(&ht, "26281001") == 0);

    ht_destroy(&ht);
}

static void test_hash_table_rehash_and_stress(void) {
    HashTable ht;
    TEST_ASSERT(ht_init(&ht, 16) == 0);

    const int N = 10000;
    char key[32];

    /* 插入 10,000 个学号，触发多次翻倍 rehash */
    for (int i = 0; i < N; ++i) {
        snprintf(key, sizeof(key), "2528%04d", i);
        TEST_ASSERT(ht_put(&ht, key, i) == 0);
    }
    TEST_ASSERT(ht_size(&ht) == (size_t)N);
    TEST_ASSERT(ht.bucket_count > (size_t)N); /* 负载因子 <= 0.75 */

    /* 全量回查 */
    for (int i = 0; i < N; ++i) {
        int val = -1;
        snprintf(key, sizeof(key), "2528%04d", i);
        TEST_ASSERT(ht_get(&ht, key, &val) == 1);
        TEST_ASSERT(val == i);
    }

    /* 删除全部偶数键，验证奇数键完好、偶数键消失 */
    for (int i = 0; i < N; i += 2) {
        snprintf(key, sizeof(key), "2528%04d", i);
        TEST_ASSERT(ht_remove(&ht, key) == 1);
    }
    TEST_ASSERT(ht_size(&ht) == (size_t)(N / 2));

    for (int i = 0; i < N; ++i) {
        int val = -1;
        snprintf(key, sizeof(key), "2528%04d", i);
        if (i % 2 == 0) {
            TEST_ASSERT(ht_get(&ht, key, &val) == 0);
        } else {
            TEST_ASSERT(ht_get(&ht, key, &val) == 1);
            TEST_ASSERT(val == i);
        }
    }

    /* clear 后可继续复用 */
    ht_clear(&ht);
    TEST_ASSERT(ht_size(&ht) == 0);
    TEST_ASSERT(ht_put(&ht, "26281001", 42) == 0);
    int val = -1;
    TEST_ASSERT(ht_get(&ht, "26281001", &val) == 1 && val == 42);

    ht_destroy(&ht);
}

static void check_adj_invariant(const AdjList *g) {
    size_t deg_sum = 0;
    for (size_t v = 0; v < g->vertex_cap; ++v) {
        int cnt = 0;
        for (const AdjNode *cur = adj_neighbors(g, (int)v); cur != NULL; cur = cur->next) {
            TEST_ASSERT(cur->to >= 0 && (size_t)cur->to < g->vertex_cap);
            TEST_ASSERT(cur->to != (int)v);
            TEST_ASSERT(adj_has_edge(g, cur->to, (int)v) == 1);
            cnt++;
        }
        TEST_ASSERT(cnt == adj_degree(g, (int)v));
        deg_sum += (size_t)cnt;
    }
    TEST_ASSERT(deg_sum == adj_edge_count(g) * 2);
}

static void test_adj_list_basic_and_clear_vertex(void) {
    AdjList g;
    TEST_ASSERT(adj_init(&g, 8) == 0);
    TEST_ASSERT(g.vertex_cap >= 16);
    TEST_ASSERT(adj_edge_count(&g) == 0);

    /* 1. 自环与越界拦截 */
    TEST_ASSERT(adj_add_edge(&g, 0, 0) == -2);
    TEST_ASSERT(adj_add_edge(&g, -1, 2) == -1);
    TEST_ASSERT(adj_add_edge(&g, 0, 999) == -1);

    /* 2. 加无向边与判重 */
    TEST_ASSERT(adj_add_edge(&g, 0, 1) == 0);
    TEST_ASSERT(adj_add_edge(&g, 1, 0) == 1); /* 重复边 */
    TEST_ASSERT(adj_add_edge(&g, 0, 2) == 0);
    TEST_ASSERT(adj_add_edge(&g, 0, 3) == 0);
    TEST_ASSERT(adj_add_edge(&g, 1, 2) == 0);
    TEST_ASSERT(adj_edge_count(&g) == 4);
    TEST_ASSERT(adj_has_edge(&g, 0, 1) == 1 && adj_has_edge(&g, 1, 0) == 1);
    TEST_ASSERT(adj_has_edge(&g, 1, 3) == 0);
    TEST_ASSERT(adj_degree(&g, 0) == 3);
    TEST_ASSERT(adj_degree(&g, 1) == 2);
    check_adj_invariant(&g);

    /* 3. 动态扩容顶点后原有边保持完好 */
    TEST_ASSERT(adj_ensure_vertex(&g, 500) == 0);
    TEST_ASSERT(g.vertex_cap > 500);
    TEST_ASSERT(adj_add_edge(&g, 0, 500) == 0);
    TEST_ASSERT(adj_edge_count(&g) == 5);
    TEST_ASSERT(adj_degree(&g, 0) == 4);
    TEST_ASSERT(adj_degree(&g, 500) == 1);
    check_adj_invariant(&g);

    /* 4. 删单边与重复删边 */
    TEST_ASSERT(adj_remove_edge(&g, 1, 2) == 1);
    TEST_ASSERT(adj_remove_edge(&g, 1, 2) == 0);
    TEST_ASSERT(adj_edge_count(&g) == 4);
    TEST_ASSERT(adj_has_edge(&g, 1, 2) == 0 && adj_has_edge(&g, 2, 1) == 0);
    check_adj_invariant(&g);

    /* 5. 清空 Hub 顶点 0 的全部关联边（模拟删除学生） */
    adj_clear_vertex_edges(&g, 0);
    TEST_ASSERT(adj_degree(&g, 0) == 0);
    TEST_ASSERT(adj_neighbors(&g, 0) == NULL);
    TEST_ASSERT(adj_degree(&g, 1) == 0);
    TEST_ASSERT(adj_degree(&g, 2) == 0);
    TEST_ASSERT(adj_degree(&g, 3) == 0);
    TEST_ASSERT(adj_degree(&g, 500) == 0);
    TEST_ASSERT(adj_edge_count(&g) == 0);
    check_adj_invariant(&g);

    /* 6. clear 后继续复用 */
    TEST_ASSERT(adj_add_edge(&g, 10, 20) == 0);
    TEST_ASSERT(adj_edge_count(&g) == 1);
    adj_clear(&g);
    TEST_ASSERT(adj_edge_count(&g) == 0);
    TEST_ASSERT(adj_degree(&g, 10) == 0);
    TEST_ASSERT(adj_add_edge(&g, 10, 20) == 0);
    TEST_ASSERT(adj_edge_count(&g) == 1);
    check_adj_invariant(&g);

    adj_destroy(&g);
}

int main(void) {
    test_hash_table_basic();
    test_hash_table_rehash_and_stress();
    printf("[test_ds_a] HashTable tests PASSED (Step A1)\n");

    test_adj_list_basic_and_clear_vertex();
    printf("[test_ds_a] AdjList tests PASSED (Step A2)\n");
    return 0;
}
