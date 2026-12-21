#include "social_internal.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CSV_LINE_BUF_SIZE 1024

/* 去除行尾 \r 与 \n */
static void strip_eol(char *line) {
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
        line[--len] = '\0';
    }
}

/* 去除首尾空格与制表符，返回裁剪后的起始指针 */
static char *trim_ws(char *s) {
    while (*s == ' ' || *s == '\t') {
        ++s;
    }
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    return s;
}

/* 跳过 UTF-8 BOM (EF BB BF) */
static char *strip_utf8_bom(char *s) {
    unsigned char *u = (unsigned char *)s;
    if (u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF) {
        return s + 3;
    }
    return s;
}

/* 按逗号原地切分字段，返回切分出的列数（若实际列数超过 max_cols，返回 max_cols + 1） */
static int split_csv_fields(char *line, char **cols, int max_cols) {
    int count = 0;
    char *p = line;
    while (1) {
        if (count >= max_cols) {
            return max_cols + 1;
        }
        cols[count++] = p;
        char *comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    for (int i = 0; i < count; ++i) {
        cols[i] = trim_ws(cols[i]);
    }
    return count;
}

static int parse_grade_strict(const char *s, int *out_val) {
    if (!s || s[0] == '\0') return 0;
    char *endptr = NULL;
    long v = strtol(s, &endptr, 10);
    if (endptr == s || *endptr != '\0') return 0;
    if (v < SOCIAL_MIN_GRADE || v > SOCIAL_MAX_GRADE) return 0;
    *out_val = (int)v;
    return 1;
}

/* 交换两个引擎的核心数据：用于事务型导入（解析成功才整体替换） */
static void swap_engine_storage(SocialEngine *a, SocialEngine *b) {
    StudentSlot *tmp_stu = a->students;
    a->students = b->students;
    b->students = tmp_stu;

    size_t tmp_cap = a->student_cap;
    a->student_cap = b->student_cap;
    b->student_cap = tmp_cap;

    size_t tmp_used = a->slot_used;
    a->slot_used = b->slot_used;
    b->slot_used = tmp_used;

    size_t tmp_act = a->active_count;
    a->active_count = b->active_count;
    b->active_count = tmp_act;

    int tmp_free = a->free_head;
    a->free_head = b->free_head;
    b->free_head = tmp_free;

    HashTable tmp_ht = a->id_to_vid;
    a->id_to_vid = b->id_to_vid;
    b->id_to_vid = tmp_ht;

    AdjList tmp_g = a->graph;
    a->graph = b->graph;
    b->graph = tmp_g;

    a->dsu_dirty = 1;
    if (a->stamp_arr && a->scratch_cap > 0) {
        memset(a->stamp_arr, 0, a->scratch_cap * sizeof(int));
    }
    a->stamp_val = 0;
}

/* 读取完整一行：若行长度超过缓冲区容量，消费至换行符并返回 1（标记截断行） */
static int read_csv_line(FILE *fp, char *buf, size_t cap, int *out_truncated) {
    if (out_truncated) *out_truncated = 0;
    if (!fgets(buf, (int)cap, fp)) return 0;

    size_t len = strlen(buf);
    if (len == cap - 1 && buf[len - 1] != '\n') {
        int ch;
        int extra = 0;
        while ((ch = fgetc(fp)) != EOF) {
            if (ch == '\n') break;
            if (ch != '\r') extra = 1;
        }
        if (extra && out_truncated) *out_truncated = 1;
    }
    return 1;
}

SocialStatus social_import_csv(
    SocialEngine *engine,
    const char *students_csv_path,
    const char *edges_csv_path,
    SocialImportReport *opt_report
) {
    if (!engine || !students_csv_path || !edges_csv_path) {
        return SOCIAL_ERR_NULL;
    }

    FILE *fs = social_fopen_utf8(students_csv_path, "rb");
    if (!fs) return SOCIAL_ERR_IO;

    FILE *fe = social_fopen_utf8(edges_csv_path, "rb");
    if (!fe) {
        fclose(fs);
        return SOCIAL_ERR_IO;
    }

    SocialEngine *tmp = social_engine_create();
    if (!tmp) {
        fclose(fs);
        fclose(fe);
        return SOCIAL_ERR_OOM;
    }

    SocialImportReport report;
    memset(&report, 0, sizeof(report));

    char line[CSV_LINE_BUF_SIZE];
    int first_non_empty = 1;
    int truncated = 0;

    /* 1. 读取学生表：id,name,gender,major,grade */
    while (read_csv_line(fs, line, sizeof(line), &truncated)) {
        if (truncated) {
            if (first_non_empty) first_non_empty = 0;
            report.students_skipped++;
            continue;
        }
        strip_eol(line);
        char *p = first_non_empty ? strip_utf8_bom(line) : line;
        p = trim_ws(p);
        if (p[0] == '\0') continue;

        char *cols[6];
        int ncols = split_csv_fields(p, cols, 5);
        if (first_non_empty) {
            first_non_empty = 0;
            if (ncols == 5 && strcmp(cols[0], "id") == 0) {
                continue; /* 跳过表头行 */
            }
        }

        int grade = 0;
        if (ncols != 5 || strlen(cols[0]) >= SOCIAL_MAX_ID_LEN ||
            !parse_grade_strict(cols[4], &grade)) {
            report.students_skipped++;
            continue;
        }

        SocialStudent stu;
        memset(&stu, 0, sizeof(stu));
        social_copy_utf8_safe(stu.id, SOCIAL_MAX_ID_LEN, cols[0]);
        social_copy_utf8_safe(stu.name, SOCIAL_MAX_NAME_LEN, cols[1]);
        social_copy_utf8_safe(stu.gender, SOCIAL_MAX_GENDER_LEN, cols[2]);
        social_copy_utf8_safe(stu.major, SOCIAL_MAX_MAJOR_LEN, cols[3]);
        stu.grade = grade;

        SocialStatus st = social_add_student(tmp, &stu);
        if (st == SOCIAL_OK) {
            report.students_loaded++;
        } else if (st == SOCIAL_ERR_OOM) {
            social_engine_destroy(tmp);
            fclose(fs);
            fclose(fe);
            return SOCIAL_ERR_OOM;
        } else {
            report.students_skipped++;
        }
    }

    /* 2. 读取好友关系表：u_id,v_id */
    first_non_empty = 1;
    while (read_csv_line(fe, line, sizeof(line), &truncated)) {
        if (truncated) {
            if (first_non_empty) first_non_empty = 0;
            report.edges_skipped_dangling++;
            continue;
        }
        strip_eol(line);
        char *p = first_non_empty ? strip_utf8_bom(line) : line;
        p = trim_ws(p);
        if (p[0] == '\0') continue;

        char *cols[3];
        int ncols = split_csv_fields(p, cols, 2);
        if (first_non_empty) {
            first_non_empty = 0;
            if (ncols == 2 && strcmp(cols[0], "u_id") == 0) {
                continue; /* 跳过表头行 */
            }
        }

        if (ncols != 2 || cols[0][0] == '\0' || cols[1][0] == '\0' ||
            strlen(cols[0]) >= SOCIAL_MAX_ID_LEN ||
            strlen(cols[1]) >= SOCIAL_MAX_ID_LEN) {
            report.edges_skipped_dangling++;
            continue;
        }

        SocialStatus st = social_add_friendship(tmp, cols[0], cols[1]);
        if (st == SOCIAL_OK) {
            report.edges_loaded++;
        } else if (st == SOCIAL_ERR_SELF_LOOP) {
            report.edges_skipped_self_loop++;
        } else if (st == SOCIAL_ERR_DUPLICATE) {
            report.edges_skipped_duplicate++;
        } else if (st == SOCIAL_ERR_NOT_FOUND) {
            report.edges_skipped_dangling++;
        } else if (st == SOCIAL_ERR_OOM) {
            social_engine_destroy(tmp);
            fclose(fs);
            fclose(fe);
            return SOCIAL_ERR_OOM;
        } else {
            /* 冻结的 SocialImportReport ABI 无独立 malformed 计数，归并计入跳过项避免静默吞错 */
            report.edges_skipped_dangling++;
        }
    }

    fclose(fs);
    fclose(fe);

    /* 事务提交：全部解析完成后再整体替换 engine，销毁旧数据 */
    swap_engine_storage(engine, tmp);
    social_engine_destroy(tmp);

    if (opt_report) {
        *opt_report = report;
    }
    return SOCIAL_OK;
}

SocialStatus social_export_csv(
    const SocialEngine *engine,
    const char *students_csv_path,
    const char *edges_csv_path
) {
    if (!engine || !students_csv_path || !edges_csv_path) {
        return SOCIAL_ERR_NULL;
    }

    FILE *fs = social_fopen_utf8(students_csv_path, "wb");
    if (!fs) return SOCIAL_ERR_IO;

    FILE *fe = social_fopen_utf8(edges_csv_path, "wb");
    if (!fe) {
        fclose(fs);
        return SOCIAL_ERR_IO;
    }

    fprintf(fs, "id,name,gender,major,grade\n");
    for (size_t i = 0; i < engine->slot_used; ++i) {
        if (!engine->students[i].active) continue;
        const SocialStudent *s = &engine->students[i].data;
        fprintf(fs, "%s,%s,%s,%s,%d\n", s->id, s->name, s->gender, s->major, s->grade);
    }

    fprintf(fe, "u_id,v_id\n");
    for (size_t u = 0; u < engine->slot_used; ++u) {
        if (!engine->students[u].active) continue;
        for (const AdjNode *cur = adj_neighbors(&engine->graph, (int)u);
             cur != NULL;
             cur = cur->next) {
            if ((int)u < cur->to && engine->students[cur->to].active) {
                fprintf(
                    fe,
                    "%s,%s\n",
                    engine->students[u].data.id,
                    engine->students[cur->to].data.id
                );
            }
        }
    }

    int io_err = (ferror(fs) || ferror(fe));
    if (fclose(fs) != 0) io_err = 1;
    if (fclose(fe) != 0) io_err = 1;
    return io_err ? SOCIAL_ERR_IO : SOCIAL_OK;
}
