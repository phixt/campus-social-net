#include "dsu.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

/* ==========================================================================
 * 并查集（成员 B）：路径压缩（迭代两趟）+ 按秩合并，同步维护 comp_size。
 * ========================================================================== */

static int dsu_ensure_capacity(DSU *dsu, size_t need) {
    int *np;
    int *nr;
    int *ns;

    if (need <= dsu->capacity) return 0;
    if (need > SIZE_MAX / sizeof(int)) return -1;
    np = (int *)malloc(need * sizeof(int));
    nr = (int *)malloc(need * sizeof(int));
    ns = (int *)malloc(need * sizeof(int));
    if (!np || !nr || !ns) {
        free(np); free(nr); free(ns);
        return -1;
    }
    free(dsu->parent);
    free(dsu->rank);
    free(dsu->comp_size);
    dsu->parent = np;
    dsu->rank = nr;
    dsu->comp_size = ns;
    dsu->capacity = need;
    return 0;
}

int dsu_init(DSU *dsu, size_t n) {
    if (!dsu) return -1;
    dsu->parent = NULL;
    dsu->rank = NULL;
    dsu->comp_size = NULL;
    dsu->capacity = 0;
    return dsu_reset(dsu, n);
}

void dsu_destroy(DSU *dsu) {
    if (!dsu) return;
    free(dsu->parent);
    free(dsu->rank);
    free(dsu->comp_size);
    dsu->parent = NULL;
    dsu->rank = NULL;
    dsu->comp_size = NULL;
    dsu->capacity = 0;
}

int dsu_reset(DSU *dsu, size_t n) {
    if (!dsu || n > (size_t)INT_MAX) return -1;
    if (dsu_ensure_capacity(dsu, n) != 0) return -1;
    for (size_t i = 0; i < n; ++i) {
        dsu->parent[i] = (int)i;
        dsu->rank[i] = 0;
        dsu->comp_size[i] = 1;
    }
    /* capacity 即当前逻辑元素个数：越界查询一律返回 -1。 */
    dsu->capacity = n;
    return 0;
}

int dsu_find(DSU *dsu, int x) {
    int root;
    if (!dsu || !dsu->parent) return -1;
    if (x < 0 || (size_t)x >= dsu->capacity) return -1;

    root = x;
    while (dsu->parent[root] != root) root = dsu->parent[root];

    /* 第二趟：把沿途所有节点的 parent 直接指向根（迭代，防递归爆栈）。 */
    while (dsu->parent[x] != x) {
        int next = dsu->parent[x];
        dsu->parent[x] = root;
        x = next;
    }
    return root;
}

int dsu_union(DSU *dsu, int x, int y) {
    int rx, ry;
    if (!dsu || !dsu->parent) return -1;
    rx = dsu_find(dsu, x);
    if (rx < 0) return -1;
    ry = dsu_find(dsu, y);
    if (ry < 0) return -1;
    if (rx == ry) return 0;

    if (dsu->rank[rx] < dsu->rank[ry]) { int t = rx; rx = ry; ry = t; }
    dsu->parent[ry] = rx;
    dsu->comp_size[rx] += dsu->comp_size[ry];
    if (dsu->rank[rx] == dsu->rank[ry]) dsu->rank[rx]++;
    return 1;
}

int dsu_connected(DSU *dsu, int x, int y) {
    int rx = dsu_find(dsu, x);
    int ry = dsu_find(dsu, y);
    if (rx < 0 || ry < 0) return 0;
    return rx == ry ? 1 : 0;
}

int dsu_component_size(DSU *dsu, int x) {
    int r = dsu_find(dsu, x);
    if (r < 0) return 0;
    return dsu->comp_size[r];
}
