#include "queue.h"
#include "dsu.h"

#include <stdio.h>

/* TODO(成员 B): 补充循环队列（环绕/扩容/出队）与并查集（路径压缩/按秩合并/连通大小）单元测试 */

int main(void) {
    IntQueue q;
    DSU dsu;
    if (queue_init(&q, 16) != 0) return 1;
    if (dsu_init(&dsu, 16) != 0) return 1;

    printf("[test_ds_b] skeleton passed (waiting for Member B assertions)\n");

    dsu_destroy(&dsu);
    queue_destroy(&q);
    return 0;
}
