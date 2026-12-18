#include "hash_table.h"
#include "adj_list.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_hash_table_basic(void) {
    HashTable ht;
    assert(ht_init(&ht, 4) == 0);
    assert(ht_size(&ht) == 0);
    assert(ht.bucket_count >= 16);

    /* 1. 空表查找与删除 */
    int val = -1;
    assert(ht_get(&ht, "26281001", &val) == 0);
    assert(ht_remove(&ht, "26281001") == 0);

    /* 2. 插入 + 外部缓冲改写验证深拷贝 */
    char key_buf[32] = "26281001";
    assert(ht_put(&ht, key_buf, 100) == 0);
    strcpy(key_buf, "MODIFIED");
    assert(ht_size(&ht) == 1);
    assert(ht_get(&ht, "26281001", &val) == 1 && val == 100);
    assert(ht_get(&ht, "MODIFIED", &val) == 0);

    /* 3. 覆盖已有键：值更新且 size 不变 */
    assert(ht_put(&ht, "26281001", 200) == 0);
    assert(ht_size(&ht) == 1);
    assert(ht_get(&ht, "26281001", &val) == 1 && val == 200);

    /* 4. 删除已有键与重复删除 */
    assert(ht_remove(&ht, "26281001") == 1);
    assert(ht_size(&ht) == 0);
    assert(ht_get(&ht, "26281001", &val) == 0);
    assert(ht_remove(&ht, "26281001") == 0);

    ht_destroy(&ht);
}

static void test_hash_table_rehash_and_stress(void) {
    HashTable ht;
    assert(ht_init(&ht, 16) == 0);

    const int N = 10000;
    char key[32];

    /* 插入 10,000 个学号，触发多次翻倍 rehash */
    for (int i = 0; i < N; ++i) {
        snprintf(key, sizeof(key), "2528%04d", i);
        assert(ht_put(&ht, key, i) == 0);
    }
    assert(ht_size(&ht) == (size_t)N);
    assert(ht.bucket_count > (size_t)N); /* 负载因子 <= 0.75 */

    /* 全量回查 */
    for (int i = 0; i < N; ++i) {
        int val = -1;
        snprintf(key, sizeof(key), "2528%04d", i);
        assert(ht_get(&ht, key, &val) == 1);
        assert(val == i);
    }

    /* 删除全部偶数键，验证奇数键完好、偶数键消失 */
    for (int i = 0; i < N; i += 2) {
        snprintf(key, sizeof(key), "2528%04d", i);
        assert(ht_remove(&ht, key) == 1);
    }
    assert(ht_size(&ht) == (size_t)(N / 2));

    for (int i = 0; i < N; ++i) {
        int val = -1;
        snprintf(key, sizeof(key), "2528%04d", i);
        if (i % 2 == 0) {
            assert(ht_get(&ht, key, &val) == 0);
        } else {
            assert(ht_get(&ht, key, &val) == 1);
            assert(val == i);
        }
    }

    /* clear 后可继续复用 */
    ht_clear(&ht);
    assert(ht_size(&ht) == 0);
    assert(ht_put(&ht, "26281001", 42) == 0);
    int val = -1;
    assert(ht_get(&ht, "26281001", &val) == 1 && val == 42);

    ht_destroy(&ht);
}

static void check_adj_invariant(const AdjList *g) {
    size_t deg_sum = 0;
    for (size_t v = 0; v < g->vertex_cap; ++v) {
        int cnt = 0;
        for (const AdjNode *cur = adj_neighbors(g, (int)v); cur != NULL; cur = cur->next) {
            assert(cur->to >= 0 && (size_t)cur->to < g->vertex_cap);
            assert(cur->to != (int)v);
            assert(adj_has_edge(g, cur->to, (int)v) == 1);
            cnt++;
        }
        assert(cnt == adj_degree(g, (int)v));
        deg_sum += (size_t)cnt;
    }
    assert(deg_sum == adj_edge_count(g) * 2);
}

static void test_adj_list_basic_and_clear_vertex(void) {
    AdjList g;
    assert(adj_init(&g, 8) == 0);
    assert(g.vertex_cap >= 16);
    assert(adj_edge_count(&g) == 0);

    /* 1. 自环与越界拦截 */
    assert(adj_add_edge(&g, 0, 0) == -2);
    assert(adj_add_edge(&g, -1, 2) == -1);
    assert(adj_add_edge(&g, 0, 999) == -1);

    /* 2. 加无向边与判重 */
    assert(adj_add_edge(&g, 0, 1) == 0);
    assert(adj_add_edge(&g, 1, 0) == 1); /* 重复边 */
    assert(adj_add_edge(&g, 0, 2) == 0);
    assert(adj_add_edge(&g, 0, 3) == 0);
    assert(adj_add_edge(&g, 1, 2) == 0);
    assert(adj_edge_count(&g) == 4);
    assert(adj_has_edge(&g, 0, 1) == 1 && adj_has_edge(&g, 1, 0) == 1);
    assert(adj_has_edge(&g, 1, 3) == 0);
    assert(adj_degree(&g, 0) == 3);
    assert(adj_degree(&g, 1) == 2);
    check_adj_invariant(&g);

    /* 3. 动态扩容顶点后原有边保持完好 */
    assert(adj_ensure_vertex(&g, 500) == 0);
    assert(g.vertex_cap > 500);
    assert(adj_add_edge(&g, 0, 500) == 0);
    assert(adj_edge_count(&g) == 5);
    assert(adj_degree(&g, 0) == 4);
    assert(adj_degree(&g, 500) == 1);
    check_adj_invariant(&g);

    /* 4. 删单边与重复删边 */
    assert(adj_remove_edge(&g, 1, 2) == 1);
    assert(adj_remove_edge(&g, 1, 2) == 0);
    assert(adj_edge_count(&g) == 4);
    assert(adj_has_edge(&g, 1, 2) == 0 && adj_has_edge(&g, 2, 1) == 0);
    check_adj_invariant(&g);

    /* 5. 清空 Hub 顶点 0 的全部关联边（模拟删除学生） */
    adj_clear_vertex_edges(&g, 0);
    assert(adj_degree(&g, 0) == 0);
    assert(adj_neighbors(&g, 0) == NULL);
    assert(adj_degree(&g, 1) == 0);
    assert(adj_degree(&g, 2) == 0);
    assert(adj_degree(&g, 3) == 0);
    assert(adj_degree(&g, 500) == 0);
    assert(adj_edge_count(&g) == 0);
    check_adj_invariant(&g);

    /* 6. clear 后继续复用 */
    assert(adj_add_edge(&g, 10, 20) == 0);
    assert(adj_edge_count(&g) == 1);
    adj_clear(&g);
    assert(adj_edge_count(&g) == 0);
    assert(adj_degree(&g, 10) == 0);
    assert(adj_add_edge(&g, 10, 20) == 0);
    assert(adj_edge_count(&g) == 1);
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
