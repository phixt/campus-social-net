#include "social_internal.h"
#include "binary_heap.h"

#include <limits.h>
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

    stamps = (int *)realloc(engine->stamp_arr, cap * sizeof(int));
    if (!stamps) return -1;
    engine->stamp_arr = stamps;

    counts = (int *)realloc(engine->common_cnt, cap * sizeof(int));
    if (!counts) return -1;
    engine->common_cnt = counts;

    memset(engine->stamp_arr + engine->scratch_cap, 0,
           (cap - engine->scratch_cap) * sizeof(int));
    engine->scratch_cap = cap;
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
    int *candidates = NULL;
    RecCand cur;
    BinaryHeap heap;
    SocialStatus status = SOCIAL_OK;

    if (!out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;
    if (!engine || !student_id || top_k == 0) {
        return (engine && student_id) ? SOCIAL_OK : SOCIAL_ERR_NULL;
    }

    target = resolve_vid(engine, student_id);
    if (target < 0) return SOCIAL_ERR_NOT_FOUND;
    if (ensure_scratch(engine) != 0) return SOCIAL_ERR_OOM;
    next_stamp(engine, &forbidden, &cand_mark);

    engine->stamp_arr[target] = forbidden;
    for (const AdjNode *u = adj_neighbors(&engine->graph, target); u; u = u->next) {
        if (u->to >= 0 && (size_t)u->to < engine->slot_used &&
            engine->students[u->to].active) {
            engine->stamp_arr[u->to] = forbidden;
        }
    }

    candidates = (int *)malloc(engine->slot_used * sizeof(int));
    if (!candidates) return SOCIAL_ERR_OOM;

    for (const AdjNode *u = adj_neighbors(&engine->graph, target); u; u = u->next) {
        if (u->to < 0 || (size_t)u->to >= engine->slot_used) continue;
        for (const AdjNode *w = adj_neighbors(&engine->graph, u->to); w; w = w->next) {
            int vid = w->to;
            if (vid < 0 || (size_t)vid >= engine->slot_used) continue;
            if (!engine->students[vid].active || engine->stamp_arr[vid] == forbidden) continue;
            if (engine->stamp_arr[vid] != cand_mark) {
                engine->stamp_arr[vid] = cand_mark;
                engine->common_cnt[vid] = 1;
                candidates[cand_count++] = vid;
            } else {
                engine->common_cnt[vid]++;
            }
        }
    }

    k = top_k < cand_count ? top_k : cand_count;
    if (k == 0) {
        free(candidates);
        return SOCIAL_OK;
    }
    if (heap_init(&heap, sizeof(RecCand), k, cmp_rec_worst_first) != 0) {
        free(candidates);
        return SOCIAL_ERR_OOM;
    }
    for (i = 0; i < cand_count; ++i) {
        cur.vid = candidates[i];
        cur.common = engine->common_cnt[candidates[i]];
        cur.id = engine->students[cur.vid].data.id;
        if (heap_size(&heap) < k) {
            if (heap_push(&heap, &cur) != 0) status = SOCIAL_ERR_OOM;
        } else if (cmp_rec_worst_first(heap_top(&heap), &cur) < 0) {
            heap_replace_top(&heap, &cur);
        }
        if (status != SOCIAL_OK) break;
    }
    free(candidates);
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

SocialStatus social_recommend_friends_fullsort(
    const SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
) {
    (void)engine;
    (void)student_id;
    (void)top_k;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_get_leaderboard(
    const SocialEngine *engine,
    SocialRankBy rank_by,
    size_t top_k,
    SocialRankList *out_list
) {
    (void)engine;
    (void)rank_by;
    (void)top_k;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}
