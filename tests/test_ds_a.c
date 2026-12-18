#include "hash_table.h"
#include "adj_list.h"

#include <stdio.h>

/* TODO(成员 A): 补充链地址法哈希表（插入/冲突/扩容/删除）与无向图邻接表单元测试 */

int main(void) {
    HashTable ht;
    AdjList g;
    if (ht_init(&ht, 16) != 0) return 1;
    if (adj_init(&g, 16) != 0) return 1;

    printf("[test_ds_a] skeleton passed (waiting for Member A assertions)\n");

    adj_destroy(&g);
    ht_destroy(&ht);
    return 0;
}
