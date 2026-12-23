mod binary;
mod commands;
mod engine;
mod ffi;
mod layout;

use commands::{resolve_data_dir, AppState};
use engine::EngineHandle;
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::{Arc, Mutex};
use tauri::{Manager, WindowEvent};
use tauri_plugin_dialog::{DialogExt, MessageDialogButtons, MessageDialogKind};

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    let engine = EngineHandle::new().expect("failed to initialize C11 SocialEngine");
    let data_dir = resolve_data_dir();
    let dirty = Arc::new(AtomicBool::new(false));
    let close_prompt_open = Arc::new(AtomicBool::new(false));

    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .manage(AppState {
            engine: Arc::new(Mutex::new(engine)),
            data_dir,
            dirty,
        })
        .on_window_event(move |window, event| {
            if let WindowEvent::CloseRequested { api, .. } = event {
                let state = window.state::<AppState>();
                if state.dirty.load(Ordering::SeqCst) {
                    api.prevent_close();
                    if close_prompt_open.swap(true, Ordering::SeqCst) {
                        return;
                    }
                    let win = window.clone();
                    let flag = close_prompt_open.clone();
                    window
                        .dialog()
                        .message("当前有尚未导出保存的数据修改。\n直接退出将丢失这些修改，确定要退出吗？")
                        .title("未保存的修改")
                        .kind(MessageDialogKind::Warning)
                        .buttons(MessageDialogButtons::OkCancelCustom(
                            "丢弃并退出".to_string(),
                            "取消".to_string(),
                        ))
                        .show(move |confirmed| {
                            flag.store(false, Ordering::SeqCst);
                            if confirmed {
                                let _ = win.destroy();
                            }
                        });
                }
            }
        })
        .invoke_handler(tauri::generate_handler![
            commands::get_engine_stats,
            commands::load_preset,
            commands::import_csv,
            commands::export_csv,
            commands::clear_engine,
            commands::get_graph_snapshot,
            commands::list_students_page,
            commands::search_students,
            commands::get_student,
            commands::add_student,
            commands::update_student,
            commands::remove_student,
            commands::add_friendship,
            commands::remove_friendship,
            commands::has_friendship,
            commands::get_neighborhood,
            commands::shortest_path,
            commands::analyze_components,
            commands::simulate_broadcast,
            commands::detect_communities,
            commands::recommend_friends,
            commands::get_leaderboard,
            commands::run_dual_benchmark,
        ])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::binary::encode_graph_snapshot;
    use crate::layout::compute_full_layout;
    use std::collections::HashMap;
    use std::time::Instant;

    #[test]
    fn verify_c11_ffi_contract_and_5000_layout() {
        let data_dir = resolve_data_dir();
        assert!(
            data_dir.join("students_tiny.csv").exists(),
            "data dir not found: {}",
            data_dir.display()
        );

        // 1) Golden truth on tiny dataset
        let mut eng = EngineHandle::new().expect("create engine");
        let rep = eng
            .import_csv(
                &data_dir.join("students_tiny.csv").to_string_lossy(),
                &data_dir.join("edges_tiny.csv").to_string_lossy(),
            )
            .expect("import tiny");
        assert_eq!(rep.students_loaded, 14);
        assert_eq!(rep.edges_loaded, 17);

        let path = eng.shortest_path("S001", "S010").expect("shortest path");
        assert!(path.reachable);
        assert_eq!(path.hops, 4);

        let unreach = eng.shortest_path("S001", "S011").expect("unreachable");
        assert!(!unreach.reachable);
        assert_eq!(unreach.hops, -1);

        let rec_heap = eng.recommend_heap("S001", 10).expect("heap rec");
        let rec_full = eng.recommend_fullsort("S001", 10).expect("full rec");
        assert_eq!(rec_heap.len(), 3);
        assert_eq!(rec_heap[0].student.id, "S005");
        assert_eq!(rec_heap[0].common_friends, 3);
        assert_eq!(rec_heap.len(), rec_full.len());
        for (a, b) in rec_heap.iter().zip(rec_full.iter()) {
            assert_eq!(a.student.id, b.student.id);
            assert_eq!(a.common_friends, b.common_friends);
        }

        let dsu = eng.analyze_components().expect("dsu");
        let bfs = eng.analyze_components_bfs().expect("bfs");
        assert_eq!(dsu, bfs);
        assert_eq!(dsu.component_count, 3);
        assert_eq!(dsu.largest_component, 10);
        assert_eq!(dsu.isolated_count, 1);

        // 2) 5000-node full graph load + parallel layout + binary encode benchmark
        let t_imp = Instant::now();
        let rep5k = eng
            .import_csv(
                &data_dir.join("students_5000.csv").to_string_lossy(),
                &data_dir.join("edges_5000.csv").to_string_lossy(),
            )
            .expect("import 5000");
        let import_ms = t_imp.elapsed().as_secs_f64() * 1000.0;
        assert_eq!(rep5k.students_loaded, 5000);
        assert_eq!(rep5k.edges_loaded, 40000);

        let t_lay = Instant::now();
        let nodes = eng.list_students(0, 0).expect("list 5000");
        let edges = eng.list_edges().expect("edges 40000");
        let mut id_map: HashMap<&str, u32> = HashMap::with_capacity(nodes.len());
        for (i, s) in nodes.iter().enumerate() {
            id_map.insert(s.id.as_str(), i as u32);
        }
        let pairs: Vec<(u32, u32)> = edges
            .iter()
            .filter_map(|e| Some((*id_map.get(e.u_id.as_str())?, *id_map.get(e.v_id.as_str())?)))
            .collect();
        let layout = compute_full_layout(&nodes, &pairs);
        let hops = vec![-1i32; nodes.len()];
        let layout_ms = t_lay.elapsed().as_secs_f64() * 1000.0;
        let payload = encode_graph_snapshot(
            &nodes,
            &layout.positions,
            &layout.major_ids,
            &hops,
            &pairs,
            &layout.major_names,
            0,
            None,
            layout_ms,
        )
        .expect("encode binary");

        assert_eq!(u32::from_le_bytes(payload[0..4].try_into().unwrap()), 0x4353_4E47);
        assert_eq!(u32::from_le_bytes(payload[8..12].try_into().unwrap()), 5000);
        assert_eq!(u32::from_le_bytes(payload[12..16].try_into().unwrap()), 40000);
        println!(
            "[5000-scale FFI + Parallel Layout] import={:.2}ms, list+layout={:.2}ms, binary_payload={} KB",
            import_ms,
            layout_ms,
            payload.len() / 1024
        );
    }
}
