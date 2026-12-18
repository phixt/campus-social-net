#include "queue.h"

/* TODO(成员 B): 实现可动态扩容的循环队列 */

int queue_init(IntQueue *q, size_t initial_cap) {
    (void)initial_cap;
    if (!q) return -1;
    q->data = NULL;
    q->capacity = 0;
    q->head = 0;
    q->tail = 0;
    q->size = 0;
    return 0;
}

void queue_destroy(IntQueue *q) {
    if (!q) return;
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
    (void)q;
    (void)value;
    return -1;
}

int queue_pop(IntQueue *q, int *out_value) {
    (void)q;
    (void)out_value;
    return 0;
}

int queue_front(const IntQueue *q, int *out_value) {
    (void)q;
    (void)out_value;
    return 0;
}

int queue_empty(const IntQueue *q) {
    return (!q || q->size == 0) ? 1 : 0;
}

size_t queue_size(const IntQueue *q) {
    return q ? q->size : 0;
}
