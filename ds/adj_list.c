#include "adj_list.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define ADJ_MIN_VERTEX_CAP 16

/* 从 heads[from] 链表中删去第一个指向 target 的边节点并更新度数 */
static int adj_unlink_one(AdjList *g, int from, int target) {
    AdjNode **pp = &g->heads[from];
    while (*pp) {
        AdjNode *cur = *pp;
        if (cur->to == target) {
            *pp = cur->next;
            free(cur);
            g->degrees[from]--;
            return 1;
        }
        pp = &cur->next;
    }
    return 0;
}

int adj_init(AdjList *g, size_t initial_vertex_cap) {
    if (!g) return -1;
    size_t cap = (initial_vertex_cap < ADJ_MIN_VERTEX_CAP)
        ? ADJ_MIN_VERTEX_CAP
        : initial_vertex_cap;

    g->heads = (AdjNode **)calloc(cap, sizeof(AdjNode *));
    g->degrees = (int *)calloc(cap, sizeof(int));
    if (!g->heads || !g->degrees) {
        free(g->heads);
        free(g->degrees);
        g->heads = NULL;
        g->degrees = NULL;
        g->vertex_cap = 0;
        g->edge_count = 0;
        return -1;
    }

    g->vertex_cap = cap;
    g->edge_count = 0;
    return 0;
}

void adj_clear(AdjList *g) {
    if (!g || !g->heads || !g->degrees) return;
    for (size_t i = 0; i < g->vertex_cap; ++i) {
        AdjNode *cur = g->heads[i];
        while (cur) {
            AdjNode *next = cur->next;
            free(cur);
            cur = next;
        }
        g->heads[i] = NULL;
        g->degrees[i] = 0;
    }
    g->edge_count = 0;
}

void adj_destroy(AdjList *g) {
    if (!g) return;
    adj_clear(g);
    free(g->heads);
    free(g->degrees);
    g->heads = NULL;
    g->degrees = NULL;
    g->vertex_cap = 0;
    g->edge_count = 0;
}

int adj_ensure_vertex(AdjList *g, int vid) {
    if (!g || vid < 0) return -1;
    size_t needed = (size_t)vid + 1;
    if (needed <= g->vertex_cap) return 0;

    size_t new_cap = (g->vertex_cap == 0) ? ADJ_MIN_VERTEX_CAP : g->vertex_cap;
    while (new_cap < needed) {
        if (new_cap > SIZE_MAX / 2) return -1;
        new_cap *= 2;
    }
    if (new_cap > SIZE_MAX / sizeof(AdjNode *) ||
        new_cap > SIZE_MAX / sizeof(int)) {
        return -1;
    }

    /* 原子分配新数组后再整体切换，避免双 realloc 半成功导致容量状态不一致 */
    AdjNode **new_heads = (AdjNode **)calloc(new_cap, sizeof(AdjNode *));
    int *new_degrees = (int *)calloc(new_cap, sizeof(int));
    if (!new_heads || !new_degrees) {
        free(new_heads);
        free(new_degrees);
        return -1;
    }
    if (g->heads && g->vertex_cap > 0) {
        memcpy(new_heads, g->heads, g->vertex_cap * sizeof(AdjNode *));
    }
    if (g->degrees && g->vertex_cap > 0) {
        memcpy(new_degrees, g->degrees, g->vertex_cap * sizeof(int));
    }
    free(g->heads);
    free(g->degrees);
    g->heads = new_heads;
    g->degrees = new_degrees;
    g->vertex_cap = new_cap;
    return 0;
}

int adj_has_edge(const AdjList *g, int u, int v) {
    if (!g || !g->heads || !g->degrees) return 0;
    if (u < 0 || v < 0) return 0;
    if ((size_t)u >= g->vertex_cap || (size_t)v >= g->vertex_cap) return 0;

    /* 挑度数更小的一端遍历邻接链表，判重复杂度 O(min(deg(u), deg(v))) */
    int from = u;
    int target = v;
    if (g->degrees[v] < g->degrees[u]) {
        from = v;
        target = u;
    }

    for (const AdjNode *cur = g->heads[from]; cur != NULL; cur = cur->next) {
        if (cur->to == target) return 1;
    }
    return 0;
}

int adj_add_edge(AdjList *g, int u, int v) {
    if (!g || !g->heads || !g->degrees) return -1;
    if (u < 0 || v < 0) return -1;
    if (u == v) return -2; /* 自环拒绝 */
    if ((size_t)u >= g->vertex_cap || (size_t)v >= g->vertex_cap) return -1;

    if (adj_has_edge(g, u, v)) return 1; /* 边已存在 */

    /* 两个方向节点先同时分配好，避免半边写入破坏无向图对称性 */
    AdjNode *node_uv = (AdjNode *)malloc(sizeof(AdjNode));
    AdjNode *node_vu = (AdjNode *)malloc(sizeof(AdjNode));
    if (!node_uv || !node_vu) {
        free(node_uv);
        free(node_vu);
        return -1;
    }

    node_uv->to = v;
    node_uv->next = g->heads[u];
    g->heads[u] = node_uv;
    g->degrees[u]++;

    node_vu->to = u;
    node_vu->next = g->heads[v];
    g->heads[v] = node_vu;
    g->degrees[v]++;

    g->edge_count++;
    return 0;
}

int adj_remove_edge(AdjList *g, int u, int v) {
    if (!g || !g->heads || !g->degrees) return -1;
    if (u < 0 || v < 0) return -1;
    if ((size_t)u >= g->vertex_cap || (size_t)v >= g->vertex_cap) return -1;
    if (u == v) return 0;

    if (!adj_unlink_one(g, u, v)) return 0; /* 边不存在 */
    adj_unlink_one(g, v, u);
    g->edge_count--;
    return 1;
}

void adj_clear_vertex_edges(AdjList *g, int vid) {
    if (!g || !g->heads || !g->degrees) return;
    if (vid < 0 || (size_t)vid >= g->vertex_cap) return;

    AdjNode *cur = g->heads[vid];
    while (cur) {
        AdjNode *next = cur->next;
        int nb = cur->to;
        /* 从邻居 nb 的链表中同步移除反向边 */
        adj_unlink_one(g, nb, vid);
        free(cur);
        g->edge_count--;
        cur = next;
    }
    g->heads[vid] = NULL;
    g->degrees[vid] = 0;
}

const AdjNode *adj_neighbors(const AdjList *g, int vid) {
    if (!g || !g->heads || vid < 0 || (size_t)vid >= g->vertex_cap) return NULL;
    return g->heads[vid];
}

int adj_degree(const AdjList *g, int vid) {
    if (!g || !g->degrees || vid < 0 || (size_t)vid >= g->vertex_cap) return 0;
    return g->degrees[vid];
}

size_t adj_edge_count(const AdjList *g) {
    return g ? g->edge_count : 0;
}
