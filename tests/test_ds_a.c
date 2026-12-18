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

int main(void) {
    test_hash_table_basic();
    test_hash_table_rehash_and_stress();
    printf("[test_ds_a] HashTable tests PASSED (Step A1)\n");

    /* Step A2: 接下来补充 AdjList 测试 */
    AdjList g;
    assert(adj_init(&g, 16) == 0);
    adj_destroy(&g);
    return 0;
}
