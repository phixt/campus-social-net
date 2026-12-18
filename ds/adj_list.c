#include "adj_list.h"

/* TODO(成员 A): 实现无向图邻接表（动态顶点扩容、增删无向边、判重、清空顶点关联边） */

int adj_init(AdjList *g, size_t initial_vertex_cap) {
    (void)initial_vertex_cap;
    if (!g) return -1;
    g->heads = NULL;
    g->degrees = NULL;
    g->vertex_cap = 0;
    g->edge_count = 0;
    return 0;
}

void adj_destroy(AdjList *g) {
    if (!g) return;
    g->heads = NULL;
    g->degrees = NULL;
    g->vertex_cap = 0;
    g->edge_count = 0;
}

void adj_clear(AdjList *g) {
    (void)g;
}

int adj_ensure_vertex(AdjList *g, int vid) {
    (void)g;
    (void)vid;
    return -1;
}

int adj_add_edge(AdjList *g, int u, int v) {
    (void)g;
    (void)u;
    (void)v;
    return -1;
}

int adj_remove_edge(AdjList *g, int u, int v) {
    (void)g;
    (void)u;
    (void)v;
    return -1;
}

int adj_has_edge(const AdjList *g, int u, int v) {
    (void)g;
    (void)u;
    (void)v;
    return 0;
}

void adj_clear_vertex_edges(AdjList *g, int vid) {
    (void)g;
    (void)vid;
}

const AdjNode *adj_neighbors(const AdjList *g, int vid) {
    if (!g || vid < 0 || (size_t)vid >= g->vertex_cap) return NULL;
    return g->heads[vid];
}

int adj_degree(const AdjList *g, int vid) {
    if (!g || vid < 0 || (size_t)vid >= g->vertex_cap) return 0;
    return g->degrees[vid];
}

size_t adj_edge_count(const AdjList *g) {
    return g ? g->edge_count : 0;
}
