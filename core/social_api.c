#include "social_internal.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

const char *social_status_str(SocialStatus status) {
    switch (status) {
        case SOCIAL_OK:              return "OK";
        case SOCIAL_ERR_NULL:        return "Null pointer argument";
        case SOCIAL_ERR_OOM:         return "Out of memory";
        case SOCIAL_ERR_NOT_FOUND:   return "Record not found";
        case SOCIAL_ERR_DUPLICATE:   return "Duplicate record or edge";
        case SOCIAL_ERR_INVALID_ARG: return "Invalid argument";
        case SOCIAL_ERR_SELF_LOOP:   return "Self-loop friendship is not allowed";
        case SOCIAL_ERR_IO:          return "File I/O error";
        case SOCIAL_ERR_FORMAT:      return "CSV format error";
        case SOCIAL_ERR_NOT_IMPL:    return "Not implemented yet";
        default:                     return "Unknown error";
    }
}

SocialEngine *social_engine_create(void) {
    SocialEngine *engine = (SocialEngine *)calloc(1, sizeof(SocialEngine));
    if (!engine) return NULL;

    if (ht_init(&engine->id_to_vid, 64) != 0 ||
        adj_init(&engine->graph, 64) != 0 ||
        dsu_init(&engine->dsu, 64) != 0) {
        social_engine_destroy(engine);
        return NULL;
    }
    engine->free_head = -1;
    engine->dsu_dirty = 1;
    return engine;
}

void social_engine_clear(SocialEngine *engine) {
    if (!engine) return;
    free(engine->students);
    engine->students = NULL;
    engine->student_cap = 0;
    engine->slot_used = 0;
    engine->active_count = 0;
    engine->free_head = -1;

    ht_clear(&engine->id_to_vid);
    adj_clear(&engine->graph);
    engine->dsu_dirty = 1;
    if (engine->stamp_arr && engine->scratch_cap > 0) {
        memset(engine->stamp_arr, 0, engine->scratch_cap * sizeof(int));
    }
    engine->stamp_val = 0;
}

void social_engine_destroy(SocialEngine *engine) {
    if (!engine) return;
    free(engine->students);
    ht_destroy(&engine->id_to_vid);
    adj_destroy(&engine->graph);
    dsu_destroy(&engine->dsu);
    free(engine->stamp_arr);
    free(engine->common_cnt);
    free(engine->rec_cands);
    free(engine);
}

SocialStatus social_engine_stats(
    const SocialEngine *engine,
    size_t *out_student_count,
    size_t *out_edge_count
) {
    if (!engine) return SOCIAL_ERR_NULL;
    if (out_student_count) *out_student_count = engine->active_count;
    if (out_edge_count) *out_edge_count = adj_edge_count(&engine->graph);
    return SOCIAL_OK;
}

int social_trace_append(
    SocialTrace *trace,
    SocialTraceKind kind,
    const char *from_id,
    const char *to_id,
    int depth
) {
    if (!trace) return 0; /* 允许传 NULL 实现基准测试零开销 */
    if (trace->count == trace->capacity) {
        if (trace->capacity > SIZE_MAX / 2) return -1;
        size_t new_cap = (trace->capacity == 0) ? 64 : trace->capacity * 2;
        if (new_cap > SIZE_MAX / sizeof(SocialTraceStep)) return -1;
        SocialTraceStep *grown = (SocialTraceStep *)realloc(
            trace->steps, new_cap * sizeof(SocialTraceStep)
        );
        if (!grown) return -1;
        trace->steps = grown;
        trace->capacity = new_cap;
    }

    SocialTraceStep *step = &trace->steps[trace->count++];
    memset(step, 0, sizeof(*step));
    step->kind = kind;
    step->depth = depth;
    if (from_id) {
        social_copy_utf8_safe(step->from_id, SOCIAL_MAX_ID_LEN, from_id);
    }
    if (to_id) {
        social_copy_utf8_safe(step->to_id, SOCIAL_MAX_ID_LEN, to_id);
    }
    return 0;
}

void social_fill_student_out(
    const SocialEngine *engine,
    int vid,
    SocialStudent *out_stu
) {
    if (!engine || !out_stu || vid < 0 || (size_t)vid >= engine->slot_used) {
        return;
    }
    *out_stu = engine->students[vid].data;
    out_stu->degree = adj_degree(&engine->graph, vid);
}

void social_copy_utf8_safe(char *dst, size_t dst_cap, const char *src) {
    if (!dst || dst_cap == 0) return;
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t max_bytes = dst_cap - 1;
    size_t i = 0;
    while (src[i] != '\0') {
        unsigned char c = (unsigned char)src[i];
        size_t char_len = 1;
        if (c < 0x80u) {
            char_len = 1;
        } else if ((c & 0xE0u) == 0xC0u) {
            char_len = 2;
        } else if ((c & 0xF0u) == 0xE0u) {
            char_len = 3;
        } else if ((c & 0xF8u) == 0xF0u) {
            char_len = 4;
        }
        size_t avail = 1;
        while (avail < char_len &&
               src[i + avail] != '\0' &&
               (((unsigned char)src[i + avail] & 0xC0u) == 0x80u)) {
            ++avail;
        }
        if (i + avail > max_bytes) break;
        memcpy(dst + i, src + i, avail);
        i += avail;
    }
    dst[i] = '\0';
}

FILE *social_fopen_utf8(const char *utf8_path, const char *mode) {
    if (!utf8_path || !mode) return NULL;
#ifdef _WIN32
    int path_wlen = MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, NULL, 0);
    int mode_wlen = MultiByteToWideChar(CP_UTF8, 0, mode, -1, NULL, 0);
    if (path_wlen <= 0 || mode_wlen <= 0) return NULL;

    wchar_t *wpath = (wchar_t *)malloc((size_t)path_wlen * sizeof(wchar_t));
    wchar_t *wmode = (wchar_t *)malloc((size_t)mode_wlen * sizeof(wchar_t));
    if (!wpath || !wmode) {
        free(wpath);
        free(wmode);
        return NULL;
    }
    MultiByteToWideChar(CP_UTF8, 0, utf8_path, -1, wpath, path_wlen);
    MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, mode_wlen);

    FILE *fp = _wfopen(wpath, wmode);
    free(wpath);
    free(wmode);
    return fp;
#else
    return fopen(utf8_path, mode);
#endif
}

#ifdef _WIN32
static wchar_t *utf8_to_wide_alloc(const char *utf8_str) {
    if (!utf8_str) return NULL;
    int wlen = MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, NULL, 0);
    if (wlen <= 0) return NULL;
    wchar_t *buf = (wchar_t *)malloc((size_t)wlen * sizeof(wchar_t));
    if (!buf) return NULL;
    MultiByteToWideChar(CP_UTF8, 0, utf8_str, -1, buf, wlen);
    return buf;
}
#endif

int social_rename_utf8(const char *old_utf8_path, const char *new_utf8_path) {
    if (!old_utf8_path || !new_utf8_path) return -1;
#ifdef _WIN32
    wchar_t *wold = utf8_to_wide_alloc(old_utf8_path);
    wchar_t *wnew = utf8_to_wide_alloc(new_utf8_path);
    if (!wold || !wnew) {
        free(wold);
        free(wnew);
        return -1;
    }
    BOOL ok = MoveFileExW(wold, wnew, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    free(wold);
    free(wnew);
    return ok ? 0 : -1;
#else
    return rename(old_utf8_path, new_utf8_path);
#endif
}

int social_remove_utf8(const char *utf8_path) {
    if (!utf8_path) return -1;
#ifdef _WIN32
    wchar_t *wpath = utf8_to_wide_alloc(utf8_path);
    if (!wpath) return -1;
    int rc = _wremove(wpath);
    free(wpath);
    return rc;
#else
    return remove(utf8_path);
#endif
}

/* ============================================================================
 * 结果释放辅助函数
 * ========================================================================== */

void social_student_list_free(SocialStudentList *list) {
    if (!list) return;
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

void social_edge_list_free(SocialEdgeList *list) {
    if (!list) return;
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

void social_trace_free(SocialTrace *trace) {
    if (!trace) return;
    free(trace->steps);
    trace->steps = NULL;
    trace->count = 0;
    trace->capacity = 0;
}

void social_path_result_free(SocialPathResult *res) {
    if (!res) return;
    free(res->nodes);
    res->nodes = NULL;
    res->node_count = 0;
    res->reachable = 0;
    res->hops = -1;
}

void social_component_stats_free(SocialComponentStats *stats) {
    if (!stats) return;
    free(stats->component_sizes);
    free(stats->isolated_students);
    memset(stats, 0, sizeof(*stats));
}

void social_recommend_list_free(SocialRecommendList *list) {
    if (!list) return;
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

void social_rank_list_free(SocialRankList *list) {
    if (!list) return;
    free(list->items);
    list->items = NULL;
    list->count = 0;
}

void social_community_result_free(SocialCommunityResult *res) {
    if (!res) return;
    free(res->items);
    res->items = NULL;
    res->count = 0;
    res->community_count = 0;
}
