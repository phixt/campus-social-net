#ifndef DS_ADJ_LIST_H
#define DS_ADJ_LIST_H

#include <stddef.h>

/* ============================================================================
 * ADT: 无向图邻接表（Adjacency List）
 * 归属：成员 A
 * 说明：
 *   - 顶点由密集整数编号 vid in [0, vertex_cap) 标识
 *   - 支持动态扩容顶点数、增删无向边、判重边、清除指定顶点的全部关联边
 * ========================================================================== */

typedef struct AdjNode {
    int to;
    struct AdjNode *next;
} AdjNode;

typedef struct AdjList {
    AdjNode **heads;    /* heads[vid] 为顶点 vid 的邻接链表头指针 */
    int *degrees;       /* degrees[vid] 为顶点 vid 的当前度数 */
    size_t vertex_cap;  /* 当前数组容量 */
    size_t edge_count;  /* 无向边总数（每条无向边只计 1 次） */
} AdjList;

int adj_init(AdjList *g, size_t initial_vertex_cap);
void adj_destroy(AdjList *g);
void adj_clear(AdjList *g);

/* 确保能够容纳下标为 vid 的顶点（必要时扩容）；返回 0 成功，-1 失败 */
int adj_ensure_vertex(AdjList *g, int vid);

/* 添加无向边 (u, v)：自环返回 -2，已存在返回 1，新增成功返回 0，错误返回 -1 */
int adj_add_edge(AdjList *g, int u, int v);

/* 删除无向边 (u, v)：删除成功返回 1，边不存在返回 0，越界返回 -1 */
int adj_remove_edge(AdjList *g, int u, int v);

/* 判断边 (u, v) 是否存在：存在返回 1，否则返回 0 */
int adj_has_edge(const AdjList *g, int u, int v);

/* 删除顶点 vid 的所有关联边（同时从其所有邻居链表中移除 vid） */
void adj_clear_vertex_edges(AdjList *g, int vid);

/* 只读访问：供成员 B/C 高效遍历邻接点 */
const AdjNode *adj_neighbors(const AdjList *g, int vid);
int adj_degree(const AdjList *g, int vid);
size_t adj_edge_count(const AdjList *g);

#endif /* DS_ADJ_LIST_H */
