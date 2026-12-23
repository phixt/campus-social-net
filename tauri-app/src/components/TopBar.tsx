import React from "react";
import { Download, FolderOpen, Trash2, Users, Share2 } from "lucide-react";
import type { EngineStatsDto } from "../types/social";

interface TopBarProps {
  activeDataset: string;
  stats: EngineStatsDto;
  dirtyCount: number;
  busy: boolean;
  onLoadPreset: (tag: "tiny" | "500" | "5000") => void;
  onImportCsv: () => void;
  onExportCsv: () => void;
  onClear: () => void;
}

export const TopBar: React.FC<TopBarProps> = ({
  activeDataset,
  stats,
  dirtyCount,
  busy,
  onLoadPreset,
  onImportCsv,
  onExportCsv,
  onClear,
}) => {
  const isDirty = dirtyCount > 0;
  const presets: Array<{ tag: "tiny" | "500" | "5000"; label: string; sub: string }> = [
    { tag: "tiny", label: "Tiny", sub: "14" },
    { tag: "500", label: "标准集", sub: "500" },
    { tag: "5000", label: "大规模", sub: "5000" },
  ];

  return (
    <header className="flex h-15 shrink-0 items-center justify-between gap-3 rounded-[20px] border border-[#E5E8EE] bg-white px-4">
      {/* Brand */}
      <div className="flex items-center gap-3">
        <div className="flex h-9 w-9 items-center justify-center rounded-2xl bg-[#2563EB] text-white">
          <Share2 className="h-4.5 w-4.5" />
        </div>
        <div className="leading-tight">
          <h1 className="text-[15px] font-semibold tracking-tight text-[#181A1F]">
            校园社交网络分析系统
          </h1>
          <p className="text-[11px] text-[#7A8290]">
            纯 C11 自研核心 · Tauri v2 原生宿主
          </p>
        </div>
      </div>

      {/* Center: Preset Dataset Switcher */}
      <div className="flex items-center gap-1 rounded-full bg-[#F2F4F7] p-1">
        {presets.map((p) => {
          const active = activeDataset === p.tag;
          return (
            <button
              key={p.tag}
              type="button"
              disabled={busy}
              onClick={() => onLoadPreset(p.tag)}
              className={`flex items-center gap-1.5 rounded-full px-3.5 py-1.5 text-xs font-medium transition-colors disabled:opacity-50 ${
                active
                  ? "bg-white text-[#181A1F] shadow-[0_1px_2px_rgba(0,0,0,0.06)]"
                  : "text-[#5F6672] hover:text-[#181A1F]"
              }`}
            >
              <span>{p.label}</span>
              <span
                className={`font-mono-num rounded-full px-1.5 py-0.2 text-[10px] ${
                  active
                    ? "bg-[#EEF4FF] text-[#2563EB]"
                    : "bg-[#E6E9EF] text-[#6B7280]"
                }`}
              >
                {p.sub}
              </span>
            </button>
          );
        })}
      </div>

      {/* Right: Stats + File Actions */}
      <div className="flex items-center gap-2">
        <div className="flex items-center gap-2.5 rounded-full bg-[#F4F5F7] px-3.5 py-1.5 text-xs text-[#4B5260]">
          <span className="flex items-center gap-1.5">
            <Users className="h-3.5 w-3.5 text-[#707885]" />
            <strong className="font-mono-num font-semibold text-[#181A1F]">
              {stats.studentCount.toLocaleString()}
            </strong>
            <span>人</span>
          </span>
          <span className="text-[#D0D5DD]">|</span>
          <span className="flex items-center gap-1">
            <strong className="font-mono-num font-semibold text-[#181A1F]">
              {stats.edgeCount.toLocaleString()}
            </strong>
            <span>条关系</span>
          </span>
        </div>

        {isDirty && (
          <span
            title={`当前有 ${dirtyCount} 次未导出的变更`}
            className="flex items-center gap-1.5 rounded-full border border-[#FDE68A] bg-[#FFFBEB] px-2.5 py-1 text-[11px] font-medium text-[#B45309]"
          >
            <i className="inline-block h-1.5 w-1.5 rounded-full bg-[#D97706]" />
            未保存
          </span>
        )}

        <button
          type="button"
          disabled={busy}
          onClick={onImportCsv}
          className="flex items-center gap-1.5 rounded-xl border border-[#E5E8EE] bg-white px-3 py-1.5 text-xs font-medium text-[#2B303A] transition-colors hover:bg-[#F5F7FA] disabled:opacity-50"
        >
          <FolderOpen className="h-3.5 w-3.5 text-[#5F6672]" />
          导入 CSV
        </button>

        <button
          type="button"
          disabled={busy || stats.studentCount === 0}
          onClick={onExportCsv}
          className={`flex items-center gap-1.5 rounded-xl border px-3 py-1.5 text-xs font-medium transition-colors disabled:opacity-50 ${
            isDirty && stats.studentCount > 0
              ? "border-[#93C5FD] bg-[#EEF4FF] text-[#1D4ED8] hover:bg-[#DCE9FF]"
              : "border-[#E5E8EE] bg-white text-[#2B303A] hover:bg-[#F5F7FA]"
          }`}
        >
          <Download
            className={`h-3.5 w-3.5 ${
              isDirty && stats.studentCount > 0 ? "text-[#2563EB]" : "text-[#5F6672]"
            }`}
          />
          导出
        </button>

        <button
          type="button"
          disabled={busy || stats.studentCount === 0}
          onClick={onClear}
          title="清空当前引擎数据"
          className="flex items-center justify-center rounded-xl border border-[#E5E8EE] bg-white p-1.5 text-[#707885] transition-colors hover:border-[#FECACA] hover:bg-[#FEF2F2] hover:text-[#DC2626] disabled:opacity-40"
        >
          <Trash2 className="h-3.5 w-3.5" />
        </button>
      </div>
    </header>
  );
};
