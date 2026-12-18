#ifndef DS_DSU_H
#define DS_DSU_H

#include <stddef.h>

/* ============================================================================
 * ADT: 并查集（Disjoint Set Union）
 * 归属：成员 B
 * 用途：连通分量统计、两点连通性判断
 * 要求：
 *   - 路径压缩（Path Compression）+ 按秩/按大小合并（Union by Rank/Size）
 *   - 单次操作均摊复杂度 O(alpha(N))
 * ========================================================================== */

typedef struct DSU {
    int *parent;
    int *rank;
    int *comp_size;
    size_t capacity;
} DSU;

int dsu_init(DSU *dsu, size_t n);
void dsu_destroy(DSU *dsu);

/* 重置为 n 个独立单元素集合（必要时扩容）；返回 0 成功，-1 失败 */
int dsu_reset(DSU *dsu, size_t n);

int dsu_find(DSU *dsu, int x);
/* 合并 x 与 y 所在集合：若原本不连通且合并成功返回 1，已连通返回 0，越界返回 -1 */
int dsu_union(DSU *dsu, int x, int y);
int dsu_connected(DSU *dsu, int x, int y);
int dsu_component_size(DSU *dsu, int x);

#endif /* DS_DSU_H */
