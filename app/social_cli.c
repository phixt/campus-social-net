#include "social_api.h"

#include <stdio.h>

/* TODO(成员 B): 完善控制台交互菜单与非交互命令行子命令（便于自动化对拍测试） */

int main(int argc, char **argv) {
    (void)argc;
    (void)argv;

    SocialEngine *engine = social_engine_create();
    if (!engine) {
        fprintf(stderr, "Failed to initialize SocialEngine.\n");
        return 1;
    }

    size_t students = 0;
    size_t edges = 0;
    social_engine_stats(engine, &students, &edges);

    printf("Campus Social Network CLI (skeleton ready)\n");
    printf("Loaded students: %lu, edges: %lu\n",
           (unsigned long)students,
           (unsigned long)edges);

    social_engine_destroy(engine);
    return 0;
}
