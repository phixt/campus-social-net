#include "social_internal.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define STORE_INITIAL_CAP 64

/* 学号合法性校验：非空、不超长、无首尾空白、不含逗号与换行（保护 CSV 导出格式） */
static int is_valid_student_id(const char *id) {
    if (!id || id[0] == '\0') return 0;
    if (id[0] == ' ' || id[0] == '\t') return 0;
    size_t len = 0;
    for (const char *p = id; *p != '\0'; ++p) {
        if (*p == ',' || *p == '\r' || *p == '\n') return 0;
        if (++len >= SOCIAL_MAX_ID_LEN) return 0;
    }
    if (id[len - 1] == ' ' || id[len - 1] == '\t') return 0;
    return 1;
}

/* 必填文本字段合法性校验：非空、非全空白，且不含逗号与换行（保证 CSV 导出后再导入无损还原） */
static int is_valid_required_text_field(const char *s) {
    int has_visible = 0;
    if (!s || s[0] == '\0') return 0;
    for (const char *p = s; *p != '\0'; ++p) {
        if (*p == ',' || *p == '\r' || *p == '\n') return 0;
        if (*p != ' ' && *p != '\t') has_visible = 1;
    }
    return has_visible;
}

static int is_valid_grade(int grade) {
    return grade >= SOCIAL_MIN_GRADE && grade <= SOCIAL_MAX_GRADE;
}

static int ensure_student_slot(SocialEngine *engine) {
    if (engine->slot_used < engine->student_cap) return 0;
    if (engine->student_cap > SIZE_MAX / 2) return -1;
    size_t new_cap = (engine->student_cap == 0)
        ? STORE_INITIAL_CAP
        : engine->student_cap * 2;
    if (new_cap > SIZE_MAX / sizeof(StudentSlot)) return -1;
    StudentSlot *grown = (StudentSlot *)realloc(
        engine->students, new_cap * sizeof(StudentSlot)
    );
    if (!grown) return -1;
    memset(
        grown + engine->student_cap,
        0,
        (new_cap - engine->student_cap) * sizeof(StudentSlot)
    );
    engine->students = grown;
    engine->student_cap = new_cap;
    return 0;
}

static int cmp_student_by_id(const void *a, const void *b) {
    const SocialStudent *sa = (const SocialStudent *)a;
    const SocialStudent *sb = (const SocialStudent *)b;
    return strcmp(sa->id, sb->id);
}

SocialStatus social_add_student(SocialEngine *engine, const SocialStudent *stu) {
    if (!engine || !stu) return SOCIAL_ERR_NULL;
    if (!is_valid_student_id(stu->id) ||
        !is_valid_required_text_field(stu->name) ||
        !is_valid_required_text_field(stu->gender) ||
        !is_valid_required_text_field(stu->major) ||
        !is_valid_grade(stu->grade)) {
        return SOCIAL_ERR_INVALID_ARG;
    }

    int existing_vid = -1;
    if (ht_get(&engine->id_to_vid, stu->id, &existing_vid)) {
        return SOCIAL_ERR_DUPLICATE;
    }

    int vid = -1;
    int reused = 0;
    int next_free = -1;

    if (engine->free_head >= 0 && (size_t)engine->free_head < engine->slot_used) {
        vid = engine->free_head;
        next_free = engine->students[vid].next_free;
        reused = 1;
    } else {
        if (engine->slot_used >= (size_t)INT_MAX) return SOCIAL_ERR_OOM;
        if (ensure_student_slot(engine) != 0) return SOCIAL_ERR_OOM;
        vid = (int)engine->slot_used;
    }

    if (adj_ensure_vertex(&engine->graph, vid) != 0) {
        return SOCIAL_ERR_OOM;
    }
    if (ht_put(&engine->id_to_vid, stu->id, vid) != 0) {
        return SOCIAL_ERR_OOM;
    }

    StudentSlot *slot = &engine->students[vid];
    memset(slot, 0, sizeof(*slot));
    social_copy_utf8_safe(slot->data.id, SOCIAL_MAX_ID_LEN, stu->id);
    social_copy_utf8_safe(slot->data.name, SOCIAL_MAX_NAME_LEN, stu->name);
    social_copy_utf8_safe(slot->data.gender, SOCIAL_MAX_GENDER_LEN, stu->gender);
    social_copy_utf8_safe(slot->data.major, SOCIAL_MAX_MAJOR_LEN, stu->major);
    slot->data.grade = stu->grade;
    slot->data.degree = 0;
    slot->active = 1;
    slot->next_free = -1;

    if (reused) {
        engine->free_head = next_free;
    } else {
        engine->slot_used++;
    }
    engine->active_count++;
    engine->dsu_dirty = 1;
    return SOCIAL_OK;
}

SocialStatus social_update_student(SocialEngine *engine, const SocialStudent *stu) {
    if (!engine || !stu) return SOCIAL_ERR_NULL;
    if (!is_valid_student_id(stu->id) ||
        !is_valid_required_text_field(stu->name) ||
        !is_valid_required_text_field(stu->gender) ||
        !is_valid_required_text_field(stu->major) ||
        !is_valid_grade(stu->grade)) {
        return SOCIAL_ERR_INVALID_ARG;
    }

    int vid = -1;
    if (!ht_get(&engine->id_to_vid, stu->id, &vid)) {
        return SOCIAL_ERR_NOT_FOUND;
    }

    SocialStudent *dst = &engine->students[vid].data;
    social_copy_utf8_safe(dst->name, SOCIAL_MAX_NAME_LEN, stu->name);
    social_copy_utf8_safe(dst->gender, SOCIAL_MAX_GENDER_LEN, stu->gender);
    social_copy_utf8_safe(dst->major, SOCIAL_MAX_MAJOR_LEN, stu->major);
    dst->grade = stu->grade;
    return SOCIAL_OK;
}

SocialStatus social_remove_student(SocialEngine *engine, const char *student_id) {
    if (!engine || !student_id) return SOCIAL_ERR_NULL;

    int vid = -1;
    if (!ht_get(&engine->id_to_vid, student_id, &vid)) {
        return SOCIAL_ERR_NOT_FOUND;
    }

    /* 墓碑删除并挂入 free-list 复用：移出哈希索引 -> 清空全部关联边 -> 标记 inactive，绝不挪动其他顶点 vid */
    ht_remove(&engine->id_to_vid, student_id);
    adj_clear_vertex_edges(&engine->graph, vid);
    engine->students[vid].active = 0;
    engine->students[vid].next_free = engine->free_head;
    engine->free_head = vid;
    engine->active_count--;
    engine->dsu_dirty = 1;
    return SOCIAL_OK;
}

/* 主查找接口：链地址法哈希表，均摊 O(1) */
SocialStatus social_get_student(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudent *out_stu
) {
    if (!engine || !student_id || !out_stu) return SOCIAL_ERR_NULL;

    int vid = -1;
    if (!ht_get(&engine->id_to_vid, student_id, &vid)) {
        return SOCIAL_ERR_NOT_FOUND;
    }
    social_fill_student_out(engine, vid, out_stu);
    return SOCIAL_OK;
}

/* 查找对比基线：顺序表线性扫描，O(V)，供 500 vs 5000 性能基准测试使用 */
SocialStatus social_get_student_linear(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudent *out_stu
) {
    if (!engine || !student_id || !out_stu) return SOCIAL_ERR_NULL;

    for (size_t i = 0; i < engine->slot_used; ++i) {
        if (engine->students[i].active &&
            strcmp(engine->students[i].data.id, student_id) == 0) {
            social_fill_student_out(engine, (int)i, out_stu);
            return SOCIAL_OK;
        }
    }
    return SOCIAL_ERR_NOT_FOUND;
}

SocialStatus social_search_students(
    const SocialEngine *engine,
    const char *keyword,
    SocialStudentList *out_list
) {
    if (!engine || !keyword || !out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;

    int match_all = (keyword[0] == '\0');
    size_t matched = 0;
    for (size_t i = 0; i < engine->slot_used; ++i) {
        if (!engine->students[i].active) continue;
        const SocialStudent *s = &engine->students[i].data;
        if (match_all ||
            strstr(s->id, keyword) != NULL ||
            strstr(s->name, keyword) != NULL ||
            strstr(s->major, keyword) != NULL) {
            matched++;
        }
    }

    if (matched == 0) return SOCIAL_OK;

    SocialStudent *arr = (SocialStudent *)malloc(matched * sizeof(SocialStudent));
    if (!arr) return SOCIAL_ERR_OOM;

    size_t idx = 0;
    for (size_t i = 0; i < engine->slot_used; ++i) {
        if (!engine->students[i].active) continue;
        const SocialStudent *s = &engine->students[i].data;
        if (match_all ||
            strstr(s->id, keyword) != NULL ||
            strstr(s->name, keyword) != NULL ||
            strstr(s->major, keyword) != NULL) {
            social_fill_student_out(engine, (int)i, &arr[idx++]);
        }
    }

    qsort(arr, idx, sizeof(SocialStudent), cmp_student_by_id);
    out_list->items = arr;
    out_list->count = idx;
    return SOCIAL_OK;
}

SocialStatus social_list_students(
    const SocialEngine *engine,
    size_t offset,
    size_t limit,
    SocialStudentList *out_list
) {
    if (!engine || !out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;

    if (offset >= engine->active_count) return SOCIAL_OK;

    size_t avail = engine->active_count - offset;
    size_t take = (limit == 0 || limit > avail) ? avail : limit;

    SocialStudent *arr = (SocialStudent *)malloc(take * sizeof(SocialStudent));
    if (!arr) return SOCIAL_ERR_OOM;

    size_t seen = 0;
    size_t idx = 0;
    for (size_t i = 0; i < engine->slot_used && idx < take; ++i) {
        if (!engine->students[i].active) continue;
        if (seen < offset) {
            seen++;
            continue;
        }
        social_fill_student_out(engine, (int)i, &arr[idx++]);
    }

    out_list->items = arr;
    out_list->count = idx;
    return SOCIAL_OK;
}

SocialStatus social_add_friendship(
    SocialEngine *engine,
    const char *id_a,
    const char *id_b
) {
    if (!engine || !id_a || !id_b) return SOCIAL_ERR_NULL;

    int vid_a = -1;
    int vid_b = -1;
    if (!ht_get(&engine->id_to_vid, id_a, &vid_a) ||
        !ht_get(&engine->id_to_vid, id_b, &vid_b)) {
        return SOCIAL_ERR_NOT_FOUND;
    }
    if (vid_a == vid_b) return SOCIAL_ERR_SELF_LOOP;

    int rc = adj_add_edge(&engine->graph, vid_a, vid_b);
    if (rc == 0) {
        engine->dsu_dirty = 1;
        return SOCIAL_OK;
    }
    if (rc == 1) return SOCIAL_ERR_DUPLICATE;
    if (rc == -2) return SOCIAL_ERR_SELF_LOOP;
    return SOCIAL_ERR_OOM;
}

SocialStatus social_remove_friendship(
    SocialEngine *engine,
    const char *id_a,
    const char *id_b
) {
    if (!engine || !id_a || !id_b) return SOCIAL_ERR_NULL;

    int vid_a = -1;
    int vid_b = -1;
    if (!ht_get(&engine->id_to_vid, id_a, &vid_a) ||
        !ht_get(&engine->id_to_vid, id_b, &vid_b)) {
        return SOCIAL_ERR_NOT_FOUND;
    }

    int rc = adj_remove_edge(&engine->graph, vid_a, vid_b);
    if (rc == 1) {
        engine->dsu_dirty = 1;
        return SOCIAL_OK;
    }
    if (rc == 0) return SOCIAL_ERR_NOT_FOUND;
    return SOCIAL_ERR_INVALID_ARG;
}

SocialStatus social_has_friendship(
    const SocialEngine *engine,
    const char *id_a,
    const char *id_b,
    int *out_connected
) {
    if (!engine || !id_a || !id_b || !out_connected) return SOCIAL_ERR_NULL;
    *out_connected = 0;

    int vid_a = -1;
    int vid_b = -1;
    if (!ht_get(&engine->id_to_vid, id_a, &vid_a) ||
        !ht_get(&engine->id_to_vid, id_b, &vid_b)) {
        return SOCIAL_ERR_NOT_FOUND;
    }

    *out_connected = adj_has_edge(&engine->graph, vid_a, vid_b);
    return SOCIAL_OK;
}

SocialStatus social_list_edges(
    const SocialEngine *engine,
    SocialEdgeList *out_list
) {
    if (!engine || !out_list) return SOCIAL_ERR_NULL;
    out_list->items = NULL;
    out_list->count = 0;

    size_t total = adj_edge_count(&engine->graph);
    if (total == 0) return SOCIAL_OK;

    SocialEdge *arr = (SocialEdge *)malloc(total * sizeof(SocialEdge));
    if (!arr) return SOCIAL_ERR_OOM;

    size_t idx = 0;
    for (size_t u = 0; u < engine->slot_used; ++u) {
        if (!engine->students[u].active) continue;
        for (const AdjNode *cur = adj_neighbors(&engine->graph, (int)u);
             cur != NULL;
             cur = cur->next) {
            /* 无向边只按 u < v 收集一次，避免重复输出 */
            if ((int)u < cur->to && engine->students[cur->to].active) {
                social_copy_utf8_safe(
                    arr[idx].u_id, SOCIAL_MAX_ID_LEN, engine->students[u].data.id
                );
                social_copy_utf8_safe(
                    arr[idx].v_id, SOCIAL_MAX_ID_LEN, engine->students[cur->to].data.id
                );
                idx++;
            }
        }
    }

    out_list->items = arr;
    out_list->count = idx;
    return SOCIAL_OK;
}
