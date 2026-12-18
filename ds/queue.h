#ifndef DS_QUEUE_H
#define DS_QUEUE_H

#include <stddef.h>

/* ============================================================================
 * ADT: 循环队列（Circular Queue）
 * 归属：成员 B
 * 用途：BFS 最短路径、二度好友遍历、连通分量 BFS 校验、事件队列消息传播
 * 要求：
 *   - 使用循环数组实现，支持满时自动倍增扩容
 *   - 入队/出队均摊复杂度 O(1)
 * ========================================================================== */

typedef struct IntQueue {
    int *data;
    size_t capacity;
    size_t head;
    size_t tail;
    size_t size;
} IntQueue;

int queue_init(IntQueue *q, size_t initial_cap);
void queue_destroy(IntQueue *q);
void queue_clear(IntQueue *q);

int queue_push(IntQueue *q, int value);
int queue_pop(IntQueue *q, int *out_value);
int queue_front(const IntQueue *q, int *out_value);

int queue_empty(const IntQueue *q);
size_t queue_size(const IntQueue *q);

#endif /* DS_QUEUE_H */
