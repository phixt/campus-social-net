#include "social_internal.h"
#include "queue.h"

/* TODO(成员 B): 实现 1/2 度好友、Ego 子图、BFS 最短链(+Trace)、并查集连通分量/孤立点、BFS 校验及选做扩展 */

SocialStatus social_get_friends(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudentList *out_list
) {
    (void)engine;
    (void)student_id;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_get_second_degree_friends(
    const SocialEngine *engine,
    const char *student_id,
    SocialStudentList *out_list
) {
    (void)engine;
    (void)student_id;
    (void)out_list;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_get_ego_graph(
    const SocialEngine *engine,
    const char *center_id,
    int max_hops,
    SocialStudentList *out_nodes,
    SocialEdgeList *out_edges
) {
    (void)engine;
    (void)center_id;
    (void)max_hops;
    (void)out_nodes;
    (void)out_edges;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_shortest_path(
    const SocialEngine *engine,
    const char *src_id,
    const char *dst_id,
    SocialPathResult *out_path,
    SocialTrace *opt_trace
) {
    (void)engine;
    (void)src_id;
    (void)dst_id;
    (void)out_path;
    (void)opt_trace;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_analyze_components(
    SocialEngine *engine,
    SocialComponentStats *out_stats
) {
    (void)engine;
    (void)out_stats;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_analyze_components_bfs(
    const SocialEngine *engine,
    SocialComponentStats *out_stats
) {
    (void)engine;
    (void)out_stats;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_simulate_broadcast(
    const SocialEngine *engine,
    const char *src_id,
    int max_steps,
    double spread_prob,
    unsigned int seed,
    SocialTrace *out_trace
) {
    (void)engine;
    (void)src_id;
    (void)max_steps;
    (void)spread_prob;
    (void)seed;
    (void)out_trace;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_detect_communities(
    const SocialEngine *engine,
    int max_iters,
    SocialCommunityResult *out_res
) {
    (void)engine;
    (void)max_iters;
    (void)out_res;
    return SOCIAL_ERR_NOT_IMPL;
}
