import React from "react";
import { AlertTriangle, X } from "lucide-react";

interface ConfirmDialogProps {
  open: boolean;
  title: string;
  description: string;
  confirmLabel?: string;
  cancelLabel?: string;
  danger?: boolean;
  onConfirm: () => void;
  onCancel: () => void;
}

export const ConfirmDialog: React.FC<ConfirmDialogProps> = ({
  open,
  title,
  description,
  confirmLabel = "确认",
  cancelLabel = "取消",
  danger = false,
  onConfirm,
  onCancel,
}) => {
  if (!open) return null;

  return (
    <div
      className="fixed inset-0 z-50 flex items-center justify-center bg-black/25 p-4"
      onClick={onCancel}
    >
      <div
        className="w-full max-w-sm rounded-[22px] border border-[#E5E8EE] bg-white p-5 shadow-[0_16px_48px_rgba(15,23,42,0.12)]"
        onClick={(e) => e.stopPropagation()}
      >
        <div className="flex items-start justify-between gap-3">
          <div className="flex items-center gap-2.5">
            <div
              className={`flex h-9 w-9 shrink-0 items-center justify-center rounded-2xl ${
                danger
                  ? "bg-[#FEF2F2] text-[#DC2626]"
                  : "bg-[#FFFBEB] text-[#D97706]"
              }`}
            >
              <AlertTriangle className="h-4.5 w-4.5" />
            </div>
            <h3 className="text-[15px] font-semibold text-[#181A1F]">{title}</h3>
          </div>
          <button
            type="button"
            onClick={onCancel}
            className="rounded-full p-1 text-[#7A8290] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
          >
            <X className="h-4 w-4" />
          </button>
        </div>

        <p className="mt-3 text-xs leading-relaxed text-[#4B5260] whitespace-pre-line">
          {description}
        </p>

        <div className="mt-5 flex items-center justify-end gap-2">
          <button
            type="button"
            onClick={onCancel}
            className="rounded-xl bg-[#F4F5F7] px-4 py-2 text-xs font-medium text-[#4B5260] hover:bg-[#E8EBF0]"
          >
            {cancelLabel}
          </button>
          <button
            type="button"
            onClick={onConfirm}
            className={`rounded-xl px-4 py-2 text-xs font-medium text-white ${
              danger
                ? "bg-[#DC2626] hover:bg-[#B91C1C]"
                : "bg-[#2563EB] hover:bg-[#1D4ED8]"
            }`}
          >
            {confirmLabel}
          </button>
        </div>
      </div>
    </div>
  );
};
