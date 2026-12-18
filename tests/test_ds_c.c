#include "binary_heap.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_ASSERT(cond) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            exit(1); \
        } \
    } while (0)

typedef struct TestCand {
    int vid;
    int common;
    const char *id;
} TestCand;

typedef struct BigElem {
    char payload[300];
    int key;
} BigElem;

static int cmp_int_min(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

static int cmp_int_max(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (vb > va) - (vb < va);
}

static int cmp_cand_worst_first(const void *a, const void *b) {
    const TestCand *ca = (const TestCand *)a;
    const TestCand *cb = (const TestCand *)b;
    if (ca->common != cb->common) return (ca->common < cb->common) ? -1 : 1;
    return strcmp(cb->id, ca->id);
}

static int cmp_big(const void *a, const void *b) {
    const BigElem *x = (const BigElem *)a;
    const BigElem *y = (const BigElem *)b;
    return (x->key > y->key) - (x->key < y->key);
}

static unsigned int next_rand(unsigned int *state) {
    *state = *state * 1103515245u + 12345u;
    return (*state >> 16) & 0x7fffu;
}

static void test_empty_and_sorted_pops(HeapCompareFn cmp, int descending) {
    enum { N = 512 };
    BinaryHeap h;
    unsigned int seed = 7;
    int prev = descending ? INT_MAX : INT_MIN;
    int i, value;

    TEST_ASSERT(heap_init(&h, sizeof(int), 8, cmp) == 0);
    TEST_ASSERT(heap_empty(&h) && heap_size(&h) == 0 && heap_top(&h) == NULL);
    TEST_ASSERT(heap_pop(&h, NULL) == 0);
    TEST_ASSERT(heap_replace_top(&h, &value) == 0);

    for (i = 0; i < N; ++i) {
        value = (int)next_rand(&seed);
        TEST_ASSERT(heap_push(&h, &value) == 0);
    }
    TEST_ASSERT(heap_size(&h) == N);
    for (i = 0; i < N; ++i) {
        TEST_ASSERT(heap_pop(&h, &value) == 1);
        if (descending) TEST_ASSERT(value <= prev);
        else TEST_ASSERT(value >= prev);
        prev = value;
    }
    TEST_ASSERT(heap_empty(&h) && heap_pop(&h, NULL) == 0);

    TEST_ASSERT(heap_push(&h, &value) == 0);
    heap_clear(&h);
    TEST_ASSERT(heap_empty(&h));
    heap_destroy(&h);
}

static void test_replace_top_and_custom_cmp(void) {
    BinaryHeap h;
    TestCand seed[] = {
        {5, 3, "S005"}, {6, 2, "S006"}, {7, 1, "S007"}
    };
    TestCand better[] = {
        {1, 3, "S001"}, {4, 4, "S004"}
    };
    TestCand out;
    const char *expected[] = {"S005", "S001", "S004"};
    size_t i;

    TEST_ASSERT(heap_init(&h, sizeof(TestCand), 2, cmp_cand_worst_first) == 0);
    for (i = 0; i < sizeof(seed) / sizeof(seed[0]); ++i) {
        TEST_ASSERT(heap_push(&h, &seed[i]) == 0);
    }
    for (i = 0; i < sizeof(better) / sizeof(better[0]); ++i) {
        const TestCand *top = (const TestCand *)heap_top(&h);
        TEST_ASSERT(top != NULL && cmp_cand_worst_first(top, &better[i]) < 0);
        TEST_ASSERT(heap_replace_top(&h, &better[i]) == 1);
    }
    TEST_ASSERT(heap_size(&h) == 3);
    for (i = 0; i < 3; ++i) {
        TEST_ASSERT(heap_pop(&h, &out) == 1);
        TEST_ASSERT(strcmp(out.id, expected[i]) == 0);
    }
    heap_destroy(&h);
}

static void test_large_elem_scratch(void) {
    BinaryHeap h;
    BigElem a, b, c, out;

    memset(&a, 'x', sizeof(a));
    memset(&b, 'y', sizeof(b));
    memset(&c, 'z', sizeof(c));
    a.key = 2;
    b.key = 1;
    c.key = 3;

    TEST_ASSERT(heap_init(&h, sizeof(BigElem), 0, cmp_big) == 0);
    TEST_ASSERT(heap_push(&h, &a) == 0);
    TEST_ASSERT(heap_push(&h, &b) == 0);
    TEST_ASSERT(heap_replace_top(&h, &c) == 1);
    TEST_ASSERT(heap_pop(&h, &out) == 1 && out.key == 2);
    TEST_ASSERT(heap_pop(&h, &out) == 1 && out.key == 3);
    heap_destroy(&h);
}

static void test_top10_reference(void) {
    enum { N = 10000, K = 10 };
    BinaryHeap h;
    int values[N], reference[N], picked[K];
    unsigned int seed = 2026;
    int i;

    for (i = 0; i < N; ++i) values[i] = (int)next_rand(&seed);
    memcpy(reference, values, sizeof(values));
    qsort(reference, N, sizeof(int), cmp_int_min);

    TEST_ASSERT(heap_init(&h, sizeof(int), K, cmp_int_max) == 0);
    for (i = 0; i < N; ++i) {
        if (heap_size(&h) < K) {
            TEST_ASSERT(heap_push(&h, &values[i]) == 0);
        } else if (cmp_int_max(heap_top(&h), &values[i]) < 0) {
            TEST_ASSERT(heap_replace_top(&h, &values[i]) == 1);
        }
    }
    TEST_ASSERT(heap_size(&h) == K);
    for (i = K - 1; i >= 0; --i) {
        TEST_ASSERT(heap_pop(&h, &picked[i]) == 1);
    }
    TEST_ASSERT(memcmp(picked, reference, sizeof(picked)) == 0);
    heap_destroy(&h);
}

int main(void) {
    TEST_ASSERT(heap_init(NULL, sizeof(int), 0, cmp_int_min) != 0);
    test_empty_and_sorted_pops(cmp_int_min, 0);
    test_empty_and_sorted_pops(cmp_int_max, 1);
    test_replace_top_and_custom_cmp();
    test_large_elem_scratch();
    test_top10_reference();

    printf("[test_ds_c] all binary heap tests passed\n");
    return 0;
}
