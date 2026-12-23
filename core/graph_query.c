#include "social_internal.h"
#include "queue.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* ==========================================================================
 * 成员 B：图关系查询、最短链 (+Trace)、连通分量（DSU + BFS 对拍）与选做扩展。
 * ========================================================================== */

/* ----------------------------- 小工具 ----------------------------- */

static int graph_vid_active(const SocialEngine *engine, int vid) {
    return engine && vid >= 0 && (size_t)vid < engine->slot_used && engine->students[vid].active;
}

/* 学号 -> 内部 vid；找不到/已删除 -> SOCIAL_ERR_NOT_FOUND。 */
static SocialStatus graph_lookup_vid(const SocialEngine *engine, const char *student_id, int *out_vid) {
    int vid = -1;
    if (!engine || !student_id || !out_vid) return SOCIAL_ERR_NULL;
    if (ht_get(&engine->id_to_vid, student_id, &vid) != 1) return SOCIAL_ERR_NOT_FOUND;
    if (!graph_vid_active(engine, vid)) return SOCIAL_ERR_NOT_FOUND;
    *out_vid = vid;
    return SOCIAL_OK;
}

static void graph_copy_id(char dst[SOCIAL_MAX_ID_LEN], const char *src) {
    size_t i = 0;
    if (!src) src = "";
    while (i + 1 < SOCIAL_MAX_ID_LEN && src[i] != '\0') { dst[i] = src[i]; ++i; }
    dst[i] = '\0';
}

static int graph_cmp_student_id(const void *a, const void *b) {
    return strcmp(((const SocialStudent *)a)->id, ((const SocialStudent *)b)->id);
}

static int graph_cmp_size_desc(const void *a, const void *b) {
    size_t x = *(const size_t *)a;
    size_t y = *(const size_t *)b;
    if (x < y) return 1;
    if (x > y) return -1;
    return 0;
}

static int graph_cmp_edge(const void *a, const void *b) {
    const SocialEdge *x = (const SocialEdge *)a;
    const SocialEdge *y = (const SocialEdge *)b;
    int c = strcmp(x->u_id, y->u_id);
    if (c != 0) return c;
    return strcmp(x->v_id, y->v_id);
}

static int graph_cmp_community_item(const void *a, const void *b) {
    return strcmp(((const SocialCommunityItem *)a)->student_id,
                  ((const SocialCommunityItem *)b)->student_id);
}

/* ==========================================================================
 * 1 度好友：邻接点按 student.id 升序返回。
 * ========================================================================== */
SocialStatus social_get_friends(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudentList *out_list
) {
    int vid = -1;
    SocialStatus st;
    size_t cnt = 0, i = 0;
    SocialStudent *items;
    const AdjNode *nb;

    if (!engine || !student_id || !out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;
    st = graph_lookup_vid(engine, student_id, &vid);
    if (st != SOCIAL_OK) return st;

    for (nb = adj_neighbors(&engine->graph, vid); nb; nb = nb->next) {
        if (graph_vid_active(engine, nb->to)) ++cnt;
    }
    if (cnt == 0) return SOCIAL_OK;
    items = (SocialStudent *)malloc(cnt * sizeof(SocialStudent));
    if (!items) return SOCIAL_ERR_OOM;
    for (nb = adj_neighbors(&engine->graph, vid); nb; nb = nb->next) {
        if (graph_vid_active(engine, nb->to) && i < cnt) {
            social_fill_student_out(engine, nb->to, &items[i++]);
        }
    }
    qsort(items, cnt, sizeof(SocialStudent), graph_cmp_student_id);
    out_list->items = items;
    out_list->count = cnt;
    return SOCIAL_OK;
}

/* ==========================================================================
 * 二度好友：严格距离 == 2（不含自己/1 度，不重复），按 id 升序。
 * ========================================================================== */
SocialStatus social_get_second_degree_friends(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudentList *out_list
) {
    int vid = -1;
    SocialStatus st;
    unsigned char *visited;
    int *cands;
    size_t cnt = 0;
    const AdjNode *nb;
    SocialStudent *items;

    if (!engine || !student_id || !out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;
    st = graph_lookup_vid(engine, student_id, &vid);
    if (st != SOCIAL_OK) return st;

    visited = (unsigned char *)calloc(engine->slot_used ? engine->slot_used : 1, 1);
    cands = (int *)malloc((engine->slot_used ? engine->slot_used : 1) * sizeof(int));
    if (!visited || !cands) { free(visited); free(cands); return SOCIAL_ERR_OOM; }

    visited[vid] = 1;
    for (nb = adj_neighbors(&engine->graph, vid); nb; nb = nb->next) {
        if (graph_vid_active(engine, nb->to)) visited[nb->to] = 1;
    }
    for (nb = adj_neighbors(&engine->graph, vid); nb; nb = nb->next) {
        const AdjNode *nn;
        int u = nb->to;
        if (!graph_vid_active(engine, u)) continue;
        for (nn = adj_neighbors(&engine->graph, u); nn; nn = nn->next) {
            int w = nn->to;
            if (!graph_vid_active(engine, w) || visited[w]) continue;
            visited[w] = 1;
            cands[cnt++] = w;
        }
    }
    free(visited);
    if (cnt == 0) { free(cands); return SOCIAL_OK; }

    items = (SocialStudent *)malloc(cnt * sizeof(SocialStudent));
    if (!items) { free(cands); return SOCIAL_ERR_OOM; }
    for (size_t i = 0; i < cnt; ++i) social_fill_student_out(engine, cands[i], &items[i]);
    qsort(items, cnt, sizeof(SocialStudent), graph_cmp_student_id);
    free(cands);
    out_list->items = items;
    out_list->count = cnt;
    return SOCIAL_OK;
}

/* ==========================================================================
 * Ego 子图：depth <= max_hops 的 BFS 节点集 + 子图内无向边（u<v 只存一次）。
 * ========================================================================== */
SocialStatus social_get_ego_graph(
    const SocialEngine *engine,
    const char *center_id,
    int max_hops,
    SocialStudentList *out_nodes,
    SocialEdgeList *out_edges
) {
    int center = -1;
    SocialStatus st;
    size_t n, cnt = 0, ecnt = 0, i;
    int *dist;
    IntQueue q;
    SocialStudent *nodes;
    SocialEdge *edges;

    if (!engine || !center_id || !out_nodes || !out_edges) return SOCIAL_ERR_NULL;
    out_nodes->items = NULL; out_nodes->count = 0;
    out_edges->items = NULL; out_edges->count = 0;
    if (max_hops < 1 || max_hops > 3) return SOCIAL_ERR_INVALID_ARG;
    st = graph_lookup_vid(engine, center_id, &center);
    if (st != SOCIAL_OK) return st;

    n = engine->slot_used;
    dist = (int *)malloc((n ? n : 1) * sizeof(int));
    if (!dist) return SOCIAL_ERR_OOM;
    for (i = 0; i < n; ++i) dist[i] = -1;
    if (queue_init(&q, 64) != 0) { free(dist); return SOCIAL_ERR_OOM; }
    dist[center] = 0;
    if (queue_push(&q, center) != 0) { queue_destroy(&q); free(dist); return SOCIAL_ERR_OOM; }

    while (!queue_empty(&q)) {
        int u = 0;
        const AdjNode *nb;
        (void)queue_pop(&q, &u);
        if (dist[u] >= max_hops) continue;
        for (nb = adj_neighbors(&engine->graph, u); nb; nb = nb->next) {
            int w = nb->to;
            if (!graph_vid_active(engine, w) || dist[w] >= 0) continue;
            dist[w] = dist[u] + 1;
            if (queue_push(&q, w) != 0) { queue_destroy(&q); free(dist); return SOCIAL_ERR_OOM; }
        }
    }
    queue_destroy(&q);

    for (i = 0; i < n; ++i) if (dist[i] >= 0) ++cnt;
    nodes = cnt ? (SocialStudent *)malloc(cnt * sizeof(SocialStudent)) : NULL;
    if (cnt && !nodes) { free(dist); return SOCIAL_ERR_OOM; }
    i = 0;
    for (size_t u = 0; u < n; ++u) {
        if (dist[u] >= 0) social_fill_student_out(engine, (int)u, &nodes[i++]);
    }
    if (cnt > 1) qsort(nodes, cnt, sizeof(SocialStudent), graph_cmp_student_id);

    for (size_t u = 0; u < n; ++u) {
        const AdjNode *nb;
        if (dist[u] < 0) continue;
        for (nb = adj_neighbors(&engine->graph, (int)u); nb; nb = nb->next) {
            int w = nb->to;
            if (w >= 0 && (size_t)w < n && dist[w] >= 0 && u < (size_t)w) ++ecnt;
        }
    }
    edges = ecnt ? (SocialEdge *)malloc(ecnt * sizeof(SocialEdge)) : NULL;
    if (ecnt && !edges) { free(nodes); free(dist); return SOCIAL_ERR_OOM; }
    i = 0;
    for (size_t u = 0; u < n; ++u) {
        const AdjNode *nb;
        if (dist[u] < 0) continue;
        for (nb = adj_neighbors(&engine->graph, (int)u); nb; nb = nb->next) {
            int w = nb->to;
            if (w >= 0 && (size_t)w < n && dist[w] >= 0 && u < (size_t)w) {
                graph_copy_id(edges[i].u_id, engine->students[u].data.id);
                graph_copy_id(edges[i].v_id, engine->students[w].data.id);
                ++i;
            }
        }
    }
    if (ecnt > 1) qsort(edges, ecnt, sizeof(SocialEdge), graph_cmp_edge);

    free(dist);
    out_nodes->items = nodes; out_nodes->count = cnt;
    out_edges->items = edges; out_edges->count = ecnt;
    return SOCIAL_OK;
}

/* ==========================================================================
 * 最短关系链：标准 BFS + 父指针还原路径；opt_trace 记录遍历边与路径节点。
 * ========================================================================== */
SocialStatus social_shortest_path(
    const SocialEngine *engine,
    const char *src_id,
    const char *dst_id,
    SocialPathResult *out_path,
    SocialTrace *opt_trace
) {
    int src = -1, dst = -1;
    SocialStatus st;
    size_t n, count, i;
    int *dist = NULL, *parent = NULL;
    IntQueue q;
    int found = 0;

    if (!engine || !src_id || !dst_id || !out_path) return SOCIAL_ERR_NULL;
    out_path->reachable = 0;
    out_path->hops = -1;
    out_path->nodes = NULL;
    out_path->node_count = 0;
    if (opt_trace) {
        memset(opt_trace, 0, sizeof(*opt_trace));
    }
    st = graph_lookup_vid(engine, src_id, &src);
    if (st != SOCIAL_OK) return st;
    st = graph_lookup_vid(engine, dst_id, &dst);
    if (st != SOCIAL_OK) return st;

    if (src == dst) {
        SocialStudent *one = (SocialStudent *)malloc(sizeof(SocialStudent));
        if (!one) return SOCIAL_ERR_OOM;
        social_fill_student_out(engine, src, one);
        if (opt_trace && social_trace_append(opt_trace, SOCIAL_TRACE_PATH_NODE,
                                              engine->students[src].data.id, "", 0) != 0) {
            free(one);
            return SOCIAL_ERR_OOM;
        }
        out_path->reachable = 1;
        out_path->hops = 0;
        out_path->nodes = one;
        out_path->node_count = 1;
        return SOCIAL_OK;
    }

    n = engine->slot_used;
    dist = (int *)malloc((n ? n : 1) * sizeof(int));
    parent = (int *)malloc((n ? n : 1) * sizeof(int));
    if (!dist || !parent) { free(dist); free(parent); return SOCIAL_ERR_OOM; }
    for (i = 0; i < n; ++i) { dist[i] = -1; parent[i] = -1; }
    if (queue_init(&q, 64) != 0) { free(dist); free(parent); return SOCIAL_ERR_OOM; }
    dist[src] = 0;
    if (queue_push(&q, src) != 0) { queue_destroy(&q); free(dist); free(parent); return SOCIAL_ERR_OOM; }

    while (!queue_empty(&q) && !found) {
        int u = 0;
        const AdjNode *nb;
        (void)queue_pop(&q, &u);
        for (nb = adj_neighbors(&engine->graph, u); nb; nb = nb->next) {
            int w = nb->to;
            if (!graph_vid_active(engine, w) || dist[w] != -1) continue;
            dist[w] = dist[u] + 1;
            parent[w] = u;
            if (opt_trace) {
                if (social_trace_append(opt_trace, SOCIAL_TRACE_TRAVERSE_EDGE,
                                        engine->students[u].data.id,
                                        engine->students[w].data.id, dist[w]) != 0) {
                    social_trace_free(opt_trace);
                    queue_destroy(&q); free(dist); free(parent);
                    return SOCIAL_ERR_OOM;
                }
            }
            if (w == dst) { found = 1; break; }
            if (queue_push(&q, w) != 0) {
                social_trace_free(opt_trace);
                queue_destroy(&q); free(dist); free(parent);
                return SOCIAL_ERR_OOM;
            }
        }
    }
    queue_destroy(&q);

    if (found) {
        int cur = dst;
        int *seq;
        SocialStudent *nodes;
        count = (size_t)dist[dst] + 1;
        seq = (int *)malloc(count * sizeof(int));
        nodes = (SocialStudent *)malloc(count * sizeof(SocialStudent));
        if (!seq || !nodes) {
            social_trace_free(opt_trace);
            free(seq); free(nodes); free(dist); free(parent);
            return SOCIAL_ERR_OOM;
        }
        for (i = count; i > 0; --i) {
            seq[i - 1] = cur;
            cur = parent[cur];
        }
        for (i = 0; i < count; ++i) social_fill_student_out(engine, seq[i], &nodes[i]);
        if (opt_trace) {
            for (i = 0; i < count; ++i) {
                if (social_trace_append(opt_trace, SOCIAL_TRACE_PATH_NODE,
                                        engine->students[seq[i]].data.id, "", (int)i) != 0) {
                    social_trace_free(opt_trace);
                    free(seq); free(nodes); free(dist); free(parent);
                    return SOCIAL_ERR_OOM;
                }
            }
        }
        out_path->reachable = 1;
        out_path->hops = dist[dst];
        out_path->nodes = nodes;
        out_path->node_count = count;
        free(seq);
    }
    free(dist);
    free(parent);
    return SOCIAL_OK;
}

/* ==========================================================================
 * 连通分量（并查集主实现）：dsu_dirty 时懒重建；sizes 降序 / isolated 按 id 升序。
 * ========================================================================== */
SocialStatus social_analyze_components(
    SocialEngine *engine,
    SocialComponentStats *out_stats
) {
    size_t n, root_count = 0, iso_count = 0;
    size_t *sizes = NULL;
    SocialStudent *isolated = NULL;

    if (!engine || !out_stats) return SOCIAL_ERR_NULL;
    memset(out_stats, 0, sizeof(*out_stats));
    n = engine->slot_used;

    if (engine->dsu_dirty) {
        if (dsu_reset(&engine->dsu, n) != 0) return SOCIAL_ERR_OOM;
        for (size_t u = 0; u < n; ++u) {
            const AdjNode *nb;
            if (!engine->students[u].active) continue;
            for (nb = adj_neighbors(&engine->graph, (int)u); nb; nb = nb->next) {
                int v = nb->to;
                if (v >= 0 && (size_t)v < n && engine->students[v].active && (int)u < v) {
                    if (dsu_union(&engine->dsu, (int)u, v) < 0) return SOCIAL_ERR_OOM;
                }
            }
        }
        engine->dsu_dirty = 0;
    }

    for (size_t u = 0; u < n; ++u) {
        if (!engine->students[u].active) continue;
        if (adj_degree(&engine->graph, (int)u) == 0) ++iso_count;
        if (dsu_find(&engine->dsu, (int)u) == (int)u) ++root_count;
    }

    if (root_count) {
        sizes = (size_t *)malloc(root_count * sizeof(size_t));
        if (!sizes) return SOCIAL_ERR_OOM;
    }
    if (iso_count) {
        isolated = (SocialStudent *)malloc(iso_count * sizeof(SocialStudent));
        if (!isolated) { free(sizes); return SOCIAL_ERR_OOM; }
    }

    {
        size_t si = 0, ii = 0;
        for (size_t u = 0; u < n; ++u) {
            if (!engine->students[u].active) continue;
            if (dsu_find(&engine->dsu, (int)u) == (int)u) {
                sizes[si++] = (size_t)dsu_component_size(&engine->dsu, (int)u);
            }
            if (adj_degree(&engine->graph, (int)u) == 0) {
                social_fill_student_out(engine, (int)u, &isolated[ii++]);
            }
        }
    }
    if (root_count > 1) qsort(sizes, root_count, sizeof(size_t), graph_cmp_size_desc);
    if (iso_count > 1) qsort(isolated, iso_count, sizeof(SocialStudent), graph_cmp_student_id);

    out_stats->component_count = root_count;
    out_stats->isolated_count = iso_count;
    out_stats->largest_component = root_count ? sizes[0] : 0;
    out_stats->component_sizes = sizes;
    out_stats->component_sizes_len = root_count;
    out_stats->isolated_students = isolated;
    out_stats->isolated_students_len = iso_count;
    return SOCIAL_OK;
}

/* ==========================================================================
 * 连通分量（BFS 对拍实现）：不读不写 dsu / dsu_dirty，结果必须与上面逐字段一致。
 * ========================================================================== */
SocialStatus social_analyze_components_bfs(
    const SocialEngine *engine,
    SocialComponentStats *out_stats
) {
    size_t n;
    unsigned char *visited;
    size_t *sizes;
    size_t cc = 0, iso_count = 0, largest = 0;
    IntQueue q;
    SocialStudent *isolated = NULL;

    if (!engine || !out_stats) return SOCIAL_ERR_NULL;
    memset(out_stats, 0, sizeof(*out_stats));
    n = engine->slot_used;
    visited = (unsigned char *)calloc(n ? n : 1, 1);
    sizes = (size_t *)malloc((n ? n : 1) * sizeof(size_t));
    if (!visited || !sizes) { free(visited); free(sizes); return SOCIAL_ERR_OOM; }
    if (queue_init(&q, 64) != 0) { free(visited); free(sizes); return SOCIAL_ERR_OOM; }

    for (size_t u = 0; u < n; ++u) {
        size_t c = 0;
        if (!engine->students[u].active || visited[u]) continue;
        visited[u] = 1;
        if (queue_push(&q, (int)u) != 0) { queue_destroy(&q); free(visited); free(sizes); return SOCIAL_ERR_OOM; }
        while (!queue_empty(&q)) {
            int x = 0;
            const AdjNode *nb;
            (void)queue_pop(&q, &x);
            ++c;
            for (nb = adj_neighbors(&engine->graph, x); nb; nb = nb->next) {
                int w = nb->to;
                if (w < 0 || (size_t)w >= n || !engine->students[w].active || visited[w]) continue;
                visited[w] = 1;
                if (queue_push(&q, w) != 0) { queue_destroy(&q); free(visited); free(sizes); return SOCIAL_ERR_OOM; }
            }
        }
        sizes[cc++] = c;
        if (c > largest) largest = c;
    }
    queue_destroy(&q);
    free(visited);

    for (size_t u = 0; u < n; ++u) {
        if (engine->students[u].active && adj_degree(&engine->graph, (int)u) == 0) ++iso_count;
    }
    if (iso_count) {
        isolated = (SocialStudent *)malloc(iso_count * sizeof(SocialStudent));
        if (!isolated) { free(sizes); return SOCIAL_ERR_OOM; }
        { size_t k = 0;
          for (size_t u = 0; u < n; ++u) {
              if (engine->students[u].active && adj_degree(&engine->graph, (int)u) == 0) {
                  social_fill_student_out(engine, (int)u, &isolated[k++]);
              }
          } }
        if (iso_count > 1) qsort(isolated, iso_count, sizeof(SocialStudent), graph_cmp_student_id);
    }
    if (cc == 0) {
        free(sizes);
        sizes = NULL;
    } else if (cc > 1) {
        qsort(sizes, cc, sizeof(size_t), graph_cmp_size_desc);
    }

    out_stats->component_count = cc;
    out_stats->isolated_count = iso_count;
    out_stats->largest_component = largest;
    out_stats->component_sizes = sizes;
    out_stats->component_sizes_len = cc;
    out_stats->isolated_students = isolated;
    out_stats->isolated_students_len = iso_count;
    return SOCIAL_OK;
}

/* ==========================================================================
 * 选做 1：消息传播模拟（波次队列 + 自研 LCG 伪随机，同 seed 完全可复现）。
 * ========================================================================== */
SocialStatus social_simulate_broadcast(
    const SocialEngine *engine,
    const char *src_id,
    int max_steps,
    double spread_prob,
    unsigned int seed,
    SocialTrace *out_trace
) {
    int src = -1;
    SocialStatus st;
    unsigned char *received;
    IntQueue q;
    uint32_t state;
    int step;

    if (!engine || !src_id || !out_trace) return SOCIAL_ERR_NULL;
    memset(out_trace, 0, sizeof(*out_trace));
    if (max_steps < 0 || !(spread_prob >= 0.0 && spread_prob <= 1.0)) return SOCIAL_ERR_INVALID_ARG;
    st = graph_lookup_vid(engine, src_id, &src);
    if (st != SOCIAL_OK) return st;

    received = (unsigned char *)calloc(engine->slot_used ? engine->slot_used : 1, 1);
    if (!received) return SOCIAL_ERR_OOM;
    if (queue_init(&q, 64) != 0) { free(received); return SOCIAL_ERR_OOM; }
    received[src] = 1;
    if (queue_push(&q, src) != 0) { queue_destroy(&q); free(received); return SOCIAL_ERR_OOM; }
    state = (uint32_t)seed;

    for (step = 1; step <= max_steps; ++step) {
        size_t layer = queue_size(&q);
        if (layer == 0) break;
        for (size_t k = 0; k < layer; ++k) {
            int u = 0;
            const AdjNode *nb;
            (void)queue_pop(&q, &u);
            for (nb = adj_neighbors(&engine->graph, u); nb; nb = nb->next) {
                int w = nb->to;
                double r;
                if (!graph_vid_active(engine, w) || received[w]) continue;
                state = state * 1664525u + 1013904223u;
                r = (double)state / 4294967296.0;
                if (r < spread_prob) {
                    received[w] = 1;
                    if (queue_push(&q, w) != 0) {
                        social_trace_free(out_trace);
                        queue_destroy(&q); free(received);
                        return SOCIAL_ERR_OOM;
                    }
                    if (social_trace_append(out_trace, SOCIAL_TRACE_WAVE_SPREAD,
                                            engine->students[u].data.id,
                                            engine->students[w].data.id, step) != 0) {
                        social_trace_free(out_trace);
                        queue_destroy(&q); free(received);
                        return SOCIAL_ERR_OOM;
                    }
                }
            }
        }
    }
    queue_destroy(&q);
    free(received);
    return SOCIAL_OK;
}

static uint32_t lpa_xorshift32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* ==========================================================================
 * 选做 2：异步 LPA 标签传播社群划分。
 * 每轮用固定种子的 Fisher-Yates 洗牌打乱访问顺序，平局优先保留当前标签，
 * 否则在并列最高票标签中均匀随机打破平局，避免固定顺序导致单一标签吞噬主分量。
 * 结束后把 label 重新编号为连续 community_id（0..community_count-1）。
 * ========================================================================== */
SocialStatus social_detect_communities(
    const SocialEngine *engine,
    int max_iters,
    SocialCommunityResult *out_res
) {
    size_t n, ac = 0;
    int *label = NULL, *cnt = NULL, *map = NULL, *order = NULL;
    SocialCommunityItem *items = NULL;
    size_t community_count = 0;
    uint32_t rng = 0x20261221u;

    if (!engine || !out_res) return SOCIAL_ERR_NULL;
    memset(out_res, 0, sizeof(*out_res));
    if (max_iters <= 0) return SOCIAL_ERR_INVALID_ARG;
    n = engine->slot_used;
    for (size_t u = 0; u < n; ++u) if (engine->students[u].active) ++ac;
    if (ac == 0) return SOCIAL_OK;

    label = (int *)malloc(n * sizeof(int));
    cnt = (int *)calloc(n, sizeof(int));
    map = (int *)malloc(n * sizeof(int));
    order = (int *)malloc(ac * sizeof(int));
    if (!label || !cnt || !map || !order) {
        free(label); free(cnt); free(map); free(order);
        return SOCIAL_ERR_OOM;
    }
    {
        size_t oi = 0;
        for (size_t u = 0; u < n; ++u) {
            if (engine->students[u].active) {
                label[u] = (int)u;
                order[oi++] = (int)u;
            } else {
                label[u] = -1;
            }
            map[u] = -1;
        }
    }

    for (int iter = 0; iter < max_iters; ++iter) {
        int changed = 0;
        for (size_t i = ac; i > 1; --i) {
            size_t j = (size_t)(lpa_xorshift32(&rng) % (uint32_t)i);
            int tmp = order[i - 1];
            order[i - 1] = order[j];
            order[j] = tmp;
        }

        for (size_t idx = 0; idx < ac; ++idx) {
            int u = order[idx];
            const AdjNode *nb;
            int best = -1, best_count = 0;
            uint32_t ties = 0;
            for (nb = adj_neighbors(&engine->graph, u); nb; nb = nb->next) {
                int v = nb->to;
                int l, c;
                if (!graph_vid_active(engine, v)) continue;
                l = label[v];
                c = ++cnt[l];
                if (c > best_count) {
                    best = l;
                    best_count = c;
                    ties = 1;
                } else if (c == best_count) {
                    ++ties;
                    if (lpa_xorshift32(&rng) % ties == 0) {
                        best = l;
                    }
                }
            }
            if (best_count > 0 && label[u] >= 0 && cnt[label[u]] == best_count) {
                best = label[u];
            }
            for (nb = adj_neighbors(&engine->graph, u); nb; nb = nb->next) {
                int v = nb->to;
                if (graph_vid_active(engine, v)) cnt[label[v]] = 0;
            }
            if (best_count > 0 && best != label[u]) {
                label[u] = best;
                changed = 1;
            }
        }
        if (!changed) break;
    }

    for (size_t u = 0; u < n; ++u) {
        if (!engine->students[u].active) continue;
        if (map[label[u]] < 0) map[label[u]] = (int)community_count++;
    }
    items = (SocialCommunityItem *)malloc(ac * sizeof(SocialCommunityItem));
    if (!items) {
        free(label); free(cnt); free(map); free(order);
        return SOCIAL_ERR_OOM;
    }
    {
        size_t k = 0;
        for (size_t u = 0; u < n; ++u) {
            if (!engine->students[u].active) continue;
            graph_copy_id(items[k].student_id, engine->students[u].data.id);
            items[k].community_id = map[label[u]];
            ++k;
        }
    }
    if (ac > 1) qsort(items, ac, sizeof(SocialCommunityItem), graph_cmp_community_item);
    out_res->community_count = community_count;
    out_res->items = items;
    out_res->count = ac;
    free(label); free(cnt); free(map); free(order);
    return SOCIAL_OK;
}
