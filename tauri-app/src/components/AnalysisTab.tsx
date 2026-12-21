import React, { useEffect, useState } from "react";
import {
  CheckCircle2,
  GitBranch,
  Layers,
  Play,
  Radio,
  Route,
  Users,
} from "lucide-react";
import { socialApi } from "../lib/api";
import type {
  ComponentsAnalysisResponse,
  NeighborhoodResponse,
  PathResultDto,
  StudentDto,
  TraceStepDto,
} from "../types/social";

interface AnalysisTabProps {
  dataVersion: number;
  selectedId: string | null;
  pathSourceHint: string | null;
  pathTargetHint: string | null;
  neighborhoodTrigger: { id: string; seq: number } | null;
  onSelectStudent: (id: string, pan?: boolean) => void;
  onApplyNeighborhoodHighlight: (
    anchorId: string,
    first: StudentDto[],
    second: StudentDto[]
  ) => void;
  onStartPathTrace: (srcId: string, path: PathResultDto) => void;
  onStartBroadcastTrace: (srcId: string, steps: TraceStepDto[]) => void;
  onApplyCommunityColors: (map: Map<string, number> | null) => void;
  onToast: (msg: string, isError?: boolean) => void;
}

type SubTab = "neighbors" | "path" | "components" | "extensions";

export const AnalysisTab: React.FC<AnalysisTabProps> = ({
  dataVersion,
  selectedId,
  pathSourceHint,
  pathTargetHint,
  neighborhoodTrigger,
  onSelectStudent,
  onApplyNeighborhoodHighlight,
  onStartPathTrace,
  onStartBroadcastTrace,
  onApplyCommunityColors,
  onToast,
}) => {
  const [subTab, setSubTab] = useState<SubTab>("neighbors");

  // 1/2 degree
  const [nbId, setNbId] = useState("");
  const [nbRes, setNbRes] = useState<NeighborhoodResponse | null>(null);
  const [nbBusy, setNbBusy] = useState(false);

  // Shortest path
  const [srcId, setSrcId] = useState("");
  const [dstId, setDstId] = useState("");
  const [pathRes, setPathRes] = useState<PathResultDto | null>(null);
  const [pathBusy, setPathBusy] = useState(false);

  // Components
  const [verifyBfs, setVerifyBfs] = useState(true);
  const [compRes, setCompRes] = useState<ComponentsAnalysisResponse | null>(null);
  const [compBusy, setCompBusy] = useState(false);

  // Broadcast & LPA
  const [waveSrc, setWaveSrc] = useState("");
  const [waveSteps, setWaveSteps] = useState(4);
  const [waveProb, setWaveProb] = useState(0.65);
  const [waveSeed, setWaveSeed] = useState(42);
  const [waveSummary, setWaveSummary] = useState("");
  const [waveBusy, setWaveBusy] = useState(false);

  const [lpaIters, setLpaIters] = useState(20);
  const [lpaSummary, setLpaSummary] = useState("");
  const [lpaGroups, setLpaGroups] = useState<Array<{ id: number; count: number }>>([]);
  const [lpaBusy, setLpaBusy] = useState(false);

  // Reset results when dataset changes
  useEffect(() => {
    setNbRes(null);
    setPathRes(null);
    setCompRes(null);
    setWaveSummary("");
    setLpaSummary("");
    setLpaGroups([]);
  }, [dataVersion]);

  useEffect(() => {
    if (selectedId) {
      if (!nbId) setNbId(selectedId);
      if (!waveSrc) setWaveSrc(selectedId);
    }
  }, [selectedId, nbId, waveSrc]);

  useEffect(() => {
    if (pathSourceHint) {
      setSrcId(pathSourceHint);
      setSubTab("path");
    }
  }, [pathSourceHint]);

  useEffect(() => {
    if (pathTargetHint) {
      setDstId(pathTargetHint);
      setSubTab("path");
    }
  }, [pathTargetHint]);

  useEffect(() => {
    if (neighborhoodTrigger) {
      setNbId(neighborhoodTrigger.id);
      setSubTab("neighbors");
      void runNeighborhood(neighborhoodTrigger.id);
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [neighborhoodTrigger]);

  const runNeighborhood = async (targetId: string) => {
    const clean = targetId.trim();
    if (!clean) return;
    setNbBusy(true);
    try {
      const res = await socialApi.getNeighborhood(clean);
      setNbRes(res);
      onApplyNeighborhoodHighlight(res.center.id, res.firstDegree, res.secondDegree);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setNbBusy(false);
    }
  };

  const runShortestPath = async () => {
    if (!srcId.trim() || !dstId.trim()) {
      onToast("请填写起点与终点学号", true);
      return;
    }
    setPathBusy(true);
    try {
      const res = await socialApi.shortestPath(srcId.trim(), dstId.trim());
      setPathRes(res);
      onStartPathTrace(srcId.trim(), res);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setPathBusy(false);
    }
  };

  const runComponents = async () => {
    setCompBusy(true);
    try {
      const res = await socialApi.analyzeComponents(verifyBfs);
      setCompRes(res);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setCompBusy(false);
    }
  };

  const runBroadcast = async () => {
    const clean = waveSrc.trim();
    if (!clean) {
      onToast("请输入消息传播源学号", true);
      return;
    }
    setWaveBusy(true);
    try {
      const steps = await socialApi.simulateBroadcast(clean, waveSteps, waveProb, waveSeed);
      const reached = new Set<string>([clean]);
      for (const s of steps) {
        if (s.toId) reached.add(s.toId);
      }
      setWaveSummary(`生成 ${steps.length} 步传播轨迹，共触达 ${reached.size} 名学生`);
      onStartBroadcastTrace(clean, steps);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setWaveBusy(false);
    }
  };

  const runLpa = async () => {
    setLpaBusy(true);
    try {
      const res = await socialApi.detectCommunities(lpaIters);
      const map = new Map<string, number>();
      const counts = new Map<number, number>();
      for (const item of res.items) {
        map.set(item.studentId, item.communityId);
        counts.set(item.communityId, (counts.get(item.communityId) ?? 0) + 1);
      }
      const sorted = Array.from(counts.entries())
        .map(([id, count]) => ({ id, count }))
        .sort((a, b) => b.count - a.count);
      setLpaGroups(sorted);
      setLpaSummary(`LPA 划分出 ${res.communityCount} 个社群，已在画布着色`);
      onApplyCommunityColors(map);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setLpaBusy(false);
    }
  };

  const subTabs: Array<{ id: SubTab; label: string; icon: React.ComponentType<{ className?: string }> }> = [
    { id: "neighbors", label: "1/2度好友", icon: Users },
    { id: "path", label: "最短链", icon: Route },
    { id: "components", label: "连通分量", icon: GitBranch },
    { id: "extensions", label: "传播/社群", icon: Radio },
  ];

  return (
    <div className="flex h-full flex-col gap-3 overflow-hidden">
      {/* Sub-tab Pill Bar */}
      <div className="grid grid-cols-4 gap-1 rounded-2xl bg-[#F2F4F7] p-1">
        {subTabs.map((t) => {
          const active = subTab === t.id;
          return (
            <button
              key={t.id}
              type="button"
              onClick={() => setSubTab(t.id)}
              className={`flex items-center justify-center gap-1 rounded-xl py-1.5 text-[11px] font-medium transition-colors ${
                active
                  ? "bg-white text-[#181A1F] shadow-[0_1px_2px_rgba(0,0,0,0.06)]"
                  : "text-[#5F6672] hover:text-[#181A1F]"
              }`}
            >
              <t.icon className="h-3 w-3" />
              {t.label}
            </button>
          );
        })}
      </div>

      {/* Sub-tab 1: 1/2 Degree Friends */}
      {subTab === "neighbors" && (
        <div className="flex min-h-0 flex-1 flex-col gap-3 overflow-hidden">
          <div className="flex items-center gap-1.5 rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-2.5">
            <input
              type="text"
              value={nbId}
              onChange={(e) => setNbId(e.target.value)}
              onKeyDown={(e) => {
                if (e.key === "Enter") void runNeighborhood(nbId);
              }}
              placeholder="输入学生学号..."
              className="font-mono-num flex-1 rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB]"
            />
            {selectedId && (
              <button
                type="button"
                onClick={() => {
                  setNbId(selectedId);
                  void runNeighborhood(selectedId);
                }}
                className="rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs text-[#4B5260] hover:bg-[#F2F4F7]"
              >
                用选中
              </button>
            )}
            <button
              type="button"
              disabled={nbBusy}
              onClick={() => void runNeighborhood(nbId)}
              className="rounded-xl bg-[#2563EB] px-3 py-1.5 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
            >
              查询高亮
            </button>
          </div>

          {nbRes ? (
            <div className="flex min-h-0 flex-1 flex-col gap-2.5 overflow-hidden">
              <div className="grid grid-cols-2 gap-2">
                <div className="rounded-2xl bg-[#ECFDF3] px-3 py-2">
                  <div className="text-[11px] text-[#15803D]">1 度直接好友</div>
                  <div className="font-mono-num mt-0.5 text-lg font-semibold text-[#14532D]">
                    {nbRes.firstDegree.length}
                  </div>
                </div>
                <div className="rounded-2xl bg-[#FEF7EC] px-3 py-2">
                  <div className="text-[11px] text-[#B45309]">2 度间接好友</div>
                  <div className="font-mono-num mt-0.5 text-lg font-semibold text-[#78350F]">
                    {nbRes.secondDegree.length}
                  </div>
                </div>
              </div>

              <div className="grid min-h-0 flex-1 grid-rows-2 gap-2.5">
                <StudentMiniList
                  title="1 度好友"
                  badgeColor="bg-[#ECFDF3] text-[#15803D]"
                  items={nbRes.firstDegree}
                  onSelect={(id) => onSelectStudent(id, true)}
                />
                <StudentMiniList
                  title="2 度好友"
                  badgeColor="bg-[#FEF7EC] text-[#B45309]"
                  items={nbRes.secondDegree}
                  onSelect={(id) => onSelectStudent(id, true)}
                />
              </div>
            </div>
          ) : (
            <div className="flex flex-1 items-center justify-center rounded-2xl border border-dashed border-[#E2E6EE] text-xs text-[#8C93A0]">
              输入学号或右键画布节点查看 1/2 度社交圈
            </div>
          )}
        </div>
      )}

      {/* Sub-tab 2: BFS Shortest Path + Trace */}
      {subTab === "path" && (
        <div className="flex min-h-0 flex-1 flex-col gap-3 overflow-y-auto pr-0.5">
          <div className="space-y-2 rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-3">
            <div className="grid grid-cols-2 gap-2">
              <div>
                <div className="mb-1 flex items-center justify-between text-[11px] text-[#5F6672]">
                  <span>起点学号</span>
                  {selectedId && (
                    <button
                      type="button"
                      onClick={() => setSrcId(selectedId)}
                      className="text-[#2563EB] hover:underline"
                    >
                      填入选中
                    </button>
                  )}
                </div>
                <input
                  type="text"
                  value={srcId}
                  onChange={(e) => setSrcId(e.target.value)}
                  placeholder="例如 S001"
                  className="font-mono-num w-full rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB]"
                />
              </div>
              <div>
                <div className="mb-1 flex items-center justify-between text-[11px] text-[#5F6672]">
                  <span>终点学号</span>
                  {selectedId && (
                    <button
                      type="button"
                      onClick={() => setDstId(selectedId)}
                      className="text-[#2563EB] hover:underline"
                    >
                      填入选中
                    </button>
                  )}
                </div>
                <input
                  type="text"
                  value={dstId}
                  onChange={(e) => setDstId(e.target.value)}
                  placeholder="例如 S010"
                  className="font-mono-num w-full rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB]"
                />
              </div>
            </div>
            <button
              type="button"
              disabled={pathBusy}
              onClick={() => void runShortestPath()}
              className="flex w-full items-center justify-center gap-1.5 rounded-xl bg-[#2563EB] py-2 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
            >
              <Play className="h-3.5 w-3.5" />
              计算 BFS 最短关系链并播放 Trace 动画
            </button>
          </div>

          {pathRes && (
            <div className="space-y-2.5 rounded-2xl border border-[#E8EBF0] bg-white p-3.5">
              <div className="flex items-center justify-between">
                <span
                  className={`rounded-full px-2.5 py-0.5 text-xs font-medium ${
                    pathRes.reachable
                      ? "bg-[#ECFDF3] text-[#15803D]"
                      : "bg-[#FEF2F2] text-[#DC2626]"
                  }`}
                >
                  {pathRes.reachable ? `可达 · 最短 ${pathRes.hops} 跳` : "两点不可达 (hops = -1)"}
                </span>
                <span className="font-mono-num text-[11px] text-[#7A8290]">
                  Trace 共 {pathRes.trace.length} 步
                </span>
              </div>

              {pathRes.reachable && pathRes.nodes.length > 0 && (
                <div className="flex flex-wrap items-center gap-1.5 pt-1">
                  {pathRes.nodes.map((node, i) => (
                    <React.Fragment key={node.id}>
                      <button
                        type="button"
                        onClick={() => onSelectStudent(node.id, true)}
                        className="rounded-xl border border-[#FECACA] bg-[#FEF2F2] px-2.5 py-1 text-xs font-medium text-[#B91C1C] hover:bg-[#FEE2E2]"
                      >
                        {node.name}
                        <span className="font-mono-num ml-1 text-[10px] opacity-80">
                          {node.id}
                        </span>
                      </button>
                      {i < pathRes.nodes.length - 1 && (
                        <span className="text-xs text-[#9CA3AF]">→</span>
                      )}
                    </React.Fragment>
                  ))}
                </div>
              )}
              <p className="text-[11px] text-[#7A8290]">
                提示：可使用画布底部悬浮回放条控制暂停、单步、进度拖动与倍速。
              </p>
            </div>
          )}
        </div>
      )}

      {/* Sub-tab 3: Components & Isolated Students (DSU + BFS Verify) */}
      {subTab === "components" && (
        <div className="flex min-h-0 flex-1 flex-col gap-3 overflow-hidden">
          <div className="flex items-center justify-between gap-2 rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-3">
            <label className="flex cursor-pointer items-center gap-2 text-xs text-[#374151]">
              <input
                type="checkbox"
                checked={verifyBfs}
                onChange={(e) => setVerifyBfs(e.target.checked)}
                className="h-3.5 w-3.5 rounded accent-[#2563EB]"
              />
              同步与 BFS 逐项对拍校验
            </label>
            <button
              type="button"
              disabled={compBusy}
              onClick={() => void runComponents()}
              className="rounded-xl bg-[#2563EB] px-3.5 py-1.5 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
            >
              {compBusy ? "分析中..." : "开始分析"}
            </button>
          </div>

          {compRes ? (
            <div className="flex min-h-0 flex-1 flex-col gap-2.5 overflow-hidden">
              <div className="grid grid-cols-3 gap-2">
                <div className="rounded-2xl border border-[#E8EBF0] bg-white p-2.5">
                  <div className="text-[11px] text-[#7A8290]">连通分量</div>
                  <div className="font-mono-num mt-0.5 text-lg font-semibold text-[#181A1F]">
                    {compRes.dsu.componentCount}
                  </div>
                </div>
                <div className="rounded-2xl border border-[#E8EBF0] bg-white p-2.5">
                  <div className="text-[11px] text-[#7A8290]">最大分量</div>
                  <div className="font-mono-num mt-0.5 text-lg font-semibold text-[#2563EB]">
                    {compRes.dsu.largestComponent}
                  </div>
                </div>
                <div className="rounded-2xl border border-[#E8EBF0] bg-white p-2.5">
                  <div className="text-[11px] text-[#7A8290]">孤立点数</div>
                  <div className="font-mono-num mt-0.5 text-lg font-semibold text-[#D97706]">
                    {compRes.dsu.isolatedCount}
                  </div>
                </div>
              </div>

              <div className="flex flex-wrap items-center justify-between gap-2 rounded-2xl bg-[#F4F5F7] px-3 py-2 text-[11px] text-[#4B5260]">
                <span className="font-mono-num">
                  DSU: {compRes.dsuMs.toFixed(3)} ms
                  {compRes.bfsMs !== null ? ` · BFS: ${compRes.bfsMs.toFixed(3)} ms` : ""}
                </span>
                {compRes.bfsVerified !== null && (
                  <span
                    className={`flex items-center gap-1 font-medium ${
                      compRes.bfsVerified ? "text-[#15803D]" : "text-[#DC2626]"
                    }`}
                  >
                    <CheckCircle2 className="h-3.5 w-3.5" />
                    {compRes.bfsVerified ? "DSU 与 BFS 100% 一致" : "对拍存在差异"}
                  </span>
                )}
              </div>

              <div className="rounded-2xl border border-[#E8EBF0] bg-white p-3">
                <div className="mb-1.5 text-[11px] font-medium text-[#6B7280]">
                  各分量规模（降序 Top 24）
                </div>
                <div className="flex flex-wrap gap-1.5">
                  {compRes.dsu.componentSizes.slice(0, 24).map((sz, idx) => (
                    <span
                      key={idx}
                      className="font-mono-num rounded-full bg-[#F2F4F7] px-2.5 py-0.5 text-[11px] text-[#374151]"
                    >
                      #{idx + 1}: {sz}
                    </span>
                  ))}
                </div>
              </div>

              <div className="min-h-0 flex-1">
                <StudentMiniList
                  title={`孤立点列表 (${compRes.dsu.isolatedStudents.length})`}
                  badgeColor="bg-[#FEF7EC] text-[#B45309]"
                  items={compRes.dsu.isolatedStudents}
                  onSelect={(id) => onSelectStudent(id, true)}
                />
              </div>
            </div>
          ) : (
            <div className="flex flex-1 items-center justify-center rounded-2xl border border-dashed border-[#E2E6EE] text-xs text-[#8C93A0]">
              点击“开始分析”调用 C11 并查集统计连通分量与孤立点
            </div>
          )}
        </div>
      )}

      {/* Sub-tab 4: Broadcast Simulation & LPA Community Detection */}
      {subTab === "extensions" && (
        <div className="flex min-h-0 flex-1 flex-col gap-3 overflow-y-auto pr-0.5">
          {/* Broadcast Card */}
          <div className="space-y-2.5 rounded-2xl border border-[#E8EBF0] bg-white p-3.5">
            <div className="flex items-center gap-1.5 text-xs font-semibold text-[#181A1F]">
              <Radio className="h-3.5 w-3.5 text-[#2563EB]" />
              选做 1：消息传播模拟（事件队列 + 波纹动画）
            </div>
            <div className="grid grid-cols-2 gap-2">
              <div>
                <label className="mb-1 block text-[11px] text-[#6B7280]">传播源学号</label>
                <input
                  type="text"
                  value={waveSrc}
                  onChange={(e) => setWaveSrc(e.target.value)}
                  placeholder="源学号"
                  className="font-mono-num w-full rounded-xl border border-[#E2E6EE] bg-[#F8F9FB] px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB] focus:bg-white"
                />
              </div>
              <div>
                <label className="mb-1 block text-[11px] text-[#6B7280]">最大波次</label>
                <input
                  type="number"
                  min={1}
                  max={12}
                  value={waveSteps}
                  onChange={(e) => setWaveSteps(Number(e.target.value))}
                  className="font-mono-num w-full rounded-xl border border-[#E2E6EE] bg-[#F8F9FB] px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB] focus:bg-white"
                />
              </div>
              <div>
                <label className="mb-1 block text-[11px] text-[#6B7280]">传播概率 (0~1)</label>
                <input
                  type="number"
                  step={0.05}
                  min={0.05}
                  max={1}
                  value={waveProb}
                  onChange={(e) => setWaveProb(Number(e.target.value))}
                  className="font-mono-num w-full rounded-xl border border-[#E2E6EE] bg-[#F8F9FB] px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB] focus:bg-white"
                />
              </div>
              <div>
                <label className="mb-1 block text-[11px] text-[#6B7280]">随机种子</label>
                <input
                  type="number"
                  min={1}
                  value={waveSeed}
                  onChange={(e) => setWaveSeed(Number(e.target.value))}
                  className="font-mono-num w-full rounded-xl border border-[#E2E6EE] bg-[#F8F9FB] px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB] focus:bg-white"
                />
              </div>
            </div>
            <button
              type="button"
              disabled={waveBusy}
              onClick={() => void runBroadcast()}
              className="flex w-full items-center justify-center gap-1.5 rounded-xl bg-[#2563EB] py-2 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
            >
              <Play className="h-3.5 w-3.5" />
              {waveBusy ? "模拟中..." : "开始消息传播并回放"}
            </button>
            {waveSummary && (
              <p className="rounded-xl bg-[#EEF4FF] px-2.5 py-1.5 text-[11px] text-[#1D4ED8]">
                {waveSummary}
              </p>
            )}
          </div>

          {/* LPA Communities Card */}
          <div className="space-y-2.5 rounded-2xl border border-[#E8EBF0] bg-white p-3.5">
            <div className="flex items-center gap-1.5 text-xs font-semibold text-[#181A1F]">
              <Layers className="h-3.5 w-3.5 text-[#16A34A]" />
              选做 2：LPA 标签传播社群划分
            </div>
            <div className="flex items-center gap-2">
              <label className="text-[11px] text-[#6B7280]">最大迭代轮数</label>
              <input
                type="number"
                min={1}
                max={100}
                value={lpaIters}
                onChange={(e) => setLpaIters(Number(e.target.value))}
                className="font-mono-num w-20 rounded-xl border border-[#E2E6EE] bg-[#F8F9FB] px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB] focus:bg-white"
              />
              <button
                type="button"
                disabled={lpaBusy}
                onClick={() => void runLpa()}
                className="flex-1 rounded-xl bg-[#181A1F] py-1.5 text-xs font-medium text-white hover:bg-[#2C303A] disabled:opacity-50"
              >
                {lpaBusy ? "划分中..." : "运行并着色"}
              </button>
              <button
                type="button"
                onClick={() => {
                  onApplyCommunityColors(null);
                  setLpaSummary("");
                }}
                className="rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs text-[#5F6672] hover:bg-[#F2F4F7]"
              >
                恢复
              </button>
            </div>
            {lpaSummary && (
              <p className="rounded-xl bg-[#ECFDF3] px-2.5 py-1.5 text-[11px] text-[#15803D]">
                {lpaSummary}
              </p>
            )}
            {lpaGroups.length > 0 && (
              <div className="flex flex-wrap gap-1.5">
                {lpaGroups.slice(0, 18).map((g) => (
                  <span
                    key={g.id}
                    className="font-mono-num rounded-full bg-[#F2F4F7] px-2.5 py-0.5 text-[11px] text-[#374151]"
                  >
                    社群 {g.id}: {g.count} 人
                  </span>
                ))}
              </div>
            )}
          </div>
        </div>
      )}
    </div>
  );
};

const StudentMiniList: React.FC<{
  title: string;
  badgeColor: string;
  items: StudentDto[];
  onSelect: (id: string) => void;
}> = ({ title, badgeColor, items, onSelect }) => (
  <div className="flex min-h-0 flex-col overflow-hidden rounded-2xl border border-[#E8EBF0] bg-white">
    <div className="flex items-center justify-between border-b border-[#F0F2F5] bg-[#FAFBFD] px-3 py-1.5">
      <span className="text-[11px] font-semibold text-[#374151]">{title}</span>
      <span className={`font-mono-num rounded-full px-2 py-0.2 text-[10px] font-medium ${badgeColor}`}>
        {items.length}
      </span>
    </div>
    <div className="min-h-0 flex-1 overflow-y-auto divide-y divide-[#F3F4F6]">
      {items.length === 0 ? (
        <div className="py-5 text-center text-[11px] text-[#9CA3AF]">无记录</div>
      ) : (
        items.map((stu) => (
          <button
            key={stu.id}
            type="button"
            onClick={() => onSelect(stu.id)}
            className="flex w-full items-center justify-between px-3 py-1.5 text-left text-xs transition-colors hover:bg-[#F5F7FA]"
          >
            <div className="min-w-0">
              <span className="font-medium text-[#181A1F]">{stu.name}</span>
              <span className="font-mono-num ml-1.5 text-[11px] text-[#7A8290]">{stu.id}</span>
            </div>
            <span className="ml-2 max-w-[110px] truncate text-[11px] text-[#6B7280]">
              {stu.major}
            </span>
          </button>
        ))
      )}
    </div>
  </div>
);
