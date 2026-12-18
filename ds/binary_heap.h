#ifndef DS_BINARY_HEAP_H
#define DS_BINARY_HEAP_H

#include <stddef.h>

/* ============================================================================
 * ADT: 通用二叉堆（Binary Heap / Priority Queue）
 * 归属：成员 C
 * 用途：
 *   - 大小为 K 的小根堆实现共同好友 Top-K 推荐（禁止全表排序）
 *   - 按度数 / 影响力排序的排行榜输出
 * 约定：
 *   - cmp(a, b) < 0 表示 a 的优先级高于 b（更靠近堆顶）
 *   - 实现小根堆时：a < b 返回负值；实现大根堆时：a > b 返回负值
 * ========================================================================== */

typedef int (*HeapCompareFn)(const void *a, const void *b);

typedef struct BinaryHeap {
    unsigned char *data;
    size_t elem_size;
    size_t size;
    size_t capacity;
    HeapCompareFn cmp;
} BinaryHeap;

int heap_init(BinaryHeap *h, size_t elem_size, size_t initial_cap, HeapCompareFn cmp);
void heap_destroy(BinaryHeap *h);
void heap_clear(BinaryHeap *h);

/* 插入元素（上滤 sift-up，O(log N)）；返回 0 成功，-1 失败 */
int heap_push(BinaryHeap *h, const void *elem);

/* 弹出堆顶（下滤 sift-down，O(log N)）；返回 1 成功，0 堆空 */
int heap_pop(BinaryHeap *h, void *out_elem);

/* 查看堆顶元素指针（堆空返回 NULL） */
const void *heap_top(const BinaryHeap *h);

/* 替换堆顶元素并一次下滤恢复堆序（Top-K 场景常用优化）；返回 1 成功，0 堆空 */
int heap_replace_top(BinaryHeap *h, const void *elem);

int heap_empty(const BinaryHeap *h);
size_t heap_size(const BinaryHeap *h);

#endif /* DS_BINARY_HEAP_H */
