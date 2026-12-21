import React from "react";
import { Pause, Play, RotateCcw, SkipForward, X } from "lucide-react";
import type { ActiveTraceSession } from "../types/social";

interface TraceBarProps {
  session: ActiveTraceSession;
  onTogglePlay: () => void;
  onStep: () => void;
  onReset: () => void;
  onSpeedChange: (ms: number) => void;
  onSeek: (cursor: number) => void;
  onClose: () => void;
}

export const TraceBar: React.FC<TraceBarProps> = ({
  session,
  onTogglePlay,
  onStep,
  onReset,
  onSpeedChange,
  onSeek,
  onClose,
}) => {
  const total = session.steps.length;
  const pct = total > 0 ? Math.min(100, Math.round((session.cursor / total) * 100)) : 0;

  return (
    <div
      className="absolute bottom-14 left-1/2 z-20 flex -translate-x-1/2 items-center gap-2.5 rounded-full border border-[#E5E8EE] bg-white px-3.5 py-2 shadow-[0_8px_24px_rgba(15,23,42,0.08)]"
      onPointerDown={(e) => e.stopPropagation()}
    >
      <span className="max-w-[160px] truncate text-xs font-semibold text-[#181A1F]">
        {session.title}
      </span>

      <div className="flex items-center gap-1">
        <button
          type="button"
          onClick={onTogglePlay}
          className="flex h-7 w-7 items-center justify-center rounded-full bg-[#2563EB] text-white hover:bg-[#1D4ED8]"
          title={session.playing ? "暂停" : "播放"}
        >
          {session.playing ? <Pause className="h-3.5 w-3.5" /> : <Play className="h-3.5 w-3.5" />}
        </button>
        <button
          type="button"
          onClick={onStep}
          disabled={session.cursor >= total}
          className="flex h-7 w-7 items-center justify-center rounded-full bg-[#F4F5F7] text-[#374151] hover:bg-[#E8EBF0] disabled:opacity-40"
          title="单步前进"
        >
          <SkipForward className="h-3.5 w-3.5" />
        </button>
        <button
          type="button"
          onClick={onReset}
          className="flex h-7 w-7 items-center justify-center rounded-full bg-[#F4F5F7] text-[#374151] hover:bg-[#E8EBF0]"
          title="重置重播"
        >
          <RotateCcw className="h-3.5 w-3.5" />
        </button>
      </div>

      <input
        type="range"
        min={0}
        max={Math.max(total, 1)}
        value={session.cursor}
        onChange={(e) => onSeek(Number(e.target.value))}
        className="h-1.5 w-28 cursor-pointer accent-[#2563EB]"
      />

      <span className="font-mono-num min-w-[68px] text-right text-[11px] text-[#5F6672]">
        {session.cursor}/{total} ({pct}%)
      </span>

      <select
        value={session.speedMs}
        onChange={(e) => onSpeedChange(Number(e.target.value))}
        className="rounded-full border border-[#E5E8EE] bg-[#F8F9FB] px-2 py-0.5 text-[11px] text-[#374151] outline-none"
      >
        <option value={220}>慢速</option>
        <option value={80}>正常</option>
        <option value={20}>快速</option>
      </select>

      <button
        type="button"
        onClick={onClose}
        className="rounded-full p-1 text-[#8C93A0] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
        title="关闭回放条"
      >
        <X className="h-3.5 w-3.5" />
      </button>
    </div>
  );
};
