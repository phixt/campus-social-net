#include "binary_heap.h"

#include <stdlib.h>
#include <string.h>

#define HEAP_STACK_BUF_SIZE 256

static unsigned char *heap_elem(const BinaryHeap *h, size_t i) {
    return h->data + i * h->elem_size;
}

static int heap_reserve(BinaryHeap *h, size_t min_cap) {
    size_t cap = h->capacity ? h->capacity : 16;
    unsigned char *grown;

    if (min_cap > (size_t)-1 / h->elem_size) return -1;
    while (cap < min_cap) {
        if (cap > (size_t)-1 / 2) {
            cap = min_cap;
            break;
        }
        cap *= 2;
    }
    if (cap > (size_t)-1 / h->elem_size) return -1;

    grown = (unsigned char *)realloc(h->data, cap * h->elem_size);
    if (!grown) return -1;
    h->data = grown;
    h->capacity = cap;
    return 0;
}

static unsigned char *heap_scratch(BinaryHeap *h, unsigned char *stack_buf) {
    if (h->elem_size <= HEAP_STACK_BUF_SIZE) return stack_buf;
    return (unsigned char *)malloc(h->elem_size);
}

static void heap_scratch_free(unsigned char *tmp, unsigned char *stack_buf) {
    if (tmp != stack_buf) free(tmp);
}

static void heap_sift_up(BinaryHeap *h, size_t idx, unsigned char *tmp) {
    while (idx > 0) {
        size_t parent = (idx - 1) / 2;
        if (h->cmp(heap_elem(h, parent), heap_elem(h, idx)) <= 0) break;
        memcpy(tmp, heap_elem(h, idx), h->elem_size);
        memcpy(heap_elem(h, idx), heap_elem(h, parent), h->elem_size);
        memcpy(heap_elem(h, parent), tmp, h->elem_size);
        idx = parent;
    }
}

static void heap_sift_down(BinaryHeap *h, size_t idx, unsigned char *tmp) {
    for (;;) {
        size_t left = idx * 2 + 1;
        size_t right = left + 1;
        size_t best = idx;

        if (left < h->size && h->cmp(heap_elem(h, left), heap_elem(h, best)) < 0) {
            best = left;
        }
        if (right < h->size && h->cmp(heap_elem(h, right), heap_elem(h, best)) < 0) {
            best = right;
        }
        if (best == idx) break;

        memcpy(tmp, heap_elem(h, idx), h->elem_size);
        memcpy(heap_elem(h, idx), heap_elem(h, best), h->elem_size);
        memcpy(heap_elem(h, best), tmp, h->elem_size);
        idx = best;
    }
}

int heap_init(BinaryHeap *h, size_t elem_size, size_t initial_cap, HeapCompareFn cmp) {
    if (!h || elem_size == 0 || !cmp) return -1;
    h->data = NULL;
    h->elem_size = elem_size;
    h->size = 0;
    h->capacity = 0;
    h->cmp = cmp;
    if (initial_cap && heap_reserve(h, initial_cap) != 0) return -1;
    return 0;
}

void heap_destroy(BinaryHeap *h) {
    if (!h) return;
    free(h->data);
    h->data = NULL;
    h->elem_size = 0;
    h->size = 0;
    h->capacity = 0;
    h->cmp = NULL;
}

void heap_clear(BinaryHeap *h) {
    if (h) h->size = 0;
}

int heap_push(BinaryHeap *h, const void *elem) {
    unsigned char stack_buf[HEAP_STACK_BUF_SIZE];
    unsigned char *tmp;

    if (!h || !elem || !h->cmp || h->elem_size == 0) return -1;
    if (h->size == h->capacity && heap_reserve(h, h->size + 1) != 0) return -1;

    tmp = heap_scratch(h, stack_buf);
    if (!tmp) return -1;
    memcpy(heap_elem(h, h->size), elem, h->elem_size);
    heap_sift_up(h, h->size++, tmp);
    heap_scratch_free(tmp, stack_buf);
    return 0;
}

int heap_pop(BinaryHeap *h, void *out_elem) {
    unsigned char stack_buf[HEAP_STACK_BUF_SIZE];
    unsigned char *tmp;

    if (!h || h->size == 0) return 0;
    if (h->size == 1) {
        if (out_elem) memcpy(out_elem, heap_elem(h, 0), h->elem_size);
        h->size = 0;
        return 1;
    }
    tmp = heap_scratch(h, stack_buf);
    if (!tmp) return 0;
    if (out_elem) memcpy(out_elem, heap_elem(h, 0), h->elem_size);

    h->size--;
    memcpy(heap_elem(h, 0), heap_elem(h, h->size), h->elem_size);
    heap_sift_down(h, 0, tmp);
    heap_scratch_free(tmp, stack_buf);
    return 1;
}

const void *heap_top(const BinaryHeap *h) {
    if (!h || h->size == 0) return NULL;
    return heap_elem(h, 0);
}

int heap_replace_top(BinaryHeap *h, const void *elem) {
    unsigned char stack_buf[HEAP_STACK_BUF_SIZE];
    unsigned char *tmp;

    if (!h || !elem || !h->size) return 0;
    tmp = heap_scratch(h, stack_buf);
    if (!tmp) return 0;
    memmove(heap_elem(h, 0), elem, h->elem_size);
    heap_sift_down(h, 0, tmp);
    heap_scratch_free(tmp, stack_buf);
    return 1;
}

int heap_empty(const BinaryHeap *h) {
    return (!h || h->size == 0) ? 1 : 0;
}

size_t heap_size(const BinaryHeap *h) {
    return h ? h->size : 0;
}
