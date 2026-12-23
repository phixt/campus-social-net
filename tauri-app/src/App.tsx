import { useCallback, useEffect, useState } from "react";
import { open as openDialog, save as saveDialog } from "@tauri-apps/plugin-dialog";
import { Database, GitFork, PanelRightClose, PanelRightOpen, Sparkles } from "lucide-react";
import { socialApi } from "./lib/api";
import type {
  ActiveTraceSession,
  EngineStatsDto,
  GraphSnapshot,
  GraphViewMode,
  HighlightState,
  PathResultDto,
  StudentDto,
  TraceStepDto,
} from "./types/social";
import { TopBar } from "./components/TopBar";
import { GraphCanvas } from "./components/GraphCanvas";
import { SelectionDock } from "./components/SelectionDock";
import { TraceBar } from "./components/TraceBar";
import { DataTab } from "./components/DataTab";
import { AnalysisTab } from "./components/AnalysisTab";
import { RecommendTab } from "./components/RecommendTab";
import { ConfirmDialog } from "./components/ConfirmDialog";

interface PendingConfirm {
  title: string;
  description: string;
  confirmLabel?: string;
  danger?: boolean;
  onConfirm: () => void;
}

function suggestEdgeExportPath(stuPath: string): string {
  const sepIdx = Math.max(stuPath.lastIndexOf("/"), stuPath.lastIndexOf("\\"));
  const dir = sepIdx >= 0 ? stuPath.slice(0, sepIdx + 1) : "";
  const file = sepIdx >= 0 ? stuPath.slice(sepIdx + 1) : stuPath;
  if (/students/i.test(file)) {
    return `${dir}${file.replace(/students/i, "edges")}`;
  }
  if (/\.csv$/i.test(file)) {
    return `${dir}${file.replace(/\.csv$/i, "_edges.csv")}`;
  }
  return `${dir}edges_export.csv`;
}

function normalizePathForCompare(path: string): string {
  return path.replace(/\\/g, "/").replace(/\/+/g, "/").replace(/\/$/, "").toLowerCase();
}

type RightTab = "data" | "analysis" | "recommend";

function emptyHighlights(): HighlightState {
  return {
    anchorId: null,
    firstDegree: new Set(),
    secondDegree: new Set(),
    recommended: new Set(),
    communityMap: null,
    pathNodes: [],
    traceVisitedEdges: [],
    traceWaveEdges: [],
    traceWaveDepths: new Map(),
  };
}

function buildTraceHighlights(
  session: ActiveTraceSession,
  prevCommunity: Map<string, number> | null
): HighlightState {
  const visitedEdges: Array<[string, string]> = [];
  const waveEdges: Array<[string, string]> = [];
  const waveDepths = new Map<string, number>();
  const pathNodes: string[] = [];

  if (session.kind === "broadcast" && session.sourceId) {
    waveDepths.set(session.sourceId, 0);
  }

  const limit = Math.min(session.cursor, session.steps.length);
  for (let i = 0; i < limit; i++) {
    const step = session.steps[i];
    if (step.kind === 1) {
      // SOCIAL_TRACE_TRAVERSE_EDGE
      if (step.fromId && step.toId) visitedEdges.push([step.fromId, step.toId]);
    } else if (step.kind === 2) {
      // SOCIAL_TRACE_PATH_NODE
      if (step.toId) pathNodes.push(step.toId);
    } else if (step.kind === 3) {
      // SOCIAL_TRACE_WAVE_SPREAD
      if (step.fromId && step.toId) waveEdges.push([step.fromId, step.toId]);
      if (step.toId) waveDepths.set(step.toId, step.depth);
    }
  }

  // Once replay finishes, ensure full shortest path nodes are shown cleanly
  if (session.kind === "path" && limit >= session.steps.length && session.pathNodes.length > 0) {
    return {
      anchorId: session.sourceId || null,
      firstDegree: new Set(),
      secondDegree: new Set(),
      recommended: new Set(),
      communityMap: prevCommunity,
      pathNodes: session.pathNodes,
      traceVisitedEdges: visitedEdges,
      traceWaveEdges: [],
      traceWaveDepths: new Map(),
    };
  }

  return {
    anchorId: session.sourceId || null,
    firstDegree: new Set(),
    secondDegree: new Set(),
    recommended: new Set(),
    communityMap: prevCommunity,
    pathNodes,
    traceVisitedEdges: visitedEdges,
    traceWaveEdges: waveEdges,
    traceWaveDepths: waveDepths,
  };
}

export default function App() {
  const [activeDataset, setActiveDataset] = useState<string>("500");
  const [stats, setStats] = useState<EngineStatsDto>({ studentCount: 0, edgeCount: 0 });
  const [dirtyCount, setDirtyCount] = useState(0);
  const [dataVersion, setDataVersion] = useState(0);
  const [busy, setBusy] = useState(false);
  const [pendingConfirm, setPendingConfirm] = useState<PendingConfirm | null>(null);

  const [viewMode, setViewMode] = useState<GraphViewMode>("full");
  const [egoCenterId, setEgoCenterId] = useState<string | null>(null);
  const [egoHops, setEgoHops] = useState<number>(2);
  const [snapshot, setSnapshot] = useState<GraphSnapshot | null>(null);
  const [graphLoading, setGraphLoading] = useState(false);

  const [selectedId, setSelectedId] = useState<string | null>(null);
  const [selectedStudent, setSelectedStudent] = useState<StudentDto | null>(null);
  const [focusRequest, setFocusRequest] = useState<{ id: string; seq: number } | null>(null);

  const [highlights, setHighlights] = useState<HighlightState>(emptyHighlights);
  const [traceSession, setTraceSession] = useState<ActiveTraceSession | null>(null);

  const [rightTab, setRightTab] = useState<RightTab>("data");
  const [drawerOpen, setDrawerOpen] = useState(true);

  const [pathSourceHint, setPathSourceHint] = useState<string | null>(null);
  const [pathTargetHint, setPathTargetHint] = useState<string | null>(null);
  const [neighborhoodTrigger, setNeighborhoodTrigger] = useState<{
    id: string;
    seq: number;
  } | null>(null);
  const [recommendTrigger, setRecommendTrigger] = useState<{
    id: string;
    seq: number;
  } | null>(null);

  const [toast, setToast] = useState<{
    msg: string;
    isError: boolean;
    durationMs: number;
  } | null>(null);

  const showToast = useCallback((msg: string, isError = false, durationMs = 3200) => {
    setToast({ msg, isError, durationMs });
  }, []);

  useEffect(() => {
    if (!toast) return;
    const timer = setTimeout(() => setToast(null), toast.durationMs);
    return () => clearTimeout(timer);
  }, [toast]);

  useEffect(() => {
    document.title =
      dirtyCount > 0 ? "* 校园社交网络分析系统" : "校园社交网络分析系统";
  }, [dirtyCount]);

  // Fetch graph snapshot from Rust FFI (binary TypedArray transport)
  const refreshGraph = useCallback(
    async (
      mode: GraphViewMode,
      centerId: string | null,
      hops: number,
      extraIds?: string[]
    ) => {
      setGraphLoading(true);
      try {
        const snap = await socialApi.getGraphSnapshot({
          mode,
          centerId,
          maxHops: hops,
          extraIds,
        });
        setSnapshot(snap);
        if (snap.mode === "ego" && snap.centerId) {
          setEgoCenterId(snap.centerId);
        }
      } catch (err) {
        showToast(String(err), true);
      } finally {
        setGraphLoading(false);
      }
    },
    [showToast]
  );

  // Load preset dataset
  const executeLoadPreset = useCallback(
    async (tag: "tiny" | "500" | "5000") => {
      setBusy(true);
      try {
        const res = await socialApi.loadPreset(tag);
        setActiveDataset(tag);
        setStats(res.stats);
        setDirtyCount(0);
        setSelectedId(null);
        setSelectedStudent(null);
        setHighlights(emptyHighlights());
        setTraceSession(null);
        setEgoCenterId(null);
        // WebGL2 effortlessly renders even 5000-node full graph at 60fps!
        setViewMode("full");
        setDataVersion((v) => v + 1);
        await refreshGraph("full", null, egoHops);
        showToast(
          `已加载 ${tag} 数据集：${res.stats.studentCount.toLocaleString()} 人 / ${res.stats.edgeCount.toLocaleString()} 边（导入 ${res.elapsedMs.toFixed(1)} ms）`
        );
      } catch (err) {
        showToast(String(err), true);
      } finally {
        setBusy(false);
      }
    },
    [egoHops, refreshGraph, showToast]
  );

  const handleLoadPreset = useCallback(
    (tag: "tiny" | "500" | "5000") => {
      if (dirtyCount > 0) {
        setPendingConfirm({
          title: "切换数据集并覆盖未保存修改？",
          description: `当前有 ${dirtyCount} 次未导出的修改。切换到「${tag}」预设数据集将覆盖现有数据，确定继续吗？`,
          confirmLabel: "丢弃并切换",
          danger: true,
          onConfirm: () => {
            setPendingConfirm(null);
            void executeLoadPreset(tag);
          },
        });
        return;
      }
      void executeLoadPreset(tag);
    },
    [dirtyCount, executeLoadPreset]
  );

  // Auto-load 500 preset on initial launch
  useEffect(() => {
    void executeLoadPreset("500");
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  // Load student details when selectedId changes
  const handleSelectStudent = useCallback(
    (id: string, pan = false) => {
      setSelectedId(id);
      if (pan) {
        setFocusRequest((prev) => ({ id, seq: (prev?.seq ?? 0) + 1 }));
      }
      void socialApi
        .getStudent(id)
        .then((stu) => setSelectedStudent(stu))
        .catch(() => setSelectedStudent(null));
    },
    []
  );

  // Switch to Ego view focused on a student
  const handleFocusEgo = useCallback(
    (id: string) => {
      setSelectedId(id);
      setEgoCenterId(id);
      setViewMode("ego");
      void socialApi
        .getStudent(id)
        .then((stu) => setSelectedStudent(stu))
        .catch(() => {});
      void refreshGraph("ego", id, egoHops);
    },
    [egoHops, refreshGraph]
  );

  // View mode toggle
  const handleViewModeChange = (mode: GraphViewMode) => {
    setViewMode(mode);
    const center = mode === "ego" ? selectedId ?? egoCenterId : null;
    void refreshGraph(mode, center, egoHops);
  };

  const handleEgoHopsChange = (hops: number) => {
    setEgoHops(hops);
    if (viewMode === "ego") {
      void refreshGraph("ego", egoCenterId ?? selectedId, hops);
    }
  };

  // CSV Import / Export / Clear
  const executeImportCsv = async () => {
    try {
      const stuPath = await openDialog({
        title: "步骤 1/2：选择学生信息表 (students_*.csv)",
        filters: [{ name: "CSV 文件", extensions: ["csv"] }],
      });
      if (!stuPath || Array.isArray(stuPath)) return;
      const edgePath = await openDialog({
        title: "步骤 2/2：选择好友关系表 (edges_*.csv)",
        filters: [{ name: "CSV 文件", extensions: ["csv"] }],
      });
      if (!edgePath || Array.isArray(edgePath)) return;
      if (normalizePathForCompare(stuPath) === normalizePathForCompare(edgePath)) {
        showToast("学生表与好友关系表不能选择同一个文件", true, 5000);
        return;
      }

      setBusy(true);
      const res = await socialApi.importCsv(stuPath, edgePath);
      setActiveDataset("custom");
      setStats(res.stats);
      setDirtyCount(0);
      setSelectedId(null);
      setSelectedStudent(null);
      setEgoCenterId(null);
      setHighlights(emptyHighlights());
      setTraceSession(null);
      setViewMode("full");
      setDataVersion((v) => v + 1);
      await refreshGraph("full", null, egoHops);

      const skippedTotal =
        res.report.studentsSkipped +
        res.report.edgesSkippedSelfLoop +
        res.report.edgesSkippedDuplicate +
        res.report.edgesSkippedDangling;
      showToast(
        `导入完成：${res.report.studentsLoaded} 人（跳过 ${res.report.studentsSkipped}），${res.report.edgesLoaded} 边（跳过自环 ${res.report.edgesSkippedSelfLoop} / 重复 ${res.report.edgesSkippedDuplicate} / 悬空或坏行 ${res.report.edgesSkippedDangling}）`,
        false,
        skippedTotal > 0 ? 6500 : 3500
      );
    } catch (err) {
      showToast(String(err), true, 5500);
    } finally {
      setBusy(false);
    }
  };

  const handleImportCsv = () => {
    if (dirtyCount > 0) {
      setPendingConfirm({
        title: "导入 CSV 并覆盖未保存修改？",
        description: `当前有 ${dirtyCount} 次未导出的修改。导入新的 CSV 文件成功后将替换现有数据，确定继续吗？`,
        confirmLabel: "继续导入",
        onConfirm: () => {
          setPendingConfirm(null);
          void executeImportCsv();
        },
      });
      return;
    }
    void executeImportCsv();
  };

  const handleExportCsv = async () => {
    try {
      const stuPath = await saveDialog({
        title: "步骤 1/2：导出学生表 CSV",
        defaultPath: "students_export.csv",
        filters: [{ name: "CSV 文件", extensions: ["csv"] }],
      });
      if (!stuPath) return;
      const edgePath = await saveDialog({
        title: "步骤 2/2：导出好友边 CSV",
        defaultPath: suggestEdgeExportPath(stuPath),
        filters: [{ name: "CSV 文件", extensions: ["csv"] }],
      });
      if (!edgePath) return;
      if (normalizePathForCompare(stuPath) === normalizePathForCompare(edgePath)) {
        showToast("学生表与好友关系表不能导出到同一个文件", true, 5000);
        return;
      }

      await socialApi.exportCsv(stuPath, edgePath);
      setDirtyCount(0);
      showToast("已安全导出学生表与好友关系表 CSV（原子替换）");
    } catch (err) {
      showToast(String(err), true, 5500);
    }
  };

  const executeClear = async () => {
    setBusy(true);
    try {
      const st = await socialApi.clearEngine();
      setStats(st);
      setDirtyCount(0);
      setActiveDataset("");
      setSelectedId(null);
      setSelectedStudent(null);
      setEgoCenterId(null);
      setHighlights(emptyHighlights());
      setTraceSession(null);
      setDataVersion((v) => v + 1);
      await refreshGraph("full", null, egoHops);
      showToast("已清空当前引擎数据");
    } catch (err) {
      showToast(String(err), true);
    } finally {
      setBusy(false);
    }
  };

  const handleClear = () => {
    const dirtyHint =
      dirtyCount > 0 ? `\n注意：当前有 ${dirtyCount} 次未导出的修改将一并丢失。` : "";
    setPendingConfirm({
      title: "确认清空当前数据？",
      description: `即将清空内存中的 ${stats.studentCount.toLocaleString()} 名学生与 ${stats.edgeCount.toLocaleString()} 条好友关系。${dirtyHint}`,
      confirmLabel: "确认清空",
      danger: true,
      onConfirm: () => {
        setPendingConfirm(null);
        void executeClear();
      },
    });
  };

  // Mutation callback from CRUD / Recommend quick-add
  const handleDataMutated = useCallback(
    async (msg: string) => {
      const st = await socialApi.getEngineStats();
      setStats(st);
      setDirtyCount((c) => c + 1);
      setDataVersion((v) => v + 1);
      if (selectedId) {
        socialApi
          .getStudent(selectedId)
          .then((stu) => setSelectedStudent(stu))
          .catch(() => {
            setSelectedId(null);
            setSelectedStudent(null);
          });
      }
      await refreshGraph(viewMode, egoCenterId, egoHops);
      showToast(msg);
    },
    [egoCenterId, egoHops, refreshGraph, selectedId, showToast, viewMode]
  );

  // Trace playback interval timer
  useEffect(() => {
    if (!traceSession || !traceSession.playing) return;
    if (traceSession.cursor >= traceSession.steps.length) {
      setTraceSession((prev) => (prev ? { ...prev, playing: false } : null));
      return;
    }
    const timer = setInterval(() => {
      setTraceSession((prev) => {
        if (!prev || !prev.playing) return prev;
        // Adaptive batch step if trace is huge (> 300 steps) so animation finishes smoothly
        const stepInc = prev.steps.length > 600 ? Math.ceil(prev.steps.length / 180) : 1;
        const nextCursor = Math.min(prev.steps.length, prev.cursor + stepInc);
        const nextSession: ActiveTraceSession = {
          ...prev,
          cursor: nextCursor,
          playing: nextCursor < prev.steps.length,
        };
        setHighlights((h) => buildTraceHighlights(nextSession, h.communityMap));
        return nextSession;
      });
    }, traceSession.speedMs);
    return () => clearInterval(timer);
  }, [traceSession]);

  const startPathTrace = async (srcId: string, path: PathResultDto) => {
    const pathIds = path.nodes.map((n) => n.id);
    // If currently in Ego mode, make sure all path nodes are visible in subgraph
    if (viewMode === "ego" && pathIds.length > 0) {
      await refreshGraph("ego", srcId, egoHops, pathIds);
    }
    const session: ActiveTraceSession = {
      kind: "path",
      title: path.reachable ? `BFS 最短链 (${path.hops} 跳)` : "BFS 搜索轨迹 (不可达)",
      steps: path.trace,
      pathNodes: pathIds,
      sourceId: srcId,
      cursor: 0,
      playing: path.trace.length > 0,
      speedMs: path.trace.length > 200 ? 25 : 80,
    };
    setTraceSession(session);
    setHighlights((h) => buildTraceHighlights(session, h.communityMap));
    handleSelectStudent(srcId, true);
  };

  const startBroadcastTrace = (srcId: string, steps: TraceStepDto[]) => {
    const session: ActiveTraceSession = {
      kind: "broadcast",
      title: `消息传播 (${srcId})`,
      steps,
      pathNodes: [],
      sourceId: srcId,
      cursor: 0,
      playing: steps.length > 0,
      speedMs: steps.length > 300 ? 25 : 80,
    };
    setTraceSession(session);
    setHighlights((h) => buildTraceHighlights(session, h.communityMap));
    handleSelectStudent(srcId, true);
  };

  const updateTraceSession = (updater: (s: ActiveTraceSession) => ActiveTraceSession) => {
    setTraceSession((prev) => {
      if (!prev) return null;
      const next = updater(prev);
      setHighlights((h) => buildTraceHighlights(next, h.communityMap));
      return next;
    });
  };

  return (
    <div className="flex h-screen w-screen flex-col gap-3 bg-[#F4F5F7] p-3">
      <TopBar
        activeDataset={activeDataset}
        stats={stats}
        dirtyCount={dirtyCount}
        busy={busy}
        onLoadPreset={handleLoadPreset}
        onImportCsv={handleImportCsv}
        onExportCsv={() => void handleExportCsv()}
        onClear={handleClear}
      />

      <main className="relative flex min-h-0 flex-1 gap-3 overflow-hidden">
        {/* Left: Primary Hardware-Accelerated Graph Canvas */}
        <section className="relative min-w-0 flex-1">
          <GraphCanvas
            snapshot={snapshot}
            loading={graphLoading}
            viewMode={viewMode}
            egoHops={egoHops}
            selectedId={selectedId}
            highlights={highlights}
            onViewModeChange={handleViewModeChange}
            onEgoHopsChange={handleEgoHopsChange}
            onSelectStudent={(id) => handleSelectStudent(id, false)}
            onFocusEgo={handleFocusEgo}
            onRequestNeighborhood={(id) => {
              setRightTab("analysis");
              setDrawerOpen(true);
              setNeighborhoodTrigger((p) => ({ id, seq: (p?.seq ?? 0) + 1 }));
            }}
            onRequestPathSource={(id) => {
              setRightTab("analysis");
              setDrawerOpen(true);
              setPathSourceHint(id);
            }}
            onRequestPathTarget={(id) => {
              setRightTab("analysis");
              setDrawerOpen(true);
              setPathTargetHint(id);
            }}
            onRequestRecommend={(id) => {
              setRightTab("recommend");
              setDrawerOpen(true);
              setRecommendTrigger((p) => ({ id, seq: (p?.seq ?? 0) + 1 }));
            }}
            onClearHighlights={() => {
              setHighlights(emptyHighlights());
              setTraceSession(null);
            }}
            focusRequest={focusRequest}
          />

          {/* Selected Student Floating Dock */}
          {selectedStudent && (
            <SelectionDock
              student={selectedStudent}
              onLocate={() =>
                setFocusRequest((p) => ({ id: selectedStudent.id, seq: (p?.seq ?? 0) + 1 }))
              }
              onFocusEgo={() => handleFocusEgo(selectedStudent.id)}
              onNeighborhood={() => {
                setRightTab("analysis");
                setDrawerOpen(true);
                setNeighborhoodTrigger((p) => ({
                  id: selectedStudent.id,
                  seq: (p?.seq ?? 0) + 1,
                }));
              }}
              onRecommend={() => {
                setRightTab("recommend");
                setDrawerOpen(true);
                setRecommendTrigger((p) => ({
                  id: selectedStudent.id,
                  seq: (p?.seq ?? 0) + 1,
                }));
              }}
              onClose={() => {
                setSelectedId(null);
                setSelectedStudent(null);
              }}
            />
          )}

          {/* Trace Playback Floating Pill */}
          {traceSession && (
            <TraceBar
              session={traceSession}
              onTogglePlay={() =>
                updateTraceSession((s) => ({
                  ...s,
                  cursor: s.cursor >= s.steps.length ? 0 : s.cursor,
                  playing: !s.playing,
                }))
              }
              onStep={() =>
                updateTraceSession((s) => ({
                  ...s,
                  playing: false,
                  cursor: Math.min(s.steps.length, s.cursor + 1),
                }))
              }
              onReset={() =>
                updateTraceSession((s) => ({
                  ...s,
                  playing: false,
                  cursor: 0,
                }))
              }
              onSpeedChange={(ms) =>
                updateTraceSession((s) => ({ ...s, speedMs: ms }))
              }
              onSeek={(cursor) =>
                updateTraceSession((s) => ({ ...s, playing: false, cursor }))
              }
              onClose={() => setTraceSession(null)}
            />
          )}

          {/* Collapse/Expand Drawer Toggle Pill */}
          {!drawerOpen && (
            <button
              type="button"
              onClick={() => setDrawerOpen(true)}
              className="absolute top-16 right-3.5 z-10 flex items-center gap-1.5 rounded-full border border-[#E5E8EE] bg-white px-3 py-1.5 text-xs font-medium text-[#2B303A] hover:bg-[#F5F7FA]"
            >
              <PanelRightOpen className="h-3.5 w-3.5" />
              展开工作台
            </button>
          )}
        </section>

        {/* Right: Clean Flat Rounded Inspector Workbench */}
        {drawerOpen && (
          <aside className="flex w-[420px] shrink-0 flex-col overflow-hidden rounded-[22px] border border-[#E5E8EE] bg-white p-3.5">
            {/* Workbench Top Tabs */}
            <div className="mb-3 flex items-center gap-2">
              <div className="grid flex-1 grid-cols-3 gap-1 rounded-2xl bg-[#F2F4F7] p-1">
                {[
                  { id: "data" as RightTab, label: "数据与管理", icon: Database },
                  { id: "analysis" as RightTab, label: "图分析", icon: GitFork },
                  { id: "recommend" as RightTab, label: "推荐与评测", icon: Sparkles },
                ].map((t) => {
                  const active = rightTab === t.id;
                  return (
                    <button
                      key={t.id}
                      type="button"
                      onClick={() => setRightTab(t.id)}
                      className={`flex items-center justify-center gap-1.5 rounded-xl py-1.5 text-xs font-medium transition-colors ${
                        active
                          ? "bg-white text-[#181A1F] shadow-[0_1px_2px_rgba(0,0,0,0.06)]"
                          : "text-[#5F6672] hover:text-[#181A1F]"
                      }`}
                    >
                      <t.icon className="h-3.5 w-3.5" />
                      {t.label}
                    </button>
                  );
                })}
              </div>
              <button
                type="button"
                onClick={() => setDrawerOpen(false)}
                title="收起工作台"
                className="rounded-xl p-2 text-[#7A8290] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
              >
                <PanelRightClose className="h-4 w-4" />
              </button>
            </div>

            {/* Panel Body (keep mounted to preserve user input state across tabs) */}
            <div className="relative min-h-0 flex-1 overflow-hidden">
              <div className={rightTab === "data" ? "h-full" : "hidden"}>
                <DataTab
                  dataVersion={dataVersion}
                  selectedId={selectedId}
                  onSelectStudent={handleSelectStudent}
                  onFocusEgo={handleFocusEgo}
                  onDataMutated={handleDataMutated}
                  onToast={showToast}
                />
              </div>
              <div className={rightTab === "analysis" ? "h-full" : "hidden"}>
                <AnalysisTab
                  dataVersion={dataVersion}
                  selectedId={selectedId}
                  pathSourceHint={pathSourceHint}
                  pathTargetHint={pathTargetHint}
                  neighborhoodTrigger={neighborhoodTrigger}
                  onSelectStudent={handleSelectStudent}
                  onApplyNeighborhoodHighlight={(anchorId, first, second) => {
                    setTraceSession(null);
                    setHighlights((h) => ({
                      ...emptyHighlights(),
                      communityMap: h.communityMap,
                      anchorId,
                      firstDegree: new Set(first.map((s) => s.id)),
                      secondDegree: new Set(second.map((s) => s.id)),
                    }));
                    handleSelectStudent(anchorId, true);
                  }}
                  onStartPathTrace={(srcId, path) => void startPathTrace(srcId, path)}
                  onStartBroadcastTrace={startBroadcastTrace}
                  onApplyCommunityColors={(map) => {
                    setHighlights((h) => ({ ...h, communityMap: map }));
                  }}
                  onToast={showToast}
                />
              </div>
              <div className={rightTab === "recommend" ? "h-full" : "hidden"}>
                <RecommendTab
                  dataVersion={dataVersion}
                  selectedId={selectedId}
                  recommendTrigger={recommendTrigger}
                  onSelectStudent={handleSelectStudent}
                  onApplyRecommendHighlight={(anchorId, candidateIds) => {
                    setTraceSession(null);
                    setHighlights((h) => ({
                      ...emptyHighlights(),
                      communityMap: h.communityMap,
                      anchorId,
                      recommended: new Set(candidateIds),
                    }));
                    handleSelectStudent(anchorId, true);
                  }}
                  onDataMutated={handleDataMutated}
                  onToast={showToast}
                />
              </div>
            </div>
          </aside>
        )}

        {/* Minimal Flat Toast Pill */}
        {toast && (
          <div
            className={`pointer-events-none fixed top-20 left-1/2 z-50 -translate-x-1/2 rounded-full border px-4 py-2 text-xs font-medium shadow-[0_6px_20px_rgba(15,23,42,0.08)] ${
              toast.isError
                ? "border-[#FECACA] bg-[#FEF2F2] text-[#DC2626]"
                : "border-[#E5E8EE] bg-[#181A1F] text-white"
            }`}
          >
            {toast.msg}
          </div>
        )}
      </main>

      <ConfirmDialog
        open={pendingConfirm !== null}
        title={pendingConfirm?.title ?? ""}
        description={pendingConfirm?.description ?? ""}
        confirmLabel={pendingConfirm?.confirmLabel}
        danger={pendingConfirm?.danger}
        onConfirm={() => pendingConfirm?.onConfirm()}
        onCancel={() => setPendingConfirm(null)}
      />
    </div>
  );
}
