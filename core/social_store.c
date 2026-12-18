#include "social_internal.h"

/* TODO(成员 A): 实现学生与好友关系 CRUD、哈希查找 vs 顺序查找对比基线 */

SocialStatus social_add_student(SocialEngine *engine, const SocialStudent *stu) {
    (void)engine;
    (void)stu;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_update_student(SocialEngine *engine, const SocialStudent *stu) {
    (void)engine;
    (void)stu;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_remove_student(SocialEngine *engine, const char *student_id) {
    (void)engine;
    (void)student_id;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_get_student(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudent *out_stu
) {
    (void)engine;
    (void)student_id;
    (void)out_stu;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_get_student_linear(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudent *out_stu
) {
    (void)engine;
    (void)student_id;
    (void)out_stu;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_search_students(
    const SocialEngine *engine,
    const char *keyword,
    SocialStudentList *out_list
) {
    (void)engine;
    (void)keyword;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_list_students(
    const SocialEngine *engine,
    size_t offset,
    size_t limit,
    SocialStudentList *out_list
) {
    (void)engine;
    (void)offset;
    (void)limit;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_add_friendship(
    SocialEngine *engine,
    const char *id_a,
    const char *id_b
) {
    (void)engine;
    (void)id_a;
    (void)id_b;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_remove_friendship(
    SocialEngine *engine,
    const char *id_a,
    const char *id_b
) {
    (void)engine;
    (void)id_a;
    (void)id_b;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_has_friendship(
    const SocialEngine *engine,
    const char *id_a,
    const char *id_b,
    int *out_connected
) {
    (void)engine;
    (void)id_a;
    (void)id_b;
    (void)out_connected;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_list_edges(
    const SocialEngine *engine,
    SocialEdgeList *out_list
) {
    (void)engine;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}
