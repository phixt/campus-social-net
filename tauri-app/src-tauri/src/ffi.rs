#![allow(dead_code, non_camel_case_types)]

use std::os::raw::{c_char, c_double, c_int, c_uint, c_void};

pub const SOCIAL_BENCH_LABEL_LEN: usize = 32;

pub const SOCIAL_MAX_ID_LEN: usize = 32;
pub const SOCIAL_MAX_NAME_LEN: usize = 64;
pub const SOCIAL_MAX_GENDER_LEN: usize = 16;
pub const SOCIAL_MAX_MAJOR_LEN: usize = 64;

pub const SOCIAL_OK: c_int = 0;
pub const SOCIAL_ERR_NULL: c_int = -1;
pub const SOCIAL_ERR_OOM: c_int = -2;
pub const SOCIAL_ERR_NOT_FOUND: c_int = -3;
pub const SOCIAL_ERR_DUPLICATE: c_int = -4;
pub const SOCIAL_ERR_INVALID_ARG: c_int = -5;
pub const SOCIAL_ERR_SELF_LOOP: c_int = -6;
pub const SOCIAL_ERR_IO: c_int = -7;
pub const SOCIAL_ERR_FORMAT: c_int = -8;
pub const SOCIAL_ERR_NOT_IMPL: c_int = -99;

pub const SOCIAL_TRACE_VISIT_NODE: c_int = 0;
pub const SOCIAL_TRACE_TRAVERSE_EDGE: c_int = 1;
pub const SOCIAL_TRACE_PATH_NODE: c_int = 2;
pub const SOCIAL_TRACE_WAVE_SPREAD: c_int = 3;

pub const SOCIAL_RANK_BY_DEGREE: c_int = 0;
pub const SOCIAL_RANK_BY_INFLUENCE: c_int = 1;

#[repr(C)]
pub struct SocialEngine {
    _private: [u8; 0],
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialStudent {
    pub id: [c_char; SOCIAL_MAX_ID_LEN],
    pub name: [c_char; SOCIAL_MAX_NAME_LEN],
    pub gender: [c_char; SOCIAL_MAX_GENDER_LEN],
    pub major: [c_char; SOCIAL_MAX_MAJOR_LEN],
    pub grade: c_int,
    pub degree: c_int,
}

impl Default for SocialStudent {
    fn default() -> Self {
        Self {
            id: [0; SOCIAL_MAX_ID_LEN],
            name: [0; SOCIAL_MAX_NAME_LEN],
            gender: [0; SOCIAL_MAX_GENDER_LEN],
            major: [0; SOCIAL_MAX_MAJOR_LEN],
            grade: 0,
            degree: 0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialEdge {
    pub u_id: [c_char; SOCIAL_MAX_ID_LEN],
    pub v_id: [c_char; SOCIAL_MAX_ID_LEN],
}

#[repr(C)]
pub struct SocialStudentList {
    pub items: *mut SocialStudent,
    pub count: usize,
}

impl Default for SocialStudentList {
    fn default() -> Self {
        Self {
            items: std::ptr::null_mut(),
            count: 0,
        }
    }
}

#[repr(C)]
pub struct SocialEdgeList {
    pub items: *mut SocialEdge,
    pub count: usize,
}

impl Default for SocialEdgeList {
    fn default() -> Self {
        Self {
            items: std::ptr::null_mut(),
            count: 0,
        }
    }
}

#[repr(C)]
#[derive(Default, Clone, Copy)]
pub struct SocialImportReport {
    pub students_loaded: usize,
    pub students_skipped: usize,
    pub edges_loaded: usize,
    pub edges_skipped_self_loop: usize,
    pub edges_skipped_duplicate: usize,
    pub edges_skipped_dangling: usize,
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialTraceStep {
    pub kind: c_int,
    pub from_id: [c_char; SOCIAL_MAX_ID_LEN],
    pub to_id: [c_char; SOCIAL_MAX_ID_LEN],
    pub depth: c_int,
}

#[repr(C)]
pub struct SocialTrace {
    pub steps: *mut SocialTraceStep,
    pub count: usize,
    pub capacity: usize,
}

impl Default for SocialTrace {
    fn default() -> Self {
        Self {
            steps: std::ptr::null_mut(),
            count: 0,
            capacity: 0,
        }
    }
}

#[repr(C)]
pub struct SocialPathResult {
    pub reachable: c_int,
    pub hops: c_int,
    pub nodes: *mut SocialStudent,
    pub node_count: usize,
}

impl Default for SocialPathResult {
    fn default() -> Self {
        Self {
            reachable: 0,
            hops: -1,
            nodes: std::ptr::null_mut(),
            node_count: 0,
        }
    }
}

#[repr(C)]
pub struct SocialComponentStats {
    pub component_count: usize,
    pub isolated_count: usize,
    pub largest_component: usize,
    pub component_sizes: *mut usize,
    pub component_sizes_len: usize,
    pub isolated_students: *mut SocialStudent,
    pub isolated_students_len: usize,
}

impl Default for SocialComponentStats {
    fn default() -> Self {
        Self {
            component_count: 0,
            isolated_count: 0,
            largest_component: 0,
            component_sizes: std::ptr::null_mut(),
            component_sizes_len: 0,
            isolated_students: std::ptr::null_mut(),
            isolated_students_len: 0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialRecommendItem {
    pub student: SocialStudent,
    pub common_friends: c_int,
    pub score: c_double,
}

#[repr(C)]
pub struct SocialRecommendList {
    pub items: *mut SocialRecommendItem,
    pub count: usize,
}

impl Default for SocialRecommendList {
    fn default() -> Self {
        Self {
            items: std::ptr::null_mut(),
            count: 0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialRankItem {
    pub student: SocialStudent,
    pub degree: c_int,
    pub influence: c_double,
}

#[repr(C)]
pub struct SocialRankList {
    pub items: *mut SocialRankItem,
    pub count: usize,
}

impl Default for SocialRankList {
    fn default() -> Self {
        Self {
            items: std::ptr::null_mut(),
            count: 0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialCommunityItem {
    pub student_id: [c_char; SOCIAL_MAX_ID_LEN],
    pub community_id: c_int,
}

#[repr(C)]
pub struct SocialCommunityResult {
    pub community_count: usize,
    pub items: *mut SocialCommunityItem,
    pub count: usize,
}

impl Default for SocialCommunityResult {
    fn default() -> Self {
        Self {
            community_count: 0,
            items: std::ptr::null_mut(),
            count: 0,
        }
    }
}

#[repr(C)]
#[derive(Clone, Copy)]
pub struct SocialBenchResult {
    pub label: [c_char; SOCIAL_BENCH_LABEL_LEN],
    pub loaded: c_int,
    pub students: usize,
    pub edges: usize,
    pub warmup_rounds: c_uint,
    pub timed_rounds: c_uint,
    pub hash_ms: c_double,
    pub hash_stddev_ms: c_double,
    pub linear_ms: c_double,
    pub linear_stddev_ms: c_double,
    pub lookup_ok: c_int,
    pub heap_ms: c_double,
    pub heap_stddev_ms: c_double,
    pub fullsort_ms: c_double,
    pub fullsort_stddev_ms: c_double,
    pub rec_samples: usize,
    pub rec_match: c_int,
    pub dsu_ms: c_double,
    pub dsu_stddev_ms: c_double,
    pub bfs_ms: c_double,
    pub bfs_stddev_ms: c_double,
    pub comp_match: c_int,
}

impl Default for SocialBenchResult {
    fn default() -> Self {
        Self {
            label: [0; SOCIAL_BENCH_LABEL_LEN],
            loaded: 0,
            students: 0,
            edges: 0,
            warmup_rounds: 0,
            timed_rounds: 0,
            hash_ms: 0.0,
            hash_stddev_ms: 0.0,
            linear_ms: 0.0,
            linear_stddev_ms: 0.0,
            lookup_ok: 0,
            heap_ms: 0.0,
            heap_stddev_ms: 0.0,
            fullsort_ms: 0.0,
            fullsort_stddev_ms: 0.0,
            rec_samples: 0,
            rec_match: 0,
            dsu_ms: 0.0,
            dsu_stddev_ms: 0.0,
            bfs_ms: 0.0,
            bfs_stddev_ms: 0.0,
            comp_match: 0,
        }
    }
}

pub type SocialBenchProgressFn = Option<extern "C" fn(*const c_char, c_int, *mut c_void)>;

extern "C" {
    pub fn social_status_str(status: c_int) -> *const c_char;

    // 1. Lifecycle
    pub fn social_engine_create() -> *mut SocialEngine;
    pub fn social_engine_destroy(engine: *mut SocialEngine);
    pub fn social_engine_clear(engine: *mut SocialEngine);
    pub fn social_engine_stats(
        engine: *const SocialEngine,
        out_student_count: *mut usize,
        out_edge_count: *mut usize,
    ) -> c_int;

    // 2. CSV & CRUD (Member A)
    pub fn social_import_csv(
        engine: *mut SocialEngine,
        students_csv_path: *const c_char,
        edges_csv_path: *const c_char,
        opt_report: *mut SocialImportReport,
    ) -> c_int;
    pub fn social_export_csv(
        engine: *const SocialEngine,
        students_csv_path: *const c_char,
        edges_csv_path: *const c_char,
    ) -> c_int;
    pub fn social_add_student(engine: *mut SocialEngine, stu: *const SocialStudent) -> c_int;
    pub fn social_update_student(engine: *mut SocialEngine, stu: *const SocialStudent) -> c_int;
    pub fn social_remove_student(engine: *mut SocialEngine, student_id: *const c_char) -> c_int;
    pub fn social_get_student(
        engine: *const SocialEngine,
        student_id: *const c_char,
        out_stu: *mut SocialStudent,
    ) -> c_int;
    pub fn social_get_student_linear(
        engine: *const SocialEngine,
        student_id: *const c_char,
        out_stu: *mut SocialStudent,
    ) -> c_int;
    pub fn social_search_students(
        engine: *const SocialEngine,
        keyword: *const c_char,
        out_list: *mut SocialStudentList,
    ) -> c_int;
    pub fn social_list_students(
        engine: *const SocialEngine,
        offset: usize,
        limit: usize,
        out_list: *mut SocialStudentList,
    ) -> c_int;
    pub fn social_add_friendship(
        engine: *mut SocialEngine,
        id_a: *const c_char,
        id_b: *const c_char,
    ) -> c_int;
    pub fn social_remove_friendship(
        engine: *mut SocialEngine,
        id_a: *const c_char,
        id_b: *const c_char,
    ) -> c_int;
    pub fn social_has_friendship(
        engine: *const SocialEngine,
        id_a: *const c_char,
        id_b: *const c_char,
        out_connected: *mut c_int,
    ) -> c_int;
    pub fn social_list_edges(
        engine: *const SocialEngine,
        out_list: *mut SocialEdgeList,
    ) -> c_int;

    // 3. Graph analysis (Member B)
    pub fn social_get_friends(
        engine: *const SocialEngine,
        student_id: *const c_char,
        out_list: *mut SocialStudentList,
    ) -> c_int;
    pub fn social_get_second_degree_friends(
        engine: *const SocialEngine,
        student_id: *const c_char,
        out_list: *mut SocialStudentList,
    ) -> c_int;
    pub fn social_get_ego_graph(
        engine: *const SocialEngine,
        center_id: *const c_char,
        max_hops: c_int,
        out_nodes: *mut SocialStudentList,
        out_edges: *mut SocialEdgeList,
    ) -> c_int;
    pub fn social_shortest_path(
        engine: *const SocialEngine,
        src_id: *const c_char,
        dst_id: *const c_char,
        out_path: *mut SocialPathResult,
        opt_trace: *mut SocialTrace,
    ) -> c_int;
    pub fn social_analyze_components(
        engine: *mut SocialEngine,
        out_stats: *mut SocialComponentStats,
    ) -> c_int;
    pub fn social_analyze_components_bfs(
        engine: *const SocialEngine,
        out_stats: *mut SocialComponentStats,
    ) -> c_int;
    pub fn social_simulate_broadcast(
        engine: *const SocialEngine,
        src_id: *const c_char,
        max_steps: c_int,
        spread_prob: c_double,
        seed: c_uint,
        out_trace: *mut SocialTrace,
    ) -> c_int;
    pub fn social_detect_communities(
        engine: *const SocialEngine,
        max_iters: c_int,
        out_res: *mut SocialCommunityResult,
    ) -> c_int;

    // 4. Recommend & Leaderboard (Member C)
    pub fn social_recommend_friends_heap(
        engine: *mut SocialEngine,
        student_id: *const c_char,
        top_k: usize,
        out_list: *mut SocialRecommendList,
    ) -> c_int;
    pub fn social_recommend_friends_fullsort(
        engine: *mut SocialEngine,
        student_id: *const c_char,
        top_k: usize,
        out_list: *mut SocialRecommendList,
    ) -> c_int;
    pub fn social_get_leaderboard(
        engine: *const SocialEngine,
        rank_by: c_int,
        top_k: usize,
        out_list: *mut SocialRankList,
    ) -> c_int;

    // 5. Free functions
    pub fn social_student_list_free(list: *mut SocialStudentList);
    pub fn social_edge_list_free(list: *mut SocialEdgeList);
    pub fn social_trace_free(trace: *mut SocialTrace);
    pub fn social_path_result_free(res: *mut SocialPathResult);
    pub fn social_component_stats_free(stats: *mut SocialComponentStats);
    pub fn social_recommend_list_free(list: *mut SocialRecommendList);
    pub fn social_rank_list_free(list: *mut SocialRankList);
    pub fn social_community_result_free(res: *mut SocialCommunityResult);

    // 6. Shared benchmark runner (app/bench_runner.c)
    pub fn social_bench_run_dataset(
        label: *const c_char,
        students_csv_path: *const c_char,
        edges_csv_path: *const c_char,
        progress_start: c_int,
        progress_end: c_int,
        on_progress: SocialBenchProgressFn,
        user_data: *mut c_void,
        out_res: *mut SocialBenchResult,
        err_buf: *mut c_char,
        err_cap: usize,
    ) -> c_int;
}

#[cfg(test)]
mod abi_tests {
    use super::*;
    use std::ffi::CStr;
    use std::mem::{align_of, offset_of, size_of};
    use std::os::raw::c_longlong;

    #[repr(C)]
    struct SocialAbiConst {
        name: *const c_char,
        value: c_longlong,
    }

    #[repr(C)]
    struct SocialAbiType {
        name: *const c_char,
        size: usize,
        align: usize,
    }

    #[repr(C)]
    struct SocialAbiField {
        type_name: *const c_char,
        field_name: *const c_char,
        offset: usize,
        size: usize,
    }

    extern "C" {
        fn social_abi_consts(out_count: *mut usize) -> *const SocialAbiConst;
        fn social_abi_types(out_count: *mut usize) -> *const SocialAbiType;
        fn social_abi_fields(out_count: *mut usize) -> *const SocialAbiField;
    }

    fn c_str(ptr: *const c_char) -> &'static str {
        unsafe { CStr::from_ptr(ptr) }
            .to_str()
            .expect("ABI probe name must be valid UTF-8")
    }

    fn field_size<T, F>(_: impl FnOnce(&T) -> &F) -> usize {
        size_of::<F>()
    }

    #[test]
    fn verify_c11_abi_constants_and_layout() {
        let mut const_count = 0usize;
        let const_ptr = unsafe { social_abi_consts(&mut const_count) };
        let c_consts = unsafe { std::slice::from_raw_parts(const_ptr, const_count) };
        let expected_consts: &[(&str, i64)] = &[
            ("SOCIAL_MAX_ID_LEN", SOCIAL_MAX_ID_LEN as i64),
            ("SOCIAL_MAX_NAME_LEN", SOCIAL_MAX_NAME_LEN as i64),
            ("SOCIAL_MAX_GENDER_LEN", SOCIAL_MAX_GENDER_LEN as i64),
            ("SOCIAL_MAX_MAJOR_LEN", SOCIAL_MAX_MAJOR_LEN as i64),
            ("SOCIAL_OK", SOCIAL_OK as i64),
            ("SOCIAL_ERR_NULL", SOCIAL_ERR_NULL as i64),
            ("SOCIAL_ERR_OOM", SOCIAL_ERR_OOM as i64),
            ("SOCIAL_ERR_NOT_FOUND", SOCIAL_ERR_NOT_FOUND as i64),
            ("SOCIAL_ERR_DUPLICATE", SOCIAL_ERR_DUPLICATE as i64),
            ("SOCIAL_ERR_INVALID_ARG", SOCIAL_ERR_INVALID_ARG as i64),
            ("SOCIAL_ERR_SELF_LOOP", SOCIAL_ERR_SELF_LOOP as i64),
            ("SOCIAL_ERR_IO", SOCIAL_ERR_IO as i64),
            ("SOCIAL_ERR_FORMAT", SOCIAL_ERR_FORMAT as i64),
            ("SOCIAL_ERR_NOT_IMPL", SOCIAL_ERR_NOT_IMPL as i64),
            ("SOCIAL_TRACE_VISIT_NODE", SOCIAL_TRACE_VISIT_NODE as i64),
            ("SOCIAL_TRACE_TRAVERSE_EDGE", SOCIAL_TRACE_TRAVERSE_EDGE as i64),
            ("SOCIAL_TRACE_PATH_NODE", SOCIAL_TRACE_PATH_NODE as i64),
            ("SOCIAL_TRACE_WAVE_SPREAD", SOCIAL_TRACE_WAVE_SPREAD as i64),
            ("SOCIAL_RANK_BY_DEGREE", SOCIAL_RANK_BY_DEGREE as i64),
            ("SOCIAL_RANK_BY_INFLUENCE", SOCIAL_RANK_BY_INFLUENCE as i64),
            ("SOCIAL_BENCH_LABEL_LEN", SOCIAL_BENCH_LABEL_LEN as i64),
        ];
        assert_eq!(c_consts.len(), expected_consts.len(), "ABI const table count mismatch");
        for (item, &(name, rust_val)) in c_consts.iter().zip(expected_consts.iter()) {
            assert_eq!(c_str(item.name), name, "ABI const name mismatch");
            assert_eq!(item.value as i64, rust_val, "ABI const value mismatch for {name}");
        }

        let mut type_count = 0usize;
        let type_ptr = unsafe { social_abi_types(&mut type_count) };
        let c_types = unsafe { std::slice::from_raw_parts(type_ptr, type_count) };
        let expected_types: &[(&str, usize, usize)] = &[
            ("SocialStudent", size_of::<SocialStudent>(), align_of::<SocialStudent>()),
            ("SocialEdge", size_of::<SocialEdge>(), align_of::<SocialEdge>()),
            ("SocialStudentList", size_of::<SocialStudentList>(), align_of::<SocialStudentList>()),
            ("SocialEdgeList", size_of::<SocialEdgeList>(), align_of::<SocialEdgeList>()),
            ("SocialImportReport", size_of::<SocialImportReport>(), align_of::<SocialImportReport>()),
            ("SocialTraceStep", size_of::<SocialTraceStep>(), align_of::<SocialTraceStep>()),
            ("SocialTrace", size_of::<SocialTrace>(), align_of::<SocialTrace>()),
            ("SocialPathResult", size_of::<SocialPathResult>(), align_of::<SocialPathResult>()),
            ("SocialComponentStats", size_of::<SocialComponentStats>(), align_of::<SocialComponentStats>()),
            ("SocialRecommendItem", size_of::<SocialRecommendItem>(), align_of::<SocialRecommendItem>()),
            ("SocialRecommendList", size_of::<SocialRecommendList>(), align_of::<SocialRecommendList>()),
            ("SocialRankItem", size_of::<SocialRankItem>(), align_of::<SocialRankItem>()),
            ("SocialRankList", size_of::<SocialRankList>(), align_of::<SocialRankList>()),
            ("SocialCommunityItem", size_of::<SocialCommunityItem>(), align_of::<SocialCommunityItem>()),
            ("SocialCommunityResult", size_of::<SocialCommunityResult>(), align_of::<SocialCommunityResult>()),
            ("SocialBenchResult", size_of::<SocialBenchResult>(), align_of::<SocialBenchResult>()),
        ];
        assert_eq!(c_types.len(), expected_types.len(), "ABI type table count mismatch");
        for (item, &(name, r_size, r_align)) in c_types.iter().zip(expected_types.iter()) {
            assert_eq!(c_str(item.name), name, "ABI type name mismatch");
            assert_eq!(item.size, r_size, "size_of mismatch for {name}");
            assert_eq!(item.align, r_align, "align_of mismatch for {name}");
        }

        macro_rules! f_entry {
            ($ty:ty, $field:ident) => {
                (
                    stringify!($ty),
                    stringify!($field),
                    offset_of!($ty, $field),
                    field_size(|s: &$ty| &s.$field),
                )
            };
        }

        let mut field_count = 0usize;
        let field_ptr = unsafe { social_abi_fields(&mut field_count) };
        let c_fields = unsafe { std::slice::from_raw_parts(field_ptr, field_count) };
        let expected_fields: &[(&str, &str, usize, usize)] = &[
            f_entry!(SocialStudent, id),
            f_entry!(SocialStudent, name),
            f_entry!(SocialStudent, gender),
            f_entry!(SocialStudent, major),
            f_entry!(SocialStudent, grade),
            f_entry!(SocialStudent, degree),
            f_entry!(SocialEdge, u_id),
            f_entry!(SocialEdge, v_id),
            f_entry!(SocialStudentList, items),
            f_entry!(SocialStudentList, count),
            f_entry!(SocialEdgeList, items),
            f_entry!(SocialEdgeList, count),
            f_entry!(SocialImportReport, students_loaded),
            f_entry!(SocialImportReport, students_skipped),
            f_entry!(SocialImportReport, edges_loaded),
            f_entry!(SocialImportReport, edges_skipped_self_loop),
            f_entry!(SocialImportReport, edges_skipped_duplicate),
            f_entry!(SocialImportReport, edges_skipped_dangling),
            f_entry!(SocialTraceStep, kind),
            f_entry!(SocialTraceStep, from_id),
            f_entry!(SocialTraceStep, to_id),
            f_entry!(SocialTraceStep, depth),
            f_entry!(SocialTrace, steps),
            f_entry!(SocialTrace, count),
            f_entry!(SocialTrace, capacity),
            f_entry!(SocialPathResult, reachable),
            f_entry!(SocialPathResult, hops),
            f_entry!(SocialPathResult, nodes),
            f_entry!(SocialPathResult, node_count),
            f_entry!(SocialComponentStats, component_count),
            f_entry!(SocialComponentStats, isolated_count),
            f_entry!(SocialComponentStats, largest_component),
            f_entry!(SocialComponentStats, component_sizes),
            f_entry!(SocialComponentStats, component_sizes_len),
            f_entry!(SocialComponentStats, isolated_students),
            f_entry!(SocialComponentStats, isolated_students_len),
            f_entry!(SocialRecommendItem, student),
            f_entry!(SocialRecommendItem, common_friends),
            f_entry!(SocialRecommendItem, score),
            f_entry!(SocialRecommendList, items),
            f_entry!(SocialRecommendList, count),
            f_entry!(SocialRankItem, student),
            f_entry!(SocialRankItem, degree),
            f_entry!(SocialRankItem, influence),
            f_entry!(SocialRankList, items),
            f_entry!(SocialRankList, count),
            f_entry!(SocialCommunityItem, student_id),
            f_entry!(SocialCommunityItem, community_id),
            f_entry!(SocialCommunityResult, community_count),
            f_entry!(SocialCommunityResult, items),
            f_entry!(SocialCommunityResult, count),
            f_entry!(SocialBenchResult, label),
            f_entry!(SocialBenchResult, loaded),
            f_entry!(SocialBenchResult, students),
            f_entry!(SocialBenchResult, edges),
            f_entry!(SocialBenchResult, warmup_rounds),
            f_entry!(SocialBenchResult, timed_rounds),
            f_entry!(SocialBenchResult, hash_ms),
            f_entry!(SocialBenchResult, hash_stddev_ms),
            f_entry!(SocialBenchResult, linear_ms),
            f_entry!(SocialBenchResult, linear_stddev_ms),
            f_entry!(SocialBenchResult, lookup_ok),
            f_entry!(SocialBenchResult, heap_ms),
            f_entry!(SocialBenchResult, heap_stddev_ms),
            f_entry!(SocialBenchResult, fullsort_ms),
            f_entry!(SocialBenchResult, fullsort_stddev_ms),
            f_entry!(SocialBenchResult, rec_samples),
            f_entry!(SocialBenchResult, rec_match),
            f_entry!(SocialBenchResult, dsu_ms),
            f_entry!(SocialBenchResult, dsu_stddev_ms),
            f_entry!(SocialBenchResult, bfs_ms),
            f_entry!(SocialBenchResult, bfs_stddev_ms),
            f_entry!(SocialBenchResult, comp_match),
        ];
        assert_eq!(c_fields.len(), expected_fields.len(), "ABI field table count mismatch");
        for (item, &(ty, field, r_off, r_size)) in c_fields.iter().zip(expected_fields.iter()) {
            assert_eq!(c_str(item.type_name), ty, "ABI field type name mismatch");
            assert_eq!(c_str(item.field_name), field, "ABI field name mismatch for {ty}.{field}");
            assert_eq!(item.offset, r_off, "offset_of mismatch for {ty}.{field}");
            assert_eq!(item.size, r_size, "field size mismatch for {ty}.{field}");
        }
    }
}
