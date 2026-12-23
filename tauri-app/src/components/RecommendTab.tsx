import React, { useEffect, useState } from "react";
import { listen } from "@tauri-apps/api/event";
import {
  Award,
  CheckCircle2,
  ClipboardCheck,
  Copy,
  Gauge,
  Play,
  Sparkles,
  UserPlus,
} from "lucide-react";
import { socialApi } from "../lib/api";
import type {
  BenchProgressEvent,
  DualBenchmarkResult,
  RankItemDto,
  RecommendResponse,
} from "../types/social";

interface RecommendTabProps {
  dataVersion: number;
  selectedId: string | null;
  recommendTrigger: { id: string; seq: number } | null;
  onSelectStudent: (id: string, pan?: boolean) => void;
  onApplyRecommendHighlight: (targetId: string, candidateIds: string[]) => void;
  onDataMutated: (msg: string) => Promise<void>;
  onToast: (msg: string, isError?: boolean) => void;
}

type SubTab = "recommend" | "leaderboard" | "benchmark";

export const RecommendTab: React.FC<RecommendTabProps> = ({
  dataVersion,
  selectedId,
  recommendTrigger,
  onSelectStudent,
  onApplyRecommendHighlight,
  onDataMutated,
  onToast,
}) => {
  const [subTab, setSubTab] = useState<SubTab>("recommend");

  // Top-K recommend
  const [targetId, setTargetId] = useState("");
  const [topK, setTopK] = useState(10);
  const [verifyFull, setVerifyFull] = useState(true);
  const [recRes, setRecRes] = useState<RecommendResponse | null>(null);
  const [recBusy, setRecBusy] = useState(false);

  // Leaderboard
  const [byInfluence, setByInfluence] = useState(false);
  const [rankK, setRankK] = useState(20);
  const [rankItems, setRankItems] = useState<RankItemDto[]>([]);
  const [rankBusy, setRankBusy] = useState(false);

  // Dual-scale benchmark
  const [benchRes, setBenchRes] = useState<DualBenchmarkResult | null>(null);
  const [benchBusy, setBenchBusy] = useState(false);
  const [benchProgress, setBenchProgress] = useState<BenchProgressEvent | null>(null);
  const [copied, setCopied] = useState(false);

  useEffect(() => {
    setRecRes(null);
    void loadLeaderboard(byInfluence, rankK);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [dataVersion]);

  useEffect(() => {
    if (selectedId && !targetId) setTargetId(selectedId);
  }, [selectedId, targetId]);

  useEffect(() => {
    if (recommendTrigger) {
      setTargetId(recommendTrigger.id);
      setSubTab("recommend");
      void runRecommend(recommendTrigger.id, topK, verifyFull);
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [recommendTrigger]);

  useEffect(() => {
    const unlistenPromise = listen<BenchProgressEvent>("bench-progress", (ev) => {
      setBenchProgress(ev.payload);
    });
    return () => {
      void unlistenPromise.then((fn) => fn());
    };
  }, []);

  const runRecommend = async (id: string, k: number, verify: boolean) => {
    const clean = id.trim();
    if (!clean) {
      onToast("请输入目标学生学号", true);
      return;
    }
    setRecBusy(true);
    try {
      const res = await socialApi.recommendFriends(clean, k, verify);
      setRecRes(res);
      onApplyRecommendHighlight(
        res.target.id,
        res.items.map((it) => it.student.id)
      );
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setRecBusy(false);
    }
  };

  const handleQuickAddFriend = async (candidateId: string) => {
    if (!recRes) return;
    try {
      await socialApi.addFriendship(recRes.target.id, candidateId);
      await onDataMutated(`已添加推荐好友 ${recRes.target.id} ↔ ${candidateId}`);
      await runRecommend(recRes.target.id, topK, verifyFull);
    } catch (err) {
      onToast(String(err), true);
    }
  };

  const loadLeaderboard = async (influence: boolean, k: number) => {
    setRankBusy(true);
    try {
      const items = await socialApi.getLeaderboard(influence, k);
      setRankItems(items);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setRankBusy(false);
    }
  };

  const runBenchmark = async () => {
    setBenchBusy(true);
    setBenchProgress({ stage: "初始化基准线程...", percent: 5 });
    try {
      const res = await socialApi.runDualBenchmark();
      setBenchRes(res);
      onToast("500 vs 5000 双规模性能评测完成");
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setBenchBusy(false);
    }
  };

  const copyMarkdown = async () => {
    if (!benchRes) return;
    const { res500: a, res5000: b } = benchRes;
    const spd = (slow: number, fast: number) => (fast > 0 ? `${(slow / fast).toFixed(2)}x` : "N/A");
    const md = [
      "## 500 vs 5000 双规模性能基准对比（Tauri v2 + 统一 C11 基准核）",
      "",
      `> 方法：splitmix64 PRNG，预热 ${a.warmupRounds} 轮，正式计时 ${a.timedRounds} 轮取中位数 ± 标准差（批量计时）。`,
      "",
      "### 1. 查找对比（10,000 次查询，80% 命中）",
      "| 数据集 | 哈希查找 (ms) | 线性查找 (ms) | 加速比 |",
      "| --- | ---: | ---: | ---: |",
      `| 500 | ${a.hashMs.toFixed(3)} ± ${a.hashStddevMs.toFixed(3)} | ${a.linearMs.toFixed(3)} ± ${a.linearStddevMs.toFixed(3)} | ${spd(a.linearMs, a.hashMs)} |`,
      `| 5000 | ${b.hashMs.toFixed(3)} ± ${b.hashStddevMs.toFixed(3)} | ${b.linearMs.toFixed(3)} ± ${b.linearStddevMs.toFixed(3)} | ${spd(b.linearMs, b.hashMs)} |`,
      "",
      "### 2. 推荐对比（200 个非孤立学生 Top-10，预热轮逐项对拍）",
      "| 数据集 | 小根堆 (ms) | 全排序 (ms) | 加速比 | 对拍 |",
      "| --- | ---: | ---: | ---: | --- |",
      `| 500 | ${a.heapMs.toFixed(3)} ± ${a.heapStddevMs.toFixed(3)} | ${a.fullsortMs.toFixed(3)} ± ${a.fullsortStddevMs.toFixed(3)} | ${spd(a.fullsortMs, a.heapMs)} | ${a.recMatch ? "一致" : "异常"} |`,
      `| 5000 | ${b.heapMs.toFixed(3)} ± ${b.heapStddevMs.toFixed(3)} | ${b.fullsortMs.toFixed(3)} ± ${b.fullsortStddevMs.toFixed(3)} | ${spd(b.fullsortMs, b.heapMs)} | ${b.recMatch ? "一致" : "异常"} |`,
      "",
      "### 3. 连通分量对比（50 轮，预热轮统计值逐项对拍）",
      "| 数据集 | 并查集 (ms) | BFS (ms) | 加速比 | 对拍 |",
      "| --- | ---: | ---: | ---: | --- |",
      `| 500 | ${a.dsuMs.toFixed(3)} ± ${a.dsuStddevMs.toFixed(3)} | ${a.bfsMs.toFixed(3)} ± ${a.bfsStddevMs.toFixed(3)} | ${spd(a.bfsMs, a.dsuMs)} | ${a.compMatch ? "一致" : "异常"} |`,
      `| 5000 | ${b.dsuMs.toFixed(3)} ± ${b.dsuStddevMs.toFixed(3)} | ${b.bfsMs.toFixed(3)} ± ${b.bfsStddevMs.toFixed(3)} | ${spd(b.bfsMs, b.dsuMs)} | ${b.compMatch ? "一致" : "异常"} |`,
    ].join("\n");
    await navigator.clipboard.writeText(md);
    setCopied(true);
    onToast("已复制 Markdown 性能对比报告到剪贴板");
    setTimeout(() => setCopied(false), 1800);
  };

  const maxMetric =
    rankItems.length > 0
      ? Math.max(
          ...rankItems.map((it) => (byInfluence ? it.influence : it.degree)),
          1e-9
        )
      : 1;

  return (
    <div className="flex h-full flex-col gap-3 overflow-hidden">
      {/* Sub-tab Pill Bar */}
      <div className="grid grid-cols-3 gap-1 rounded-2xl bg-[#F2F4F7] p-1">
        {[
          { id: "recommend" as SubTab, label: "好友推荐", icon: Sparkles },
          { id: "leaderboard" as SubTab, label: "排行榜", icon: Award },
          { id: "benchmark" as SubTab, label: "性能基准", icon: Gauge },
        ].map((t) => {
          const active = subTab === t.id;
          return (
            <button
              key={t.id}
              type="button"
              onClick={() => {
                setSubTab(t.id);
                if (t.id === "leaderboard" && rankItems.length === 0) {
                  void loadLeaderboard(byInfluence, rankK);
                }
              }}
              className={`flex items-center justify-center gap-1 rounded-xl py-1.5 text-[11px] font-medium transition-colors ${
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

      {/* Sub-tab 1: Top-K Recommendation */}
      {subTab === "recommend" && (
        <div className="flex min-h-0 flex-1 flex-col gap-2.5 overflow-hidden">
          <div className="space-y-2 rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-3">
            <div className="flex items-center gap-1.5">
              <input
                type="text"
                value={targetId}
                onChange={(e) => setTargetId(e.target.value)}
                onKeyDown={(e) => {
                  if (e.key === "Enter") void runRecommend(targetId, topK, verifyFull);
                }}
                placeholder="目标学生学号"
                className="font-mono-num flex-1 rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB]"
              />
              <div className="flex items-center gap-1 rounded-xl border border-[#E2E6EE] bg-white px-2 py-1 text-xs">
                <span className="text-[#7A8290]">Top</span>
                <input
                  type="number"
                  min={1}
                  max={50}
                  value={topK}
                  onChange={(e) => setTopK(Number(e.target.value))}
                  className="font-mono-num w-10 text-center outline-none"
                />
              </div>
              <button
                type="button"
                disabled={recBusy}
                onClick={() => void runRecommend(targetId, topK, verifyFull)}
                className="rounded-xl bg-[#2563EB] px-3 py-1.5 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
              >
                推荐
              </button>
            </div>
            <div className="flex items-center justify-between text-[11px]">
              <label className="flex cursor-pointer items-center gap-1.5 text-[#4B5260]">
                <input
                  type="checkbox"
                  checked={verifyFull}
                  onChange={(e) => setVerifyFull(e.target.checked)}
                  className="h-3.5 w-3.5 rounded accent-[#2563EB]"
                />
                与全表排序基线逐项对拍
              </label>
              {selectedId && (
                <button
                  type="button"
                  onClick={() => {
                    setTargetId(selectedId);
                    void runRecommend(selectedId, topK, verifyFull);
                  }}
                  className="text-[#2563EB] hover:underline"
                >
                  使用当前选中
                </button>
              )}
            </div>
          </div>

          {recRes ? (
            <>
              <div className="flex flex-wrap items-center justify-between gap-1.5 rounded-2xl bg-[#F4F5F7] px-3 py-2 text-[11px]">
                <span className="font-mono-num text-[#4B5260]">
                  小根堆 {recRes.heapMs.toFixed(3)} ms
                  {recRes.fullsortMs !== null
                    ? ` · 全排序 ${recRes.fullsortMs.toFixed(3)} ms`
                    : ""}
                </span>
                {recRes.fullsortVerified !== null && (
                  <span
                    className={`flex items-center gap-1 font-medium ${
                      recRes.fullsortVerified ? "text-[#15803D]" : "text-[#DC2626]"
                    }`}
                  >
                    <CheckCircle2 className="h-3.5 w-3.5" />
                    {recRes.fullsortVerified ? "结果 100% 一致" : "对拍不一致"}
                  </span>
                )}
              </div>

              <div className="min-h-0 flex-1 overflow-y-auto rounded-2xl border border-[#E8EBF0] bg-white divide-y divide-[#F2F4F7]">
                {recRes.items.length === 0 ? (
                  <div className="py-10 text-center text-xs text-[#8C93A0]">
                    暂无可推荐的二度共同好友
                  </div>
                ) : (
                  recRes.items.map((item, idx) => (
                    <div
                      key={item.student.id}
                      onClick={() => onSelectStudent(item.student.id, true)}
                      className="flex cursor-pointer items-center justify-between gap-2 px-3 py-2.5 transition-colors hover:bg-[#F8F9FB]"
                    >
                      <div className="flex min-w-0 items-center gap-2.5">
                        <span className="font-mono-num flex h-5 w-5 shrink-0 items-center justify-center rounded-full bg-[#F2F4F7] text-[10px] font-semibold text-[#5F6672]">
                          {idx + 1}
                        </span>
                        <div className="min-w-0">
                          <div className="flex items-center gap-1.5">
                            <span className="truncate text-xs font-medium text-[#181A1F]">
                              {item.student.name}
                            </span>
                            <span className="font-mono-num text-[11px] text-[#7A8290]">
                              {item.student.id}
                            </span>
                          </div>
                          <div className="truncate text-[11px] text-[#7A8290]">
                            {item.student.major} · 共同好友{" "}
                            <strong className="font-mono-num text-[#6D28D9]">
                              {item.commonFriends}
                            </strong>
                          </div>
                        </div>
                      </div>
                      <button
                        type="button"
                        onClick={(e) => {
                          e.stopPropagation();
                          void handleQuickAddFriend(item.student.id);
                        }}
                        className="flex shrink-0 items-center gap-1 rounded-full bg-[#EEF4FF] px-2.5 py-1 text-[11px] font-medium text-[#2563EB] hover:bg-[#DCE9FF]"
                      >
                        <UserPlus className="h-3 w-3" />
                        加好友
                      </button>
                    </div>
                  ))
                )}
              </div>
            </>
          ) : (
            <div className="flex flex-1 items-center justify-center rounded-2xl border border-dashed border-[#E2E6EE] text-xs text-[#8C93A0]">
              输入学号运行 C11 小根堆 Top-K 好友推荐
            </div>
          )}
        </div>
      )}

      {/* Sub-tab 2: Leaderboard (Degree / PageRank) */}
      {subTab === "leaderboard" && (
        <div className="flex min-h-0 flex-1 flex-col gap-2.5 overflow-hidden">
          <div className="flex items-center justify-between gap-2 rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-2">
            <div className="flex items-center gap-1 rounded-xl bg-[#ECEFF4] p-0.5 text-[11px]">
              <button
                type="button"
                onClick={() => {
                  setByInfluence(false);
                  void loadLeaderboard(false, rankK);
                }}
                className={`rounded-lg px-2.5 py-1 font-medium transition-colors ${
                  !byInfluence ? "bg-white text-[#181A1F]" : "text-[#5F6672]"
                }`}
              >
                好友数 (度数)
              </button>
              <button
                type="button"
                onClick={() => {
                  setByInfluence(true);
                  void loadLeaderboard(true, rankK);
                }}
                className={`rounded-lg px-2.5 py-1 font-medium transition-colors ${
                  byInfluence ? "bg-white text-[#181A1F]" : "text-[#5F6672]"
                }`}
              >
                PageRank 影响力
              </button>
            </div>
            <select
              value={rankK}
              onChange={(e) => {
                const k = Number(e.target.value);
                setRankK(k);
                void loadLeaderboard(byInfluence, k);
              }}
              className="font-mono-num rounded-xl border border-[#E2E6EE] bg-white px-2 py-1 text-xs text-[#374151] outline-none"
            >
              <option value={10}>Top 10</option>
              <option value={20}>Top 20</option>
              <option value={50}>Top 50</option>
            </select>
          </div>

          <div className="min-h-0 flex-1 overflow-y-auto rounded-2xl border border-[#E8EBF0] bg-white divide-y divide-[#F2F4F7]">
            {rankBusy ? (
              <div className="py-10 text-center text-xs text-[#8C93A0]">正在计算排行...</div>
            ) : (
              rankItems.map((it, idx) => {
                const val = byInfluence ? it.influence : it.degree;
                const pct = Math.max(4, Math.round((val / maxMetric) * 100));
                return (
                  <button
                    key={it.student.id}
                    type="button"
                    onClick={() => onSelectStudent(it.student.id, true)}
                    className="block w-full px-3 py-2 text-left transition-colors hover:bg-[#F8F9FB]"
                  >
                    <div className="flex items-center justify-between gap-2">
                      <div className="flex min-w-0 items-center gap-2">
                        <span
                          className={`font-mono-num flex h-5 w-5 shrink-0 items-center justify-center rounded-full text-[10px] font-semibold ${
                            idx < 3
                              ? "bg-[#EEF4FF] text-[#2563EB]"
                              : "bg-[#F2F4F7] text-[#6B7280]"
                          }`}
                        >
                          {idx + 1}
                        </span>
                        <span className="truncate text-xs font-medium text-[#181A1F]">
                          {it.student.name}
                        </span>
                        <span className="font-mono-num text-[11px] text-[#7A8290]">
                          {it.student.id}
                        </span>
                      </div>
                      <span className="font-mono-num text-xs font-semibold text-[#181A1F]">
                        {byInfluence ? it.influence.toFixed(5) : `${it.degree}`}
                      </span>
                    </div>
                    <div className="mt-1.5 flex items-center gap-2 pl-7">
                      <div className="h-1.5 flex-1 overflow-hidden rounded-full bg-[#F1F3F6]">
                        <div
                          className="h-full rounded-full bg-[#2563EB]"
                          style={{ width: `${pct}%` }}
                        />
                      </div>
                      <span className="max-w-[110px] truncate text-[10px] text-[#8C93A0]">
                        {it.student.major}
                      </span>
                    </div>
                  </button>
                );
              })
            )}
          </div>
        </div>
      )}

      {/* Sub-tab 3: 500 vs 5000 Dual-Scale Benchmark */}
      {subTab === "benchmark" && (
        <div className="flex min-h-0 flex-1 flex-col gap-3 overflow-y-auto pr-0.5">
          <div className="space-y-2.5 rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-3">
            <p className="text-[11px] leading-relaxed text-[#5F6672]">
              在独立 Rust 后台线程中直接调用与{" "}
              <code className="font-mono-num rounded bg-white px-1 py-0.5 text-[10px]">
                social_bench
              </code>{" "}
              共享的 C11 基准核（{" "}
              <code className="font-mono-num rounded bg-white px-1 py-0.5 text-[10px]">
                app/bench_runner.c
              </code>
              ），执行预热 + 多轮中位数与一致性对拍。
            </p>
            <div className="flex items-center gap-2">
              <button
                type="button"
                disabled={benchBusy}
                onClick={() => void runBenchmark()}
                className="flex flex-1 items-center justify-center gap-1.5 rounded-xl bg-[#2563EB] py-2 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
              >
                <Play className="h-3.5 w-3.5" />
                {benchBusy ? "评测运行中..." : "运行 500 vs 5000 性能对比"}
              </button>
              {benchRes && (
                <button
                  type="button"
                  onClick={() => void copyMarkdown()}
                  className="flex items-center gap-1 rounded-xl border border-[#E2E6EE] bg-white px-3 py-2 text-xs font-medium text-[#374151] hover:bg-[#F2F4F7]"
                >
                  {copied ? (
                    <ClipboardCheck className="h-3.5 w-3.5 text-[#16A34A]" />
                  ) : (
                    <Copy className="h-3.5 w-3.5" />
                  )}
                  复制 MD
                </button>
              )}
            </div>
            {benchBusy && benchProgress && (
              <div className="space-y-1">
                <div className="flex items-center justify-between text-[11px] text-[#5F6672]">
                  <span>{benchProgress.stage}</span>
                  <span className="font-mono-num">{benchProgress.percent}%</span>
                </div>
                <div className="h-1.5 overflow-hidden rounded-full bg-[#E5E8EE]">
                  <div
                    className="h-full rounded-full bg-[#2563EB] transition-all duration-300"
                    style={{ width: `${benchProgress.percent}%` }}
                  />
                </div>
              </div>
            )}
          </div>

          {benchRes && <BenchmarkResultsCard result={benchRes} />}
        </div>
      )}
    </div>
  );
};

const BenchmarkResultsCard: React.FC<{ result: DualBenchmarkResult }> = ({ result }) => {
  const { res500: a, res5000: b } = result;
  const speedup = (slow: number, fast: number) => (fast > 0 ? slow / fast : 0);

  const metrics = [
    {
      name: "查找 (Hash vs Linear)",
      s500: speedup(a.linearMs, a.hashMs),
      s5000: speedup(b.linearMs, b.hashMs),
      detail500: `${a.hashMs.toFixed(2)} / ${a.linearMs.toFixed(2)} ms`,
      detail5000: `${b.hashMs.toFixed(2)} / ${b.linearMs.toFixed(2)} ms`,
      ok: a.lookupOk && b.lookupOk,
    },
    {
      name: "推荐 (Heap vs Fullsort)",
      s500: speedup(a.fullsortMs, a.heapMs),
      s5000: speedup(b.fullsortMs, b.heapMs),
      detail500: `${a.heapMs.toFixed(2)} / ${a.fullsortMs.toFixed(2)} ms`,
      detail5000: `${b.heapMs.toFixed(2)} / ${b.fullsortMs.toFixed(2)} ms`,
      ok: a.recMatch && b.recMatch,
    },
    {
      name: "连通分量 (DSU vs BFS)",
      s500: speedup(a.bfsMs, a.dsuMs),
      s5000: speedup(b.bfsMs, b.dsuMs),
      detail500: `${a.dsuMs.toFixed(2)} / ${a.bfsMs.toFixed(2)} ms`,
      detail5000: `${b.dsuMs.toFixed(2)} / ${b.bfsMs.toFixed(2)} ms`,
      ok: a.compMatch && b.compMatch,
    },
  ];

  const maxSpeedup = Math.max(...metrics.flatMap((m) => [m.s500, m.s5000]), 2);

  return (
    <div className="space-y-3">
      {/* Flat SVG Speedup Comparison Bars */}
      <div className="rounded-2xl border border-[#E8EBF0] bg-white p-3.5">
        <div className="mb-3 flex items-center justify-between">
          <span className="text-xs font-semibold text-[#181A1F]">加速比对比（基线 ÷ 优化算法）</span>
          <div className="flex items-center gap-3 text-[10px] text-[#6B7280]">
            <span className="flex items-center gap-1">
              <i className="inline-block h-2 w-2 rounded-full bg-[#93B4F5]" />
              500 人
            </span>
            <span className="flex items-center gap-1">
              <i className="inline-block h-2 w-2 rounded-full bg-[#2563EB]" />
              5000 人
            </span>
          </div>
        </div>

        <div className="space-y-3">
          {metrics.map((m) => {
            const w500 = Math.max(4, Math.min(100, (Math.log10(m.s500 + 1) / Math.log10(maxSpeedup + 1)) * 100));
            const w5000 = Math.max(4, Math.min(100, (Math.log10(m.s5000 + 1) / Math.log10(maxSpeedup + 1)) * 100));
            return (
              <div key={m.name} className="space-y-1">
                <div className="flex items-center justify-between text-[11px]">
                  <span className="font-medium text-[#2B303A]">{m.name}</span>
                  <span
                    className={`rounded-full px-1.5 py-0.2 text-[10px] font-medium ${
                      m.ok ? "bg-[#ECFDF3] text-[#15803D]" : "bg-[#FEF2F2] text-[#DC2626]"
                    }`}
                  >
                    {m.ok ? "对拍通过" : "异常"}
                  </span>
                </div>
                <div className="space-y-1">
                  <div className="flex items-center gap-2">
                    <span className="font-mono-num w-9 text-[10px] text-[#7A8290]">500</span>
                    <div className="h-2 flex-1 overflow-hidden rounded-full bg-[#F1F3F6]">
                      <div
                        className="h-full rounded-full bg-[#93B4F5]"
                        style={{ width: `${w500}%` }}
                      />
                    </div>
                    <span className="font-mono-num w-14 text-right text-[11px] font-semibold text-[#4B5260]">
                      {m.s500.toFixed(1)}x
                    </span>
                  </div>
                  <div className="flex items-center gap-2">
                    <span className="font-mono-num w-9 text-[10px] text-[#7A8290]">5000</span>
                    <div className="h-2 flex-1 overflow-hidden rounded-full bg-[#F1F3F6]">
                      <div
                        className="h-full rounded-full bg-[#2563EB]"
                        style={{ width: `${w5000}%` }}
                      />
                    </div>
                    <span className="font-mono-num w-14 text-right text-[11px] font-semibold text-[#2563EB]">
                      {m.s5000.toFixed(1)}x
                    </span>
                  </div>
                </div>
                <div className="font-mono-num flex justify-between pt-0.5 text-[10px] text-[#8C93A0]">
                  <span>500: {m.detail500}</span>
                  <span>5000: {m.detail5000}</span>
                </div>
              </div>
            );
          })}
        </div>
      </div>
    </div>
  );
};
