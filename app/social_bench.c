#include "social_api.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static double now_ms(void) {
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart * 1000.0 / (double)freq.QuadPart;
}
#else
#include <time.h>
static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}
#endif

#define QUERY_ROUNDS   10000u
#define REC_SAMPLES    200u
#define REC_TOP_K      10u
#define COMP_ROUNDS    50u
#define BENCH_SEED     20261218u
#define MISS_ID        "ZZZ_NOT_EXIST_999999"

typedef struct BenchResult {
    const char *label;
    size_t students;
    size_t edges;
    double hash_ms, linear_ms;
    int lookup_ok;
    double heap_ms, fullsort_ms;
    size_t rec_samples;
    int rec_match;
    double dsu_ms, bfs_ms;
    int comp_match;
} BenchResult;

static unsigned int next_rand(unsigned int *state) {
    *state = *state * 1103515245u + 12345u;
    return (*state >> 16) & 0x7fffu;
}

static void make_path(char *buf, size_t cap, const char *dir, const char *file) {
    snprintf(buf, cap, "%s/%s", dir, file);
}

static SocialEngine *load_dataset(const char *dir, const char *stu, const char *edges) {
    char stu_path[512], edge_path[512];
    SocialEngine *engine = social_engine_create();
    if (!engine) return NULL;

    make_path(stu_path, sizeof(stu_path), dir, stu);
    make_path(edge_path, sizeof(edge_path), dir, edges);
    if (social_import_csv(engine, stu_path, edge_path, NULL) != SOCIAL_OK) {
        fprintf(stderr, "[bench] 无法加载数据集 %s / %s（需成员 A 完成 CSV 导入）\n",
                stu_path, edge_path);
        social_engine_destroy(engine);
        return NULL;
    }
    return engine;
}

static int rec_lists_equal(const SocialRecommendList *a, const SocialRecommendList *b) {
    size_t i;
    if (a->count != b->count) return 0;
    for (i = 0; i < a->count; ++i) {
        if (strcmp(a->items[i].student.id, b->items[i].student.id) != 0 ||
            a->items[i].common_friends != b->items[i].common_friends ||
            a->items[i].score != b->items[i].score) {
            return 0;
        }
    }
    return 1;
}

static int stats_equal(const SocialComponentStats *a, const SocialComponentStats *b) {
    size_t i;
    if (a->component_count != b->component_count ||
        a->isolated_count != b->isolated_count ||
        a->largest_component != b->largest_component ||
        a->component_sizes_len != b->component_sizes_len ||
        a->isolated_students_len != b->isolated_students_len) {
        return 0;
    }
    for (i = 0; i < a->component_sizes_len; ++i) {
        if (a->component_sizes[i] != b->component_sizes[i]) return 0;
    }
    for (i = 0; i < a->isolated_students_len; ++i) {
        if (strcmp(a->isolated_students[i].id, b->isolated_students[i].id) != 0) return 0;
    }
    return 1;
}

static void run_lookup(
    SocialEngine *engine, const SocialStudentList *students, BenchResult *res
) {
    unsigned int seed = BENCH_SEED;
    double t0, t1;
    unsigned int i;

    res->lookup_ok = 1;
    t0 = now_ms();
    for (i = 0; i < QUERY_ROUNDS; ++i) {
        SocialStudent out;
        int existing = (i % 5 != 0);
        const char *id = existing ? students->items[next_rand(&seed) % students->count].id
                                  : MISS_ID;
        SocialStatus st = social_get_student(engine, id, &out);
        if (st != (existing ? SOCIAL_OK : SOCIAL_ERR_NOT_FOUND)) {
            res->lookup_ok = 0;
            break;
        }
    }
    t1 = now_ms();
    res->hash_ms = t1 - t0;
    if (!res->lookup_ok) return;

    seed = BENCH_SEED;
    t0 = now_ms();
    for (i = 0; i < QUERY_ROUNDS; ++i) {
        SocialStudent out;
        int existing = (i % 5 != 0);
        const char *id = existing ? students->items[next_rand(&seed) % students->count].id
                                  : MISS_ID;
        SocialStatus st = social_get_student_linear(engine, id, &out);
        if (st != (existing ? SOCIAL_OK : SOCIAL_ERR_NOT_FOUND)) {
            res->lookup_ok = 0;
            break;
        }
    }
    t1 = now_ms();
    res->linear_ms = t1 - t0;
}

static void run_recommend(
    SocialEngine *engine, const SocialStudentList *students, BenchResult *res
) {
    unsigned int seed = BENCH_SEED + 1;
    size_t attempts = 0;

    res->rec_match = 1;
    while (res->rec_samples < REC_SAMPLES && attempts < REC_SAMPLES * 20u) {
        SocialRecommendList heap_list = {0}, full_list = {0};
        const char *id;
        SocialStudent stu;
        double t0, t1;
        SocialStatus st;

        ++attempts;
        id = students->items[next_rand(&seed) % students->count].id;
        if (social_get_student(engine, id, &stu) != SOCIAL_OK || stu.degree == 0) continue;

        t0 = now_ms();
        st = social_recommend_friends_heap(engine, id, REC_TOP_K, &heap_list);
        t1 = now_ms();
        if (st != SOCIAL_OK) {
            res->rec_match = 0;
            fprintf(stderr, "[bench] heap 推荐失败：%s\n", social_status_str(st));
            return;
        }
        res->heap_ms += t1 - t0;

        t0 = now_ms();
        st = social_recommend_friends_fullsort(engine, id, REC_TOP_K, &full_list);
        t1 = now_ms();
        if (st != SOCIAL_OK) {
            res->rec_match = 0;
            fprintf(stderr, "[bench] fullsort 推荐失败：%s\n", social_status_str(st));
            social_recommend_list_free(&heap_list);
            return;
        }
        res->fullsort_ms += t1 - t0;

        if (!rec_lists_equal(&heap_list, &full_list)) {
            res->rec_match = 0;
            fprintf(stderr, "[bench] 推荐结果不一致：%s\n", id);
        }
        social_recommend_list_free(&heap_list);
        social_recommend_list_free(&full_list);
        if (!res->rec_match) return;
        ++res->rec_samples;
    }
    if (res->rec_samples == 0) res->rec_match = 0;
}

static void run_components(SocialEngine *engine, BenchResult *res) {
    SocialEdgeList edges = {NULL, 0};
    unsigned int round;

    res->comp_match = 1;
    if (social_list_edges(engine, &edges) != SOCIAL_OK || edges.count == 0) {
        res->comp_match = 0;
        return;
    }
    for (round = 0; round < COMP_ROUNDS; ++round) {
        SocialComponentStats dsu = {0}, bfs = {0};
        double t0, t1;
        SocialStatus st1, st2;

        /* 增删同一条边使 dsu_dirty 置 1，强制下一轮并查集全量重建 */
        social_remove_friendship(engine, edges.items[0].u_id, edges.items[0].v_id);
        social_add_friendship(engine, edges.items[0].u_id, edges.items[0].v_id);

        t0 = now_ms();
        st1 = social_analyze_components(engine, &dsu);
        t1 = now_ms();
        res->dsu_ms += t1 - t0;

        t0 = now_ms();
        st2 = social_analyze_components_bfs(engine, &bfs);
        t1 = now_ms();
        res->bfs_ms += t1 - t0;

        if (st1 != SOCIAL_OK || st2 != SOCIAL_OK || !stats_equal(&dsu, &bfs)) {
            res->comp_match = 0;
            fprintf(stderr, "[bench] 连通分量统计不一致（第 %u 轮）\n", round + 1);
        }
        social_component_stats_free(&dsu);
        social_component_stats_free(&bfs);
        if (!res->comp_match) break;
    }
    social_edge_list_free(&edges);
}

static void run_dataset(const char *label, const char *dir, BenchResult *res) {
    SocialStudentList students = {NULL, 0};
    SocialEngine *engine = load_dataset(dir,
        strcmp(label, "500") == 0 ? "students_500.csv" : "students_5000.csv",
        strcmp(label, "500") == 0 ? "edges_500.csv" : "edges_5000.csv");

    memset(res, 0, sizeof(*res));
    res->label = label;
    if (!engine) return;
    social_engine_stats(engine, &res->students, &res->edges);

    if (social_list_students(engine, 0, 0, &students) != SOCIAL_OK || students.count == 0) {
        fprintf(stderr, "[bench] 无法列出学生（需成员 A 完成列表接口）\n");
    } else {
        run_lookup(engine, &students, res);
        run_recommend(engine, &students, res);
    }
    if (res->students > 0) run_components(engine, res);
    social_student_list_free(&students);
    social_engine_destroy(engine);
}

static void print_compare_row(const BenchResult *res, int kind) {
    double fast = 0.0, slow = 0.0;
    int ok;
    if (kind == 0) { fast = res->hash_ms; slow = res->linear_ms; ok = res->lookup_ok; }
    else if (kind == 1) { fast = res->heap_ms; slow = res->fullsort_ms; ok = res->rec_match; }
    else { fast = res->dsu_ms; slow = res->bfs_ms; ok = res->comp_match; }

    if (ok && fast > 0.0 && slow > 0.0) {
        printf("| %s | %.3f | %.3f | %.2fx |\n", res->label, fast, slow, slow / fast);
    } else {
        printf("| %s | N/A | N/A | N/A |\n", res->label);
    }
}

static void print_tables(const BenchResult *a, const BenchResult *b) {
    printf("\n## 500 vs 5000 实测耗时（总耗时 ms / 加速比 = 基线 ÷ 优化算法）\n\n");
    printf("### 1. 查找对比（各 10,000 次查询，80%% 命中）\n\n");
    printf("| 数据集 | 哈希查找 (ms) | 线性查找 (ms) | 加速比 |\n| --- | ---: | ---: | ---: |\n");
    print_compare_row(a, 0);
    print_compare_row(b, 0);

    printf("\n### 2. 推荐对比（200 个非孤立学生，Top-10，结果逐项对拍）\n\n");
    printf("| 数据集 | 小根堆 (ms) | 全排序 (ms) | 小根堆加速比 |\n| --- | ---: | ---: | ---: |\n");
    print_compare_row(a, 1);
    print_compare_row(b, 1);

    printf("\n### 3. 连通分量对比（各 50 轮，统计值逐项对拍）\n\n");
    printf("| 数据集 | 并查集 (ms) | BFS (ms) | 并查集加速比 |\n| --- | ---: | ---: | ---: |\n");
    print_compare_row(a, 2);
    print_compare_row(b, 2);

    printf("\n结论标记：查找=%s/%s，推荐=%s/%s，连通分量=%s/%s\n",
           a->lookup_ok ? "OK" : "SKIP", b->lookup_ok ? "OK" : "SKIP",
           a->rec_match ? "OK" : "SKIP", b->rec_match ? "OK" : "SKIP",
           a->comp_match ? "OK" : "SKIP", b->comp_match ? "OK" : "SKIP");
}

int main(int argc, char **argv) {
    const char *dir = (argc > 1) ? argv[1] : "data";
    BenchResult small, big;

    printf("# 校园社交网络双规模性能基准（seed=%u）\n", BENCH_SEED);
    run_dataset("500", dir, &small);
    run_dataset("5000", dir, &big);
    print_tables(&small, &big);

    return (small.lookup_ok && small.rec_match && small.comp_match &&
            big.lookup_ok && big.rec_match && big.comp_match) ? 0 : 1;
}
