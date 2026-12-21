use crate::ffi;
use serde::{Deserialize, Serialize};
use std::ffi::{CStr, CString};
use std::os::raw::{c_char, c_int};

/* ============================================================================
 * Serializable DTOs (strictly mirroring include/social_api.h POD types)
 * ========================================================================== */

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct StudentDto {
    pub id: String,
    pub name: String,
    pub gender: String,
    pub major: String,
    pub grade: i32,
    pub degree: i32,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct EdgeDto {
    pub u_id: String,
    pub v_id: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct EngineStatsDto {
    pub student_count: usize,
    pub edge_count: usize,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct ImportReportDto {
    pub students_loaded: usize,
    pub students_skipped: usize,
    pub edges_loaded: usize,
    pub edges_skipped_self_loop: usize,
    pub edges_skipped_duplicate: usize,
    pub edges_skipped_dangling: usize,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct TraceStepDto {
    pub kind: i32,
    pub from_id: String,
    pub to_id: String,
    pub depth: i32,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct PathResultDto {
    pub reachable: bool,
    pub hops: i32,
    pub nodes: Vec<StudentDto>,
    pub trace: Vec<TraceStepDto>,
}

#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq)]
#[serde(rename_all = "camelCase")]
pub struct ComponentStatsDto {
    pub component_count: usize,
    pub isolated_count: usize,
    pub largest_component: usize,
    pub component_sizes: Vec<usize>,
    pub isolated_students: Vec<StudentDto>,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct RecommendItemDto {
    pub student: StudentDto,
    pub common_friends: i32,
    pub score: f64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct RankItemDto {
    pub student: StudentDto,
    pub degree: i32,
    pub influence: f64,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct CommunityItemDto {
    pub student_id: String,
    pub community_id: i32,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct CommunityResultDto {
    pub community_count: usize,
    pub items: Vec<CommunityItemDto>,
}

/* ============================================================================
 * RAII Resource Guards for C11 Heap Allocations
 * ========================================================================== */

struct StudentListGuard(ffi::SocialStudentList);
impl Default for StudentListGuard {
    fn default() -> Self {
        Self(ffi::SocialStudentList::default())
    }
}
impl Drop for StudentListGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_student_list_free(&mut self.0) };
    }
}

struct EdgeListGuard(ffi::SocialEdgeList);
impl Default for EdgeListGuard {
    fn default() -> Self {
        Self(ffi::SocialEdgeList::default())
    }
}
impl Drop for EdgeListGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_edge_list_free(&mut self.0) };
    }
}

struct TraceGuard(ffi::SocialTrace);
impl Default for TraceGuard {
    fn default() -> Self {
        Self(ffi::SocialTrace::default())
    }
}
impl Drop for TraceGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_trace_free(&mut self.0) };
    }
}

struct PathResultGuard(ffi::SocialPathResult);
impl Default for PathResultGuard {
    fn default() -> Self {
        Self(ffi::SocialPathResult::default())
    }
}
impl Drop for PathResultGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_path_result_free(&mut self.0) };
    }
}

struct ComponentStatsGuard(ffi::SocialComponentStats);
impl Default for ComponentStatsGuard {
    fn default() -> Self {
        Self(ffi::SocialComponentStats::default())
    }
}
impl Drop for ComponentStatsGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_component_stats_free(&mut self.0) };
    }
}

struct RecommendListGuard(ffi::SocialRecommendList);
impl Default for RecommendListGuard {
    fn default() -> Self {
        Self(ffi::SocialRecommendList::default())
    }
}
impl Drop for RecommendListGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_recommend_list_free(&mut self.0) };
    }
}

struct RankListGuard(ffi::SocialRankList);
impl Default for RankListGuard {
    fn default() -> Self {
        Self(ffi::SocialRankList::default())
    }
}
impl Drop for RankListGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_rank_list_free(&mut self.0) };
    }
}

struct CommunityResultGuard(ffi::SocialCommunityResult);
impl Default for CommunityResultGuard {
    fn default() -> Self {
        Self(ffi::SocialCommunityResult::default())
    }
}
impl Drop for CommunityResultGuard {
    fn drop(&mut self) {
        unsafe { ffi::social_community_result_free(&mut self.0) };
    }
}

/* ============================================================================
 * Helpers
 * ========================================================================== */

pub fn status_message(status: c_int) -> String {
    let raw = unsafe { ffi::social_status_str(status) };
    if raw.is_null() {
        return format!("未知错误 ({status})");
    }
    let code = unsafe { CStr::from_ptr(raw) }.to_string_lossy();
    match status {
        ffi::SOCIAL_ERR_NOT_FOUND => format!("未找到目标记录 ({code})"),
        ffi::SOCIAL_ERR_DUPLICATE => format!("记录或关系已存在 ({code})"),
        ffi::SOCIAL_ERR_SELF_LOOP => format!("不允许添加自环好友 ({code})"),
        ffi::SOCIAL_ERR_INVALID_ARG => format!("参数不合法 ({code})"),
        ffi::SOCIAL_ERR_IO => format!("文件读写失败 ({code})"),
        ffi::SOCIAL_ERR_FORMAT => format!("CSV 格式错误 ({code})"),
        ffi::SOCIAL_ERR_OOM => format!("内存不足 ({code})"),
        _ => code.into_owned(),
    }
}

fn check(status: c_int) -> Result<(), String> {
    if status == ffi::SOCIAL_OK {
        Ok(())
    } else {
        Err(status_message(status))
    }
}

fn to_cstring(s: &str, field: &str) -> Result<CString, String> {
    CString::new(s).map_err(|_| format!("{field} 不能包含空字符"))
}

fn c_buf_to_string(buf: &[c_char]) -> String {
    let bytes: Vec<u8> = buf
        .iter()
        .take_while(|&&c| c != 0)
        .map(|&c| c as u8)
        .collect();
    String::from_utf8_lossy(&bytes).into_owned()
}

fn copy_str_to_c_buf(src: &str, dst: &mut [c_char]) {
    dst.fill(0);
    if dst.len() <= 1 {
        return;
    }
    let max_bytes = dst.len() - 1;
    let mut end = 0usize;
    for (idx, ch) in src.char_indices() {
        let next = idx + ch.len_utf8();
        if next > max_bytes {
            break;
        }
        end = next;
    }
    for (i, &b) in src.as_bytes()[..end].iter().enumerate() {
        dst[i] = b as c_char;
    }
}

fn student_from_c(c: &ffi::SocialStudent) -> StudentDto {
    StudentDto {
        id: c_buf_to_string(&c.id),
        name: c_buf_to_string(&c.name),
        gender: c_buf_to_string(&c.gender),
        major: c_buf_to_string(&c.major),
        grade: c.grade,
        degree: c.degree,
    }
}

fn student_to_c(dto: &StudentDto) -> ffi::SocialStudent {
    let mut s = ffi::SocialStudent::default();
    copy_str_to_c_buf(dto.id.trim(), &mut s.id);
    copy_str_to_c_buf(dto.name.trim(), &mut s.name);
    copy_str_to_c_buf(dto.gender.trim(), &mut s.gender);
    copy_str_to_c_buf(dto.major.trim(), &mut s.major);
    s.grade = dto.grade;
    s.degree = 0;
    s
}

fn students_from_list(list: &ffi::SocialStudentList) -> Vec<StudentDto> {
    if list.items.is_null() || list.count == 0 {
        return Vec::new();
    }
    let slice = unsafe { std::slice::from_raw_parts(list.items, list.count) };
    slice.iter().map(student_from_c).collect()
}

fn edges_from_list(list: &ffi::SocialEdgeList) -> Vec<EdgeDto> {
    if list.items.is_null() || list.count == 0 {
        return Vec::new();
    }
    let slice = unsafe { std::slice::from_raw_parts(list.items, list.count) };
    slice
        .iter()
        .map(|e| EdgeDto {
            u_id: c_buf_to_string(&e.u_id),
            v_id: c_buf_to_string(&e.v_id),
        })
        .collect()
}

fn trace_from_c(trace: &ffi::SocialTrace) -> Vec<TraceStepDto> {
    if trace.steps.is_null() || trace.count == 0 {
        return Vec::new();
    }
    let slice = unsafe { std::slice::from_raw_parts(trace.steps, trace.count) };
    slice
        .iter()
        .map(|s| TraceStepDto {
            kind: s.kind,
            from_id: c_buf_to_string(&s.from_id),
            to_id: c_buf_to_string(&s.to_id),
            depth: s.depth,
        })
        .collect()
}

fn component_stats_from_c(stats: &ffi::SocialComponentStats) -> ComponentStatsDto {
    let component_sizes = if stats.component_sizes.is_null() || stats.component_sizes_len == 0 {
        Vec::new()
    } else {
        unsafe { std::slice::from_raw_parts(stats.component_sizes, stats.component_sizes_len) }
            .to_vec()
    };
    let isolated_students = if stats.isolated_students.is_null() || stats.isolated_students_len == 0
    {
        Vec::new()
    } else {
        unsafe { std::slice::from_raw_parts(stats.isolated_students, stats.isolated_students_len) }
            .iter()
            .map(student_from_c)
            .collect()
    };
    ComponentStatsDto {
        component_count: stats.component_count,
        isolated_count: stats.isolated_count,
        largest_component: stats.largest_component,
        component_sizes,
        isolated_students,
    }
}

fn recommends_from_c(list: &ffi::SocialRecommendList) -> Vec<RecommendItemDto> {
    if list.items.is_null() || list.count == 0 {
        return Vec::new();
    }
    let slice = unsafe { std::slice::from_raw_parts(list.items, list.count) };
    slice
        .iter()
        .map(|item| RecommendItemDto {
            student: student_from_c(&item.student),
            common_friends: item.common_friends,
            score: item.score,
        })
        .collect()
}

/* ============================================================================
 * Safe EngineHandle (exclusively owns *mut SocialEngine)
 * ========================================================================== */

pub struct EngineHandle {
    ptr: *mut ffi::SocialEngine,
}

// Safety: EngineHandle is never aliased; concurrent access is serialized by Mutex.
unsafe impl Send for EngineHandle {}

impl Drop for EngineHandle {
    fn drop(&mut self) {
        if !self.ptr.is_null() {
            unsafe { ffi::social_engine_destroy(self.ptr) };
            self.ptr = std::ptr::null_mut();
        }
    }
}

impl EngineHandle {
    pub fn new() -> Result<Self, String> {
        let ptr = unsafe { ffi::social_engine_create() };
        if ptr.is_null() {
            Err("无法创建 C11 SocialEngine 实例".to_string())
        } else {
            Ok(Self { ptr })
        }
    }

    pub fn raw(&self) -> *mut ffi::SocialEngine {
        self.ptr
    }

    pub fn clear(&mut self) {
        unsafe { ffi::social_engine_clear(self.ptr) };
    }

    pub fn stats(&self) -> Result<EngineStatsDto, String> {
        let mut student_count = 0usize;
        let mut edge_count = 0usize;
        check(unsafe { ffi::social_engine_stats(self.ptr, &mut student_count, &mut edge_count) })?;
        Ok(EngineStatsDto {
            student_count,
            edge_count,
        })
    }

    pub fn import_csv(
        &mut self,
        students_csv: &str,
        edges_csv: &str,
    ) -> Result<ImportReportDto, String> {
        let c_stu = to_cstring(students_csv, "学生 CSV 路径")?;
        let c_edge = to_cstring(edges_csv, "好友边 CSV 路径")?;
        let mut report = ffi::SocialImportReport::default();
        check(unsafe {
            ffi::social_import_csv(self.ptr, c_stu.as_ptr(), c_edge.as_ptr(), &mut report)
        })?;
        Ok(ImportReportDto {
            students_loaded: report.students_loaded,
            students_skipped: report.students_skipped,
            edges_loaded: report.edges_loaded,
            edges_skipped_self_loop: report.edges_skipped_self_loop,
            edges_skipped_duplicate: report.edges_skipped_duplicate,
            edges_skipped_dangling: report.edges_skipped_dangling,
        })
    }

    pub fn export_csv(&self, students_csv: &str, edges_csv: &str) -> Result<(), String> {
        let c_stu = to_cstring(students_csv, "学生 CSV 路径")?;
        let c_edge = to_cstring(edges_csv, "好友边 CSV 路径")?;
        check(unsafe { ffi::social_export_csv(self.ptr, c_stu.as_ptr(), c_edge.as_ptr()) })
    }

    pub fn add_student(&mut self, stu: &StudentDto) -> Result<(), String> {
        let c_stu = student_to_c(stu);
        check(unsafe { ffi::social_add_student(self.ptr, &c_stu) })
    }

    pub fn update_student(&mut self, stu: &StudentDto) -> Result<(), String> {
        let c_stu = student_to_c(stu);
        check(unsafe { ffi::social_update_student(self.ptr, &c_stu) })
    }

    pub fn remove_student(&mut self, id: &str) -> Result<(), String> {
        let c_id = to_cstring(id.trim(), "学号")?;
        check(unsafe { ffi::social_remove_student(self.ptr, c_id.as_ptr()) })
    }

    pub fn get_student(&self, id: &str) -> Result<StudentDto, String> {
        let c_id = to_cstring(id.trim(), "学号")?;
        let mut out = ffi::SocialStudent::default();
        check(unsafe { ffi::social_get_student(self.ptr, c_id.as_ptr(), &mut out) })?;
        Ok(student_from_c(&out))
    }

    pub fn search_students(&self, keyword: &str) -> Result<Vec<StudentDto>, String> {
        let c_kw = to_cstring(keyword, "搜索关键词")?;
        let mut guard = StudentListGuard::default();
        check(unsafe { ffi::social_search_students(self.ptr, c_kw.as_ptr(), &mut guard.0) })?;
        Ok(students_from_list(&guard.0))
    }

    pub fn list_students(&self, offset: usize, limit: usize) -> Result<Vec<StudentDto>, String> {
        let mut guard = StudentListGuard::default();
        check(unsafe { ffi::social_list_students(self.ptr, offset, limit, &mut guard.0) })?;
        Ok(students_from_list(&guard.0))
    }

    pub fn add_friendship(&mut self, id_a: &str, id_b: &str) -> Result<(), String> {
        let ca = to_cstring(id_a.trim(), "学号 A")?;
        let cb = to_cstring(id_b.trim(), "学号 B")?;
        check(unsafe { ffi::social_add_friendship(self.ptr, ca.as_ptr(), cb.as_ptr()) })
    }

    pub fn remove_friendship(&mut self, id_a: &str, id_b: &str) -> Result<(), String> {
        let ca = to_cstring(id_a.trim(), "学号 A")?;
        let cb = to_cstring(id_b.trim(), "学号 B")?;
        check(unsafe { ffi::social_remove_friendship(self.ptr, ca.as_ptr(), cb.as_ptr()) })
    }

    pub fn has_friendship(&self, id_a: &str, id_b: &str) -> Result<bool, String> {
        let ca = to_cstring(id_a.trim(), "学号 A")?;
        let cb = to_cstring(id_b.trim(), "学号 B")?;
        let mut connected: c_int = 0;
        check(unsafe {
            ffi::social_has_friendship(self.ptr, ca.as_ptr(), cb.as_ptr(), &mut connected)
        })?;
        Ok(connected != 0)
    }

    pub fn list_edges(&self) -> Result<Vec<EdgeDto>, String> {
        let mut guard = EdgeListGuard::default();
        check(unsafe { ffi::social_list_edges(self.ptr, &mut guard.0) })?;
        Ok(edges_from_list(&guard.0))
    }

    pub fn get_friends(&self, id: &str) -> Result<Vec<StudentDto>, String> {
        let c_id = to_cstring(id.trim(), "学号")?;
        let mut guard = StudentListGuard::default();
        check(unsafe { ffi::social_get_friends(self.ptr, c_id.as_ptr(), &mut guard.0) })?;
        Ok(students_from_list(&guard.0))
    }

    pub fn get_second_degree_friends(&self, id: &str) -> Result<Vec<StudentDto>, String> {
        let c_id = to_cstring(id.trim(), "学号")?;
        let mut guard = StudentListGuard::default();
        check(unsafe {
            ffi::social_get_second_degree_friends(self.ptr, c_id.as_ptr(), &mut guard.0)
        })?;
        Ok(students_from_list(&guard.0))
    }

    pub fn get_ego_graph(
        &self,
        center_id: &str,
        max_hops: i32,
    ) -> Result<(Vec<StudentDto>, Vec<EdgeDto>), String> {
        let c_id = to_cstring(center_id.trim(), "中心学号")?;
        let mut nodes = StudentListGuard::default();
        let mut edges = EdgeListGuard::default();
        check(unsafe {
            ffi::social_get_ego_graph(
                self.ptr,
                c_id.as_ptr(),
                max_hops as c_int,
                &mut nodes.0,
                &mut edges.0,
            )
        })?;
        Ok((students_from_list(&nodes.0), edges_from_list(&edges.0)))
    }

    pub fn shortest_path(&self, src_id: &str, dst_id: &str) -> Result<PathResultDto, String> {
        let c_src = to_cstring(src_id.trim(), "起点学号")?;
        let c_dst = to_cstring(dst_id.trim(), "终点学号")?;
        let mut path = PathResultGuard::default();
        let mut trace = TraceGuard::default();
        check(unsafe {
            ffi::social_shortest_path(
                self.ptr,
                c_src.as_ptr(),
                c_dst.as_ptr(),
                &mut path.0,
                &mut trace.0,
            )
        })?;
        let nodes = if path.0.nodes.is_null() || path.0.node_count == 0 {
            Vec::new()
        } else {
            unsafe { std::slice::from_raw_parts(path.0.nodes, path.0.node_count) }
                .iter()
                .map(student_from_c)
                .collect()
        };
        Ok(PathResultDto {
            reachable: path.0.reachable != 0,
            hops: path.0.hops,
            nodes,
            trace: trace_from_c(&trace.0),
        })
    }

    pub fn analyze_components(&mut self) -> Result<ComponentStatsDto, String> {
        let mut guard = ComponentStatsGuard::default();
        check(unsafe { ffi::social_analyze_components(self.ptr, &mut guard.0) })?;
        Ok(component_stats_from_c(&guard.0))
    }

    pub fn analyze_components_bfs(&self) -> Result<ComponentStatsDto, String> {
        let mut guard = ComponentStatsGuard::default();
        check(unsafe { ffi::social_analyze_components_bfs(self.ptr, &mut guard.0) })?;
        Ok(component_stats_from_c(&guard.0))
    }

    pub fn simulate_broadcast(
        &self,
        src_id: &str,
        max_steps: i32,
        spread_prob: f64,
        seed: u32,
    ) -> Result<Vec<TraceStepDto>, String> {
        let c_src = to_cstring(src_id.trim(), "源学号")?;
        let mut guard = TraceGuard::default();
        check(unsafe {
            ffi::social_simulate_broadcast(
                self.ptr,
                c_src.as_ptr(),
                max_steps as c_int,
                spread_prob,
                seed,
                &mut guard.0,
            )
        })?;
        Ok(trace_from_c(&guard.0))
    }

    pub fn detect_communities(&self, max_iters: i32) -> Result<CommunityResultDto, String> {
        let mut guard = CommunityResultGuard::default();
        check(unsafe {
            ffi::social_detect_communities(self.ptr, max_iters as c_int, &mut guard.0)
        })?;
        let items = if guard.0.items.is_null() || guard.0.count == 0 {
            Vec::new()
        } else {
            unsafe { std::slice::from_raw_parts(guard.0.items, guard.0.count) }
                .iter()
                .map(|it| CommunityItemDto {
                    student_id: c_buf_to_string(&it.student_id),
                    community_id: it.community_id,
                })
                .collect()
        };
        Ok(CommunityResultDto {
            community_count: guard.0.community_count,
            items,
        })
    }

    pub fn recommend_heap(
        &mut self,
        student_id: &str,
        top_k: usize,
    ) -> Result<Vec<RecommendItemDto>, String> {
        let c_id = to_cstring(student_id.trim(), "学号")?;
        let mut guard = RecommendListGuard::default();
        check(unsafe {
            ffi::social_recommend_friends_heap(self.ptr, c_id.as_ptr(), top_k, &mut guard.0)
        })?;
        Ok(recommends_from_c(&guard.0))
    }

    pub fn recommend_fullsort(
        &mut self,
        student_id: &str,
        top_k: usize,
    ) -> Result<Vec<RecommendItemDto>, String> {
        let c_id = to_cstring(student_id.trim(), "学号")?;
        let mut guard = RecommendListGuard::default();
        check(unsafe {
            ffi::social_recommend_friends_fullsort(self.ptr, c_id.as_ptr(), top_k, &mut guard.0)
        })?;
        Ok(recommends_from_c(&guard.0))
    }

    pub fn get_leaderboard(
        &self,
        by_influence: bool,
        top_k: usize,
    ) -> Result<Vec<RankItemDto>, String> {
        let rank_by = if by_influence {
            ffi::SOCIAL_RANK_BY_INFLUENCE
        } else {
            ffi::SOCIAL_RANK_BY_DEGREE
        };
        let mut guard = RankListGuard::default();
        check(unsafe { ffi::social_get_leaderboard(self.ptr, rank_by, top_k, &mut guard.0) })?;
        let items = if guard.0.items.is_null() || guard.0.count == 0 {
            Vec::new()
        } else {
            unsafe { std::slice::from_raw_parts(guard.0.items, guard.0.count) }
                .iter()
                .map(|it| RankItemDto {
                    student: student_from_c(&it.student),
                    degree: it.degree,
                    influence: it.influence,
                })
                .collect()
        };
        Ok(items)
    }
}
