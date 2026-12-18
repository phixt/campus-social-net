#include "binary_heap.h"

/* TODO(成员 C): 实现通用二叉堆（支持自定义比较器，上滤/下滤/堆顶替换） */

int heap_init(BinaryHeap *h, size_t elem_size, size_t initial_cap, HeapCompareFn cmp) {
    (void)initial_cap;
    if (!h || elem_size == 0 || !cmp) return -1;
    h->data = NULL;
    h->elem_size = elem_size;
    h->size = 0;
    h->capacity = 0;
    h->cmp = cmp;
    return 0;
}

void heap_destroy(BinaryHeap *h) {
    if (!h) return;
    h->data = NULL;
    h->size = 0;
    h->capacity = 0;
}

void heap_clear(BinaryHeap *h) {
    if (!h) return;
    h->size = 0;
}

int heap_push(BinaryHeap *h, const void *elem) {
    (void)h;
    (void)elem;
    return -1;
}

int heap_pop(BinaryHeap *h, void *out_elem) {
    (void)h;
    (void)out_elem;
    return 0;
}

const void *heap_top(const BinaryHeap *h) {
    (void)h;
    return NULL;
}

int heap_replace_top(BinaryHeap *h, const void *elem) {
    (void)h;
    (void)elem;
    return 0;
}

int heap_empty(const BinaryHeap *h) {
    return (!h || h->size == 0) ? 1 : 0;
}

size_t heap_size(const BinaryHeap *h) {
    return h ? h->size : 0;
}
