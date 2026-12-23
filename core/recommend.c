#include "social_internal.h"
#include "binary_heap.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define PAGERANK_ROUNDS 20
#define PAGERANK_DAMPING 0.85

typedef struct RecCand {
    int vid;
    int common;
    const char *id;
} RecCand;

/* 堆顶放“最差候选”：共同好友少者优先淘汰，同数时 ID 字典序大者优先淘汰 */
static int cmp_rec_worst_first(const void *a, const void *b) {
    const RecCand *ca = (const RecCand *)a;
    const RecCand *cb = (const RecCand *)b;
    if (ca->common != cb->common) return (ca->common < cb->common) ? -1 : 1;
    return strcmp(cb->id, ca->id);
}

static int resolve_vid(const SocialEngine *engine, const char *student_id) {
    int vid = -1;
    if (!engine || !student_id || !ht_get(&engine->id_to_vid, student_id, &vid)) return -1;
    if (vid < 0 || (size_t)vid >= engine->slot_used) return -1;
    if (!engine->students[vid].active) return -1;
    return vid;
}

static int ensure_scratch(SocialEngine *engine) {
    size_t need = engine->slot_used;
    size_t cap;
    int *stamps, *counts;

    if (engine->scratch_cap >= need) return 0;
    cap = engine->scratch_cap ? engine->scratch_cap : 64;
    while (cap < need) {
        if (cap > (size_t)-1 / 2) return -1;
        cap *= 2;
    }
    if (cap > (size_t)-1 / sizeof(int)) return -1;

    /* 原子分配新缓冲，避免双 realloc 半成功导致容量状态不一致 */
    stamps = (int *)calloc(cap, sizeof(int));
    counts = (int *)malloc(cap * sizeof(int));
    if (!stamps || !counts) {
        free(stamps);
        free(counts);
        return -1;
    }
    if (engine->stamp_arr && engine->scratch_cap > 0) {
        memcpy(stamps, engine->stamp_arr, engine->scratch_cap * sizeof(int));
    }
    free(engine->stamp_arr);
    free(engine->common_cnt);
    engine->stamp_arr = stamps;
    engine->common_cnt = counts;
    engine->scratch_cap = cap;
    return 0;
}

static int ensure_rec_cands(SocialEngine *engine, size_t need) {
    size_t cap;
    int *buf;

    if (engine->rec_cand_cap >= need) return 0;
    cap = engine->rec_cand_cap ? engine->rec_cand_cap : 64;
    while (cap < need) {
        if (cap > (size_t)-1 / 2) return -1;
        cap *= 2;
    }
    if (cap > (size_t)-1 / sizeof(int)) return -1;

    buf = (int *)realloc(engine->rec_cands, cap * sizeof(int));
    if (!buf) return -1;
    engine->rec_cands = buf;
    engine->rec_cand_cap = cap;
    return 0;
}

static void next_stamp(SocialEngine *engine, int *forbidden, int *cand_mark) {
    if (engine->stamp_val >= INT_MAX - 2) {
        memset(engine->stamp_arr, 0, engine->scratch_cap * sizeof(int));
        engine->stamp_val = 0;
    }
    *forbidden = ++engine->stamp_val;
    *cand_mark = ++engine->stamp_val;
}

SocialStatus social_recommend_friends_heap(
    SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
) {
    int target, forbidden, cand_mark;
    size_t cand_count = 0, k, i, count;
    RecCand cur;
    BinaryHeap heap;
    SocialStatus status = SOCIAL_OK;

    if (!out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;
    if (!engine || !student_id) return SOCIAL_ERR_NULL;

    target = resolve_vid(engine, student_id);
    if (target < 0) return SOCIAL_ERR_NOT_FOUND;
    if (top_k == 0) return SOCIAL_OK;
    if (ensure_scratch(engine) != 0) return SOCIAL_ERR_OOM;
    next_stamp(engine, &forbidden, &cand_mark);

    engine->stamp_arr[target] = forbidden;
    for (const AdjNode *u = adj_neighbors(&engine->graph, target); u; u = u->next) {
        if (u->to >= 0 && (size_t)u->to < engine->slot_used &&
            engine->students[u->to].active) {
            engine->stamp_arr[u->to] = forbidden;
        }
    }

    for (const AdjNode *u = adj_neighbors(&engine->graph, target); u; u = u->next) {
        if (u->to < 0 || (size_t)u->to >= engine->slot_used ||
            !engine->students[u->to].active) continue;
        for (const AdjNode *w = adj_neighbors(&engine->graph, u->to); w; w = w->next) {
            int vid = w->to;
            if (vid < 0 || (size_t)vid >= engine->slot_used) continue;
            if (!engine->students[vid].active || engine->stamp_arr[vid] == forbidden) continue;
            if (engine->stamp_arr[vid] != cand_mark) {
                if (ensure_rec_cands(engine, cand_count + 1) != 0) {
                    return SOCIAL_ERR_OOM;
                }
                engine->stamp_arr[vid] = cand_mark;
                engine->common_cnt[vid] = 1;
                engine->rec_cands[cand_count++] = vid;
            } else {
                engine->common_cnt[vid]++;
            }
        }
    }

    k = top_k < cand_count ? top_k : cand_count;
    if (k == 0) {
        return SOCIAL_OK;
    }
    if (heap_init(&heap, sizeof(RecCand), k, cmp_rec_worst_first) != 0) {
        return SOCIAL_ERR_OOM;
    }
    for (i = 0; i < cand_count; ++i) {
        cur.vid = engine->rec_cands[i];
        cur.common = engine->common_cnt[cur.vid];
        cur.id = engine->students[cur.vid].data.id;
        if (heap_size(&heap) < k) {
            if (heap_push(&heap, &cur) != 0) status = SOCIAL_ERR_OOM;
        } else if (cmp_rec_worst_first(heap_top(&heap), &cur) < 0) {
            if (!heap_replace_top(&heap, &cur)) status = SOCIAL_ERR_OOM;
        }
        if (status != SOCIAL_OK) break;
    }
    if (status != SOCIAL_OK) {
        heap_destroy(&heap);
        return status;
    }

    count = heap_size(&heap);
    out_list->items = (SocialRecommendItem *)malloc(count * sizeof(SocialRecommendItem));
    if (!out_list->items) {
        heap_destroy(&heap);
        return SOCIAL_ERR_OOM;
    }
    out_list->count = count;
    for (i = count; i > 0; --i) {
        if (!heap_pop(&heap, &cur)) break;
        social_fill_student_out(engine, cur.vid, &out_list->items[i - 1].student);
        out_list->items[i - 1].common_friends = cur.common;
        out_list->items[i - 1].score = (double)cur.common;
    }
    heap_destroy(&heap);
    return SOCIAL_OK;
}

static int cmp_rec_best_first(const void *a, const void *b) {
    const RecCand *ca = (const RecCand *)a;
    const RecCand *cb = (const RecCand *)b;
    if (ca->common != cb->common) return (ca->common > cb->common) ? -1 : 1;
    return strcmp(ca->id, cb->id);
}

SocialStatus social_recommend_friends_fullsort(
    const SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
) {
    unsigned char *friend_mark = NULL;
    RecCand *cands = NULL;
    size_t n, cand_count = 0, k, i;
    int target;
    SocialStatus status = SOCIAL_OK;

    if (!out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;
    if (!engine || !student_id) return SOCIAL_ERR_NULL;
    target = resolve_vid(engine, student_id);
    if (target < 0) return SOCIAL_ERR_NOT_FOUND;
    if (top_k == 0) return SOCIAL_OK;

    n = engine->slot_used;
    friend_mark = (unsigned char *)calloc(n, 1);
    cands = (RecCand *)malloc(n * sizeof(RecCand));
    if (!friend_mark || !cands) {
        status = SOCIAL_ERR_OOM;
        goto cleanup;
    }

    friend_mark[target] = 1;
    for (const AdjNode *u = adj_neighbors(&engine->graph, target); u; u = u->next) {
        if (u->to >= 0 && (size_t)u->to < n && engine->students[u->to].active) {
            friend_mark[u->to] = 1;
        }
    }
    for (size_t v = 0; v < n; ++v) {
        int cnt = 0;
        if (!engine->students[v].active || friend_mark[v]) continue;
        for (const AdjNode *u = adj_neighbors(&engine->graph, (int)v); u; u = u->next) {
            if (u->to != target && u->to >= 0 && (size_t)u->to < n && friend_mark[u->to]) {
                ++cnt;
            }
        }
        if (cnt > 0) {
            cands[cand_count].vid = (int)v;
            cands[cand_count].common = cnt;
            cands[cand_count].id = engine->students[v].data.id;
            ++cand_count;
        }
    }

    k = top_k < cand_count ? top_k : cand_count;
    if (k == 0) goto cleanup;

    qsort(cands, cand_count, sizeof(RecCand), cmp_rec_best_first);
    out_list->items = (SocialRecommendItem *)malloc(k * sizeof(SocialRecommendItem));
    if (!out_list->items) {
        status = SOCIAL_ERR_OOM;
        goto cleanup;
    }
    out_list->count = k;
    for (i = 0; i < k; ++i) {
        social_fill_student_out(engine, cands[i].vid, &out_list->items[i].student);
        out_list->items[i].common_friends = cands[i].common;
        out_list->items[i].score = (double)cands[i].common;
    }

cleanup:
    if (status != SOCIAL_OK) {
        free(out_list->items);
        out_list->items = NULL;
        out_list->count = 0;
    }
    free(friend_mark);
    free(cands);
    return status;
}

typedef struct RankCand {
    int vid;
    int degree;
    double influence;
    int64_t influence_key;
    const char *id;
} RankCand;

/* 将非负 PageRank 值按 1e-12 精度量化为整数键，确保比较器满足严格弱序传递性 */
static int64_t quantize_influence(double v) {
    if (!(v > 0.0)) return 0;
    if (v >= 1e6) return INT64_MAX;
    return (int64_t)(v * 1e12 + 0.5);
}

static int cmp_rank_worst_first_degree(const void *a, const void *b) {
    const RankCand *ca = (const RankCand *)a;
    const RankCand *cb = (const RankCand *)b;
    if (ca->degree != cb->degree) return (ca->degree < cb->degree) ? -1 : 1;
    return strcmp(cb->id, ca->id);
}

static int cmp_rank_worst_first(const void *a, const void *b) {
    const RankCand *ca = (const RankCand *)a;
    const RankCand *cb = (const RankCand *)b;
    if (ca->influence_key != cb->influence_key) {
        return (ca->influence_key < cb->influence_key) ? -1 : 1;
    }
    return strcmp(cb->id, ca->id);
}

static SocialStatus compute_influence(
    const SocialEngine *engine, const int *vids, size_t n, double *out_values
) {
    int *vid_to_idx = (int *)malloc(engine->slot_used * sizeof(int));
    double *pr = (double *)calloc(n, sizeof(double));
    double *next = (double *)malloc(n * sizeof(double));
    SocialStatus status = SOCIAL_OK;
    size_t i, round;

    if (!vid_to_idx || !pr || !next) {
        status = SOCIAL_ERR_OOM;
        goto cleanup;
    }
    for (i = 0; i < engine->slot_used; ++i) vid_to_idx[i] = -1;
    for (i = 0; i < n; ++i) {
        vid_to_idx[vids[i]] = (int)i;
        pr[i] = 1.0 / (double)n;
    }

    for (round = 0; round < PAGERANK_ROUNDS; ++round) {
        double dangling = 0.0;
        double base;
        for (i = 0; i < n; ++i) {
            if (adj_degree(&engine->graph, vids[i]) == 0) dangling += pr[i];
        }
        base = (1.0 - PAGERANK_DAMPING) / (double)n +
               PAGERANK_DAMPING * dangling / (double)n;
        for (i = 0; i < n; ++i) next[i] = base;
        for (i = 0; i < n; ++i) {
            int deg = adj_degree(&engine->graph, vids[i]);
            double share;
            if (deg == 0) continue;
            share = PAGERANK_DAMPING * pr[i] / (double)deg;
            for (const AdjNode *w = adj_neighbors(&engine->graph, vids[i]); w; w = w->next) {
                int j;
                if (w->to < 0 || (size_t)w->to >= engine->slot_used) continue;
                j = vid_to_idx[w->to];
                if (j >= 0) next[j] += share;
            }
        }
        {
            double *swap = pr;
            pr = next;
            next = swap;
        }
    }
    memcpy(out_values, pr, n * sizeof(double));

cleanup:
    free(vid_to_idx);
    free(pr);
    free(next);
    return status;
}

SocialStatus social_get_leaderboard(
    const SocialEngine *engine,
    SocialRankBy rank_by,
    size_t top_k,
    SocialRankList *out_list
) {
    int *vids = NULL;
    RankCand *cands = NULL;
    double *influence = NULL;
    BinaryHeap heap;
    int heap_ready = 0;
    size_t n, k, i, active = 0;
    SocialStatus status = SOCIAL_OK;
    HeapCompareFn cmp = (rank_by == SOCIAL_RANK_BY_DEGREE)
                            ? cmp_rank_worst_first_degree
                            : cmp_rank_worst_first;

    if (!out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;
    if (!engine) return SOCIAL_ERR_NULL;
    if (rank_by != SOCIAL_RANK_BY_DEGREE && rank_by != SOCIAL_RANK_BY_INFLUENCE) {
        return SOCIAL_ERR_INVALID_ARG;
    }

    n = engine->active_count;
    k = (top_k == 0 || top_k >= n) ? n : top_k;
    if (n == 0 || k == 0) return SOCIAL_OK;

    vids = (int *)malloc(n * sizeof(int));
    cands = (RankCand *)malloc(n * sizeof(RankCand));
    if (!vids || !cands) {
        status = SOCIAL_ERR_OOM;
        goto cleanup;
    }
    for (i = 0; i < engine->slot_used && active < n; ++i) {
        if (engine->students[i].active) vids[active++] = (int)i;
    }
    if (rank_by == SOCIAL_RANK_BY_INFLUENCE) {
        influence = (double *)malloc(n * sizeof(double));
        if (!influence) {
            status = SOCIAL_ERR_OOM;
            goto cleanup;
        }
        status = compute_influence(engine, vids, n, influence);
        if (status != SOCIAL_OK) goto cleanup;
    }
    for (i = 0; i < n; ++i) {
        cands[i].vid = vids[i];
        cands[i].degree = adj_degree(&engine->graph, vids[i]);
        cands[i].influence = influence ? influence[i] : 0.0;
        cands[i].influence_key = quantize_influence(cands[i].influence);
        cands[i].id = engine->students[vids[i]].data.id;
    }

    if (heap_init(&heap, sizeof(RankCand), k, cmp) != 0) {
        status = SOCIAL_ERR_OOM;
        goto cleanup;
    }
    heap_ready = 1;
    for (i = 0; i < n; ++i) {
        if (heap_size(&heap) < k) {
            if (heap_push(&heap, &cands[i]) != 0) {
                status = SOCIAL_ERR_OOM;
                goto cleanup;
            }
        } else if (cmp(heap_top(&heap), &cands[i]) < 0) {
            if (!heap_replace_top(&heap, &cands[i])) {
                status = SOCIAL_ERR_OOM;
                goto cleanup;
            }
        }
    }

    out_list->items = (SocialRankItem *)malloc(k * sizeof(SocialRankItem));
    if (!out_list->items) {
        status = SOCIAL_ERR_OOM;
        goto cleanup;
    }
    out_list->count = k;
    for (i = k; i > 0; --i) {
        RankCand cur;
        if (!heap_pop(&heap, &cur)) break;
        social_fill_student_out(engine, cur.vid, &out_list->items[i - 1].student);
        out_list->items[i - 1].degree = cur.degree;
        out_list->items[i - 1].influence = cur.influence;
    }

cleanup:
    if (heap_ready) heap_destroy(&heap);
    if (status != SOCIAL_OK) {
        free(out_list->items);
        out_list->items = NULL;
        out_list->count = 0;
    }
    free(vids);
    free(cands);
    free(influence);
    return status;
}
