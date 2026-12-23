#include "social_api.h"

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

static void assert_valid_utf8(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    while (*p != '\0') {
        if (*p < 0x80u) {
            ++p;
        } else if ((*p & 0xE0u) == 0xC0u) {
            TEST_ASSERT((p[1] & 0xC0u) == 0x80u);
            p += 2;
        } else if ((*p & 0xF0u) == 0xE0u) {
            TEST_ASSERT((p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u);
            p += 3;
        } else if ((*p & 0xF8u) == 0xF0u) {
            TEST_ASSERT((p[1] & 0xC0u) == 0x80u &&
                        (p[2] & 0xC0u) == 0x80u &&
                        (p[3] & 0xC0u) == 0x80u);
            p += 4;
        } else {
            TEST_ASSERT(0 && "Invalid UTF-8 lead byte");
        }
    }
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

static void test_store_crud_and_search(void) {
    SocialEngine *eng = social_engine_create();
    TEST_ASSERT(eng != NULL);

    /* 1. 新增学生 + 重复/非法学号拦截 */
    SocialStudent s1 = make_stu("26281001", "崔文博", "M", "计算机类", 2026);
    SocialStudent s2 = make_stu("25281002", "余博文", "M", "软件工程", 2025);
    SocialStudent s3 = make_stu("25281001", "韩芳", "F", "计算机科学与技术", 2025);
    SocialStudent bad = make_stu("bad,id", "非法", "M", "计算机类", 2026);

    TEST_ASSERT(social_add_student(eng, &s1) == SOCIAL_OK);
    TEST_ASSERT(social_add_student(eng, &s1) == SOCIAL_ERR_DUPLICATE);
    TEST_ASSERT(social_add_student(eng, &bad) == SOCIAL_ERR_INVALID_ARG);
    {
        SocialStudent bad_empty_name = make_stu("26289901", "", "M", "计算机类", 2026);
        SocialStudent bad_ws_name = make_stu("26289902", "   ", "M", "计算机类", 2026);
        SocialStudent bad_empty_gender = make_stu("26289903", "测试", "", "计算机类", 2026);
        SocialStudent bad_empty_major = make_stu("26289904", "测试", "M", "", 2026);
        SocialStudent bad_neg_grade = make_stu("26289905", "测试", "M", "计算机类", -1);
        SocialStudent bad_zero_grade = make_stu("26289906", "测试", "M", "计算机类", 0);
        SocialStudent bad_huge_grade = make_stu("26289907", "测试", "M", "计算机类", 999999);
        TEST_ASSERT(social_add_student(eng, &bad_empty_name) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_ws_name) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_empty_gender) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_empty_major) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_neg_grade) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_zero_grade) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_add_student(eng, &bad_huge_grade) == SOCIAL_ERR_INVALID_ARG);
    }
    TEST_ASSERT(social_add_student(eng, &s2) == SOCIAL_OK);
    TEST_ASSERT(social_add_student(eng, &s3) == SOCIAL_OK);

    size_t stu_cnt = 0, edge_cnt = 0;
    TEST_ASSERT(social_engine_stats(eng, &stu_cnt, &edge_cnt) == SOCIAL_OK);
    TEST_ASSERT(stu_cnt == 3 && edge_cnt == 0);

    /* 2. 好友关系增删查 + 自环/重边/不存在拦截 */
    TEST_ASSERT(social_add_friendship(eng, "26281001", "26281001") == SOCIAL_ERR_SELF_LOOP);
    TEST_ASSERT(social_add_friendship(eng, "26281001", "99999999") == SOCIAL_ERR_NOT_FOUND);
    TEST_ASSERT(social_add_friendship(eng, "26281001", "25281002") == SOCIAL_OK);
    TEST_ASSERT(social_add_friendship(eng, "25281002", "26281001") == SOCIAL_ERR_DUPLICATE);
    TEST_ASSERT(social_add_friendship(eng, "26281001", "25281001") == SOCIAL_OK);

    int conn = 0;
    TEST_ASSERT(social_has_friendship(eng, "26281001", "25281002", &conn) == SOCIAL_OK && conn == 1);
    TEST_ASSERT(social_has_friendship(eng, "25281002", "25281001", &conn) == SOCIAL_OK && conn == 0);

    /* 3. 哈希查找 vs 线性扫描结果一致 + degree 自动填充 */
    SocialStudent out_hash, out_lin;
    TEST_ASSERT(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK);
    TEST_ASSERT(social_get_student_linear(eng, "26281001", &out_lin) == SOCIAL_OK);
    TEST_ASSERT(strcmp(out_hash.name, out_lin.name) == 0);
    TEST_ASSERT(out_hash.degree == 2 && out_lin.degree == 2);
    TEST_ASSERT(social_get_student_linear(eng, "nonexistent", &out_lin) == SOCIAL_ERR_NOT_FOUND);

    /* 4. 更新学生信息不破坏原有好友关系，且同样拦截非法字段与越界年级 */
    {
        SocialStudent bad_upd_grade = make_stu("26281001", "崔文博", "M", "人工智能", -2026);
        SocialStudent bad_upd_name = make_stu("26281001", "", "M", "人工智能", 2026);
        TEST_ASSERT(social_update_student(eng, &bad_upd_grade) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_update_student(eng, &bad_upd_name) == SOCIAL_ERR_INVALID_ARG);
    }
    SocialStudent s1_mod = make_stu("26281001", "崔文博", "M", "人工智能", 2026);
    TEST_ASSERT(social_update_student(eng, &s1_mod) == SOCIAL_OK);
    TEST_ASSERT(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK);
    TEST_ASSERT(strcmp(out_hash.major, "人工智能") == 0 && out_hash.degree == 2);

    /* 5. 关键词搜索与分页列出 */
    SocialStudentList list = {0};
    TEST_ASSERT(social_search_students(eng, "文", &list) == SOCIAL_OK);
    TEST_ASSERT(list.count == 2);
    TEST_ASSERT(strcmp(list.items[0].id, "25281002") == 0); /* 按 id 升序 */
    TEST_ASSERT(strcmp(list.items[1].id, "26281001") == 0);
    social_student_list_free(&list);

    TEST_ASSERT(social_list_students(eng, 1, 2, &list) == SOCIAL_OK);
    TEST_ASSERT(list.count == 2);
    social_student_list_free(&list);

    SocialEdgeList edges = {0};
    TEST_ASSERT(social_list_edges(eng, &edges) == SOCIAL_OK);
    TEST_ASSERT(edges.count == 2);
    social_edge_list_free(&edges);

    /* 6. 墓碑删除学生后：关联边自动清理、邻居度数归零、同 ID 允许重新添加 */
    TEST_ASSERT(social_remove_student(eng, "26281001") == SOCIAL_OK);
    TEST_ASSERT(social_remove_student(eng, "26281001") == SOCIAL_ERR_NOT_FOUND);
    TEST_ASSERT(social_engine_stats(eng, &stu_cnt, &edge_cnt) == SOCIAL_OK);
    TEST_ASSERT(stu_cnt == 2 && edge_cnt == 0);
    TEST_ASSERT(social_get_student(eng, "25281002", &out_hash) == SOCIAL_OK && out_hash.degree == 0);
    TEST_ASSERT(social_get_student_linear(eng, "26281001", &out_lin) == SOCIAL_ERR_NOT_FOUND);

    /* 删掉后重新加入该学号应成功（复用墓碑槽位且不破坏既有顶点关系） */
    TEST_ASSERT(social_add_student(eng, &s1) == SOCIAL_OK);
    TEST_ASSERT(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK && out_hash.degree == 0);

    /* 7. 高频增删压力测试：验证墓碑槽位 free-list 复用后增删查、好友边与推荐均稳定 */
    TEST_ASSERT(social_add_friendship(eng, "25281002", "25281001") == SOCIAL_OK);
    for (int round = 0; round < 30; ++round) {
        char id_buf[32];
        for (int i = 0; i < 40; ++i) {
            snprintf(id_buf, sizeof(id_buf), "CYC_%d_%d", round, i);
            SocialStudent tmp = make_stu(id_buf, "循环测试", "M", "软件工程", 2025);
            TEST_ASSERT(social_add_student(eng, &tmp) == SOCIAL_OK);
            TEST_ASSERT(social_add_friendship(eng, id_buf, "26281001") == SOCIAL_OK);
        }
        for (int i = 0; i < 40; ++i) {
            snprintf(id_buf, sizeof(id_buf), "CYC_%d_%d", round, i);
            TEST_ASSERT(social_remove_student(eng, id_buf) == SOCIAL_OK);
        }
    }
    TEST_ASSERT(social_engine_stats(eng, &stu_cnt, &edge_cnt) == SOCIAL_OK);
    TEST_ASSERT(stu_cnt == 3 && edge_cnt == 1);
    TEST_ASSERT(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK && out_hash.degree == 0);
    TEST_ASSERT(social_get_student(eng, "25281002", &out_hash) == SOCIAL_OK && out_hash.degree == 1);

    social_engine_destroy(eng);
}

#ifndef SOCIAL_DATA_DIR
#define SOCIAL_DATA_DIR "data"
#endif

static void make_data_path(char *buf, size_t cap, const char *filename) {
    snprintf(buf, cap, "%s/%s", SOCIAL_DATA_DIR, filename);
}

static void test_csv_datasets_and_roundtrip(void) {
    char stu_path[256];
    char edge_path[256];
    SocialImportReport rep;
    size_t n_stu = 0, n_edge = 0;
    SocialStudent s;

    SocialEngine *eng = social_engine_create();
    TEST_ASSERT(eng != NULL);

    /* 1. 验证 tiny 黄金数据集 */
    make_data_path(stu_path, sizeof(stu_path), "students_tiny.csv");
    make_data_path(edge_path, sizeof(edge_path), "edges_tiny.csv");
    TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, &rep) == SOCIAL_OK);
    TEST_ASSERT(rep.students_loaded == 14 && rep.edges_loaded == 17);
    TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
    TEST_ASSERT(n_stu == 14 && n_edge == 17);
    TEST_ASSERT(social_get_student(eng, "S001", &s) == SOCIAL_OK && s.degree == 3);
    TEST_ASSERT(social_get_student(eng, "S014", &s) == SOCIAL_OK && s.degree == 0);

    /* 2. 验证 500 人标准数据集与 CONTRACT.md 真值一致 */
    make_data_path(stu_path, sizeof(stu_path), "students_500.csv");
    make_data_path(edge_path, sizeof(edge_path), "edges_500.csv");
    TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, &rep) == SOCIAL_OK);
    TEST_ASSERT(rep.students_loaded == 500 && rep.edges_loaded == 3800);
    TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
    TEST_ASSERT(n_stu == 500 && n_edge == 3800);
    TEST_ASSERT(social_get_student(eng, "23241008", &s) == SOCIAL_OK && s.degree == 47);
    TEST_ASSERT(social_get_student(eng, "23252001", &s) == SOCIAL_OK && s.degree == 0);

    /* 3. 事务安全验证：导入不存在的文件不会破坏当前 500 人数据 */
    TEST_ASSERT(social_import_csv(eng, "no_such_stu.csv", edge_path, NULL) == SOCIAL_ERR_IO);
    TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
    TEST_ASSERT(n_stu == 500 && n_edge == 3800);

    /* 4. 导出再重新导入无损往返验证 */
    const char *tmp_stu = "tmp_roundtrip_students.csv";
    const char *tmp_edge = "tmp_roundtrip_edges.csv";
    TEST_ASSERT(social_export_csv(eng, tmp_stu, tmp_edge) == SOCIAL_OK);

    SocialEngine *eng2 = social_engine_create();
    TEST_ASSERT(eng2 != NULL);
    TEST_ASSERT(social_import_csv(eng2, tmp_stu, tmp_edge, &rep) == SOCIAL_OK);
    TEST_ASSERT(rep.students_loaded == 500 && rep.edges_loaded == 3800);
    TEST_ASSERT(social_get_student(eng2, "23241008", &s) == SOCIAL_OK && s.degree == 47);
    social_engine_destroy(eng2);
    remove(tmp_stu);
    remove(tmp_edge);

    /* 5. 验证 5000 人大规模数据集与 CONTRACT.md 真值一致 */
    make_data_path(stu_path, sizeof(stu_path), "students_5000.csv");
    make_data_path(edge_path, sizeof(edge_path), "edges_5000.csv");
    TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, &rep) == SOCIAL_OK);
    TEST_ASSERT(rep.students_loaded == 5000 && rep.edges_loaded == 40000);
    TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
    TEST_ASSERT(n_stu == 5000 && n_edge == 40000);
    TEST_ASSERT(social_get_student(eng, "23261048", &s) == SOCIAL_OK && s.degree == 72);
    TEST_ASSERT(social_get_student(eng, "23262033", &s) == SOCIAL_OK && s.degree == 0);

    /* 6. 脏数据容错验证：BOM、空行、重学号、坏列、自环、重边、悬空边 */
    const char *dirty_stu = "tmp_dirty_students.csv";
    const char *dirty_edge = "tmp_dirty_edges.csv";
    FILE *fs = fopen(dirty_stu, "wb");
    TEST_ASSERT(fs != NULL);
    fprintf(fs, "\xEF\xBB\xBFid,name,gender,major,grade\r\n");
    fprintf(fs, "\r\n");
    fprintf(fs, "A01,张三,M,计算机类,2026\r\n");
    fprintf(fs, "A02,李四,F,软件工程,2025\r\n");
    fprintf(fs, "A01,重复,M,计算机类,2026\r\n");
    fprintf(fs, "A03,坏年级,M,计算机类,not_a_number\r\n");
    fprintf(fs, "A04,越界零年级,M,计算机类,0\r\n");
    fprintf(fs, "A05,越界大年级,M,计算机类,999999\r\n");
    fprintf(fs, "A06,,M,计算机类,2026\r\n");
    fclose(fs);

    FILE *fe = fopen(dirty_edge, "wb");
    TEST_ASSERT(fe != NULL);
    fprintf(fe, "u_id,v_id\n");
    fprintf(fe, "A01,A02\n");
    fprintf(fe, "A02,A01\n");   /* 重复边 */
    fprintf(fe, "A01,A01\n");   /* 自环 */
    fprintf(fe, "A01,GHOST\n"); /* 悬空边 */
    fclose(fe);

    TEST_ASSERT(social_import_csv(eng, dirty_stu, dirty_edge, &rep) == SOCIAL_OK);
    TEST_ASSERT(rep.students_loaded == 2 && rep.students_skipped == 5);
    TEST_ASSERT(rep.edges_loaded == 1);
    TEST_ASSERT(rep.edges_skipped_duplicate == 1);
    TEST_ASSERT(rep.edges_skipped_self_loop == 1);
    TEST_ASSERT(rep.edges_skipped_dangling == 1);
    remove(dirty_stu);
    remove(dirty_edge);

    /* 7. UTF-8 安全截断测试：超长中文字段不可从字符中间劈裂 */
    {
        const char *utf8_stu = "tmp_utf8_students.csv";
        const char *utf8_edge = "tmp_utf8_edges.csv";
        FILE *fu = fopen(utf8_stu, "wb");
        FILE *fe2 = fopen(utf8_edge, "wb");
        TEST_ASSERT(fu != NULL && fe2 != NULL);

        fprintf(fu, "id,name,gender,major,grade\n");
        /* "A" + 25 个 "中"(75字节) = 76 字节，截断到 63 字节上限时应落在 1 + 20*3 = 61 字节 */
        fprintf(fu, "U_UTF8,A");
        for (int i = 0; i < 25; ++i) fprintf(fu, "\xE4\xB8\xAD");
        /* "A" + 6 个 "男"(18字节) = 19 字节，截断到 15 字节上限时应落在 1 + 4*3 = 13 字节 */
        fprintf(fu, ",A");
        for (int i = 0; i < 6; ++i) fprintf(fu, "\xE7\x94\xB7");
        fprintf(fu, ",A");
        for (int i = 0; i < 25; ++i) fprintf(fu, "\xE8\xAE\xA1");
        fprintf(fu, ",2025\n");
        fclose(fu);

        fprintf(fe2, "u_id,v_id\n");
        fclose(fe2);

        TEST_ASSERT(social_import_csv(eng, utf8_stu, utf8_edge, &rep) == SOCIAL_OK);
        TEST_ASSERT(rep.students_loaded == 1);
        TEST_ASSERT(social_get_student(eng, "U_UTF8", &s) == SOCIAL_OK);
        TEST_ASSERT(strlen(s.name) == 61);
        TEST_ASSERT(strlen(s.gender) == 13);
        TEST_ASSERT(strlen(s.major) == 61);
        assert_valid_utf8(s.name);
        assert_valid_utf8(s.gender);
        assert_valid_utf8(s.major);

        remove(utf8_stu);
        remove(utf8_edge);
    }

    /* 8. 导入导出安全防护：同路径、表头错位、全坏行、非法 UTF-8、导出失败不破坏原文件 */
    {
        TEST_ASSERT(social_import_csv(eng, stu_path, edge_path, &rep) == SOCIAL_OK);
        TEST_ASSERT(rep.students_loaded == 5000 && rep.edges_loaded == 40000);

        /* 8.1 同路径导入/导出必须拒绝 */
        TEST_ASSERT(social_import_csv(eng, stu_path, stu_path, NULL) == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_export_csv(eng, "same_out.csv", "same_out.csv") == SOCIAL_ERR_INVALID_ARG);
        TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
        TEST_ASSERT(n_stu == 5000 && n_edge == 40000);

        /* 8.2 学生表与边表互换/表头错位必须拒绝且不清空现有数据 */
        TEST_ASSERT(social_import_csv(eng, edge_path, stu_path, NULL) == SOCIAL_ERR_FORMAT);
        TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
        TEST_ASSERT(n_stu == 5000 && n_edge == 40000);

        /* 8.3 学生表全坏行（0 条加载、>0 跳过）必须拒绝且保留原数据 */
        const char *allbad_stu = "tmp_allbad_students.csv";
        const char *allbad_edge = "tmp_allbad_edges.csv";
        FILE *fb = fopen(allbad_stu, "wb");
        FILE *fbe = fopen(allbad_edge, "wb");
        TEST_ASSERT(fb != NULL && fbe != NULL);
        fprintf(fb, "id,name,gender,major,grade\n");
        fprintf(fb, "BAD1,,M,CS,2025\n");
        fprintf(fb, "BAD2,李四,F,CS,1800\n");
        fclose(fb);
        fprintf(fbe, "u_id,v_id\n");
        fclose(fbe);
        TEST_ASSERT(social_import_csv(eng, allbad_stu, allbad_edge, NULL) == SOCIAL_ERR_FORMAT);
        TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
        TEST_ASSERT(n_stu == 5000 && n_edge == 40000);
        remove(allbad_stu);
        remove(allbad_edge);

        /* 8.4 非法 UTF-8（模拟 GBK 字节）必须拒绝且保留原数据 */
        const char *gbk_stu = "tmp_gbk_students.csv";
        const char *gbk_edge = "tmp_gbk_edges.csv";
        FILE *fg = fopen(gbk_stu, "wb");
        FILE *fge = fopen(gbk_edge, "wb");
        TEST_ASSERT(fg != NULL && fge != NULL);
        fprintf(fg, "id,name,gender,major,grade\n");
        fprintf(fg, "G01,\xD5\xC5\xC8\xFD,M,CS,2025\n");
        fclose(fg);
        fprintf(fge, "u_id,v_id\n");
        fclose(fge);
        TEST_ASSERT(social_import_csv(eng, gbk_stu, gbk_edge, NULL) == SOCIAL_ERR_FORMAT);
        TEST_ASSERT(social_engine_stats(eng, &n_stu, &n_edge) == SOCIAL_OK);
        TEST_ASSERT(n_stu == 5000 && n_edge == 40000);
        remove(gbk_stu);
        remove(gbk_edge);

        /* 8.5 原子导出失败时绝不截断/毁坏已有的学生 CSV 文件 */
        const char *keep_stu = "tmp_keep_existing.csv";
        FILE *fk = fopen(keep_stu, "wb");
        TEST_ASSERT(fk != NULL);
        fprintf(fk, "KEEP_ORIGINAL_CONTENT\n");
        fclose(fk);
        TEST_ASSERT(
            social_export_csv(eng, keep_stu, "no_such_dir_xyz/edges.csv") == SOCIAL_ERR_IO
        );
        char verify_buf[64] = {0};
        FILE *fr = fopen(keep_stu, "rb");
        TEST_ASSERT(fr != NULL);
        size_t nread = fread(verify_buf, 1, sizeof(verify_buf) - 1, fr);
        fclose(fr);
        TEST_ASSERT(nread > 0 && strcmp(verify_buf, "KEEP_ORIGINAL_CONTENT\n") == 0);
        remove(keep_stu);
    }

    social_engine_destroy(eng);
}

int main(void) {
    test_store_crud_and_search();
    printf("[test_store_a] SocialStore CRUD tests PASSED (Step A3)\n");

    test_csv_datasets_and_roundtrip();
    printf("[test_store_a] CSV import/export & 500/5000 tests PASSED (Step A4)\n");
    return 0;
}
