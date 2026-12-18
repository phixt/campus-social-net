#include "social_internal.h"
#include "binary_heap.h"

/* TODO(成员 C): 实现小根堆 Top-K 共同好友推荐（禁用全表排序）、全排序对比基线、度数/影响力排行榜 */

SocialStatus social_recommend_friends_heap(
    SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
) {
    (void)engine;
    (void)student_id;
    (void)top_k;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_recommend_friends_fullsort(
    const SocialEngine *engine,
    const char *student_id,
    size_t top_k,
    SocialRecommendList *out_list
) {
    (void)engine;
    (void)student_id;
    (void)top_k;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_get_leaderboard(
    const SocialEngine *engine,
    SocialRankBy rank_by,
    size_t top_k,
    SocialRankList *out_list
) {
    (void)engine;
    (void)rank_by;
    (void)top_k;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}
