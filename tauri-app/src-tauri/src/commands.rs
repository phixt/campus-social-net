use crate::binary::encode_graph_snapshot;
use crate::engine::{
    CommunityResultDto, ComponentStatsDto, EngineHandle, EngineStatsDto, ImportReportDto,
    PathResultDto, RankItemDto, RecommendItemDto, StudentDto, TraceStepDto,
};
use crate::ffi;
use crate::layout::{compute_ego_layout, compute_full_layout};
use serde::{Deserialize, Serialize};
use std::collections::{HashMap, HashSet};
use std::ffi::CString;
use std::path::PathBuf;
use std::sync::{Arc, Mutex};
use std::time::Instant;
use tauri::{ipc::Response, AppHandle, Emitter, State};

pub struct AppState {
    pub engine: Arc<Mutex<EngineHandle>>,
    pub data_dir: PathBuf,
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
    pub hash_ms: f64,
    pub linear_ms: f64,
    pub lookup_ok: bool,
    pub heap_ms: f64,
    pub fullsort_ms: f64,
    pub rec_samples: usize,
    pub rec_match: bool,
    pub dsu_ms: f64,
    pub bfs_ms: f64,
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
    let stu_str = stu_path.to_string_lossy().into_owned();
    let edge_str = edge_path.to_string_lossy().into_owned();

    tauri::async_runtime::spawn_blocking(move || {
        let t0 = Instant::now();
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let report = guard.import_csv(&stu_str, &edge_str)?;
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
    tauri::async_runtime::spawn_blocking(move || {
        let t0 = Instant::now();
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        let report = guard.import_csv(&students_path, &edges_path)?;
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
    tauri::async_runtime::spawn_blocking(move || {
        let guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.export_csv(&students_path, &edges_path)
    })
    .await
    .map_err(|e| format!("后台任务失败: {e}"))?
}

#[tauri::command]
pub async fn clear_engine(state: State<'_, AppState>) -> Result<EngineStatsDto, String> {
    let eng = state.engine.clone();
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.clear();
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
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.add_student(&student)?;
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
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.update_student(&student)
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
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.remove_student(&student_id)?;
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
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.add_friendship(&id_a, &id_b)?;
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
    tauri::async_runtime::spawn_blocking(move || {
        let mut guard = eng.lock().map_err(|_| "引擎锁异常".to_string())?;
        guard.remove_friendship(&id_a, &id_b)?;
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

/// Exact mirror of app/social_bench.c running on isolated EngineHandle instances in background.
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

fn next_rand(state: &mut u32) -> u32 {
    *state = state.wrapping_mul(1_103_515_245).wrapping_add(12_345);
    (*state >> 16) & 0x7fff
}

fn bench_single_dataset(
    data_dir: &PathBuf,
    label: &str,
    app: &AppHandle,
    p_start: u8,
    p_end: u8,
) -> Result<BenchDatasetResult, String> {
    const QUERY_ROUNDS: u32 = 10_000;
    const REC_SAMPLES: usize = 200;
    const REC_TOP_K: usize = 10;
    const COMP_ROUNDS: usize = 50;
    const BENCH_SEED: u32 = 20_261_218;
    const MISS_ID: &str = "ZZZ_NOT_EXIST_999999";

    let stu_path = data_dir.join(format!("students_{label}.csv"));
    let edge_path = data_dir.join(format!("edges_{label}.csv"));
    if !stu_path.exists() || !edge_path.exists() {
        return Err(format!(
            "缺少 {label} 数据集文件: {}",
            stu_path.display()
        ));
    }

    let mut engine = EngineHandle::new()?;
    engine.import_csv(
        &stu_path.to_string_lossy(),
        &edge_path.to_string_lossy(),
    )?;
    let stats = engine.stats()?;
    let students = engine.list_students(0, 0)?;

    // Pre-build CStrings so Rust FFI timing measures pure C11 lookup without CString allocation noise
    let c_ids: Vec<CString> = students
        .iter()
        .map(|s| CString::new(s.id.as_str()).unwrap())
        .collect();
    let c_miss = CString::new(MISS_ID).unwrap();

    // 1) Lookup: Hash vs Linear (10,000 queries, 80% hit)
    let mut lookup_ok = true;
    let mut seed = BENCH_SEED;
    let t0 = Instant::now();
    for i in 0..QUERY_ROUNDS {
        let existing = i % 5 != 0;
        let ptr = if existing {
            c_ids[(next_rand(&mut seed) as usize) % c_ids.len()].as_ptr()
        } else {
            c_miss.as_ptr()
        };
        let mut out = ffi::SocialStudent::default();
        let st = unsafe { ffi::social_get_student(engine.raw(), ptr, &mut out) };
        let expected = if existing {
            ffi::SOCIAL_OK
        } else {
            ffi::SOCIAL_ERR_NOT_FOUND
        };
        if st != expected {
            lookup_ok = false;
            break;
        }
    }
    let hash_ms = t0.elapsed().as_secs_f64() * 1000.0;

    let mut linear_ms = 0.0;
    if lookup_ok {
        seed = BENCH_SEED;
        let t1 = Instant::now();
        for i in 0..QUERY_ROUNDS {
            let existing = i % 5 != 0;
            let ptr = if existing {
                c_ids[(next_rand(&mut seed) as usize) % c_ids.len()].as_ptr()
            } else {
                c_miss.as_ptr()
            };
            let mut out = ffi::SocialStudent::default();
            let st = unsafe { ffi::social_get_student_linear(engine.raw(), ptr, &mut out) };
            let expected = if existing {
                ffi::SOCIAL_OK
            } else {
                ffi::SOCIAL_ERR_NOT_FOUND
            };
            if st != expected {
                lookup_ok = false;
                break;
            }
        }
        linear_ms = t1.elapsed().as_secs_f64() * 1000.0;
    }

    let mid1 = p_start + (p_end - p_start) / 3;
    let _ = app.emit(
        "bench-progress",
        BenchProgressPayload {
            stage: format!("{label} 人集：正在对拍 Top-10 推荐（小根堆 vs 全排序）..."),
            percent: mid1,
        },
    );

    // 2) Recommend: Heap vs Fullsort (200 non-isolated students, Top-10)
    let mut rec_match = true;
    let mut rec_samples = 0usize;
    let mut heap_ms = 0.0;
    let mut fullsort_ms = 0.0;
    let mut seed_r = BENCH_SEED + 1;
    let mut attempts = 0usize;

    while rec_samples < REC_SAMPLES && attempts < REC_SAMPLES * 20 {
        attempts += 1;
        let idx = (next_rand(&mut seed_r) as usize) % students.len();
        if students[idx].degree == 0 {
            continue;
        }
        let id = &students[idx].id;

        let th = Instant::now();
        let heap_list = engine.recommend_heap(id, REC_TOP_K)?;
        heap_ms += th.elapsed().as_secs_f64() * 1000.0;

        let tf = Instant::now();
        let full_list = engine.recommend_fullsort(id, REC_TOP_K)?;
        fullsort_ms += tf.elapsed().as_secs_f64() * 1000.0;

        let eq = heap_list.len() == full_list.len()
            && heap_list.iter().zip(full_list.iter()).all(|(a, b)| {
                a.student.id == b.student.id
                    && a.common_friends == b.common_friends
                    && (a.score - b.score).abs() < 1e-12
            });
        if !eq {
            rec_match = false;
            break;
        }
        rec_samples += 1;
    }
    if rec_samples == 0 {
        rec_match = false;
    }

    let mid2 = p_start + ((p_end - p_start) * 2) / 3;
    let _ = app.emit(
        "bench-progress",
        BenchProgressPayload {
            stage: format!("{label} 人集：正在对拍连通分量（并查集 vs BFS，50 轮）..."),
            percent: mid2,
        },
    );

    // 3) Components: DSU rebuild vs BFS (50 rounds)
    let edges = engine.list_edges()?;
    let mut comp_match = !edges.is_empty();
    let mut dsu_ms = 0.0;
    let mut bfs_ms = 0.0;

    if let Some(first_edge) = edges.first() {
        for _ in 0..COMP_ROUNDS {
            let _ = engine.remove_friendship(&first_edge.u_id, &first_edge.v_id);
            let _ = engine.add_friendship(&first_edge.u_id, &first_edge.v_id);

            let td = Instant::now();
            let dsu = engine.analyze_components()?;
            dsu_ms += td.elapsed().as_secs_f64() * 1000.0;

            let tb = Instant::now();
            let bfs = engine.analyze_components_bfs()?;
            bfs_ms += tb.elapsed().as_secs_f64() * 1000.0;

            if dsu != bfs {
                comp_match = false;
                break;
            }
        }
    }

    Ok(BenchDatasetResult {
        label: label.to_string(),
        loaded: true,
        students: stats.student_count,
        edges: stats.edge_count,
        hash_ms,
        linear_ms,
        lookup_ok,
        heap_ms,
        fullsort_ms,
        rec_samples,
        rec_match,
        dsu_ms,
        bfs_ms,
        comp_match,
    })
}
