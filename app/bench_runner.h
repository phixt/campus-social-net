#ifndef CAMPUS_SOCIAL_BENCH_RUNNER_H
#define CAMPUS_SOCIAL_BENCH_RUNNER_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SOCIAL_BENCH_QUERY_ROUNDS  10000u
#define SOCIAL_BENCH_REC_SAMPLES   200u
#define SOCIAL_BENCH_REC_TOP_K     10u
#define SOCIAL_BENCH_COMP_ROUNDS   50u
#define SOCIAL_BENCH_WARMUP_ROUNDS 1u
#define SOCIAL_BENCH_TIMED_ROUNDS  5u
#define SOCIAL_BENCH_SEED          20261218ULL
#define SOCIAL_BENCH_LABEL_LEN     32

typedef struct SocialBenchResult {
    char label[SOCIAL_BENCH_LABEL_LEN];
    int loaded;
    size_t students;
    size_t edges;
    unsigned int warmup_rounds;
    unsigned int timed_rounds;
    double hash_ms;
    double hash_stddev_ms;
    double linear_ms;
    double linear_stddev_ms;
    int lookup_ok;
    double heap_ms;
    double heap_stddev_ms;
    double fullsort_ms;
    double fullsort_stddev_ms;
    size_t rec_samples;
    int rec_match;
    double dsu_ms;
    double dsu_stddev_ms;
    double bfs_ms;
    double bfs_stddev_ms;
    int comp_match;
} SocialBenchResult;

typedef void (*SocialBenchProgressFn)(
    const char *stage,
    int percent,
    void *user_data
);

/*
 * 运行单套数据集的统一性能基准（splitmix64 + warmup + 多轮中位数/标准差 + 批量计时）。
 * 供 app/social_bench.c 与 Tauri Rust 后端共同编译调用，保证单一事实来源。
 * 返回 1 表示数据加载成功并完成评测（各子项一致性见 out_res）；返回 0 表示致命错误。
 */
int social_bench_run_dataset(
    const char *label,
    const char *students_csv_path,
    const char *edges_csv_path,
    int progress_start,
    int progress_end,
    SocialBenchProgressFn on_progress,
    void *user_data,
    SocialBenchResult *out_res,
    char *err_buf,
    size_t err_cap
);

#ifdef __cplusplus
}
#endif

#endif /* CAMPUS_SOCIAL_BENCH_RUNNER_H */
