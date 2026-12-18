#include "dsu.h"

/* TODO(成员 B): 实现并查集（路径压缩 + 按秩/按大小合并） */

int dsu_init(DSU *dsu, size_t n) {
    (void)n;
    if (!dsu) return -1;
    dsu->parent = NULL;
    dsu->rank = NULL;
    dsu->comp_size = NULL;
    dsu->capacity = 0;
    return 0;
}

void dsu_destroy(DSU *dsu) {
    if (!dsu) return;
    dsu->parent = NULL;
    dsu->rank = NULL;
    dsu->comp_size = NULL;
    dsu->capacity = 0;
}

int dsu_reset(DSU *dsu, size_t n) {
    (void)dsu;
    (void)n;
    return -1;
}

int dsu_find(DSU *dsu, int x) {
    (void)dsu;
    (void)x;
    return -1;
}

int dsu_union(DSU *dsu, int x, int y) {
    (void)dsu;
    (void)x;
    (void)y;
    return -1;
}

int dsu_connected(DSU *dsu, int x, int y) {
    (void)dsu;
    (void)x;
    (void)y;
    return 0;
}

int dsu_component_size(DSU *dsu, int x) {
    (void)dsu;
    (void)x;
    return 0;
}
