use crate::engine::StudentDto;
use rayon::prelude::*;
use std::collections::{BTreeMap, HashMap};
use std::f32::consts::PI;

/// Pure visual 2D layout output (strictly L4 presentation layer; zero business/graph algorithms).
pub struct LayoutOutput {
    pub positions: Vec<[f32; 2]>,
    pub major_ids: Vec<u32>,
    pub major_names: Vec<String>,
}

/// Assign each distinct major a deterministic index (sorted alphabetically).
fn assign_majors(nodes: &[StudentDto]) -> (Vec<u32>, Vec<String>) {
    let mut unique: BTreeMap<&str, u32> = BTreeMap::new();
    for s in nodes {
        unique.entry(s.major.as_str()).or_insert(0);
    }
    let mut names = Vec::with_capacity(unique.len());
    for (idx, (name, slot)) in unique.iter_mut().enumerate() {
        *slot = idx as u32;
        names.push((*name).to_string());
    }
    let major_ids = nodes
        .iter()
        .map(|s| *unique.get(s.major.as_str()).unwrap_or(&0))
        .collect();
    (major_ids, names)
}

/// Compute full-graph 2D coordinates:
/// - N <= 64: Fruchterman-Reingold force layout (clean, balanced for tiny datasets)
/// - N > 64: Major-clustered golden-spiral layout + Rayon-parallel local edge-spring polish
pub fn compute_full_layout(nodes: &[StudentDto], edges: &[(u32, u32)]) -> LayoutOutput {
    let n = nodes.len();
    let (major_ids, major_names) = assign_majors(nodes);
    if n == 0 {
        return LayoutOutput {
            positions: Vec::new(),
            major_ids,
            major_names,
        };
    }

    let positions = if n <= 64 {
        small_force_layout(nodes, edges)
    } else {
        clustered_parallel_layout(nodes, &major_ids, major_names.len(), edges)
    };

    LayoutOutput {
        positions,
        major_ids,
        major_names,
    }
}

/// Compute Ego concentric layout:
/// hop 0 at origin, hop 1 on inner ring, hop 2 grouped near connected hop-1 neighbor on outer ring,
/// hop >= 3 (extra pinned path nodes) on outermost ring.
pub fn compute_ego_layout(
    nodes: &[StudentDto],
    hops: &[i32],
    edges: &[(u32, u32)],
) -> LayoutOutput {
    let n = nodes.len();
    let (major_ids, major_names) = assign_majors(nodes);
    let mut positions = vec![[0.0f32, 0.0f32]; n];
    if n == 0 {
        return LayoutOutput {
            positions,
            major_ids,
            major_names,
        };
    }

    let mut ring1: Vec<usize> = Vec::new();
    let mut ring2: Vec<usize> = Vec::new();
    let mut ring3: Vec<usize> = Vec::new();

    for (i, &h) in hops.iter().enumerate() {
        match h {
            0 => positions[i] = [0.0, 0.0],
            1 => ring1.push(i),
            2 => ring2.push(i),
            _ => ring3.push(i),
        }
    }

    // Place ring 1 evenly
    let r1 = (150.0 + (ring1.len() as f32) * 3.5).clamp(160.0, 320.0);
    let mut ring1_angle: HashMap<usize, f32> = HashMap::with_capacity(ring1.len());
    for (k, &idx) in ring1.iter().enumerate() {
        let angle = -PI / 2.0 + (2.0 * PI * k as f32) / (ring1.len().max(1) as f32);
        positions[idx] = [r1 * angle.cos(), r1 * angle.sin()];
        ring1_angle.insert(idx, angle);
    }

    // Find an anchor ring-1 angle for each ring-2 node to keep radial edges clean
    let mut ring2_anchor: Vec<(usize, f32)> = Vec::with_capacity(ring2.len());
    let mut neighbor_r1: HashMap<usize, Vec<f32>> = HashMap::new();
    for &(u, v) in edges {
        let (ui, vi) = (u as usize, v as usize);
        if let Some(&ang) = ring1_angle.get(&ui) {
            if hops.get(vi).copied() == Some(2) {
                neighbor_r1.entry(vi).or_default().push(ang);
            }
        }
        if let Some(&ang) = ring1_angle.get(&vi) {
            if hops.get(ui).copied() == Some(2) {
                neighbor_r1.entry(ui).or_default().push(ang);
            }
        }
    }

    for (k, &idx) in ring2.iter().enumerate() {
        let angle = if let Some(angs) = neighbor_r1.get(&idx) {
            let (mut sx, mut sy) = (0.0f32, 0.0f32);
            for &a in angs {
                sx += a.cos();
                sy += a.sin();
            }
            if sx.abs() + sy.abs() > 1e-4 {
                sy.atan2(sx)
            } else {
                -PI / 2.0 + 2.0 * PI * (k as f32) / (ring2.len().max(1) as f32)
            }
        } else {
            -PI / 2.0 + 2.0 * PI * (k as f32) / (ring2.len().max(1) as f32)
        };
        ring2_anchor.push((idx, angle));
    }

    // Sort ring-2 by anchor angle and place across 1-2 staggered outer bands if dense
    ring2_anchor.sort_by(|a, b| a.1.total_cmp(&b.1));
    let m2 = ring2_anchor.len();
    let r2_base = r1 + (170.0 + (m2 as f32).sqrt() * 20.0).clamp(180.0, 440.0);
    let bands = if m2 > 140 {
        3
    } else if m2 > 55 {
        2
    } else {
        1
    };
    for (k, (idx, _)) in ring2_anchor.into_iter().enumerate() {
        let angle = -PI / 2.0 + 2.0 * PI * (k as f32) / (m2.max(1) as f32);
        let band = (k % bands) as f32;
        let r = r2_base + band * 52.0;
        positions[idx] = [r * angle.cos(), r * angle.sin()];
    }

    // Outermost ring for extra pinned nodes (e.g., long shortest-path endpoints)
    if !ring3.is_empty() {
        let r3 = r2_base + (bands as f32) * 52.0 + 95.0;
        for (k, &idx) in ring3.iter().enumerate() {
            let angle = -PI / 2.0 + 2.0 * PI * (k as f32) / (ring3.len() as f32);
            positions[idx] = [r3 * angle.cos(), r3 * angle.sin()];
        }
    }

    LayoutOutput {
        positions,
        major_ids,
        major_names,
    }
}

fn small_force_layout(nodes: &[StudentDto], edges: &[(u32, u32)]) -> Vec<[f32; 2]> {
    let n = nodes.len();
    let init_r = 220.0f32;
    let mut pos: Vec<[f32; 2]> = (0..n)
        .map(|i| {
            let angle = 2.0 * PI * (i as f32) / (n as f32);
            let jitter = 1.0 + ((i % 3) as f32 - 1.0) * 0.08;
            [init_r * jitter * angle.cos(), init_r * jitter * angle.sin()]
        })
        .collect();

    let area = 680.0f32 * 680.0f32;
    let k = (area / (n as f32)).sqrt() * 0.92;
    let k2 = k * k;
    let iterations = 160;
    let mut temp = 120.0f32;
    let cooling = temp / (iterations as f32 + 1.0);
    let mut disp = vec![[0.0f32, 0.0f32]; n];

    for _ in 0..iterations {
        for d in &mut disp {
            *d = [0.0, 0.0];
        }
        // Repulsion
        for i in 0..n {
            for j in (i + 1)..n {
                let dx = pos[i][0] - pos[j][0];
                let dy = pos[i][1] - pos[j][1];
                let dist2 = dx * dx + dy * dy + 0.01;
                let dist = dist2.sqrt();
                let force = k2 / dist;
                let fx = (dx / dist) * force;
                let fy = (dy / dist) * force;
                disp[i][0] += fx;
                disp[i][1] += fy;
                disp[j][0] -= fx;
                disp[j][1] -= fy;
            }
        }
        // Attraction
        for &(u, v) in edges {
            let (ui, vi) = (u as usize, v as usize);
            let dx = pos[ui][0] - pos[vi][0];
            let dy = pos[ui][1] - pos[vi][1];
            let dist = (dx * dx + dy * dy + 0.01).sqrt();
            let force = (dist * dist) / k;
            let fx = (dx / dist) * force;
            let fy = (dy / dist) * force;
            disp[ui][0] -= fx;
            disp[ui][1] -= fy;
            disp[vi][0] += fx;
            disp[vi][1] += fy;
        }
        // Mild gravity to keep disconnected components tidy
        for i in 0..n {
            disp[i][0] -= pos[i][0] * 0.08;
            disp[i][1] -= pos[i][1] * 0.08;
            let len = (disp[i][0] * disp[i][0] + disp[i][1] * disp[i][1]).sqrt();
            if len > 1e-4 {
                let step = len.min(temp);
                pos[i][0] += (disp[i][0] / len) * step;
                pos[i][1] += (disp[i][1] / len) * step;
            }
        }
        temp = (temp - cooling).max(1.0);
    }

    // Center around (0, 0)
    let (mut cx, mut cy) = (0.0f32, 0.0f32);
    for p in &pos {
        cx += p[0];
        cy += p[1];
    }
    cx /= n as f32;
    cy /= n as f32;
    for p in &mut pos {
        p[0] -= cx;
        p[1] -= cy;
    }
    pos
}

fn clustered_parallel_layout(
    nodes: &[StudentDto],
    major_ids: &[u32],
    major_count: usize,
    edges: &[(u32, u32)],
) -> Vec<[f32; 2]> {
    let n = nodes.len();
    let num_clusters = major_count.max(1);
    let mut clusters: Vec<Vec<usize>> = vec![Vec::new(); num_clusters];
    for (idx, &mid) in major_ids.iter().enumerate() {
        clusters[mid as usize].push(idx);
    }

    // Sort each cluster by degree descending so hubs sit near cluster core
    for group in &mut clusters {
        group.sort_unstable_by(|&a, &b| {
            nodes[b]
                .degree
                .cmp(&nodes[a].degree)
                .then_with(|| nodes[a].id.cmp(&nodes[b].id))
        });
    }

    // Compute cluster centers on a golden-angle sunflower disk (avoids empty central hole)
    let scale = if n >= 2000 { 2600.0f32 } else { 1150.0f32 };
    let golden_angle = PI * (3.0 - 5.0f32.sqrt());
    let mut cluster_centers = vec![[0.0f32, 0.0f32]; num_clusters];
    for c in 0..num_clusters {
        if num_clusters == 1 {
            cluster_centers[c] = [0.0, 0.0];
        } else {
            let frac = (c as f32 + 0.5) / (num_clusters as f32);
            let r = scale * frac.sqrt();
            let theta = c as f32 * golden_angle;
            cluster_centers[c] = [r * theta.cos(), r * theta.sin()];
        }
    }

    // Initial placement inside each cluster via Vogel phyllotaxis spiral
    let mut pos = vec![[0.0f32, 0.0f32]; n];
    let mut anchor = vec![[0.0f32, 0.0f32]; n];
    let spacing = if n >= 2000 { 25.0f32 } else { 28.0f32 };

    for (c, group) in clusters.iter().enumerate() {
        let [cx, cy] = cluster_centers[c];
        for (rank, &idx) in group.iter().enumerate() {
            let r = spacing * (rank as f32 + 0.35).sqrt();
            let theta = rank as f32 * golden_angle + (c as f32) * 0.7;
            let p = [cx + r * theta.cos(), cy + r * theta.sin()];
            pos[idx] = p;
            anchor[idx] = p;
        }
    }

    // Build light CSR-style adjacency for parallel spring relaxation (pure visual polish)
    let mut adj: Vec<Vec<usize>> = vec![Vec::new(); n];
    for &(u, v) in edges {
        let (ui, vi) = (u as usize, v as usize);
        if ui < n && vi < n {
            adj[ui].push(vi);
            adj[vi].push(ui);
        }
    }

    // Parallel Jacobi-style spring relaxation toward neighbor centroid + anchor retention
    let iters = if n >= 2000 { 14 } else { 22 };
    let mut next_pos = pos.clone();
    for iter in 0..iters {
        let alpha = 0.28f32 * (1.0 - (iter as f32) / (iters as f32 + 2.0));
        next_pos
            .par_iter_mut()
            .enumerate()
            .for_each(|(i, out)| {
                let cur = pos[i];
                let anc = anchor[i];
                let nbrs = &adj[i];
                if nbrs.is_empty() {
                    *out = cur;
                    return;
                }
                let (mut sx, mut sy) = (0.0f32, 0.0f32);
                for &nb in nbrs {
                    sx += pos[nb][0];
                    sy += pos[nb][1];
                }
                let inv = 1.0 / (nbrs.len() as f32);
                let tx = sx * inv;
                let ty = sy * inv;
                // Blend: 55% neighbor centroid + 45% cluster anchor so majors remain legible
                let target_x = tx * 0.55 + anc[0] * 0.45;
                let target_y = ty * 0.55 + anc[1] * 0.45;
                out[0] = cur[0] + (target_x - cur[0]) * alpha;
                out[1] = cur[1] + (target_y - cur[1]) * alpha;
            });
        std::mem::swap(&mut pos, &mut next_pos);
    }

    // Normalize bounding center to (0, 0)
    let (mut min_x, mut max_x) = (f32::MAX, f32::MIN);
    let (mut min_y, mut max_y) = (f32::MAX, f32::MIN);
    for p in &pos {
        min_x = min_x.min(p[0]);
        max_x = max_x.max(p[0]);
        min_y = min_y.min(p[1]);
        max_y = max_y.max(p[1]);
    }
    let ox = (min_x + max_x) * 0.5;
    let oy = (min_y + max_y) * 0.5;
    for p in &mut pos {
        p[0] -= ox;
        p[1] -= oy;
    }

    pos
}
