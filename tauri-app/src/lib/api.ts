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

function decodeGraphSnapshot(raw: ArrayBuffer): GraphSnapshot {
  const view = new DataView(raw);
  const magic = view.getUint32(0, true);
  if (magic !== CSNG_MAGIC) {
    throw new Error(`非法图快照二进制格式 (magic=0x${magic.toString(16)})`);
  }
  const nodeCount = view.getUint32(8, true);
  const edgeCount = view.getUint32(12, true);
  const modeCode = view.getUint32(16, true);
  const maxDegree = view.getUint32(20, true);
  const metaLen = view.getUint32(24, true);

  let offset = 32;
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
  const meta = JSON.parse(metaJson) as {
    ids: string[];
    names: string[];
    genders: string[];
    majors: string[];
    majorPaletteNames: string[];
    centerId: string | null;
    layoutMs: number;
  };

  const idToIndex = new Map<string, number>();
  for (let i = 0; i < meta.ids.length; i++) {
    idToIndex.set(meta.ids[i], i);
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
    ids: meta.ids,
    names: meta.names,
    genders: meta.genders,
    majors: meta.majors,
    majorPaletteNames: meta.majorPaletteNames,
    centerId: meta.centerId,
    layoutMs: meta.layoutMs,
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
