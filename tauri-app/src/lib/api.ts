import { invoke } from "@tauri-apps/api/core";
import type {
  CommunityResultDto,
  ComponentsAnalysisResponse,
  DualBenchmarkResult,
  EngineStatsDto,
  GraphSnapshot,
  GraphViewMode,
  LoadPresetResponse,
  NeighborhoodResponse,
  PageStudentsResponse,
  PathResultDto,
  RankItemDto,
  RecommendResponse,
  StudentDto,
  TraceStepDto,
} from "../types/social";

const CSNG_MAGIC = 0x43534e47; // "CSNG"
const CSNG_VERSION = 1;
const CSNG_HEADER_BYTES = 32;
const CSNG_BYTES_PER_NODE = 24; // positions(8) + degrees(4) + grades(4) + majorIds(4) + hops(4)
const CSNG_BYTES_PER_EDGE = 8;  // edges(2 x u32)

function isStringArrayWithLen(value: unknown, expectedLen: number): value is string[] {
  return (
    Array.isArray(value) &&
    value.length === expectedLen &&
    value.every((item) => typeof item === "string")
  );
}

export function decodeGraphSnapshot(raw: ArrayBuffer): GraphSnapshot {
  if (!(raw instanceof ArrayBuffer) || raw.byteLength < CSNG_HEADER_BYTES) {
    const actualLen = raw instanceof ArrayBuffer ? raw.byteLength : -1;
    throw new Error(
      `非法图快照二进制帧长度 (actual=${actualLen}, min=${CSNG_HEADER_BYTES})`
    );
  }

  const view = new DataView(raw);
  const magic = view.getUint32(0, true);
  if (magic !== CSNG_MAGIC) {
    throw new Error(`非法图快照二进制格式 (magic=0x${magic.toString(16)})`);
  }

  const version = view.getUint32(4, true);
  if (version !== CSNG_VERSION) {
    throw new Error(
      `不支持的图快照协议版本 (version=${version}, expected=${CSNG_VERSION})`
    );
  }

  const nodeCount = view.getUint32(8, true);
  const edgeCount = view.getUint32(12, true);
  const modeCode = view.getUint32(16, true);
  const maxDegree = view.getUint32(20, true);
  const metaLen = view.getUint32(24, true);

  if (modeCode !== 0 && modeCode !== 1) {
    throw new Error(`非法图快照视图模式 (mode=${modeCode})`);
  }

  const expectedBytes =
    CSNG_HEADER_BYTES +
    nodeCount * CSNG_BYTES_PER_NODE +
    edgeCount * CSNG_BYTES_PER_EDGE +
    metaLen;
  if (!Number.isSafeInteger(expectedBytes) || raw.byteLength !== expectedBytes) {
    throw new Error(
      `图快照二进制帧长度校验失败 (actual=${raw.byteLength}, expected=${expectedBytes})`
    );
  }

  let offset = CSNG_HEADER_BYTES;
  const positions = new Float32Array(raw, offset, nodeCount * 2);
  offset += nodeCount * 8;

  const degrees = new Uint32Array(raw, offset, nodeCount);
  offset += nodeCount * 4;

  const grades = new Int32Array(raw, offset, nodeCount);
  offset += nodeCount * 4;

  const majorIds = new Uint32Array(raw, offset, nodeCount);
  offset += nodeCount * 4;

  const hops = new Int32Array(raw, offset, nodeCount);
  offset += nodeCount * 4;

  const edges = new Uint32Array(raw, offset, edgeCount * 2);
  offset += edgeCount * 8;

  const metaBytes = new Uint8Array(raw, offset, metaLen);
  const metaJson = new TextDecoder("utf-8").decode(metaBytes);
  let parsed: unknown;
  try {
    parsed = JSON.parse(metaJson);
  } catch (err) {
    throw new Error(`图快照元数据 JSON 解析失败: ${String(err)}`);
  }

  if (typeof parsed !== "object" || parsed === null) {
    throw new Error("图快照元数据格式无效");
  }
  const meta = parsed as Record<string, unknown>;
  if (
    !isStringArrayWithLen(meta.ids, nodeCount) ||
    !isStringArrayWithLen(meta.names, nodeCount) ||
    !isStringArrayWithLen(meta.genders, nodeCount) ||
    !isStringArrayWithLen(meta.majors, nodeCount) ||
    !Array.isArray(meta.majorPaletteNames) ||
    !meta.majorPaletteNames.every((item) => typeof item === "string") ||
    (meta.centerId !== null && typeof meta.centerId !== "string") ||
    typeof meta.layoutMs !== "number" ||
    !Number.isFinite(meta.layoutMs)
  ) {
    throw new Error("图快照元数据字段缺失或与节点数不匹配");
  }

  const ids = meta.ids;
  const names = meta.names;
  const genders = meta.genders;
  const majors = meta.majors;
  const majorPaletteNames = meta.majorPaletteNames;
  const centerId = meta.centerId;
  const layoutMs = meta.layoutMs;

  const idToIndex = new Map<string, number>();
  for (let i = 0; i < ids.length; i++) {
    idToIndex.set(ids[i], i);
  }

  return {
    nodeCount,
    edgeCount,
    mode: modeCode === 1 ? "ego" : "full",
    maxDegree,
    positions,
    degrees,
    grades,
    majorIds,
    hops,
    edges,
    ids,
    names,
    genders,
    majors,
    majorPaletteNames,
    centerId,
    layoutMs,
    idToIndex,
  };
}

export const socialApi = {
  getEngineStats: () => invoke<EngineStatsDto>("get_engine_stats"),

  loadPreset: (tag: "tiny" | "500" | "5000") =>
    invoke<LoadPresetResponse>("load_preset", { tag }),

  importCsv: (studentsPath: string, edgesPath: string) =>
    invoke<LoadPresetResponse>("import_csv", { studentsPath, edgesPath }),

  exportCsv: (studentsPath: string, edgesPath: string) =>
    invoke<void>("export_csv", { studentsPath, edgesPath }),

  clearEngine: () => invoke<EngineStatsDto>("clear_engine"),

  getGraphSnapshot: async (req: {
    mode: GraphViewMode;
    centerId?: string | null;
    maxHops?: number;
    extraIds?: string[];
  }): Promise<GraphSnapshot> => {
    const raw = await invoke<ArrayBuffer>("get_graph_snapshot", {
      req: {
        mode: req.mode,
        centerId: req.centerId ?? null,
        maxHops: req.maxHops ?? 2,
        extraIds: req.extraIds ?? null,
      },
    });
    return decodeGraphSnapshot(raw);
  },

  listStudentsPage: (offset: number, limit: number) =>
    invoke<PageStudentsResponse>("list_students_page", { offset, limit }),

  searchStudents: (keyword: string) =>
    invoke<StudentDto[]>("search_students", { keyword }),

  getStudent: (studentId: string) =>
    invoke<StudentDto>("get_student", { studentId }),

  addStudent: (student: StudentDto) =>
    invoke<EngineStatsDto>("add_student", { student }),

  updateStudent: (student: StudentDto) =>
    invoke<void>("update_student", { student }),

  removeStudent: (studentId: string) =>
    invoke<EngineStatsDto>("remove_student", { studentId }),

  addFriendship: (idA: string, idB: string) =>
    invoke<EngineStatsDto>("add_friendship", { idA, idB }),

  removeFriendship: (idA: string, idB: string) =>
    invoke<EngineStatsDto>("remove_friendship", { idA, idB }),

  hasFriendship: (idA: string, idB: string) =>
    invoke<boolean>("has_friendship", { idA, idB }),

  getNeighborhood: (studentId: string) =>
    invoke<NeighborhoodResponse>("get_neighborhood", { studentId }),

  shortestPath: (srcId: string, dstId: string) =>
    invoke<PathResultDto>("shortest_path", { srcId, dstId }),

  analyzeComponents: (verifyBfs: boolean) =>
    invoke<ComponentsAnalysisResponse>("analyze_components", { verifyBfs }),

  simulateBroadcast: (
    srcId: string,
    maxSteps: number,
    spreadProb: number,
    seed: number
  ) =>
    invoke<TraceStepDto[]>("simulate_broadcast", {
      srcId,
      maxSteps,
      spreadProb,
      seed,
    }),

  detectCommunities: (maxIters: number) =>
    invoke<CommunityResultDto>("detect_communities", { maxIters }),

  recommendFriends: (
    studentId: string,
    topK: number,
    verifyFullsort: boolean
  ) =>
    invoke<RecommendResponse>("recommend_friends", {
      studentId,
      topK,
      verifyFullsort,
    }),

  getLeaderboard: (byInfluence: boolean, topK: number) =>
    invoke<RankItemDto[]>("get_leaderboard", { byInfluence, topK }),

  runDualBenchmark: () => invoke<DualBenchmarkResult>("run_dual_benchmark"),
};
