#ifndef CAMPUS_SOCIAL_INTERNAL_H
#define CAMPUS_SOCIAL_INTERNAL_H

#include <stdio.h>

#include "social_api.h"
#include "hash_table.h"
#include "adj_list.h"
#include "dsu.h"

/* ============================================================================
 * 内核内部共享结构（仅 core 目录下源文件可包含，严禁暴露给 gui 或 app）
 * 目的：让 A/B/C 三人并行开发各自 .c 文件而不互相阻塞
 * ========================================================================== */

#define SOCIAL_MIN_GRADE 1900
#define SOCIAL_MAX_GRADE 2100

typedef struct StudentSlot {
    SocialStudent data;
    int active;    /* 1 = 有效学生；0 = 已删除（墓碑槽位） */
    int next_free; /* 墓碑空闲链表下一个槽位下标，-1 表示链表尾 */
} StudentSlot;

struct SocialEngine {
    /* 成员 A 维护：顶点存储表 + 学号哈希索引 + 邻接表 */
    StudentSlot *students;
    size_t student_cap;     /* students 数组已分配长度 */
    size_t slot_used;       /* 已使用过的最大槽位上界（遍历有效顶点范围 [0, slot_used)） */
    size_t active_count;    /* 当前有效学生总数 */
    int free_head;          /* 墓碑空闲槽位链表表头（-1 表示无空闲槽位） */
    HashTable id_to_vid;    /* student_id -> vid */
    AdjList graph;          /* 无向好友邻接表 */

    /* 成员 B 维护：并查集 + 脏标记（成员 A 增删点/边时只需将 dsu_dirty 置 1） */
    DSU dsu;
    int dsu_dirty;

    /* 成员 C 维护：时间戳数组与 2-hop 候选复用缓冲（避免推荐算法每次 O(V) 分配或 memset） */
    int *stamp_arr;
    int *common_cnt;
    size_t scratch_cap;
    int stamp_val;
    int *rec_cands;
    size_t rec_cand_cap;
};

/* 供 core 内部复用的小工具函数（实现在 core/social_api.c 或 core/social_store.c） */
int social_trace_append(
    SocialTrace *trace,
    SocialTraceKind kind,
    const char *from_id,
    const char *to_id,
    int depth
);

/* 根据 vid 构造对外可见的 SocialStudent（自动填好最新 degree） */
void social_fill_student_out(
    const SocialEngine *engine,
    int vid,
    SocialStudent *out_stu
);

/* 按 UTF-8 字符边界安全拷贝并截断，避免从多字节中文字符中间劈裂 */
void social_copy_utf8_safe(char *dst, size_t dst_cap, const char *src);

/* 跨平台 UTF-8 路径打开文件（Windows 下走 _wfopen，兼容 Qt 传入的中文路径） */
FILE *social_fopen_utf8(const char *utf8_path, const char *mode);

/* 跨平台 UTF-8 路径原子替换与删除（供 CSV 原子导出使用） */
int social_rename_utf8(const char *old_utf8_path, const char *new_utf8_path);
int social_remove_utf8(const char *utf8_path);

#endif /* CAMPUS_SOCIAL_INTERNAL_H */
