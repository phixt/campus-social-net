import React from "react";
import { Crosshair, LocateFixed, Sparkles, Users, X } from "lucide-react";
import type { StudentDto } from "../types/social";

interface SelectionDockProps {
  student: StudentDto;
  onLocate: () => void;
  onFocusEgo: () => void;
  onNeighborhood: () => void;
  onRecommend: () => void;
  onClose: () => void;
}

export const SelectionDock: React.FC<SelectionDockProps> = ({
  student,
  onLocate,
  onFocusEgo,
  onNeighborhood,
  onRecommend,
  onClose,
}) => {
  return (
    <div
      className="absolute bottom-3.5 left-3.5 z-10 w-[332px] rounded-[20px] border border-[#E5E8EE] bg-white p-3.5 shadow-[0_6px_24px_rgba(15,23,42,0.06)]"
      onPointerDown={(e) => e.stopPropagation()}
    >
      <div className="flex items-start justify-between gap-2">
        <div className="min-w-0">
          <div className="flex items-center gap-2">
            <span className="truncate text-sm font-semibold text-[#181A1F]">
              {student.name}
            </span>
            <span className="font-mono-num rounded-full bg-[#EEF4FF] px-2 py-0.5 text-[11px] font-medium text-[#2563EB]">
              {student.id}
            </span>
          </div>
          <div className="mt-1 flex flex-wrap items-center gap-1.5 text-xs text-[#6B7280]">
            <span>{student.major}</span>
            <span>·</span>
            <span className="tabular-nums">{student.grade} 级</span>
            <span>·</span>
            <span>{student.gender}</span>
            <span>·</span>
            <span className="font-mono-num font-medium text-[#374151]">
              {student.degree} 好友
            </span>
          </div>
        </div>
        <button
          type="button"
          onClick={onClose}
          className="rounded-full p-1 text-[#8C93A0] hover:bg-[#F2F4F7] hover:text-[#374151]"
        >
          <X className="h-3.5 w-3.5" />
        </button>
      </div>

      <div className="mt-3 flex flex-wrap items-center gap-1.5">
        <button
          type="button"
          onClick={onLocate}
          className="flex items-center gap-1 rounded-full bg-[#F4F5F7] px-2.5 py-1 text-[11px] font-medium text-[#2B303A] hover:bg-[#E9ECF2]"
        >
          <LocateFixed className="h-3 w-3" />
          定位
        </button>
        <button
          type="button"
          onClick={onFocusEgo}
          className="flex items-center gap-1 rounded-full bg-[#EEF4FF] px-2.5 py-1 text-[11px] font-medium text-[#2563EB] hover:bg-[#E0EBFF]"
        >
          <Crosshair className="h-3 w-3" />
          Ego 焦点
        </button>
        <button
          type="button"
          onClick={onNeighborhood}
          className="flex items-center gap-1 rounded-full bg-[#ECFDF3] px-2.5 py-1 text-[11px] font-medium text-[#15803D] hover:bg-[#DCFCE7]"
        >
          <Users className="h-3 w-3" />
          1/2 度好友
        </button>
        <button
          type="button"
          onClick={onRecommend}
          className="flex items-center gap-1 rounded-full bg-[#F5F3FF] px-2.5 py-1 text-[11px] font-medium text-[#6D28D9] hover:bg-[#EDE9FE]"
        >
          <Sparkles className="h-3 w-3" />
          推荐好友
        </button>
      </div>
    </div>
  );
};
