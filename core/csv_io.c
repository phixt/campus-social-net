#include "social_internal.h"

/* TODO(成员 A): 实现 students.csv 与 edges.csv 的解析、容错校验与导出 */

SocialStatus social_import_csv(
    SocialEngine *engine,
    const char *students_csv_path,
    const char *edges_csv_path,
    SocialImportReport *opt_report
) {
    (void)engine;
    (void)students_csv_path;
    (void)edges_csv_path;
    (void)opt_report;
    return SOCIAL_ERR_NOT_IMPL;
}

SocialStatus social_export_csv(
    const SocialEngine *engine,
    const char *students_csv_path,
    const char *edges_csv_path
) {
    (void)engine;
    (void)students_csv_path;
    (void)edges_csv_path;
    return SOCIAL_ERR_NOT_IMPL;
}
