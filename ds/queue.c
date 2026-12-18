#include "queue.h"

#include <stdint.h>
#include <stdlib.h>

/* ==========================================================================
 * 循环队列（成员 B）
 * 约定：成功返回 0；失败（NULL / 空队列 / 分配失败）返回 -1。
 * 不变量：0 <= size <= capacity；head 指向队首，tail 指向下一个写入位置；
 *         当 size > 0 时 (head + size) % capacity == tail；不假设 head < tail。
 * ========================================================================== */

int queue_init(IntQueue *q, size_t initial_cap) {
    if (!q) return -1;
    q->data = NULL;
    q->capacity = 0;
    q->head = 0;
    q->tail = 0;
    q->size = 0;

    if (initial_cap == 0) initial_cap = 16;
    if (initial_cap > SIZE_MAX / sizeof(int)) return -1;
    q->data = (int *)malloc(initial_cap * sizeof(int));
    if (!q->data) return -1;
    q->capacity = initial_cap;
    return 0;
}

void queue_destroy(IntQueue *q) {
    if (!q) return;
    free(q->data);
    q->data = NULL;
    q->capacity = 0;
    q->head = 0;
    q->tail = 0;
    q->size = 0;
}

void queue_clear(IntQueue *q) {
    if (!q) return;
    q->head = 0;
    q->tail = 0;
    q->size = 0;
}

int queue_push(IntQueue *q, int value) {
    if (!q) return -1;

    /* 支持未经 queue_init 的零初始化队列：按默认容量补初始化。 */
    if (q->capacity == 0) {
        if (queue_init(q, 16) != 0) return -1;
    }

    if (q->size == q->capacity) {
        /* 关键：不能直接 realloc。必须按逻辑顺序搬运，再重置 head/tail。 */
        if (q->capacity > SIZE_MAX / 2) return -1;
        size_t new_cap = q->capacity * 2;
        if (new_cap > SIZE_MAX / sizeof(int)) return -1;
        int *new_data = (int *)malloc(new_cap * sizeof(int));
        if (!new_data) return -1;
        for (size_t i = 0; i < q->size; ++i) {
            new_data[i] = q->data[(q->head + i) % q->capacity];
        }
        free(q->data);
        q->data = new_data;
        q->capacity = new_cap;
        q->head = 0;
        q->tail = q->size;
    }

    q->data[q->tail] = value;
    q->tail = (q->tail + 1) % q->capacity;
    q->size++;
    return 0;
}

int queue_pop(IntQueue *q, int *out_value) {
    if (!q || q->size == 0) return -1;
    if (out_value) *out_value = q->data[q->head];
    q->head = (q->head + 1) % q->capacity;
    q->size--;
    return 0;
}

int queue_front(const IntQueue *q, int *out_value) {
    if (!q || q->size == 0) return -1;
    if (out_value) *out_value = q->data[q->head];
    return 0;
}

int queue_empty(const IntQueue *q) {
    return (!q || q->size == 0) ? 1 : 0;
}

size_t queue_size(const IntQueue *q) {
    return q ? q->size : 0;
}
