export interface StudentDto {
  id: string;
  name: string;
  gender: string;
  major: string;
  grade: number;
  degree: number;
}

export interface EngineStatsDto {
  studentCount: number;
  edgeCount: number;
}

export interface ImportReportDto {
  studentsLoaded: number;
  studentsSkipped: number;
  edgesLoaded: number;
  edgesSkippedSelfLoop: number;
  edgesSkippedDuplicate: number;
  edgesSkippedDangling: number;
}

export interface LoadPresetResponse {
  tag: string;
  report: ImportReportDto;
  stats: EngineStatsDto;
  elapsedMs: number;
}

export interface PageStudentsResponse {
  items: StudentDto[];
  total: number;
  offset: number;
  limit: number;
}

export interface TraceStepDto {
  kind: number; // 0=VISIT_NODE, 1=TRAVERSE_EDGE, 2=PATH_NODE, 3=WAVE_SPREAD
  fromId: string;
  toId: string;
  depth: number;
}

export interface PathResultDto {
  reachable: boolean;
  hops: number;
  nodes: StudentDto[];
  trace: TraceStepDto[];
}

export interface ComponentStatsDto {
  componentCount: number;
  isolatedCount: number;
  largestComponent: number;
  componentSizes: number[];
  isolatedStudents: StudentDto[];
}

export interface ComponentsAnalysisResponse {
  dsu: ComponentStatsDto;
  dsuMs: number;
  bfsVerified: boolean | null;
  bfsMs: number | null;
}

export interface NeighborhoodResponse {
  center: StudentDto;
  firstDegree: StudentDto[];
  secondDegree: StudentDto[];
}

export interface CommunityItemDto {
  studentId: string;
  communityId: number;
}

export interface CommunityResultDto {
  communityCount: number;
  items: CommunityItemDto[];
}

export interface RecommendItemDto {
  student: StudentDto;
  commonFriends: number;
  score: number;
}

export interface RecommendResponse {
  target: StudentDto;
  items: RecommendItemDto[];
  heapMs: number;
  fullsortVerified: boolean | null;
  fullsortMs: number | null;
}

export interface RankItemDto {
  student: StudentDto;
  degree: number;
  influence: number;
}

export interface BenchDatasetResult {
  label: string;
  loaded: boolean;
  students: number;
  edges: number;
  warmupRounds: number;
  timedRounds: number;
  hashMs: number;
  hashStddevMs: number;
  linearMs: number;
  linearStddevMs: number;
  lookupOk: boolean;
  heapMs: number;
  heapStddevMs: number;
  fullsortMs: number;
  fullsortStddevMs: number;
  recSamples: number;
  recMatch: boolean;
  dsuMs: number;
  dsuStddevMs: number;
  bfsMs: number;
  bfsStddevMs: number;
  compMatch: boolean;
}

export interface DualBenchmarkResult {
  res500: BenchDatasetResult;
  res5000: BenchDatasetResult;
}

export interface BenchProgressEvent {
  stage: string;
  percent: number;
}

export type GraphViewMode = "full" | "ego";

export interface GraphSnapshot {
  nodeCount: number;
  edgeCount: number;
  mode: GraphViewMode;
  maxDegree: number;
  positions: Float32Array; // length = nodeCount * 2
  degrees: Uint32Array;    // length = nodeCount
  grades: Int32Array;      // length = nodeCount
  majorIds: Uint32Array;   // length = nodeCount
  hops: Int32Array;        // length = nodeCount (-1 in full mode)
  edges: Uint32Array;      // length = edgeCount * 2
  ids: string[];
  names: string[];
  genders: string[];
  majors: string[];
  majorPaletteNames: string[];
  centerId: string | null;
  layoutMs: number;
  idToIndex: Map<string, number>;
}

export interface HighlightState {
  anchorId: string | null;
  firstDegree: Set<string>;
  secondDegree: Set<string>;
  recommended: Set<string>;
  communityMap: Map<string, number> | null;
  pathNodes: string[];
  traceVisitedEdges: Array<[string, string]>;
  traceWaveEdges: Array<[string, string]>;
  traceWaveDepths: Map<string, number>;
}

export interface ActiveTraceSession {
  kind: "path" | "broadcast";
  title: string;
  steps: TraceStepDto[];
  pathNodes: string[];
  sourceId: string;
  cursor: number;
  playing: boolean;
  speedMs: number;
}
