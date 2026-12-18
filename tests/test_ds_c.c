#include "binary_heap.h"

#include <stdio.h>

/* TODO(成员 C): 补充通用二叉堆（小根堆/大根堆/replace_top/Top-K 场景）单元测试 */

static int cmp_int_min(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

int main(void) {
    BinaryHeap h;
    if (heap_init(&h, sizeof(int), 16, cmp_int_min) != 0) return 1;

    printf("[test_ds_c] skeleton passed (waiting for Member C assertions)\n");

    heap_destroy(&h);
    return 0;
}
