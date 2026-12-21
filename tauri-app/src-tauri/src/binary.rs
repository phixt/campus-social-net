use crate::engine::StudentDto;
use serde::Serialize;

const MAGIC: u32 = 0x4353_4E47; // "CSNG"
const VERSION: u32 = 1;

#[derive(Serialize)]
#[serde(rename_all = "camelCase")]
struct SnapshotMeta<'a> {
    ids: Vec<&'a str>,
    names: Vec<&'a str>,
    genders: Vec<&'a str>,
    majors: Vec<&'a str>,
    major_palette_names: &'a [String],
    center_id: Option<&'a str>,
    layout_ms: f64,
}

/// Encode a graph snapshot into a compact little-endian binary payload for zero-parse TypedArray
/// ingestion in WebGL2 / Canvas2D.
///
/// Binary layout (4-byte aligned):
/// - [0..32)   Header: 8 x u32 = [magic, version, node_count, edge_count, mode, max_degree, meta_len, 0]
/// - positions: node_count * 2 * f32
/// - degrees:   node_count * u32
/// - grades:    node_count * i32
/// - major_ids: node_count * u32
/// - hops:      node_count * i32
/// - edges:     edge_count * 2 * u32
/// - meta_json: meta_len UTF-8 bytes
#[allow(clippy::too_many_arguments)]
pub fn encode_graph_snapshot(
    nodes: &[StudentDto],
    positions: &[[f32; 2]],
    major_ids: &[u32],
    hops: &[i32],
    edges: &[(u32, u32)],
    major_palette_names: &[String],
    mode: u32,
    center_id: Option<&str>,
    layout_ms: f64,
) -> Result<Vec<u8>, String> {
    let n = nodes.len();
    let e = edges.len();
    let max_degree = nodes
        .iter()
        .map(|s| s.degree.max(0) as u32)
        .max()
        .unwrap_or(0);

    let meta = SnapshotMeta {
        ids: nodes.iter().map(|s| s.id.as_str()).collect(),
        names: nodes.iter().map(|s| s.name.as_str()).collect(),
        genders: nodes.iter().map(|s| s.gender.as_str()).collect(),
        majors: nodes.iter().map(|s| s.major.as_str()).collect(),
        major_palette_names,
        center_id,
        layout_ms,
    };
    let meta_bytes =
        serde_json::to_vec(&meta).map_err(|err| format!("序列化图元数据失败: {err}"))?;

    let total_bytes = 32
        + n * 8 // positions (2 x f32)
        + n * 4 // degrees
        + n * 4 // grades
        + n * 4 // major_ids
        + n * 4 // hops
        + e * 8 // edges (2 x u32)
        + meta_bytes.len();

    let mut buf = Vec::with_capacity(total_bytes);

    // Header (8 x u32 = 32 bytes)
    buf.extend_from_slice(&MAGIC.to_le_bytes());
    buf.extend_from_slice(&VERSION.to_le_bytes());
    buf.extend_from_slice(&(n as u32).to_le_bytes());
    buf.extend_from_slice(&(e as u32).to_le_bytes());
    buf.extend_from_slice(&mode.to_le_bytes());
    buf.extend_from_slice(&max_degree.to_le_bytes());
    buf.extend_from_slice(&(meta_bytes.len() as u32).to_le_bytes());
    buf.extend_from_slice(&0u32.to_le_bytes());

    // Positions
    for p in positions {
        buf.extend_from_slice(&p[0].to_le_bytes());
        buf.extend_from_slice(&p[1].to_le_bytes());
    }
    // Degrees
    for s in nodes {
        buf.extend_from_slice(&(s.degree.max(0) as u32).to_le_bytes());
    }
    // Grades
    for s in nodes {
        buf.extend_from_slice(&s.grade.to_le_bytes());
    }
    // Major IDs
    for &mid in major_ids {
        buf.extend_from_slice(&mid.to_le_bytes());
    }
    // Hops
    for &h in hops {
        buf.extend_from_slice(&h.to_le_bytes());
    }
    // Edges
    for &(u, v) in edges {
        buf.extend_from_slice(&u.to_le_bytes());
        buf.extend_from_slice(&v.to_le_bytes());
    }
    // Trailing UTF-8 JSON metadata
    buf.extend_from_slice(&meta_bytes);

    Ok(buf)
}
