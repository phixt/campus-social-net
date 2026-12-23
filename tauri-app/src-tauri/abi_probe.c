#include "social_api.h"
#include "bench_runner.h"

#include <stddef.h>

typedef struct SocialAbiConst {
    const char *name;
    long long value;
} SocialAbiConst;

typedef struct SocialAbiType {
    const char *name;
    size_t size;
    size_t align;
} SocialAbiType;

typedef struct SocialAbiField {
    const char *type_name;
    const char *field_name;
    size_t offset;
    size_t size;
} SocialAbiField;

#define ABI_CONST(sym) { #sym, (long long)(sym) }
#define ABI_TYPE(ty) { #ty, sizeof(ty), _Alignof(ty) }
#define ABI_FIELD(ty, f) { #ty, #f, offsetof(ty, f), sizeof(((ty *)0)->f) }

static const SocialAbiConst k_consts[] = {
    ABI_CONST(SOCIAL_MAX_ID_LEN),
    ABI_CONST(SOCIAL_MAX_NAME_LEN),
    ABI_CONST(SOCIAL_MAX_GENDER_LEN),
    ABI_CONST(SOCIAL_MAX_MAJOR_LEN),
    ABI_CONST(SOCIAL_OK),
    ABI_CONST(SOCIAL_ERR_NULL),
    ABI_CONST(SOCIAL_ERR_OOM),
    ABI_CONST(SOCIAL_ERR_NOT_FOUND),
    ABI_CONST(SOCIAL_ERR_DUPLICATE),
    ABI_CONST(SOCIAL_ERR_INVALID_ARG),
    ABI_CONST(SOCIAL_ERR_SELF_LOOP),
    ABI_CONST(SOCIAL_ERR_IO),
    ABI_CONST(SOCIAL_ERR_FORMAT),
    ABI_CONST(SOCIAL_ERR_NOT_IMPL),
    ABI_CONST(SOCIAL_TRACE_VISIT_NODE),
    ABI_CONST(SOCIAL_TRACE_TRAVERSE_EDGE),
    ABI_CONST(SOCIAL_TRACE_PATH_NODE),
    ABI_CONST(SOCIAL_TRACE_WAVE_SPREAD),
    ABI_CONST(SOCIAL_RANK_BY_DEGREE),
    ABI_CONST(SOCIAL_RANK_BY_INFLUENCE),
    ABI_CONST(SOCIAL_BENCH_LABEL_LEN),
};

static const SocialAbiType k_types[] = {
    ABI_TYPE(SocialStudent),
    ABI_TYPE(SocialEdge),
    ABI_TYPE(SocialStudentList),
    ABI_TYPE(SocialEdgeList),
    ABI_TYPE(SocialImportReport),
    ABI_TYPE(SocialTraceStep),
    ABI_TYPE(SocialTrace),
    ABI_TYPE(SocialPathResult),
    ABI_TYPE(SocialComponentStats),
    ABI_TYPE(SocialRecommendItem),
    ABI_TYPE(SocialRecommendList),
    ABI_TYPE(SocialRankItem),
    ABI_TYPE(SocialRankList),
    ABI_TYPE(SocialCommunityItem),
    ABI_TYPE(SocialCommunityResult),
    ABI_TYPE(SocialBenchResult),
};

static const SocialAbiField k_fields[] = {
    /* SocialStudent */
    ABI_FIELD(SocialStudent, id),
    ABI_FIELD(SocialStudent, name),
    ABI_FIELD(SocialStudent, gender),
    ABI_FIELD(SocialStudent, major),
    ABI_FIELD(SocialStudent, grade),
    ABI_FIELD(SocialStudent, degree),
    /* SocialEdge */
    ABI_FIELD(SocialEdge, u_id),
    ABI_FIELD(SocialEdge, v_id),
    /* SocialStudentList */
    ABI_FIELD(SocialStudentList, items),
    ABI_FIELD(SocialStudentList, count),
    /* SocialEdgeList */
    ABI_FIELD(SocialEdgeList, items),
    ABI_FIELD(SocialEdgeList, count),
    /* SocialImportReport */
    ABI_FIELD(SocialImportReport, students_loaded),
    ABI_FIELD(SocialImportReport, students_skipped),
    ABI_FIELD(SocialImportReport, edges_loaded),
    ABI_FIELD(SocialImportReport, edges_skipped_self_loop),
    ABI_FIELD(SocialImportReport, edges_skipped_duplicate),
    ABI_FIELD(SocialImportReport, edges_skipped_dangling),
    /* SocialTraceStep */
    ABI_FIELD(SocialTraceStep, kind),
    ABI_FIELD(SocialTraceStep, from_id),
    ABI_FIELD(SocialTraceStep, to_id),
    ABI_FIELD(SocialTraceStep, depth),
    /* SocialTrace */
    ABI_FIELD(SocialTrace, steps),
    ABI_FIELD(SocialTrace, count),
    ABI_FIELD(SocialTrace, capacity),
    /* SocialPathResult */
    ABI_FIELD(SocialPathResult, reachable),
    ABI_FIELD(SocialPathResult, hops),
    ABI_FIELD(SocialPathResult, nodes),
    ABI_FIELD(SocialPathResult, node_count),
    /* SocialComponentStats */
    ABI_FIELD(SocialComponentStats, component_count),
    ABI_FIELD(SocialComponentStats, isolated_count),
    ABI_FIELD(SocialComponentStats, largest_component),
    ABI_FIELD(SocialComponentStats, component_sizes),
    ABI_FIELD(SocialComponentStats, component_sizes_len),
    ABI_FIELD(SocialComponentStats, isolated_students),
    ABI_FIELD(SocialComponentStats, isolated_students_len),
    /* SocialRecommendItem */
    ABI_FIELD(SocialRecommendItem, student),
    ABI_FIELD(SocialRecommendItem, common_friends),
    ABI_FIELD(SocialRecommendItem, score),
    /* SocialRecommendList */
    ABI_FIELD(SocialRecommendList, items),
    ABI_FIELD(SocialRecommendList, count),
    /* SocialRankItem */
    ABI_FIELD(SocialRankItem, student),
    ABI_FIELD(SocialRankItem, degree),
    ABI_FIELD(SocialRankItem, influence),
    /* SocialRankList */
    ABI_FIELD(SocialRankList, items),
    ABI_FIELD(SocialRankList, count),
    /* SocialCommunityItem */
    ABI_FIELD(SocialCommunityItem, student_id),
    ABI_FIELD(SocialCommunityItem, community_id),
    /* SocialCommunityResult */
    ABI_FIELD(SocialCommunityResult, community_count),
    ABI_FIELD(SocialCommunityResult, items),
    ABI_FIELD(SocialCommunityResult, count),
    /* SocialBenchResult */
    ABI_FIELD(SocialBenchResult, label),
    ABI_FIELD(SocialBenchResult, loaded),
    ABI_FIELD(SocialBenchResult, students),
    ABI_FIELD(SocialBenchResult, edges),
    ABI_FIELD(SocialBenchResult, warmup_rounds),
    ABI_FIELD(SocialBenchResult, timed_rounds),
    ABI_FIELD(SocialBenchResult, hash_ms),
    ABI_FIELD(SocialBenchResult, hash_stddev_ms),
    ABI_FIELD(SocialBenchResult, linear_ms),
    ABI_FIELD(SocialBenchResult, linear_stddev_ms),
    ABI_FIELD(SocialBenchResult, lookup_ok),
    ABI_FIELD(SocialBenchResult, heap_ms),
    ABI_FIELD(SocialBenchResult, heap_stddev_ms),
    ABI_FIELD(SocialBenchResult, fullsort_ms),
    ABI_FIELD(SocialBenchResult, fullsort_stddev_ms),
    ABI_FIELD(SocialBenchResult, rec_samples),
    ABI_FIELD(SocialBenchResult, rec_match),
    ABI_FIELD(SocialBenchResult, dsu_ms),
    ABI_FIELD(SocialBenchResult, dsu_stddev_ms),
    ABI_FIELD(SocialBenchResult, bfs_ms),
    ABI_FIELD(SocialBenchResult, bfs_stddev_ms),
    ABI_FIELD(SocialBenchResult, comp_match),
};

const SocialAbiConst *social_abi_consts(size_t *out_count) {
    if (out_count) *out_count = sizeof(k_consts) / sizeof(k_consts[0]);
    return k_consts;
}

const SocialAbiType *social_abi_types(size_t *out_count) {
    if (out_count) *out_count = sizeof(k_types) / sizeof(k_types[0]);
    return k_types;
}

const SocialAbiField *social_abi_fields(size_t *out_count) {
    if (out_count) *out_count = sizeof(k_fields) / sizeof(k_fields[0]);
    return k_fields;
}
