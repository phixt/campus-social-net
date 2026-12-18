#include "social_api.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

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
    assert(eng != NULL);

    /* 1. 新增学生 + 重复/非法学号拦截 */
    SocialStudent s1 = make_stu("26281001", "崔文博", "M", "计算机类", 2026);
    SocialStudent s2 = make_stu("25281002", "余博文", "M", "软件工程", 2025);
    SocialStudent s3 = make_stu("25281001", "韩芳", "F", "计算机科学与技术", 2025);
    SocialStudent bad = make_stu("bad,id", "非法", "M", "计算机类", 2026);

    assert(social_add_student(eng, &s1) == SOCIAL_OK);
    assert(social_add_student(eng, &s1) == SOCIAL_ERR_DUPLICATE);
    assert(social_add_student(eng, &bad) == SOCIAL_ERR_INVALID_ARG);
    assert(social_add_student(eng, &s2) == SOCIAL_OK);
    assert(social_add_student(eng, &s3) == SOCIAL_OK);

    size_t stu_cnt = 0, edge_cnt = 0;
    assert(social_engine_stats(eng, &stu_cnt, &edge_cnt) == SOCIAL_OK);
    assert(stu_cnt == 3 && edge_cnt == 0);

    /* 2. 好友关系增删查 + 自环/重边/不存在拦截 */
    assert(social_add_friendship(eng, "26281001", "26281001") == SOCIAL_ERR_SELF_LOOP);
    assert(social_add_friendship(eng, "26281001", "99999999") == SOCIAL_ERR_NOT_FOUND);
    assert(social_add_friendship(eng, "26281001", "25281002") == SOCIAL_OK);
    assert(social_add_friendship(eng, "25281002", "26281001") == SOCIAL_ERR_DUPLICATE);
    assert(social_add_friendship(eng, "26281001", "25281001") == SOCIAL_OK);

    int conn = 0;
    assert(social_has_friendship(eng, "26281001", "25281002", &conn) == SOCIAL_OK && conn == 1);
    assert(social_has_friendship(eng, "25281002", "25281001", &conn) == SOCIAL_OK && conn == 0);

    /* 3. 哈希查找 vs 线性扫描结果一致 + degree 自动填充 */
    SocialStudent out_hash, out_lin;
    assert(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK);
    assert(social_get_student_linear(eng, "26281001", &out_lin) == SOCIAL_OK);
    assert(strcmp(out_hash.name, out_lin.name) == 0);
    assert(out_hash.degree == 2 && out_lin.degree == 2);
    assert(social_get_student_linear(eng, "nonexistent", &out_lin) == SOCIAL_ERR_NOT_FOUND);

    /* 4. 更新学生信息不破坏原有好友关系 */
    SocialStudent s1_mod = make_stu("26281001", "崔文博", "M", "人工智能", 2026);
    assert(social_update_student(eng, &s1_mod) == SOCIAL_OK);
    assert(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK);
    assert(strcmp(out_hash.major, "人工智能") == 0 && out_hash.degree == 2);

    /* 5. 关键词搜索与分页列出 */
    SocialStudentList list = {0};
    assert(social_search_students(eng, "文", &list) == SOCIAL_OK);
    assert(list.count == 2);
    assert(strcmp(list.items[0].id, "25281002") == 0); /* 按 id 升序 */
    assert(strcmp(list.items[1].id, "26281001") == 0);
    social_student_list_free(&list);

    assert(social_list_students(eng, 1, 2, &list) == SOCIAL_OK);
    assert(list.count == 2);
    social_student_list_free(&list);

    SocialEdgeList edges = {0};
    assert(social_list_edges(eng, &edges) == SOCIAL_OK);
    assert(edges.count == 2);
    social_edge_list_free(&edges);

    /* 6. 墓碑删除学生后：关联边自动清理、邻居度数归零、同 ID 允许重新添加 */
    assert(social_remove_student(eng, "26281001") == SOCIAL_OK);
    assert(social_remove_student(eng, "26281001") == SOCIAL_ERR_NOT_FOUND);
    assert(social_engine_stats(eng, &stu_cnt, &edge_cnt) == SOCIAL_OK);
    assert(stu_cnt == 2 && edge_cnt == 0);
    assert(social_get_student(eng, "25281002", &out_hash) == SOCIAL_OK && out_hash.degree == 0);
    assert(social_get_student_linear(eng, "26281001", &out_lin) == SOCIAL_ERR_NOT_FOUND);

    /* 删掉后重新加入该学号应成功（新槽位） */
    assert(social_add_student(eng, &s1) == SOCIAL_OK);
    assert(social_get_student(eng, "26281001", &out_hash) == SOCIAL_OK && out_hash.degree == 0);

    social_engine_destroy(eng);
}

int main(void) {
    test_store_crud_and_search();
    printf("[test_store_a] SocialStore CRUD tests PASSED (Step A3)\n");
    return 0;
}
