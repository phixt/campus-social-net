#include "social_api.h"

#include <stdio.h>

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

/*
 * TODO(成员 C 主导，成员 A/B 配合):
 * 在 data/students_500.csv + edges_500.csv 与 students_5000.csv + edges_5000.csv 上运行对比测试：
 *   1. 查找对比：social_get_student (哈希表 O(1)) vs social_get_student_linear (线性扫描 O(V))
 *   2. 推荐对比：social_recommend_friends_heap (小根堆 Top-K) vs social_recommend_friends_fullsort (全排序)
 *   3. 连通分量：social_analyze_components (并查集) vs social_analyze_components_bfs (BFS)
 */
int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    double t0 = now_ms();
    SocialEngine *engine = social_engine_create();
    if (!engine) {
        fprintf(stderr, "Failed to initialize SocialEngine.\n");
        return 1;
    }
    double t1 = now_ms();

    printf("Campus Social Network Benchmark Harness (skeleton ready)\n");
    printf("Engine init time: %.4f ms\n", t1 - t0);

    social_engine_destroy(engine);
    return 0;
}
