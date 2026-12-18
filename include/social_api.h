#ifndef CAMPUS_SOCIAL_API_H
#define CAMPUS_SOCIAL_API_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 常量与状态码
 * ========================================================================== */

#define SOCIAL_MAX_ID_LEN     32
#define SOCIAL_MAX_NAME_LEN   64
#define SOCIAL_MAX_GENDER_LEN 16
#define SOCIAL_MAX_MAJOR_LEN  64

typedef enum SocialStatus {
    SOCIAL_OK = 0,
    SOCIAL_ERR_NULL = -1,
    SOCIAL_ERR_OOM = -2,
    SOCIAL_ERR_NOT_FOUND = -3,
    SOCIAL_ERR_DUPLICATE = -4,
    SOCIAL_ERR_INVALID_ARG = -5,
    SOCIAL_ERR_SELF_LOOP = -6,
    SOCIAL_ERR_IO = -7,
    SOCIAL_ERR_FORMAT = -8,
    SOCIAL_ERR_NOT_IMPL = -99
} SocialStatus;

const char *social_status_str(SocialStatus status);

/* ============================================================================
 * 不透明引擎句柄与纯值数据结构体（POD）
 * GUI / CLI / Bench 只能通过本头文件与核心引擎交互
 * ========================================================================== */

typedef struct SocialEngine SocialEngine;

typedef struct SocialStudent {
    char id[SOCIAL_MAX_ID_LEN];
    char name[SOCIAL_MAX_NAME_LEN];
    char gender[SOCIAL_MAX_GENDER_LEN];
    char major[SOCIAL_MAX_MAJOR_LEN];
    int grade;
    int degree; /* 只读输出字段：当前好友数；新增/修改时可填 0 */
} SocialStudent;

typedef struct SocialEdge {
    char u_id[SOCIAL_MAX_ID_LEN];
    char v_id[SOCIAL_MAX_ID_LEN];
} SocialEdge;

typedef struct SocialStudentList {
    SocialStudent *items;
    size_t count;
} SocialStudentList;

typedef struct SocialEdgeList {
    SocialEdge *items;
    size_t count;
} SocialEdgeList;

typedef struct SocialImportReport {
    size_t students_loaded;
    size_t students_skipped;
    size_t edges_loaded;
    size_t edges_skipped_self_loop;
    size_t edges_skipped_duplicate;
    size_t edges_skipped_dangling;
} SocialImportReport;

/* ============================================================================
 * 可视化轨迹结构（解耦算法与动画播放：基准测试可传 NULL 实现零开销）
 * ========================================================================== */

typedef enum SocialTraceKind {
    SOCIAL_TRACE_VISIT_NODE = 0,
    SOCIAL_TRACE_TRAVERSE_EDGE = 1,
    SOCIAL_TRACE_PATH_NODE = 2,
    SOCIAL_TRACE_WAVE_SPREAD = 3
} SocialTraceKind;

typedef struct SocialTraceStep {
    SocialTraceKind kind;
    char from_id[SOCIAL_MAX_ID_LEN];
    char to_id[SOCIAL_MAX_ID_LEN];
    int depth;
} SocialTraceStep;

typedef struct SocialTrace {
    SocialTraceStep *steps;
    size_t count;
    size_t capacity;
} SocialTrace;

/* ============================================================================
 * 关系查询、推荐与排行榜结果结构
 * ========================================================================== */

typedef struct SocialPathResult {
    int reachable;   /* 1 可达，0 不可达 */
    int hops;        /* 边数（不可达时为 -1，起终点相同时为 0） */
    SocialStudent *nodes;
    size_t node_count;
} SocialPathResult;

typedef struct SocialComponentStats {
    size_t component_count;    /* 连通分量总数（含孤立点） */
    size_t isolated_count;     /* 孤立点（度数为 0）总数 */
    size_t largest_component;  /* 最大连通分量顶点数 */
    size_t *component_sizes;   /* 按降序排列的各连通分量大小数组 */
    size_t component_sizes_len;
    SocialStudent *isolated_students;
    size_t isolated_students_len;
} SocialComponentStats;

typedef struct SocialRecommendItem {
    SocialStudent student;
    int common_friends;
    double score;
} SocialRecommendItem;

typedef struct SocialRecommendList {
    SocialRecommendItem *items;
    size_t count;
} SocialRecommendList;

typedef enum SocialRankBy {
    SOCIAL_RANK_BY_DEGREE = 0,
    SOCIAL_RANK_BY_INFLUENCE = 1
} SocialRankBy;

typedef struct SocialRankItem {
    SocialStudent student;
    int degree;
    double influence;
} SocialRankItem;

typedef struct SocialRankList {
    SocialRankItem *items;
    size_t count;
} SocialRankList;

typedef struct SocialCommunityItem {
    char student_id[SOCIAL_MAX_ID_LEN];
    int community_id;
} SocialCommunityItem;

typedef struct SocialCommunityResult {
    size_t community_count;
    SocialCommunityItem *items;
    size_t count;
} SocialCommunityResult;

/* ============================================================================
 * 1. 引擎生命周期
 * ========================================================================== */

SocialEngine *social_engine_create(void);
void social_engine_destroy(SocialEngine *engine);
void social_engine_clear(SocialEngine *engine);
SocialStatus social_engine_stats(
    const SocialEngine *engine,
    size_t *out_student_count,
    size_t *out_edge_count
);

/* ============================================================================
 * 2. CSV 导入导出与 CRUD（成员 A）
 * ========================================================================== */

SocialStatus social_import_csv(
    SocialEngine *engine,
    const char *students_csv_path,
    const char *edges_csv_path,
    SocialImportReport *opt_report
);

SocialStatus social_export_csv(
    const SocialEngine *engine,
    const char *students_csv_path,
    const char *edges_csv_path
);

SocialStatus social_add_student(SocialEngine *engine, const SocialStudent *stu);
SocialStatus social_update_student(SocialEngine *engine, const SocialStudent *stu);
SocialStatus social_remove_student(SocialEngine *engine, const char *student_id);

/* 主查找接口（链地址法哈希表，O(1)） */
SocialStatus social_get_student(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudent *out_stu
);

/* 查找对比基线（线性表顺序扫描，O(V)） */
SocialStatus social_get_student_linear(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudent *out_stu
);

SocialStatus social_search_students(
    const SocialEngine *engine,
    const char *keyword,
    SocialStudentList *out_list
);

/* offset >= 0；limit <= 0 表示返回从 offset 起的全部记录 */
SocialStatus social_list_students(
    const SocialEngine *engine,
    size_t offset,
    size_t limit,
    SocialStudentList *out_list
);

SocialStatus social_add_friendship(
    SocialEngine *engine,
    const char *id_a,
    const char *id_b
);

SocialStatus social_remove_friendship(
    SocialEngine *engine,
    const char *id_a,
    const char *id_b
);

SocialStatus social_has_friendship(
    const SocialEngine *engine,
    const char *id_a,
    const char *id_b,
    int *out_connected
);

SocialStatus social_list_edges(
    const SocialEngine *engine,
    SocialEdgeList *out_list
);

/* ============================================================================
 * 3. 图关系查询、连通性分析与选做传播/社群（成员 B）
 * ========================================================================== */

SocialStatus social_get_friends(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudentList *out_list
);

SocialStatus social_get_second_degree_friends(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudentList *out_list
);

/* 导出以 center_id 为中心、最多 max_hops 跳（建议 1 或 2）的局部子图，供 5000 人 GUI 流畅渲染 */
SocialStatus social_get_ego_graph(
    const SocialEngine *engine,
    const char *center_id,
    int max_hops,
    SocialStudentList *out_nodes,
    SocialEdgeList *out_edges
);

/* 任意两人最短关系链（BFS）；opt_trace 可为 NULL */
SocialStatus social_shortest_path(
    const SocialEngine *engine,
    const char *src_id,
    const char *dst_id,
    SocialPathResult *out_path,
    SocialTrace *opt_trace
);

/* 连通分量与孤立点统计（并查集实现） */
SocialStatus social_analyze_components(
    SocialEngine *engine,
    SocialComponentStats *out_stats
);

/* 连通分量对拍/对比接口（BFS 实现） */
SocialStatus social_analyze_components_bfs(
    const SocialEngine *engine,
    SocialComponentStats *out_stats
);

/* 选做 1：消息传播模拟（事件队列 + Trace 轨迹） */
SocialStatus social_simulate_broadcast(
    const SocialEngine *engine,
    const char *src_id,
    int max_steps,
    double spread_prob,
    unsigned int seed,
    SocialTrace *out_trace
);

/* 选做 2：简单社群划分（如标签传播 LPA） */
SocialStatus social_detect_communities(
    const SocialEngine *engine,
    int max_iters,
    SocialCommunityResult *out_res
);

/* ============================================================================
 * 4. 好友推荐与排行榜（成员 C）
 * ========================================================================== */

/* 主推荐接口：共同好友数 Top-K（必须用大小 K 的二叉堆实现，禁止全表排序） */
SocialStatus social_recommend_friends_heap(
    SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
);

/* 推荐对比基线：全表扫描共同好友 + 全表排序（用于 500 vs 5000 性能对比） */
SocialStatus social_recommend_friends_fullsort(
    const SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
);

/* 度数或影响力排行榜（使用二叉堆实现） */
SocialStatus social_get_leaderboard(
    const SocialEngine *engine,
    SocialRankBy rank_by,
    size_t top_k,
    SocialRankList *out_list
);

/* ============================================================================
 * 5. 结果内存释放（GUI / CLI / Bench 必须调用对应 free 函数）
 * ========================================================================== */

void social_student_list_free(SocialStudentList *list);
void social_edge_list_free(SocialEdgeList *list);
void social_trace_free(SocialTrace *trace);
void social_path_result_free(SocialPathResult *res);
void social_component_stats_free(SocialComponentStats *stats);
void social_recommend_list_free(SocialRecommendList *list);
void social_rank_list_free(SocialRankList *list);
void social_community_result_free(SocialCommunityResult *res);

#ifdef __cplusplus
}
#endif

#endif /* CAMPUS_SOCIAL_API_H */
