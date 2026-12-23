use crate::binary::encode_graph_snapshot;
use crate::engine::{
    CommunityResultDto, ComponentStatsDto, EngineHandle, EngineStatsDto, ImportReportDto,
    PathResultDto, RankItemDto, RecommendItemDto, StudentDto, TraceStepDto,
};
use crate::ffi;
use crate::layout::{compute_ego_layout, compute_full_layout};
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet};
use std::ffi::{CStr, CString};
use std::os::raw::{c_char, c_int, c_void};
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use std::time::Instant;
use tauri::{ipc::Response, AppHandle, Emitter, State};

pub struct AppState {
    pub engine: Arc<Mutex<EngineHandle>>,
    pub data_dir: PathBuf,
    pub dirty: Arc<AtomicBool>,
}

pub fn resolve_data_dir() -> PathBuf {
    if let Ok(exe) = std::env::current_exe() {
        if let Some(dir) = exe.parent() {
            let local = dir.join("data");
            if local.join("students_500.csv").exists() {
                return local;
            }
        }
    }
    let dev = PathBuf::from(env!("SOCIAL_DEV_DATA_DIR"));
    if dev.join("students_500.csv").exists() {
        return dev;
    }
    PathBuf::from("data")
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct LoadPresetResponse {
    pub tag: String,
    pub report: ImportReportDto,
    pub stats: EngineStatsDto,
    pub elapsed_ms: f64,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct PageStudentsResponse {
    pub items: Vec<StudentDto>,
    pub total: usize,
    pub offset: usize,
    pub limit: usize,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct NeighborhoodResponse {
    pub center: StudentDto,
    pub first_degree: Vec<StudentDto>,
    pub second_degree: Vec<StudentDto>,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ComponentsAnalysisResponse {
    pub dsu: ComponentStatsDto,
    pub dsu_ms: f64,
    pub bfs_verified: Option<bool>,
    pub bfs_ms: Option<f64>,
}

#[derive(Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct RecommendResponse {
    pub target: StudentDto,
    pub items: Vec<RecommendItemDto>,
    pub heap_ms: f64,
    pub fullsort_verified: Option<bool>,
    pub fullsort_ms: Option<f64>,
}

#[derive(Debug, Serialize, Clone)]
#[serde(rename_all = "camelCase")]
pub struct BenchDatasetResult {
    pub label: String,
    pub loaded: bool,
    pub students: usize,
    pub edges: usize,
    pub warmup_rounds: u32,
    pub timed_rounds: u32,
    pub hash_ms: f64,
    pub hash_stddev_ms: f64,
    pub linear_ms: f64,
    pub linear_stddev_ms: f64,
    pub lookup_ok: bool,
    pub heap_ms: f64,
    pub heap_stddev_ms: f64,
    pub fullsort_ms: f64,
    pub fullsort_stddev_ms: f64,
    pub rec_samples: usize,
    pub rec_match: bool,
    pub dsu_ms: f64,
    pub dsu_stddev_ms: f64,
    pub bfs_ms: f64,
    pub bfs_stddev_ms: f64,
    pub comp_match: bool,
}

#[derive(Debug, Serialize, Clone)]
#[serde(rename_all = "camelCase")]
pub struct DualBenchmarkResult {
    pub res500: BenchDatasetResult,
    pub res5000: BenchDatasetResult,
}

#[derive(Debug, Serialize, Clone)]
#[serde(rename_all = "camelCase")]
struct BenchProgressPayload {
    stage: String,
    percent: u8,
}

#[derive(Debug, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct GraphSnapshotRequest {
    pub mode: String, // "full" | "ego"
    pub center_id: Option<String>,
    pub max_hops: Option<i32>,
    pub extra_ids: Option<Vec<String>>,
}

/* ============================================================================
 * 1. Dataset & Lifecycle Commands
 * ========================================================================== */

#[tauri::command]
pub async fn get_engine_stats(state: State<'_, AppState>) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.stats()
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn load_preset(
    state: State<'_, AppState>,
    tag: String,
) -> Result<LoadPresetResponse, String> {
    let (stu_file, edge_file) = match tag.as_str() {
        "tiny" => ("students_tiny.csv", "edges_tiny.csv"),
        "500" => ("students_500.csv", "edges_500.csv"),
        "5000" => ("students_5000.csv", "edges_5000.csv"),
        _ => return Err(format!("未知预设数据集: {tag}")),
    };
    let stu_path = state.data_dir.join(stu_file);
    let edge_path = state.data_dir.join(edge_file);
    if !stu_path.exists() || !edge_path.exists() {
        return Err(format!(
            "未找到预设数据文件: {} / {}",
            stu_path.display(),
            edge_path.display()
        ));
    }

    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    let stu_str = stu_path.to_string_lossy().into_owned();
    let edge_str = edge_path.to_string_lossy().into_owned();

    tauri::async_runtime::spawn_blocking(move || {
        let t0 = Instant::now();
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let report = guard.import_csv(&stu_str, &edge_str)?;
        dirty.store(false, Ordering::SeqCst);
        let stats = guard.stats()?;
        Ok(LoadPresetResponse {
            tag,
            report,
            stats,
            elapsed_ms: t0.elapsed().as_secs_f64() * 1000.0,
        })
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn import_csv(
    state: State<'_, AppState>,
    students_path: String,
    edges_path: String,
) -> Result<LoadPresetResponse, String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let t0 = Instant::now();
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let report = guard.import_csv(&students_path, &edges_path)?;
        dirty.store(false, Ordering::SeqCst);
        let stats = guard.stats()?;
        Ok(LoadPresetResponse {
            tag: "custom".to_string(),
            report,
            stats,
            elapsed_ms: t0.elapsed().as_secs_f64() * 1000.0,
        })
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn export_csv(
    state: State<'_, AppState>,
    students_path: String,
    edges_path: String,
) -> Result<(), String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.export_csv(&students_path, &edges_path)?;
        dirty.store(false, Ordering::SeqCst);
        Ok(())
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn clear_engine(state: State<'_, AppState>) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.clear();
        dirty.store(false, Ordering::SeqCst);
        guard.stats()
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

/* ============================================================================
 * 2. Binary Graph Snapshot (High-Performance WebGL2/Canvas2D Transport)
 * ========================================================================== */

#[tauri::command]
pub async fn get_graph_snapshot(
    state: State<'_, AppState>,
    req: GraphSnapshotRequest,
) -> Result<Response, String> {
    let eng = state.engine.clone();
    let bytes = tauri::async_runtime::spawn_blocking(move || -> Result<Vec<u8>, String> {
        let t0 = Instant::now();
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let stats = guard.stats()?;

        if stats.student_count == 0 {
            return encode_graph_snapshot(&[], &[], &[], &[], &[], &[], 0, None, 0.0);
        }

        if req.mode == "ego" {
            // Pick center: requested center or top-degree student via C11 leaderboard API
            let center_id = if let Some(cid) = req.center_id.filter(|s| !s.trim().is_empty()) {
                if guard.get_student(&cid).is_ok() {
                    cid
                } else {
                    pick_default_center(&guard)?
                }
            } else {
                pick_default_center(&guard)?
            };

            let max_hops = req.max_hops.unwrap_or(2).clamp(1, 2);
            let (mut nodes, raw_edges) = guard.get_ego_graph(&center_id, max_hops)?;

            // Collect 1-degree set via C11 API to tag visual ring hops accurately
            let first_set: HashSet<String> = guard
                .get_friends(&center_id)
                .unwrap_or_default()
                .into_iter()
                .map(|s| s.id)
                .collect();

            let mut id_to_idx: HashMap<String, u32> = HashMap::with_capacity(nodes.len() + 16);
            let mut hops: Vec<i32> = Vec::with_capacity(nodes.len() + 16);

            for (i, s) in nodes.iter().enumerate() {
                id_to_idx.insert(s.id.clone(), i as u32);
                let h = if s.id == center_id {
                    0
                } else if first_set.contains(&s.id) {
                    1
                } else {
                    2
                };
                hops.push(h);
            }

            // Append optional extra pinned nodes (e.g. shortest path nodes beyond ego radius)
            if let Some(extras) = req.extra_ids {
                for ex in extras {
                    if !id_to_idx.contains_key(&ex) {
                        if let Ok(stu) = guard.get_student(&ex) {
                            let idx = nodes.len() as u32;
                            id_to_idx.insert(stu.id.clone(), idx);
                            nodes.push(stu);
                            hops.push(3);
                        }
                    }
                }
            }

            let mut edge_pairs: Vec<(u32, u32)> = Vec::with_capacity(raw_edges.len());
            for e in &raw_edges {
                if let (Some(&u), Some(&v)) = (id_to_idx.get(&e.u_id), id_to_idx.get(&e.v_id)) {
                    edge_pairs.push((u, v));
                }
            }

            drop(guard); // release engine lock before layout calculation
            let layout = compute_ego_layout(&nodes, &hops, &edge_pairs);
            let layout_ms = t0.elapsed().as_secs_f64() * 1000.0;
            encode_graph_snapshot(
                &nodes,
                &layout.positions,
                &layout.major_ids,
                &hops,
                &edge_pairs,
                &layout.major_names,
                1,
                Some(&center_id),
                layout_ms,
            )
        } else {
            let nodes = guard.list_students(0, 0)?;
            let raw_edges = guard.list_edges()?;
            drop(guard); // release lock before parallel layout

            let mut id_to_idx: HashMap<&str, u32> = HashMap::with_capacity(nodes.len());
            for (i, s) in nodes.iter().enumerate() {
                id_to_idx.insert(s.id.as_str(), i as u32);
            }
            let mut edge_pairs: Vec<(u32, u32)> = Vec::with_capacity(raw_edges.len());
            for e in &raw_edges {
                if let (Some(&u), Some(&v)) =
                    (id_to_idx.get(e.u_id.as_str()), id_to_idx.get(e.v_id.as_str()))
                {
                    edge_pairs.push((u, v));
                }
            }
            let hops = vec![-1i32; nodes.len()];
            let layout = compute_full_layout(&nodes, &edge_pairs);
            let layout_ms = t0.elapsed().as_secs_f64() * 1000.0;
            encode_graph_snapshot(
                &nodes,
                &layout.positions,
                &layout.major_ids,
                &hops,
                &edge_pairs,
                &layout.major_names,
                0,
                None,
                layout_ms,
            )
        }
    })
    .await
    .map_err(|e| format!("图布局任务失败: {e}"))??;

    Ok(Response::new(bytes))
}

fn pick_default_center(engine: &EngineHandle) -> Result<String, String> {
    if let Ok(top) = engine.get_leaderboard(false, 1) {
        if let Some(first) = top.into_iter().next() {
            return Ok(first.student.id);
        }
    }
    let first_page = engine.list_students(0, 1)?;
    first_page
        .into_iter()
        .next()
        .map(|s| s.id)
        .ok_or_else(|| "当前图为空".to_string())
}

/* ============================================================================
 * 3. Member A: Data Management & CRUD Commands
 * ========================================================================== */

#[tauri::command]
pub async fn list_students_page(
    state: State<'_, AppState>,
    offset: usize,
    limit: usize,
) -> Result<PageStudentsResponse, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let stats = guard.stats()?;
        let items = guard.list_students(offset, limit)?;
        Ok(PageStudentsResponse {
            items,
            total: stats.student_count,
            offset,
            limit,
        })
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn search_students(
    state: State<'_, AppState>,
    keyword: String,
) -> Result<Vec<StudentDto>, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.search_students(&keyword)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn get_student(
    state: State<'_, AppState>,
    student_id: String,
) -> Result<StudentDto, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.get_student(&student_id)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn add_student(
    state: State<'_, AppState>,
    student: StudentDto,
) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.add_student(&student)?;
        dirty.store(true, Ordering::SeqCst);
        guard.stats()
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn update_student(
    state: State<'_, AppState>,
    student: StudentDto,
) -> Result<(), String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.update_student(&student)?;
        dirty.store(true, Ordering::SeqCst);
        Ok(())
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn remove_student(
    state: State<'_, AppState>,
    student_id: String,
) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.remove_student(&student_id)?;
        dirty.store(true, Ordering::SeqCst);
        guard.stats()
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn add_friendship(
    state: State<'_, AppState>,
    id_a: String,
    id_b: String,
) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.add_friendship(&id_a, &id_b)?;
        dirty.store(true, Ordering::SeqCst);
        guard.stats()
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn remove_friendship(
    state: State<'_, AppState>,
    id_a: String,
    id_b: String,
) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    let dirty = state.dirty.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.remove_friendship(&id_a, &id_b)?;
        dirty.store(true, Ordering::SeqCst);
        guard.stats()
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn has_friendship(
    state: State<'_, AppState>,
    id_a: String,
    id_b: String,
) -> Result<bool, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.has_friendship(&id_a, &id_b)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

/* ============================================================================
 * 4. Member B: Graph Analysis, Trace & Extensions
 * ========================================================================== */

#[tauri::command]
pub async fn get_neighborhood(
    state: State<'_, AppState>,
    student_id: String,
) -> Result<NeighborhoodResponse, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let center = guard.get_student(&student_id)?;
        let first_degree = guard.get_friends(&student_id)?;
        let second_degree = guard.get_second_degree_friends(&student_id)?;
        Ok(NeighborhoodResponse {
            center,
            first_degree,
            second_degree,
        })
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn shortest_path(
    state: State<'_, AppState>,
    src_id: String,
    dst_id: String,
) -> Result<PathResultDto, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.shortest_path(&src_id, &dst_id)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn analyze_components(
    state: State<'_, AppState>,
    verify_bfs: bool,
) -> Result<ComponentsAnalysisResponse, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let t0 = Instant::now();
        let dsu = guard.analyze_components()?;
        let dsu_ms = t0.elapsed().as_secs_f64() * 1000.0;

        let (bfs_verified, bfs_ms) = if verify_bfs {
            let t1 = Instant::now();
            let bfs = guard.analyze_components_bfs()?;
            let elapsed = t1.elapsed().as_secs_f64() * 1000.0;
            (Some(dsu == bfs), Some(elapsed))
        } else {
            (None, None)
        };

        Ok(ComponentsAnalysisResponse {
            dsu,
            dsu_ms,
            bfs_verified,
            bfs_ms,
        })
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn simulate_broadcast(
    state: State<'_, AppState>,
    src_id: String,
    max_steps: i32,
    spread_prob: f64,
    seed: u32,
) -> Result<Vec<TraceStepDto>, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.simulate_broadcast(&src_id, max_steps, spread_prob, seed)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn detect_communities(
    state: State<'_, AppState>,
    max_iters: i32,
) -> Result<CommunityResultDto, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.detect_communities(max_iters)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

/* ============================================================================
 * 5. Member C: Recommendations, Leaderboard & Dual-Scale Benchmark
 * ========================================================================== */

#[tauri::command]
pub async fn recommend_friends(
    state: State<'_, AppState>,
    student_id: String,
    top_k: usize,
    verify_fullsort: bool,
) -> Result<RecommendResponse, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let target = guard.get_student(&student_id)?;
        let t0 = Instant::now();
        let items = guard.recommend_heap(&student_id, top_k)?;
        let heap_ms = t0.elapsed().as_secs_f64() * 1000.0;

        let (fullsort_verified, fullsort_ms) = if verify_fullsort {
            let t1 = Instant::now();
            let full = guard.recommend_fullsort(&student_id, top_k)?;
            let elapsed = t1.elapsed().as_secs_f64() * 1000.0;
            let matched = items.len() == full.len()
                && items.iter().zip(full.iter()).all(|(a, b)| {
                    a.student.id == b.student.id
                        && a.common_friends == b.common_friends
                        && (a.score - b.score).abs() < 1e-12
                });
            (Some(matched), Some(elapsed))
        } else {
            (None, None)
        };

        Ok(RecommendResponse {
            target,
            items,
            heap_ms,
            fullsort_verified,
            fullsort_ms,
        })
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn get_leaderboard(
    state: State<'_, AppState>,
    by_influence: bool,
    top_k: usize,
) -> Result<Vec<RankItemDto>, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.get_leaderboard(by_influence, top_k)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

/// Runs the shared C11 benchmark runner (`app/bench_runner.c`) in a background thread so
/// CLI `social_bench` and Tauri UI always share identical methodology and results.
#[tauri::command]
pub async fn run_dual_benchmark(
    app: AppHandle,
    state: State<'_, AppState>,
) -> Result<DualBenchmarkResult, String> {
    let data_dir = state.data_dir.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let _ = app.emit(
            "bench-progress",
            BenchProgressPayload {
                stage: "正在评测 500 人标准数据集...".to_string(),
                percent: 10,
            },
        );
        let res500 = bench_single_dataset(&data_dir, "500", &app, 10, 45)?;

        let _ = app.emit(
            "bench-progress",
            BenchProgressPayload {
                stage: "正在评测 5000 人大规模数据集...".to_string(),
                percent: 50,
            },
        );
        let res5000 = bench_single_dataset(&data_dir, "5000", &app, 50, 98)?;

        let _ = app.emit(
            "bench-progress",
            BenchProgressPayload {
                stage: "双规模基准测试完成".to_string(),
                percent: 100,
            },
        );
        Ok(DualBenchmarkResult { res500, res5000 })
    })
    .await
    .map_err(|e| format!("基准测试线程异常: {e}"))?
}

extern "C" fn bench_progress_trampoline(stage: *const c_char, percent: c_int, user_data: *mut c_void) {
    if stage.is_null() || user_data.is_null() {
        return;
    }
    let app = unsafe { &*(user_data as *const AppHandle) };
    let msg = unsafe { CStr::from_ptr(stage) }.to_string_lossy().into_owned();
    let _ = app.emit(
        "bench-progress",
        BenchProgressPayload {
            stage: msg,
            percent: percent.clamp(0, 100) as u8,
        },
    );
}

fn bench_single_dataset(
    data_dir: &PathBuf,
    label: &str,
    app: &AppHandle,
    p_start: u8,
    p_end: u8,
) -> Result<BenchDatasetResult, String> {
    let stu_path = data_dir.join(format!("students_{label}.csv"));
    let edge_path = data_dir.join(format!("edges_{label}.csv"));
    if !stu_path.exists() || !edge_path.exists() {
        return Err(format!(
            "缺少 {label} 数据集文件: {}",
            stu_path.display()
        ));
    }

    let c_label = CString::new(label).map_err(|_| "非法数据集标签".to_string())?;
    let c_stu = CString::new(stu_path.to_string_lossy().as_bytes())
        .map_err(|_| "学生 CSV 路径包含 NUL 字节".to_string())?;
    let c_edge = CString::new(edge_path.to_string_lossy().as_bytes())
        .map_err(|_| "边 CSV 路径包含 NUL 字节".to_string())?;

    let mut raw = ffi::SocialBenchResult::default();
    let mut err_buf = vec![0 as c_char; 256];
    let ok = unsafe {
        ffi::social_bench_run_dataset(
            c_label.as_ptr(),
            c_stu.as_ptr(),
            c_edge.as_ptr(),
            p_start as c_int,
            p_end as c_int,
            Some(bench_progress_trampoline),
            app as *const AppHandle as *mut c_void,
            &mut raw,
            err_buf.as_mut_ptr(),
            err_buf.len(),
        )
    };

    if ok == 0 {
        let msg = unsafe { CStr::from_ptr(err_buf.as_ptr()) }
            .to_string_lossy()
            .into_owned();
        return Err(if msg.is_empty() {
            format!("执行 {label} 数据集基准测试失败")
        } else {
            msg
        });
    }

    let label_str = unsafe { CStr::from_ptr(raw.label.as_ptr()) }
        .to_string_lossy()
        .into_owned();

    Ok(BenchDatasetResult {
        label: label_str,
        loaded: raw.loaded != 0,
        students: raw.students,
        edges: raw.edges,
        warmup_rounds: raw.warmup_rounds,
        timed_rounds: raw.timed_rounds,
        hash_ms: raw.hash_ms,
        hash_stddev_ms: raw.hash_stddev_ms,
        linear_ms: raw.linear_ms,
        linear_stddev_ms: raw.linear_stddev_ms,
        lookup_ok: raw.lookup_ok != 0,
        heap_ms: raw.heap_ms,
        heap_stddev_ms: raw.heap_stddev_ms,
        fullsort_ms: raw.fullsort_ms,
        fullsort_stddev_ms: raw.fullsort_stddev_ms,
        rec_samples: raw.rec_samples,
        rec_match: raw.rec_match != 0,
        dsu_ms: raw.dsu_ms,
        dsu_stddev_ms: raw.dsu_stddev_ms,
        bfs_ms: raw.bfs_ms,
        bfs_stddev_ms: raw.bfs_stddev_ms,
        comp_match: raw.comp_match != 0,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shared_c11_benchmark_runner_works_on_500_dataset() {
        let data_dir = resolve_data_dir();
        let c_label = CString::new("500").unwrap();
        let c_stu = CString::new(data_dir.join("students_500.csv").to_string_lossy().as_bytes())
            .unwrap();
        let c_edge = CString::new(data_dir.join("edges_500.csv").to_string_lossy().as_bytes())
            .unwrap();

        let mut raw = ffi::SocialBenchResult::default();
        let mut err_buf = vec![0 as c_char; 256];
        let ok = unsafe {
            ffi::social_bench_run_dataset(
                c_label.as_ptr(),
                c_stu.as_ptr(),
                c_edge.as_ptr(),
                0,
                100,
                None,
                std::ptr::null_mut(),
                &mut raw,
                err_buf.as_mut_ptr(),
                err_buf.len(),
            )
        };
        assert_eq!(ok, 1, "social_bench_run_dataset failed");
        assert_eq!(raw.loaded, 1);
        assert_eq!(raw.students, 500);
        assert_eq!(raw.edges, 3800);
        assert_eq!(raw.lookup_ok, 1);
        assert_eq!(raw.rec_match, 1);
        assert_eq!(raw.comp_match, 1);
        assert!(raw.hash_ms > 0.0 && raw.linear_ms > 0.0);
        assert!(raw.heap_ms > 0.0 && raw.fullsort_ms > 0.0);
        assert!(raw.dsu_ms > 0.0 && raw.bfs_ms > 0.0);
    }
}
