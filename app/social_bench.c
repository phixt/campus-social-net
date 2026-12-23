#include "bench_runner.h"

#include <stdio.h>

static void make_path(char *buf, size_t cap, const char *dir, const char *file) {
    snprintf(buf, cap, "%s/%s", dir, file);
}

static void print_compare_row(const SocialBenchResult *res, int kind) {
    double fast = 0.0, fast_sd = 0.0;
    double slow = 0.0, slow_sd = 0.0;
    int ok;

    if (kind == 0) {
        fast = res->hash_ms;
        fast_sd = res->hash_stddev_ms;
        slow = res->linear_ms;
        slow_sd = res->linear_stddev_ms;
        ok = res->lookup_ok;
    } else if (kind == 1) {
        fast = res->heap_ms;
        fast_sd = res->heap_stddev_ms;
        slow = res->fullsort_ms;
        slow_sd = res->fullsort_stddev_ms;
        ok = res->rec_match;
    } else {
        fast = res->dsu_ms;
        fast_sd = res->dsu_stddev_ms;
        slow = res->bfs_ms;
        slow_sd = res->bfs_stddev_ms;
        ok = res->comp_match;
    }

    if (ok && fast > 0.0 && slow > 0.0) {
        printf(
            "| %s | %.3f ± %.3f | %.3f ± %.3f | %.2fx |\n",
            res->label,
            fast,
            fast_sd,
            slow,
            slow_sd,
            slow / fast
        );
    } else {
        printf("| %s | N/A | N/A | N/A |\n", res->label);
    }
}

static void print_tables(const SocialBenchResult *a, const SocialBenchResult *b) {
    printf(
        "\n## 500 vs 5000 实测耗时（中位数 ± 标准差 ms / 加速比 = 基线 ÷ 优化算法）\n\n"
    );
    printf("### 1. 查找对比（各 %u 次查询，80%% 命中，批量计时）\n\n", SOCIAL_BENCH_QUERY_ROUNDS);
    printf("| 数据集 | 哈希查找 (ms) | 线性查找 (ms) | 加速比 |\n| --- | ---: | ---: | ---: |\n");
    print_compare_row(a, 0);
    print_compare_row(b, 0);

    printf(
        "\n### 2. 推荐对比（%u 个非孤立学生，Top-%u，批量计时，预热轮逐项对拍）\n\n",
        SOCIAL_BENCH_REC_SAMPLES,
        SOCIAL_BENCH_REC_TOP_K
    );
    printf("| 数据集 | 小根堆 (ms) | 全排序 (ms) | 小根堆加速比 |\n| --- | ---: | ---: | ---: |\n");
    print_compare_row(a, 1);
    print_compare_row(b, 1);

    printf(
        "\n### 3. 连通分量对比（各 %u 轮，预热轮统计值逐项对拍）\n\n",
        SOCIAL_BENCH_COMP_ROUNDS
    );
    printf("| 数据集 | 并查集 (ms) | BFS (ms) | 并查集加速比 |\n| --- | ---: | ---: | ---: |\n");
    print_compare_row(a, 2);
    print_compare_row(b, 2);

    printf(
        "\n结论标记：查找=%s/%s，推荐=%s/%s，连通分量=%s/%s\n",
        a->lookup_ok ? "OK" : "SKIP",
        b->lookup_ok ? "OK" : "SKIP",
        a->rec_match ? "OK" : "SKIP",
        b->rec_match ? "OK" : "SKIP",
        a->comp_match ? "OK" : "SKIP",
        b->comp_match ? "OK" : "SKIP"
    );
}

int main(int argc, char **argv) {
    const char *dir = (argc > 1) ? argv[1] : "data";
    char stu_500[512], edge_500[512], stu_5000[512], edge_5000[512];
    char err[256] = {0};
    SocialBenchResult small, big;

    make_path(stu_500, sizeof(stu_500), dir, "students_500.csv");
    make_path(edge_500, sizeof(edge_500), dir, "edges_500.csv");
    make_path(stu_5000, sizeof(stu_5000), dir, "students_5000.csv");
    make_path(edge_5000, sizeof(edge_5000), dir, "edges_5000.csv");

    printf(
        "# 校园社交网络双规模性能基准（seed=%llu, prng=splitmix64, warmup=%u, rounds=%u, metric=median）\n",
        (unsigned long long)SOCIAL_BENCH_SEED,
        SOCIAL_BENCH_WARMUP_ROUNDS,
        SOCIAL_BENCH_TIMED_ROUNDS
    );

    if (!social_bench_run_dataset("500", stu_500, edge_500, 0, 50, NULL, NULL, &small, err, sizeof(err))) {
        fprintf(stderr, "[bench] %s\n", err);
    }
    if (!social_bench_run_dataset("5000", stu_5000, edge_5000, 50, 100, NULL, NULL, &big, err, sizeof(err))) {
        fprintf(stderr, "[bench] %s\n", err);
    }

    print_tables(&small, &big);

    return (small.lookup_ok && small.rec_match && small.comp_match &&
            big.lookup_ok && big.rec_match && big.comp_match) ? 0 : 1;
}
