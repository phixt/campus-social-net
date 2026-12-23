#include "social_api.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_ASSERT(cond) \
    do { \
        if (!(cond)) { \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            exit(1); \
        } \
    } while (0)

#ifndef SOCIAL_DATA_DIR
#define SOCIAL_DATA_DIR "data"
#endif

static void make_data_path(char *buf, size_t cap, const char *filename) {
    snprintf(buf, cap, "%s/%s", SOCIAL_DATA_DIR, filename);
}

static SocialStudent make_stu(
    const char *id,
    const char *name,
    const char *gender,
    const char *major,
    int grade
) {
    SocialStudent s;
    memset(&s, 0, sizeof(s));
    strncpy(s.id, id, SOCIAL_MAX_ID_LEN - 1);
    strncpy(s.name, name, SOCIAL_MAX_NAME_LEN - 1);
    strncpy(s.gender, gender, SOCIAL_MAX_GENDER_LEN - 1);
    strncpy(s.major, major, SOCIAL_MAX_MAJOR_LEN - 1);
    s.grade = grade;
    return s;
}

static void assert_rec_equal(const SocialRecommendList *a, const SocialRecommendList *b) {
    TEST_ASSERT(a->count == b->count);
    for (size_t i = 0; i < a->count; ++i) {
        TEST_ASSERT(strcmp(a->items[i].student.id, b->items[i].student.id) == 0);
        TEST_ASSERT(a->items[i].common_friends == b->items[i].common_friends);
        TEST_ASSERT(fabs(a->items[i].score - b->items[i].score) < 1e-12);
    }
}

static void test_tiny_recommend_and_leaderboard(void) {
    char stu_path[256], edge_path[256];
    SocialEngine *eng = social_engine_create();
    SocialRecommendList rec_heap = {0}, rec_full = {0};
    SocialRankList rank = {0};

    TEST_ASSERT(eng != NULL);
    make_data_path(stu_path, sizeof(stu_path), "students_tiny.csv");
    make_data_path(edge_path, sizeof(edge_path), "edges_tiny.csv");
    TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, NULL) == SOCIAL_OK);

    /* tiny 黄金用例：S001 推荐 S005(3), S006(2), S007(1) */
    TEST_ASSERT(social_recommend_friends_heap(eng, "S001", 10, &rec_heap) == SOCIAL_OK);
    TEST_ASSERT(social_recommend_friends_fullsort(eng, "S001", 10, &rec_full) == SOCIAL_OK);
    assert_rec_equal(&rec_heap, &rec_full);
    TEST_ASSERT(rec_heap.count == 3);
    TEST_ASSERT(strcmp(rec_heap.items[0].student.id, "S005") == 0 && rec_heap.items[0].common_friends == 3);
    TEST_ASSERT(strcmp(rec_heap.items[1].student.id, "S006") == 0 && rec_heap.items[1].common_friends == 2);
    TEST_ASSERT(strcmp(rec_heap.items[2].student.id, "S007") == 0 && rec_heap.items[2].common_friends == 1);
    social_recommend_list_free(&rec_heap);
    social_recommend_list_free(&rec_full);

    /* top_k 截断 & top_k == 0 & 不存在学号校验 */
    TEST_ASSERT(social_recommend_friends_heap(eng, "S001", 2, &rec_heap) == SOCIAL_OK);
    TEST_ASSERT(rec_heap.count == 2);
    TEST_ASSERT(strcmp(rec_heap.items[0].student.id, "S005") == 0);
    TEST_ASSERT(strcmp(rec_heap.items[1].student.id, "S006") == 0);
    social_recommend_list_free(&rec_heap);

    TEST_ASSERT(social_recommend_friends_heap(eng, "S001", 0, &rec_heap) == SOCIAL_OK);
    TEST_ASSERT(rec_heap.count == 0 && rec_heap.items == NULL);
    TEST_ASSERT(social_recommend_friends_heap(eng, "NO_SUCH", 0, &rec_heap) == SOCIAL_ERR_NOT_FOUND);
    TEST_ASSERT(social_recommend_friends_fullsort(eng, "NO_SUCH", 0, &rec_full) == SOCIAL_ERR_NOT_FOUND);

    /* 孤立点无推荐 */
    TEST_ASSERT(social_recommend_friends_heap(eng, "S014", 5, &rec_heap) == SOCIAL_OK);
    TEST_ASSERT(rec_heap.count == 0);
    social_recommend_list_free(&rec_heap);

    /* 回归测试：推荐后重新导入 CSV，stamp_arr 不得残留污染推荐结果 */
    TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, NULL) == SOCIAL_OK);
    TEST_ASSERT(social_recommend_friends_heap(eng, "S001", 10, &rec_heap) == SOCIAL_OK);
    TEST_ASSERT(social_recommend_friends_fullsort(eng, "S001", 10, &rec_full) == SOCIAL_OK);
    assert_rec_equal(&rec_heap, &rec_full);
    TEST_ASSERT(rec_heap.count == 3);
    TEST_ASSERT(strcmp(rec_heap.items[0].student.id, "S005") == 0 && rec_heap.items[0].common_friends == 3);
    social_recommend_list_free(&rec_heap);
    social_recommend_list_free(&rec_full);

    /* 回归测试：social_engine_clear 后重建图再推荐，stamp_arr 不得残留 */
    social_engine_clear(eng);
    {
        SocialStudent a = make_stu("U1", "甲", "M", "CS", 2025);
        SocialStudent b = make_stu("U2", "乙", "M", "CS", 2025);
        SocialStudent c = make_stu("U3", "丙", "F", "CS", 2025);
        TEST_ASSERT(social_add_student(eng, &a) == SOCIAL_OK);
        TEST_ASSERT(social_add_student(eng, &b) == SOCIAL_OK);
        TEST_ASSERT(social_add_student(eng, &c) == SOCIAL_OK);
        TEST_ASSERT(social_add_friendship(eng, "U1", "U2") == SOCIAL_OK);
        TEST_ASSERT(social_add_friendship(eng, "U2", "U3") == SOCIAL_OK);
        TEST_ASSERT(social_recommend_friends_heap(eng, "U1", 5, &rec_heap) == SOCIAL_OK);
        TEST_ASSERT(rec_heap.count == 1 && strcmp(rec_heap.items[0].student.id, "U3") == 0);
        social_recommend_list_free(&rec_heap);
    }

    /* 重新加载 tiny 验证度数与 PageRank 排行榜 */
    TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, NULL) == SOCIAL_OK);
    TEST_ASSERT(social_get_leaderboard(eng, SOCIAL_RANK_BY_DEGREE, 3, &rank) == SOCIAL_OK);
    TEST_ASSERT(rank.count == 3);
    TEST_ASSERT(strcmp(rank.items[0].student.id, "S002") == 0 && rank.items[0].degree == 4);
    TEST_ASSERT(strcmp(rank.items[1].student.id, "S003") == 0 && rank.items[1].degree == 4);
    TEST_ASSERT(strcmp(rank.items[2].student.id, "S005") == 0 && rank.items[2].degree == 4);
    social_rank_list_free(&rank);

    /* PageRank 概率分布总和应严格守恒为 1.0，且按 1e-12 量化键满足严格弱序 */
    TEST_ASSERT(social_get_leaderboard(eng, SOCIAL_RANK_BY_INFLUENCE, 0, &rank) == SOCIAL_OK);
    TEST_ASSERT(rank.count == 14);
    {
        double sum = 0.0;
        for (size_t i = 0; i < rank.count; ++i) {
            TEST_ASSERT(rank.items[i].influence > 0.0);
            sum += rank.items[i].influence;
            if (i > 0) {
                long long prev_key = (long long)(rank.items[i - 1].influence * 1e12 + 0.5);
                long long cur_key = (long long)(rank.items[i].influence * 1e12 + 0.5);
                TEST_ASSERT(prev_key >= cur_key);
                if (prev_key == cur_key) {
                    TEST_ASSERT(strcmp(rank.items[i - 1].student.id, rank.items[i].student.id) < 0);
                }
            }
        }
        TEST_ASSERT(fabs(sum - 1.0) < 1e-9);
    }
    social_rank_list_free(&rank);

    /* 非法 rank_by 参数 */
    TEST_ASSERT(social_get_leaderboard(eng, (SocialRankBy)99, 5, &rank) == SOCIAL_ERR_INVALID_ARG);

    social_engine_destroy(eng);
}

static void test_edge_cases_and_robustness(void) {
    SocialEngine *eng = social_engine_create();
    SocialComponentStats c1 = {0}, c2 = {0};
    SocialRankList rank = {0};
    SocialCommunityResult comm = {0};
    SocialPathResult path = {0};
    SocialTrace trace;

    TEST_ASSERT(eng != NULL);

    /* 1. 空引擎全接口安全调用 */
    TEST_ASSERT(social_analyze_components(eng, &c1) == SOCIAL_OK);
    TEST_ASSERT(social_analyze_components_bfs(eng, &c2) == SOCIAL_OK);
    TEST_ASSERT(c1.component_count == 0 && c1.isolated_count == 0 && c1.largest_component == 0);
    TEST_ASSERT(c2.component_count == 0 && c2.isolated_count == 0 && c2.largest_component == 0);
    social_component_stats_free(&c1);
    social_component_stats_free(&c2);

    TEST_ASSERT(social_get_leaderboard(eng, SOCIAL_RANK_BY_INFLUENCE, 10, &rank) == SOCIAL_OK);
    TEST_ASSERT(rank.count == 0 && rank.items == NULL);

    TEST_ASSERT(social_detect_communities(eng, 10, &comm) == SOCIAL_OK);
    TEST_ASSERT(comm.count == 0 && comm.community_count == 0);
    TEST_ASSERT(social_detect_communities(eng, 0, &comm) == SOCIAL_ERR_INVALID_ARG);

    /* 2. 字段校验：拦截含逗号/换行的 name/major 与带首尾空格的 id */
    {
        SocialStudent bad_name = make_stu("S1", "张,三", "M", "CS", 2025);
        SocialStudent bad_major = make_stu("S2", "李四", "F", "CS\nSE", 2025);
        SocialStudent bad_id_ws = make_stu(" S3", "王五", "M", "CS", 2025);
        SocialStudent ok_s1 = make_stu("S1", "张三", "M", "CS", 2025);
        SocialStudent ok_s2 = make_stu("S2", "李四", "F", "SE", 2025);

        TEST_ASSERT(social_add_student(eng, &bad_name) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_major) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_id_ws) == SOCIAL_ERR_INVALID_ARG);

        TEST_ASSERT(social_add_student(eng, &ok_s1) == SOCIAL_OK);
        TEST_ASSERT(social_add_student(eng, &ok_s2) == SOCIAL_OK);
        TEST_ASSERT(social_update_student(eng, &bad_name) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_friendship(eng, "S1", "S2") == SOCIAL_OK);
    }

    /* 3. 未清零的 SocialTrace 结构体传入 shortest_path / simulate_broadcast 不会崩溃 */
    memset(&trace, 0xA5, sizeof(trace));
    TEST_ASSERT(social_shortest_path(eng, "S1", "S2", &path, &trace) == SOCIAL_OK);
    TEST_ASSERT(path.reachable == 1 && path.hops == 1 && trace.count >= 2);
    social_path_result_free(&path);
    social_trace_free(&trace);

    memset(&trace, 0xA5, sizeof(trace));
    TEST_ASSERT(social_simulate_broadcast(eng, "S1", 2, 1.0, 42u, &trace) == SOCIAL_OK);
    TEST_ASSERT(trace.count == 1);
    social_trace_free(&trace);

    /* 4. NaN 传播概率被严格拒绝 */
    {
        double nan_val = strtod("nan", NULL);
        memset(&trace, 0xA5, sizeof(trace));
        TEST_ASSERT(social_simulate_broadcast(eng, "S1", 2, nan_val, 1u, &trace) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(trace.steps == NULL && trace.count == 0);
    }

    /* 5. 全部学生删除后的全墓碑引擎 */
    TEST_ASSERT(social_remove_student(eng, "S1") == SOCIAL_OK);
    TEST_ASSERT(social_remove_student(eng, "S2") == SOCIAL_OK);
    TEST_ASSERT(social_analyze_components(eng, &c1) == SOCIAL_OK);
    TEST_ASSERT(social_analyze_components_bfs(eng, &c2) == SOCIAL_OK);
    TEST_ASSERT(c1.component_count == 0 && c2.component_count == 0);
    social_component_stats_free(&c1);
    social_component_stats_free(&c2);
    TEST_ASSERT(social_get_leaderboard(eng, SOCIAL_RANK_BY_DEGREE, 5, &rank) == SOCIAL_OK);
    TEST_ASSERT(rank.count == 0);
    TEST_ASSERT(social_detect_communities(eng, 10, &comm) == SOCIAL_OK);
    TEST_ASSERT(comm.count == 0);

    /* 6. CSV 超长行与超长学号容错测试 */
    {
        const char *long_stu = "tmp_long_students.csv";
        const char *long_edge = "tmp_long_edges.csv";
        SocialImportReport rep;
        FILE *fs = fopen(long_stu, "wb");
        FILE *fe = fopen(long_edge, "wb");
        TEST_ASSERT(fs != NULL && fe != NULL);

        fprintf(fs, "id,name,gender,major,grade\n");
        /* 写入一行超过 1200 字节的超长坏行 */
        fprintf(fs, "BADLONG,");
        for (int i = 0; i < 1200; ++i) fputc('A', fs);
        fprintf(fs, ",M,CS,2026\n");
        /* 写入一个超过 31 字节的超长学号（不应静默截断） */
        fprintf(fs, "12345678901234567890123456789012345,TooLongId,M,CS,2026\n");
        /* 写入正常学生 */
        fprintf(fs, "OK01,正常甲,M,计算机类,2026\n");
        fprintf(fs, "OK02,正常乙,F,软件工程,2025\n");
        fclose(fs);

        fprintf(fe, "u_id,v_id\n");
        fprintf(fe, "OK01,OK02\n");
        fclose(fe);

        TEST_ASSERT(social_import_csv(eng, long_stu, long_edge, &rep) == SOCIAL_OK);
        TEST_ASSERT(rep.students_loaded == 2);
        TEST_ASSERT(rep.students_skipped == 2);
        TEST_ASSERT(rep.edges_loaded == 1);

        remove(long_stu);
        remove(long_edge);
    }

    social_engine_destroy(eng);
}

int main(void) {
    test_tiny_recommend_and_leaderboard();
    printf("[test_core_bc] recommend, leaderboard & stamp-reset regression tests PASSED\n");

    test_edge_cases_and_robustness();
    printf("[test_core_bc] edge-case & CSV/API robustness tests PASSED\n");
    return 0;
}
