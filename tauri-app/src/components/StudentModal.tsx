import React, { useEffect, useState } from "react";
import { X } from "lucide-react";
import type { StudentDto } from "../types/social";

interface StudentModalProps {
  open: boolean;
  mode: "add" | "edit";
  initial?: StudentDto | null;
  onClose: () => void;
  onSubmit: (stu: StudentDto) => Promise<void>;
}

export const StudentModal: React.FC<StudentModalProps> = ({
  open,
  mode,
  initial,
  onClose,
  onSubmit,
}) => {
  const [id, setId] = useState("");
  const [name, setName] = useState("");
  const [gender, setGender] = useState("M");
  const [major, setMajor] = useState("计算机科学与技术");
  const [grade, setGrade] = useState(2025);
  const [error, setError] = useState<string | null>(null);
  const [submitting, setSubmitting] = useState(false);

  useEffect(() => {
    if (!open) return;
    setError(null);
    if (mode === "edit" && initial) {
      setId(initial.id);
      setName(initial.name);
      setGender(initial.gender || "M");
      setMajor(initial.major);
      setGrade(initial.grade || 2025);
    } else {
      setId("");
      setName("");
      setGender("M");
      setMajor("计算机科学与技术");
      setGrade(2025);
    }
  }, [open, mode, initial]);

  if (!open) return null;

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (!id.trim() || !name.trim() || !major.trim()) {
      setError("请完整填写学号、姓名与专业");
      return;
    }
    setSubmitting(true);
    setError(null);
    try {
      await onSubmit({
        id: id.trim(),
        name: name.trim(),
        gender,
        major: major.trim(),
        grade: Number(grade),
        degree: initial?.degree ?? 0,
      });
      onClose();
    } catch (err) {
      setError(String(err));
    } finally {
      setSubmitting(false);
    }
  };

  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/25 p-4">
      <div className="w-full max-w-md rounded-[22px] border border-[#E5E8EE] bg-white p-5 shadow-[0_16px_48px_rgba(15,23,42,0.12)]">
        <div className="flex items-center justify-between">
          <h3 className="text-base font-semibold text-[#181A1F]">
            {mode === "add" ? "新增学生" : "编辑学生信息"}
          </h3>
          <button
            type="button"
            onClick={onClose}
            className="rounded-full p-1.5 text-[#7A8290] hover:bg-[#F2F4F7] hover:text-[#181A1F]"
          >
            <X className="h-4 w-4" />
          </button>
        </div>

        <form onSubmit={handleSubmit} className="mt-4 space-y-3.5">
          <div>
            <label className="mb-1 block text-xs font-medium text-[#4B5260]">学号</label>
            <input
              type="text"
              value={id}
              disabled={mode === "edit"}
              onChange={(e) => setId(e.target.value)}
              placeholder="例如 26281099 或 S015"
              className="font-mono-num w-full rounded-xl border border-[#DFE3EB] bg-white px-3 py-2 text-sm text-[#181A1F] outline-none focus:border-[#2563EB] disabled:bg-[#F4F5F7] disabled:text-[#7A8290]"
            />
          </div>

          <div>
            <label className="mb-1 block text-xs font-medium text-[#4B5260]">姓名</label>
            <input
              type="text"
              value={name}
              onChange={(e) => setName(e.target.value)}
              placeholder="输入姓名"
              className="w-full rounded-xl border border-[#DFE3EB] bg-white px-3 py-2 text-sm text-[#181A1F] outline-none focus:border-[#2563EB]"
            />
          </div>

          <div className="grid grid-cols-2 gap-3">
            <div>
              <label className="mb-1 block text-xs font-medium text-[#4B5260]">性别</label>
              <select
                value={gender}
                onChange={(e) => setGender(e.target.value)}
                className="w-full rounded-xl border border-[#DFE3EB] bg-white px-3 py-2 text-sm text-[#181A1F] outline-none focus:border-[#2563EB]"
              >
                <option value="M">M</option>
                <option value="F">F</option>
                <option value="Other">Other</option>
              </select>
            </div>
            <div>
              <label className="mb-1 block text-xs font-medium text-[#4B5260]">年级</label>
              <input
                type="number"
                min={2018}
                max={2032}
                value={grade}
                onChange={(e) => setGrade(Number(e.target.value))}
                className="font-mono-num w-full rounded-xl border border-[#DFE3EB] bg-white px-3 py-2 text-sm text-[#181A1F] outline-none focus:border-[#2563EB]"
              />
            </div>
          </div>

          <div>
            <label className="mb-1 block text-xs font-medium text-[#4B5260]">专业 / 大类</label>
            <input
              type="text"
              value={major}
              onChange={(e) => setMajor(e.target.value)}
              placeholder="如 计算机科学与技术 / 软件工程"
              className="w-full rounded-xl border border-[#DFE3EB] bg-white px-3 py-2 text-sm text-[#181A1F] outline-none focus:border-[#2563EB]"
            />
          </div>

          {error && (
            <div className="rounded-xl bg-[#FEF2F2] px-3 py-2 text-xs text-[#DC2626]">{error}</div>
          )}

          <div className="flex items-center justify-end gap-2 pt-2">
            <button
              type="button"
              onClick={onClose}
              className="rounded-xl bg-[#F4F5F7] px-4 py-2 text-xs font-medium text-[#4B5260] hover:bg-[#E8EBF0]"
            >
              取消
            </button>
            <button
              type="submit"
              disabled={submitting}
              className="rounded-xl bg-[#2563EB] px-4 py-2 text-xs font-medium text-white hover:bg-[#1D4ED8] disabled:opacity-50"
            >
              {submitting ? "保存中..." : mode === "add" ? "确认新增" : "保存修改"}
            </button>
          </div>
        </form>
      </div>
    </div>
  );
};
