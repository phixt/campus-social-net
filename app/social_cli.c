#include "social_api.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==========================================================================
 * 成员 B：social_cli —— 交互菜单 + 非交互子命令 / 批处理模式。
 * 只通过 social_api.h 的公共 API 工作，不实现任何课内算法。
 * ========================================================================== */

static SocialEngine *g_engine = NULL;
static int g_json = 0;

static void json_string(const char *s) {
    const unsigned char *p = (const unsigned char *)s;
    putchar('"');
    for (; p && *p; ++p) {
        switch (*p) {
            case '"': fputs("\\\"", stdout); break;
            case '\\': fputs("\\\\", stdout); break;
            case '\n': fputs("\\n", stdout); break;
            case '\r': fputs("\\r", stdout); break;
            case '\t': fputs("\\t", stdout); break;
            default:
                if (*p < 0x20) printf("\\u%04x", (unsigned)*p);
                else putchar(*p);
                break;
        }
    }
    putchar('"');
}

static void print_student_obj(const SocialStudent *s) {
    printf("{\"id\":"); json_string(s->id);
    printf(",\"name\":"); json_string(s->name);
    printf(",\"gender\":"); json_string(s->gender);
    printf(",\"major\":"); json_string(s->major);
    printf(",\"grade\":%d,\"degree\":%d}", s->grade, s->degree);
}

static void print_student_array(const SocialStudent *items, size_t n) {
    putchar('[');
    for (size_t i = 0; i < n; ++i) {
        if (i) putchar(',');
        print_student_obj(&items[i]);
    }
    putchar(']');
}

static int parse_int_arg(const char *s, int *out) {
    char *end = NULL;
    long v;
    if (!s || !*s) return 0;
    errno = 0;
    v = strtol(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0') return 0;
    if (v < INT_MIN || v > INT_MAX) return 0;
    *out = (int)v;
    return 1;
}

static int parse_uint_arg(const char *s, unsigned int *out) {
    char *end = NULL;
    unsigned long v;
    if (!s || !*s || s[0] == '-') return 0;
    errno = 0;
    v = strtoul(s, &end, 10);
    if (errno == ERANGE || end == s || *end != '\0') return 0;
    if (v > UINT_MAX) return 0;
    *out = (unsigned int)v;
    return 1;
}

static void print_status_error(SocialStatus st) {
    fprintf(stderr, "error: %s (%d)\n", social_status_str(st), (int)st);
}

static void print_ok(void) {
    if (g_json) puts("{\"ok\":true}");
    else puts("ok");
}

static void print_components_obj(const SocialComponentStats *s) {
    printf("{\"component_count\":%lu,\"isolated_count\":%lu,\"largest_component\":%lu,\"component_sizes\":[",
           (unsigned long)s->component_count, (unsigned long)s->isolated_count,
           (unsigned long)s->largest_component);
    for (size_t i = 0; i < s->component_sizes_len; ++i) {
        if (i) putchar(',');
        printf("%lu", (unsigned long)s->component_sizes[i]);
    }
    fputs("],\"isolated_students\":[", stdout);
    for (size_t i = 0; i < s->isolated_students_len; ++i) {
        if (i) putchar(',');
        json_string(s->isolated_students[i].id);
    }
    fputs("]}", stdout);
}

static void print_components_text(const SocialComponentStats *s) {
    printf("component_count=%lu\nisolated_count=%lu\nlargest_component=%lu\ncomponent_sizes=",
           (unsigned long)s->component_count, (unsigned long)s->isolated_count,
           (unsigned long)s->largest_component);
    for (size_t i = 0; i < s->component_sizes_len; ++i) printf("%s%lu", i ? "," : "", (unsigned long)s->component_sizes[i]);
    printf("\nisolated_students=");
    for (size_t i = 0; i < s->isolated_students_len; ++i) printf("%s%s", i ? "," : "", s->isolated_students[i].id);
    printf("\n");
}

static int stats_equal(const SocialComponentStats *a, const SocialComponentStats *b) {
    if (a->component_count != b->component_count) return 0;
    if (a->isolated_count != b->isolated_count) return 0;
    if (a->largest_component != b->largest_component) return 0;
    if (a->component_sizes_len != b->component_sizes_len) return 0;
    if (a->isolated_students_len != b->isolated_students_len) return 0;
    for (size_t i = 0; i < a->component_sizes_len; ++i) {
        if (a->component_sizes[i] != b->component_sizes[i]) return 0;
    }
    for (size_t i = 0; i < a->isolated_students_len; ++i) {
        if (strcmp(a->isolated_students[i].id, b->isolated_students[i].id) != 0) return 0;
    }
    return 1;
}

/* ------------------------------- 子命令 ------------------------------- */

static int do_stats(int argc, char **argv) {
    size_t sc = 0, ec = 0;
    (void)argc; (void)argv;
    social_engine_stats(g_engine, &sc, &ec);
    if (g_json) printf("{\"students\":%lu,\"edges\":%lu}\n", (unsigned long)sc, (unsigned long)ec);
    else printf("students=%lu edges=%lu\n", (unsigned long)sc, (unsigned long)ec);
    return 0;
}

static int do_student(int argc, char **argv) {
    SocialStudent s;
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: student <id>\n"); return 2; }
    st = social_get_student(g_engine, argv[0], &s);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { print_student_obj(&s); putchar('\n'); }
    else printf("%s %s %s %s %d degree=%d\n", s.id, s.name, s.gender, s.major, s.grade, s.degree);
    return 0;
}

static int do_search(int argc, char **argv) {
    SocialStudentList list = {0};
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: search <keyword>\n"); return 2; }
    st = social_search_students(g_engine, argv[0], &list);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { print_student_array(list.items, list.count); putchar('\n'); }
    else { for (size_t i = 0; i < list.count; ++i) printf("%s %s\n", list.items[i].id, list.items[i].name); }
    social_student_list_free(&list);
    return 0;
}

static int do_list(int argc, char **argv) {
    size_t off = 0, lim = 0;
    int v;
    SocialStudentList list = {0};
    SocialStatus st;
    if (argc >= 1) { if (!parse_int_arg(argv[0], &v) || v < 0) { fprintf(stderr, "bad offset\n"); return 2; } off = (size_t)v; }
    if (argc >= 2) { if (!parse_int_arg(argv[1], &v)) { fprintf(stderr, "bad limit\n"); return 2; } lim = v > 0 ? (size_t)v : 0; }
    st = social_list_students(g_engine, off, lim, &list);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { print_student_array(list.items, list.count); putchar('\n'); }
    else { for (size_t i = 0; i < list.count; ++i) printf("%s %s\n", list.items[i].id, list.items[i].name); }
    social_student_list_free(&list);
    return 0;
}

static int do_friends(int argc, char **argv) {
    SocialStudentList list = {0};
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: friends <id>\n"); return 2; }
    st = social_get_friends(g_engine, argv[0], &list);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { fputs("{\"id\":", stdout); json_string(argv[0]); printf(",\"count\":%lu,\"friends\":", (unsigned long)list.count); print_student_array(list.items, list.count); fputs("}\n", stdout); }
    else { printf("%s friends (%lu):", argv[0], (unsigned long)list.count); for (size_t i = 0; i < list.count; ++i) printf(" %s", list.items[i].id); printf("\n"); }
    social_student_list_free(&list);
    return 0;
}

static int do_second(int argc, char **argv) {
    SocialStudentList list = {0};
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: second <id>\n"); return 2; }
    st = social_get_second_degree_friends(g_engine, argv[0], &list);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { fputs("{\"id\":", stdout); json_string(argv[0]); printf(",\"count\":%lu,\"second_degree\":", (unsigned long)list.count); print_student_array(list.items, list.count); fputs("}\n", stdout); }
    else { printf("%s second-degree (%lu):", argv[0], (unsigned long)list.count); for (size_t i = 0; i < list.count; ++i) printf(" %s", list.items[i].id); printf("\n"); }
    social_student_list_free(&list);
    return 0;
}

static int do_ego(int argc, char **argv) {
    SocialStudentList nodes = {0};
    SocialEdgeList edges = {0};
    SocialStatus st;
    int hops = 2;
    if (argc < 1) { fprintf(stderr, "usage: ego <id> [max_hops]\n"); return 2; }
    if (argc >= 2 && (!parse_int_arg(argv[1], &hops))) { fprintf(stderr, "bad max_hops\n"); return 2; }
    st = social_get_ego_graph(g_engine, argv[0], hops, &nodes, &edges);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) {
        fputs("{\"center\":", stdout); json_string(argv[0]);
        printf(",\"max_hops\":%d,\"node_count\":%lu,\"edge_count\":%lu,\"nodes\":", hops, (unsigned long)nodes.count, (unsigned long)edges.count);
        print_student_array(nodes.items, nodes.count);
        fputs(",\"edges\":[", stdout);
        for (size_t i = 0; i < edges.count; ++i) { if (i) putchar(','); putchar('['); json_string(edges.items[i].u_id); putchar(','); json_string(edges.items[i].v_id); putchar(']'); }
        fputs("]}\n", stdout);
    } else {
        printf("center=%s max_hops=%d nodes=%lu edges=%lu\n", argv[0], hops, (unsigned long)nodes.count, (unsigned long)edges.count);
        for (size_t i = 0; i < nodes.count; ++i) printf("%s\n", nodes.items[i].id);
        for (size_t i = 0; i < edges.count; ++i) printf("%s-%s\n", edges.items[i].u_id, edges.items[i].v_id);
    }
    social_student_list_free(&nodes); social_edge_list_free(&edges);
    return 0;
}

static int do_path(int argc, char **argv) {
    SocialPathResult r = {0};
    SocialTrace tr = {0};
    SocialStatus st;
    if (argc < 2) { fprintf(stderr, "usage: path <src> <dst>\n"); return 2; }
    st = social_shortest_path(g_engine, argv[0], argv[1], &r, &tr);
    if (st != SOCIAL_OK) { print_status_error(st); social_path_result_free(&r); social_trace_free(&tr); return 1; }
    if (g_json) {
        fputs("{\"src\":", stdout); json_string(argv[0]);
        fputs(",\"dst\":", stdout); json_string(argv[1]);
        printf(",\"reachable\":%d,\"hops\":%d,\"node_count\":%lu,\"path\":[", r.reachable, r.hops, (unsigned long)r.node_count);
        for (size_t i = 0; i < r.node_count; ++i) { if (i) putchar(','); json_string(r.nodes[i].id); }
        printf("],\"trace_count\":%lu}\n", (unsigned long)tr.count);
    } else {
        printf("reachable=%d hops=%d node_count=%lu\npath=", r.reachable, r.hops, (unsigned long)r.node_count);
        for (size_t i = 0; i < r.node_count; ++i) printf("%s%s", i ? "->" : "", r.nodes[i].id);
        printf("\n");
    }
    social_path_result_free(&r); social_trace_free(&tr);
    return 0;
}

static int do_components(int argc, char **argv) {
    SocialComponentStats s = {0};
    SocialStatus st;
    (void)argc; (void)argv;
    st = social_analyze_components(g_engine, &s);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { print_components_obj(&s); putchar('\n'); } else print_components_text(&s);
    social_component_stats_free(&s);
    return 0;
}

static int do_components_bfs(int argc, char **argv) {
    SocialComponentStats s = {0};
    SocialStatus st;
    (void)argc; (void)argv;
    st = social_analyze_components_bfs(g_engine, &s);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) { print_components_obj(&s); putchar('\n'); } else print_components_text(&s);
    social_component_stats_free(&s);
    return 0;
}

static int do_components_check(int argc, char **argv) {
    SocialComponentStats a = {0}, b = {0};
    SocialStatus st;
    int eq;
    (void)argc; (void)argv;
    st = social_analyze_components(g_engine, &a);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    st = social_analyze_components_bfs(g_engine, &b);
    if (st != SOCIAL_OK) { print_status_error(st); social_component_stats_free(&a); return 1; }
    eq = stats_equal(&a, &b);
    if (g_json) { printf("{\"equal\":%s,\"dsu\":", eq ? "true" : "false"); print_components_obj(&a); fputs(",\"bfs\":", stdout); print_components_obj(&b); fputs("}\n", stdout); }
    else printf("equal=%d\n", eq);
    social_component_stats_free(&a); social_component_stats_free(&b);
    return eq ? 0 : 1;
}

static int do_recommend(int argc, char **argv) {
    size_t k = 10;
    int v;
    SocialRecommendList list = {0};
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: recommend <id> [top_k]\n"); return 2; }
    if (argc >= 2) { if (!parse_int_arg(argv[1], &v) || v < 0) { fprintf(stderr, "bad top_k\n"); return 2; } k = (size_t)v; }
    st = social_recommend_friends_heap(g_engine, argv[0], k, &list);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) {
        fputs("{\"id\":", stdout); json_string(argv[0]);
        printf(",\"count\":%lu,\"items\":[", (unsigned long)list.count);
        for (size_t i = 0; i < list.count; ++i) {
            if (i) putchar(',');
            putchar('{'); fputs("\"id\":", stdout); json_string(list.items[i].student.id);
            printf(",\"common_friends\":%d,\"score\":%.17g}", list.items[i].common_friends, list.items[i].score);
        }
        fputs("]}\n", stdout);
    } else {
        for (size_t i = 0; i < list.count; ++i) printf("%s common=%d score=%.6f\n", list.items[i].student.id, list.items[i].common_friends, list.items[i].score);
    }
    social_recommend_list_free(&list);
    return 0;
}

static int do_leaderboard(int argc, char **argv) {
    SocialRankBy rb;
    size_t k = 10;
    int v;
    SocialRankList list = {0};
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: leaderboard degree|influence [top_k]\n"); return 2; }
    if (strcmp(argv[0], "degree") == 0) rb = SOCIAL_RANK_BY_DEGREE;
    else if (strcmp(argv[0], "influence") == 0) rb = SOCIAL_RANK_BY_INFLUENCE;
    else { fprintf(stderr, "bad rank mode\n"); return 2; }
    if (argc >= 2) { if (!parse_int_arg(argv[1], &v) || v < 0) { fprintf(stderr, "bad top_k\n"); return 2; } k = (size_t)v; }
    st = social_get_leaderboard(g_engine, rb, k, &list);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) {
        printf("{\"rank_by\":\"%s\",\"count\":%lu,\"items\":[", argv[0], (unsigned long)list.count);
        for (size_t i = 0; i < list.count; ++i) {
            if (i) putchar(',');
            fputs("{\"id\":", stdout); json_string(list.items[i].student.id);
            printf(",\"degree\":%d,\"influence\":%.17g}", list.items[i].degree, list.items[i].influence);
        }
        fputs("]}\n", stdout);
    } else {
        for (size_t i = 0; i < list.count; ++i) printf("%s degree=%d influence=%.6f\n", list.items[i].student.id, list.items[i].degree, list.items[i].influence);
    }
    social_rank_list_free(&list);
    return 0;
}

static int do_broadcast(int argc, char **argv) {
    SocialTrace tr = {0};
    SocialStatus st;
    int steps = 0;
    double prob = 0.0;
    unsigned int seed = 0;
    char *end = NULL;
    if (argc < 4) { fprintf(stderr, "usage: broadcast <src> <max_steps> <spread_prob> <seed>\n"); return 2; }
    if (!parse_int_arg(argv[1], &steps) || steps < 0) { fprintf(stderr, "bad max_steps\n"); return 2; }
    prob = strtod(argv[2], &end);
    if (end == argv[2] || *end || !(prob >= 0.0 && prob <= 1.0)) { fprintf(stderr, "bad spread_prob\n"); return 2; }
    if (!parse_uint_arg(argv[3], &seed)) { fprintf(stderr, "bad seed\n"); return 2; }
    st = social_simulate_broadcast(g_engine, argv[0], steps, prob, seed, &tr);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) {
        fputs("{\"src\":", stdout); json_string(argv[0]);
        printf(",\"max_steps\":%d,\"spread_prob\":%.17g,\"seed\":%u,\"spread_count\":%lu,\"steps\":[",
               steps, prob, seed, (unsigned long)tr.count);
        for (size_t i = 0; i < tr.count; ++i) {
            if (i) putchar(',');
            printf("{\"kind\":%d,\"from\":", (int)tr.steps[i].kind); json_string(tr.steps[i].from_id);
            fputs(",\"to\":", stdout); json_string(tr.steps[i].to_id);
            printf(",\"depth\":%d}", tr.steps[i].depth);
        }
        fputs("]}\n", stdout);
    } else printf("spread_count=%lu\n", (unsigned long)tr.count);
    social_trace_free(&tr);
    return 0;
}

static int do_communities(int argc, char **argv) {
    int iters = 15;
    SocialCommunityResult r = {0};
    SocialStatus st;
    if (argc >= 1) {
        int v = 0;
        if (!parse_int_arg(argv[0], &v) || v <= 0) { fprintf(stderr, "bad max_iters\n"); return 2; }
        iters = v;
    }
    st = social_detect_communities(g_engine, iters, &r);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) {
        printf("{\"community_count\":%lu,\"count\":%lu,\"items\":[", (unsigned long)r.community_count, (unsigned long)r.count);
        for (size_t i = 0; i < r.count; ++i) {
            if (i) putchar(',');
            fputs("{\"student_id\":", stdout); json_string(r.items[i].student_id);
            printf(",\"community_id\":%d}", r.items[i].community_id);
        }
        fputs("]}\n", stdout);
    } else printf("community_count=%lu count=%lu\n", (unsigned long)r.community_count, (unsigned long)r.count);
    social_community_result_free(&r);
    return 0;
}

static int do_add_student(int argc, char **argv) {
    SocialStudent s;
    int grade;
    SocialStatus st;
    if (argc < 5) { fprintf(stderr, "usage: add-student <id> <name> <gender> <major> <grade>\n"); return 2; }
    if (strlen(argv[0]) >= SOCIAL_MAX_ID_LEN) { fprintf(stderr, "student id too long (max %d)\n", SOCIAL_MAX_ID_LEN - 1); return 2; }
    if (!parse_int_arg(argv[4], &grade)) { fprintf(stderr, "bad grade\n"); return 2; }
    memset(&s, 0, sizeof(s));
    snprintf(s.id, sizeof(s.id), "%s", argv[0]);
    snprintf(s.name, sizeof(s.name), "%s", argv[1]);
    snprintf(s.gender, sizeof(s.gender), "%s", argv[2]);
    snprintf(s.major, sizeof(s.major), "%s", argv[3]);
    s.grade = grade;
    st = social_add_student(g_engine, &s);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    print_ok();
    return 0;
}
static int do_remove_student(int argc, char **argv) {
    SocialStatus st;
    if (argc < 1) { fprintf(stderr, "usage: remove-student <id>\n"); return 2; }
    st = social_remove_student(g_engine, argv[0]);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    print_ok();
    return 0;
}
static int do_add_edge(int argc, char **argv) {
    SocialStatus st;
    if (argc < 2) { fprintf(stderr, "usage: add-edge <a> <b>\n"); return 2; }
    st = social_add_friendship(g_engine, argv[0], argv[1]);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    print_ok();
    return 0;
}
static int do_remove_edge(int argc, char **argv) {
    SocialStatus st;
    if (argc < 2) { fprintf(stderr, "usage: remove-edge <a> <b>\n"); return 2; }
    st = social_remove_friendship(g_engine, argv[0], argv[1]);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    print_ok();
    return 0;
}
static int do_export(int argc, char **argv) {
    SocialStatus st;
    if (argc < 2) { fprintf(stderr, "usage: export <students.csv> <edges.csv>\n"); return 2; }
    st = social_export_csv(g_engine, argv[0], argv[1]);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    print_ok();
    return 0;
}
static int do_import(int argc, char **argv) {
    SocialImportReport rep;
    SocialStatus st;
    if (argc < 2) { fprintf(stderr, "usage: import <students.csv> <edges.csv>\n"); return 2; }
    memset(&rep, 0, sizeof(rep));
    st = social_import_csv(g_engine, argv[0], argv[1], &rep);
    if (st != SOCIAL_OK) { print_status_error(st); return 1; }
    if (g_json) printf("{\"students_loaded\":%lu,\"students_skipped\":%lu,\"edges_loaded\":%lu}\n",
                       (unsigned long)rep.students_loaded, (unsigned long)rep.students_skipped, (unsigned long)rep.edges_loaded);
    else printf("loaded students=%lu skipped=%lu edges=%lu self=%lu dup=%lu dangling=%lu\n",
                (unsigned long)rep.students_loaded, (unsigned long)rep.students_skipped, (unsigned long)rep.edges_loaded,
                (unsigned long)rep.edges_skipped_self_loop, (unsigned long)rep.edges_skipped_duplicate, (unsigned long)rep.edges_skipped_dangling);
    return 0;
}

static int do_help(int argc, char **argv) {
    (void)argc; (void)argv;
    puts("social_cli --students FILE --edges FILE --cmd <command> [args] [--json]");
    puts("commands: stats | student <id> | search <kw> | list [off] [lim]");
    puts("  friends <id> | second <id> | ego <id> [hops] | path <src> <dst>");
    puts("  components | components-bfs | components-check");
    puts("  recommend <id> [k] | leaderboard degree|influence [k]");
    puts("  broadcast <src> <steps> <prob> <seed> | communities [iters]");
    puts("  add-student <id> <name> <gender> <major> <grade> | remove-student <id>");
    puts("  add-edge <a> <b> | remove-edge <a> <b> | export <students.csv> <edges.csv>");
    puts("  import <students.csv> <edges.csv>");
    puts("other: --batch FILE | --interactive | --json | --help");
    return 0;
}

static int dispatch(const char *name, int argc, char **argv) {
    if (strcmp(name, "stats") == 0) return do_stats(argc, argv);
    if (strcmp(name, "student") == 0) return do_student(argc, argv);
    if (strcmp(name, "search") == 0) return do_search(argc, argv);
    if (strcmp(name, "list") == 0) return do_list(argc, argv);
    if (strcmp(name, "friends") == 0) return do_friends(argc, argv);
    if (strcmp(name, "second") == 0 || strcmp(name, "second-degree") == 0) return do_second(argc, argv);
    if (strcmp(name, "ego") == 0) return do_ego(argc, argv);
    if (strcmp(name, "path") == 0) return do_path(argc, argv);
    if (strcmp(name, "components") == 0) return do_components(argc, argv);
    if (strcmp(name, "components-bfs") == 0) return do_components_bfs(argc, argv);
    if (strcmp(name, "components-check") == 0) return do_components_check(argc, argv);
    if (strcmp(name, "recommend") == 0) return do_recommend(argc, argv);
    if (strcmp(name, "leaderboard") == 0) return do_leaderboard(argc, argv);
    if (strcmp(name, "broadcast") == 0) return do_broadcast(argc, argv);
    if (strcmp(name, "communities") == 0) return do_communities(argc, argv);
    if (strcmp(name, "add-student") == 0) return do_add_student(argc, argv);
    if (strcmp(name, "remove-student") == 0) return do_remove_student(argc, argv);
    if (strcmp(name, "add-edge") == 0) return do_add_edge(argc, argv);
    if (strcmp(name, "remove-edge") == 0) return do_remove_edge(argc, argv);
    if (strcmp(name, "export") == 0) return do_export(argc, argv);
    if (strcmp(name, "import") == 0) return do_import(argc, argv);
    if (strcmp(name, "help") == 0) return do_help(argc, argv);
    fprintf(stderr, "unknown command: %s\n", name);
    return 2;
}

/* 从一行文本切出 token，返回个数。会修改 line。 */
static int split_tokens(char *line, char **out, int max_out) {
    int n = 0;
    char *t = strtok(line, " \t\r\n");
    while (t && n < max_out) { out[n++] = t; t = strtok(NULL, " \t\r\n"); }
    return n;
}

static int run_batch_file(const char *path) {
    FILE *f = fopen(path, "r");
    char line[2048];
    int rc = 0;
    if (!f) { fprintf(stderr, "cannot open batch file: %s\n", path); return 1; }
    while (fgets(line, sizeof(line), f)) {
        char *tok[64];
        int n = split_tokens(line, tok, 64);
        int code;
        if (n == 0 || tok[0][0] == '#') continue;
        code = dispatch(tok[0], n - 1, tok + 1);
        if (code != 0) rc = 1;
    }
    fclose(f);
    return rc;
}

static void print_menu(void) {
    puts("=== 校园社交网络 CLI（成员 B 菜单） ===");
    puts(" 1 stats                  2 student <id>           3 friends <id>");
    puts(" 4 second <id>            5 path <src> <dst>       6 ego <id> <hops>");
    puts(" 7 components             8 components-bfs         9 components-check");
    puts("10 recommend <id> [k]    11 leaderboard degree [k] 12 leaderboard influence [k]");
    puts("13 broadcast <src> <steps> <prob> <seed>            14 communities [iters]");
    puts("15 add-student <id> <name> <gender> <major> <grade>");
    puts("16 remove-student <id>   17 add-edge <a> <b>       18 remove-edge <a> <b>");
    puts("19 export <students.csv> <edges.csv>                20 import <students.csv> <edges.csv>");
    puts("21 help                  0 quit");
    puts("也可以直接输入命令名（如 friends S001）。");
}

static void run_interactive(void) {
    char line[2048];
    static const char *menu_cmd[] = {
        NULL, "stats", "student", "friends", "second", "path", "ego",
        "components", "components-bfs", "components-check", "recommend",
        "leaderboard", "leaderboard", "broadcast", "communities",
        "add-student", "remove-student", "add-edge", "remove-edge",
        "export", "import", "help"
    };
    for (;;) {
        print_menu();
        printf("> ");
        fflush(stdout);
        if (!fgets(line, sizeof(line), stdin)) break;
        {
            char *tok[64];
            int n = split_tokens(line, tok, 64);
            const char *cmdname = NULL;
            int argstart = 0;
            if (n == 0) continue;
            if (strcmp(tok[0], "0") == 0 || strcmp(tok[0], "q") == 0 || strcmp(tok[0], "quit") == 0) break;
            {
                int idx = 0;
                if (parse_int_arg(tok[0], &idx)) {
                    if (idx >= 1 && idx <= 21) { cmdname = menu_cmd[idx]; argstart = 1; }
                    if ((idx == 11 || idx == 12) && n < 63) {
                        const char *mode = (idx == 11) ? "degree" : "influence";
                        if (n < 2 || (strcmp(tok[1], "degree") != 0 && strcmp(tok[1], "influence") != 0)) {
                            for (int k = n; k >= 2; --k) tok[k] = tok[k - 1];
                            tok[1] = (char *)mode;
                            n++;
                        }
                    }
                } else {
                    cmdname = tok[0];
                }
            }
            if (!cmdname) continue;
            dispatch(cmdname, n - argstart, tok + argstart);
        }
    }
}

static void print_usage(void) {
    puts("social_cli — 校园社交网络 成员 B 命令行工具");
    puts("  social_cli --students FILE --edges FILE --cmd <command> [args...] [--json]");
    puts("  social_cli --students FILE --edges FILE --batch script.txt [--json]");
    puts("  social_cli --students FILE --edges FILE [--interactive]   （无参数则直接进入菜单）");
    puts("  social_cli --cmd help");
}

int main(int argc, char **argv) {
    const char *students_path = NULL, *edges_path = NULL, *batch_path = NULL, *cmd_name = NULL;
    char *cmd_args[64];
    int cmd_argc = 0, interactive = 0, want_json = 0, rc = 0;

    if (argc == 1) interactive = 1;
    for (int i = 1; i < argc; ++i) {
        const char *a = argv[i];
        if (strcmp(a, "--students") == 0 && i + 1 < argc) students_path = argv[++i];
        else if (strcmp(a, "--edges") == 0 && i + 1 < argc) edges_path = argv[++i];
        else if (strcmp(a, "--batch") == 0 && i + 1 < argc) batch_path = argv[++i];
        else if (strcmp(a, "--json") == 0) want_json = 1;
        else if (strcmp(a, "--interactive") == 0) interactive = 1;
        else if (strcmp(a, "--cmd") == 0) {
            if (i + 1 >= argc) { fprintf(stderr, "--cmd needs a name\n"); return 2; }
            cmd_name = argv[++i];
        } else if (strcmp(a, "--help") == 0 || strcmp(a, "-h") == 0) { print_usage(); return 0; }
        else if (cmd_name && cmd_argc < 64) cmd_args[cmd_argc++] = argv[i];
        else { fprintf(stderr, "unknown option: %s\n", a); return 2; }
    }
    g_json = want_json;
    g_engine = social_engine_create();
    if (!g_engine) { fprintf(stderr, "Failed to initialize SocialEngine.\n"); return 1; }

    if (students_path || edges_path) {
        SocialImportReport rep;
        SocialStatus st;
        if (!students_path || !edges_path) { fprintf(stderr, "need both --students and --edges\n"); social_engine_destroy(g_engine); return 2; }
        memset(&rep, 0, sizeof(rep));
        st = social_import_csv(g_engine, students_path, edges_path, &rep);
        if (st != SOCIAL_OK) {
            print_status_error(st);
            social_engine_destroy(g_engine);
            return 1;
        }
        if (!g_json) printf("loaded students=%lu edges=%lu (skipped students=%lu self=%lu dup=%lu dangling=%lu)\n",
                            (unsigned long)rep.students_loaded, (unsigned long)rep.edges_loaded, (unsigned long)rep.students_skipped,
                            (unsigned long)rep.edges_skipped_self_loop, (unsigned long)rep.edges_skipped_duplicate, (unsigned long)rep.edges_skipped_dangling);
    }

    if (cmd_name) rc = dispatch(cmd_name, cmd_argc, cmd_args);
    else if (batch_path) rc = run_batch_file(batch_path);
    else if (interactive || argc == 1) run_interactive();

    social_engine_destroy(g_engine);
    return rc;
}
