#![allow(dead_code, non_camel_case_types)]

use std::os::raw::{c_char, c_double, c_int, c_uint};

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
}
