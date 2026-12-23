#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 199309L
#endif

#include "bench_runner.h"
#include "social_api.h"

#include <math.h>
#include <stdarg.h>
#include <stdint.h>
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

#define MISS_ID "ZZZ_NOT_EXIST_999999"

static void set_error(char *buf, size_t cap, const char *fmt, ...) {
    va_list args;
    if (!buf || cap == 0) return;
    va_start(args, fmt);
    vsnprintf(buf, cap, fmt, args);
    va_end(args);
}

static void emit_progress(
    SocialBenchProgressFn fn,
    void *user_data,
    int percent,
    const char *fmt,
    ...
) {
    char msg[256];
    va_list args;
    if (!fn) return;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    fn(msg, percent, user_data);
}

/* splitmix64: 64-bit state, full-width uniform output, portable across C11 compilers */
static uint64_t splitmix64_next(uint64_t *state) {
    uint64_t z = (*state += UINT64_C(0x9e3779b97f4a7c15));
    z = (z ^ (z >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    z = (z ^ (z >> 27)) * UINT64_C(0x94d049bb133111eb);
    return z ^ (z >> 31);
}

static void compute_stats(
    double *samples,
    size_t n,
    double *out_median,
    double *out_stddev
) {
    size_t i, j;
    double sum = 0.0;
    double mean;
    double var = 0.0;

    if (n == 0) {
        *out_median = 0.0;
        *out_stddev = 0.0;
        return;
    }

    for (i = 1; i < n; ++i) {
        double key = samples[i];
        j = i;
        while (j > 0 && samples[j - 1] > key) {
            samples[j] = samples[j - 1];
            --j;
        }
        samples[j] = key;
    }

    if (n % 2 == 1) {
        *out_median = samples[n / 2];
    } else {
        *out_median = 0.5 * (samples[n / 2 - 1] + samples[n / 2]);
    }

    for (i = 0; i < n; ++i) {
        sum += samples[i];
    }
    mean = sum / (double)n;
    if (n > 1) {
        for (i = 0; i < n; ++i) {
            double d = samples[i] - mean;
            var += d * d;
        }
        *out_stddev = sqrt(var / (double)(n - 1));
    } else {
        *out_stddev = 0.0;
    }
}

static int rec_lists_equal(const SocialRecommendList *a, const SocialRecommendList *b) {
    size_t i;
    if (a->count != b->count) return 0;
    for (i = 0; i < a->count; ++i) {
        double diff = fabs(a->items[i].score - b->items[i].score);
        if (strcmp(a->items[i].student.id, b->items[i].student.id) != 0 ||
            a->items[i].common_friends != b->items[i].common_friends ||
            diff >= 1e-12) {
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
    SocialEngine *engine,
    const SocialStudentList *students,
    SocialBenchResult *res
) {
    const char **query_ids = NULL;
    int *expected_hit = NULL;
    double hash_samples[SOCIAL_BENCH_TIMED_ROUNDS];
    double linear_samples[SOCIAL_BENCH_TIMED_ROUNDS];
    uint64_t rng = SOCIAL_BENCH_SEED;
    size_t i, r;

    query_ids = (const char **)malloc(SOCIAL_BENCH_QUERY_ROUNDS * sizeof(*query_ids));
    expected_hit = (int *)malloc(SOCIAL_BENCH_QUERY_ROUNDS * sizeof(*expected_hit));
    if (!query_ids || !expected_hit) {
        free(query_ids);
        free(expected_hit);
        res->lookup_ok = 0;
        return;
    }

    for (i = 0; i < SOCIAL_BENCH_QUERY_ROUNDS; ++i) {
        int existing = (i % 5 != 0);
        expected_hit[i] = existing;
        query_ids[i] = existing
            ? students->items[(size_t)(splitmix64_next(&rng) % students->count)].id
            : MISS_ID;
    }

    res->lookup_ok = 1;

    /* Warmup + correctness verification pass */
    for (r = 0; r < SOCIAL_BENCH_WARMUP_ROUNDS; ++r) {
        for (i = 0; i < SOCIAL_BENCH_QUERY_ROUNDS; ++i) {
            SocialStudent out;
            SocialStatus expected = expected_hit[i] ? SOCIAL_OK : SOCIAL_ERR_NOT_FOUND;
            if (social_get_student(engine, query_ids[i], &out) != expected ||
                social_get_student_linear(engine, query_ids[i], &out) != expected) {
                res->lookup_ok = 0;
                break;
            }
        }
        if (!res->lookup_ok) break;
    }

    if (res->lookup_ok) {
        /* Interleave hash/linear per round to reduce thermal/frequency drift bias */
        for (r = 0; r < SOCIAL_BENCH_TIMED_ROUNDS; ++r) {
            volatile int sink = 0;
            double t0, t1;

            t0 = now_ms();
            for (i = 0; i < SOCIAL_BENCH_QUERY_ROUNDS; ++i) {
                SocialStudent out;
                if (social_get_student(engine, query_ids[i], &out) == SOCIAL_OK) {
                    sink += out.degree;
                }
            }
            t1 = now_ms();
            hash_samples[r] = t1 - t0;

            t0 = now_ms();
            for (i = 0; i < SOCIAL_BENCH_QUERY_ROUNDS; ++i) {
                SocialStudent out;
                if (social_get_student_linear(engine, query_ids[i], &out) == SOCIAL_OK) {
                    sink += out.degree;
                }
            }
            t1 = now_ms();
            linear_samples[r] = t1 - t0;
            (void)sink;
        }

        compute_stats(
            hash_samples,
            SOCIAL_BENCH_TIMED_ROUNDS,
            &res->hash_ms,
            &res->hash_stddev_ms
        );
        compute_stats(
            linear_samples,
            SOCIAL_BENCH_TIMED_ROUNDS,
            &res->linear_ms,
            &res->linear_stddev_ms
        );
    }

    free(query_ids);
    free(expected_hit);
}

static void free_rec_batch(SocialRecommendList *lists, size_t count) {
    size_t i;
    if (!lists) return;
    for (i = 0; i < count; ++i) {
        social_recommend_list_free(&lists[i]);
    }
}

static void run_recommend(
    SocialEngine *engine,
    const SocialStudentList *students,
    SocialBenchResult *res
) {
    const char *rec_ids[SOCIAL_BENCH_REC_SAMPLES];
    SocialRecommendList *heap_lists = NULL;
    SocialRecommendList *full_lists = NULL;
    double heap_samples[SOCIAL_BENCH_TIMED_ROUNDS];
    double full_samples[SOCIAL_BENCH_TIMED_ROUNDS];
    uint64_t rng = SOCIAL_BENCH_SEED + UINT64_C(1);
    size_t attempts = 0;
    size_t count = 0;
    size_t i, r;

    res->rec_match = 1;
    while (count < SOCIAL_BENCH_REC_SAMPLES && attempts < SOCIAL_BENCH_REC_SAMPLES * 20u) {
        SocialStudent stu;
        const char *id;
        ++attempts;
        id = students->items[(size_t)(splitmix64_next(&rng) % students->count)].id;
        if (social_get_student(engine, id, &stu) != SOCIAL_OK || stu.degree == 0) {
            continue;
        }
        rec_ids[count++] = id;
    }

    res->rec_samples = count;
    if (count == 0) {
        res->rec_match = 0;
        return;
    }

    heap_lists = (SocialRecommendList *)calloc(count, sizeof(*heap_lists));
    full_lists = (SocialRecommendList *)calloc(count, sizeof(*full_lists));
    if (!heap_lists || !full_lists) {
        free(heap_lists);
        free(full_lists);
        res->rec_match = 0;
        return;
    }

    /* Warmup + strict equality check outside timed region */
    for (r = 0; r < SOCIAL_BENCH_WARMUP_ROUNDS; ++r) {
        for (i = 0; i < count; ++i) {
            SocialRecommendList h = {0}, f = {0};
            SocialStatus st1 = social_recommend_friends_heap(
                engine, rec_ids[i], SOCIAL_BENCH_REC_TOP_K, &h
            );
            SocialStatus st2 = social_recommend_friends_fullsort(
                engine, rec_ids[i], SOCIAL_BENCH_REC_TOP_K, &f
            );
            if (st1 != SOCIAL_OK || st2 != SOCIAL_OK || !rec_lists_equal(&h, &f)) {
                res->rec_match = 0;
            }
            social_recommend_list_free(&h);
            social_recommend_list_free(&f);
            if (!res->rec_match) break;
        }
        if (!res->rec_match) break;
    }

    if (res->rec_match) {
        /* Batch timing: single timer window per algorithm eliminates per-call QPC noise */
        for (r = 0; r < SOCIAL_BENCH_TIMED_ROUNDS; ++r) {
            double t0, t1;
            int ok = 1;

            memset(heap_lists, 0, count * sizeof(*heap_lists));
            t0 = now_ms();
            for (i = 0; i < count; ++i) {
                if (social_recommend_friends_heap(
                        engine, rec_ids[i], SOCIAL_BENCH_REC_TOP_K, &heap_lists[i]
                    ) != SOCIAL_OK) {
                    ok = 0;
                    break;
                }
            }
            t1 = now_ms();
            free_rec_batch(heap_lists, count);
            heap_samples[r] = t1 - t0;
            if (!ok) {
                res->rec_match = 0;
                break;
            }

            memset(full_lists, 0, count * sizeof(*full_lists));
            t0 = now_ms();
            for (i = 0; i < count; ++i) {
                if (social_recommend_friends_fullsort(
                        engine, rec_ids[i], SOCIAL_BENCH_REC_TOP_K, &full_lists[i]
                    ) != SOCIAL_OK) {
                    ok = 0;
                    break;
                }
            }
            t1 = now_ms();
            free_rec_batch(full_lists, count);
            full_samples[r] = t1 - t0;
            if (!ok) {
                res->rec_match = 0;
                break;
            }
        }
    }

    if (res->rec_match) {
        compute_stats(
            heap_samples,
            SOCIAL_BENCH_TIMED_ROUNDS,
            &res->heap_ms,
            &res->heap_stddev_ms
        );
        compute_stats(
            full_samples,
            SOCIAL_BENCH_TIMED_ROUNDS,
            &res->fullsort_ms,
            &res->fullsort_stddev_ms
        );
    }

    free(heap_lists);
    free(full_lists);
}

static void run_components(SocialEngine *engine, SocialBenchResult *res) {
    SocialEdgeList edges = {NULL, 0};
    double dsu_samples[SOCIAL_BENCH_TIMED_ROUNDS];
    double bfs_samples[SOCIAL_BENCH_TIMED_ROUNDS];
    size_t r, iter;

    res->comp_match = 1;
    if (social_list_edges(engine, &edges) != SOCIAL_OK || edges.count == 0) {
        res->comp_match = 0;
        social_edge_list_free(&edges);
        return;
    }

    /* Warmup + strict equality check outside timed region */
    for (r = 0; r < SOCIAL_BENCH_WARMUP_ROUNDS; ++r) {
        SocialComponentStats dsu = {0}, bfs = {0};
        SocialStatus st1, st2;

        if (social_remove_friendship(engine, edges.items[0].u_id, edges.items[0].v_id) != SOCIAL_OK ||
            social_add_friendship(engine, edges.items[0].u_id, edges.items[0].v_id) != SOCIAL_OK) {
            res->comp_match = 0;
            break;
        }
        st1 = social_analyze_components(engine, &dsu);
        st2 = social_analyze_components_bfs(engine, &bfs);
        if (st1 != SOCIAL_OK || st2 != SOCIAL_OK || !stats_equal(&dsu, &bfs)) {
            res->comp_match = 0;
        }
        social_component_stats_free(&dsu);
        social_component_stats_free(&bfs);
        if (!res->comp_match) break;
    }

    if (res->comp_match) {
        for (r = 0; r < SOCIAL_BENCH_TIMED_ROUNDS; ++r) {
            double round_dsu_ms = 0.0;
            double round_bfs_ms = 0.0;

            for (iter = 0; iter < SOCIAL_BENCH_COMP_ROUNDS; ++iter) {
                SocialComponentStats dsu = {0}, bfs = {0};
                double t0, t1;
                SocialStatus st1, st2;

                /* 增删同一条边使 dsu_dirty 置 1，强制下一轮并查集全量重建 */
                if (social_remove_friendship(engine, edges.items[0].u_id, edges.items[0].v_id) != SOCIAL_OK ||
                    social_add_friendship(engine, edges.items[0].u_id, edges.items[0].v_id) != SOCIAL_OK) {
                    res->comp_match = 0;
                    break;
                }

                t0 = now_ms();
                st1 = social_analyze_components(engine, &dsu);
                t1 = now_ms();
                round_dsu_ms += t1 - t0;

                t0 = now_ms();
                st2 = social_analyze_components_bfs(engine, &bfs);
                t1 = now_ms();
                round_bfs_ms += t1 - t0;

                if (st1 != SOCIAL_OK || st2 != SOCIAL_OK) {
                    res->comp_match = 0;
                }
                social_component_stats_free(&dsu);
                social_component_stats_free(&bfs);
                if (!res->comp_match) break;
            }
            if (!res->comp_match) break;
            dsu_samples[r] = round_dsu_ms;
            bfs_samples[r] = round_bfs_ms;
        }
    }

    if (res->comp_match) {
        compute_stats(
            dsu_samples,
            SOCIAL_BENCH_TIMED_ROUNDS,
            &res->dsu_ms,
            &res->dsu_stddev_ms
        );
        compute_stats(
            bfs_samples,
            SOCIAL_BENCH_TIMED_ROUNDS,
            &res->bfs_ms,
            &res->bfs_stddev_ms
        );
    }

    social_edge_list_free(&edges);
}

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
) {
    SocialEngine *engine = NULL;
    SocialStudentList students = {NULL, 0};
    SocialStatus st;
    int span = progress_end - progress_start;
    int mid1 = progress_start + span / 3;
    int mid2 = progress_start + (span * 2) / 3;

    if (!label || !students_csv_path || !edges_csv_path || !out_res) {
        set_error(err_buf, err_cap, "benchmark invalid arguments");
        return 0;
    }

    memset(out_res, 0, sizeof(*out_res));
    snprintf(out_res->label, sizeof(out_res->label), "%s", label);
    out_res->warmup_rounds = SOCIAL_BENCH_WARMUP_ROUNDS;
    out_res->timed_rounds = SOCIAL_BENCH_TIMED_ROUNDS;

    engine = social_engine_create();
    if (!engine) {
        set_error(err_buf, err_cap, "无法创建 SocialEngine");
        return 0;
    }

    st = social_import_csv(engine, students_csv_path, edges_csv_path, NULL);
    if (st != SOCIAL_OK) {
        set_error(
            err_buf,
            err_cap,
            "无法加载数据集 %s / %s：%s",
            students_csv_path,
            edges_csv_path,
            social_status_str(st)
        );
        social_engine_destroy(engine);
        return 0;
    }

    out_res->loaded = 1;
    social_engine_stats(engine, &out_res->students, &out_res->edges);

    emit_progress(
        on_progress,
        user_data,
        progress_start,
        "%s 人集：正在评测查找（Hash vs Linear，预热 %u 轮 / 计时 %u 轮）...",
        label,
        SOCIAL_BENCH_WARMUP_ROUNDS,
        SOCIAL_BENCH_TIMED_ROUNDS
    );

    if (social_list_students(engine, 0, 0, &students) == SOCIAL_OK && students.count > 0) {
        run_lookup(engine, &students, out_res);
        emit_progress(
            on_progress,
            user_data,
            mid1,
            "%s 人集：正在对拍 Top-10 推荐（小根堆 vs 全排序）...",
            label
        );
        run_recommend(engine, &students, out_res);
    }

    if (out_res->students > 0) {
        emit_progress(
            on_progress,
            user_data,
            mid2,
            "%s 人集：正在对拍连通分量（并查集 vs BFS，50 轮 × %u 次）...",
            label,
            SOCIAL_BENCH_TIMED_ROUNDS
        );
        run_components(engine, out_res);
    }

    social_student_list_free(&students);
    social_engine_destroy(engine);
    return 1;
}
