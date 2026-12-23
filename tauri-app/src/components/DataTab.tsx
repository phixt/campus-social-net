import React, { useEffect, useState } from "react";
import {
  ChevronLeft,
  ChevronRight,
  Link2,
  Pencil,
  Plus,
  RotateCcw,
  Search,
  Trash2,
  Unlink2,
  UserSearch,
} from "lucide-react";
import { socialApi } from "../lib/api";
import type { StudentDto } from "../types/social";
import { StudentModal } from "./StudentModal";
import { ConfirmDialog } from "./ConfirmDialog";

interface DataTabProps {
  dataVersion: number;
  selectedId: string | null;
  onSelectStudent: (id: string, pan?: boolean) => void;
  onFocusEgo: (id: string) => void;
  onDataMutated: (msg: string) => Promise<void>;
  onToast: (msg: string, isError?: boolean) => void;
}

const PAGE_SIZE = 50;

export const DataTab: React.FC<DataTabProps> = ({
  dataVersion,
  selectedId,
  onSelectStudent,
  onFocusEgo,
  onDataMutated,
  onToast,
}) => {
  const [keyword, setKeyword] = useState("");
  const [searchMode, setSearchMode] = useState(false);
  const [searchSummary, setSearchSummary] = useState("");
  const [page, setPage] = useState(0);
  const [total, setTotal] = useState(0);
  const [rows, setRows] = useState<StudentDto[]>([]);
  const [loading, setLoading] = useState(false);

  const [modalOpen, setModalOpen] = useState(false);
  const [modalMode, setModalMode] = useState<"add" | "edit">("add");
  const [editingStudent, setEditingStudent] = useState<StudentDto | null>(null);
  const [deletingStudent, setDeletingStudent] = useState<StudentDto | null>(null);

  const [idA, setIdA] = useState("");
  const [idB, setIdB] = useState("");
  const [edgeFeedback, setEdgeFeedback] = useState<{ text: string; ok: boolean } | null>(null);

  const loadPage = async (targetPage: number) => {
    setLoading(true);
    try {
      const res = await socialApi.listStudentsPage(targetPage * PAGE_SIZE, PAGE_SIZE);
      setRows(res.items);
      setTotal(res.total);
      setPage(targetPage);
      setSearchMode(false);
      setSearchSummary("");
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setLoading(false);
    }
  };

  useEffect(() => {
    void loadPage(0);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [dataVersion]);

  useEffect(() => {
    if (selectedId && !idA) {
      setIdA(selectedId);
    }
  }, [selectedId, idA]);

  const handleSearch = async () => {
    const q = keyword.trim();
    if (!q) {
      void loadPage(0);
      return;
    }
    setLoading(true);
    try {
      const res = await socialApi.searchStudents(q);
      setRows(res);
      setSearchMode(true);
      setSearchSummary(`关键词 “${q}” 命中 ${res.length} 条记录`);
    } catch (err) {
      onToast(String(err), true);
    } finally {
      setLoading(false);
    }
  };

  const handleExactLookup = async () => {
    const q = keyword.trim();
    if (!q) {
      onToast("请输入要精查的学号", true);
      return;
    }
    setLoading(true);
    try {
      const t0 = performance.now();
      const stu = await socialApi.getStudent(q);
      const dt = (performance.now() - t0).toFixed(2);
      setRows([stu]);
      setSearchMode(true);
      setSearchSummary(`O(1) 哈希精查命中 ${stu.id}（IPC 总往返 ${dt} ms）`);
      onSelectStudent(stu.id, true);
    } catch (err) {
      setRows([]);
      setSearchMode(true);
      setSearchSummary(`O(1) 哈希未找到学号 “${q}”`);
      onToast(String(err), true);
    } finally {
      setLoading(false);
    }
  };

  const handleReset = () => {
    setKeyword("");
    void loadPage(0);
  };

  const handleAddOrEdit = async (stu: StudentDto) => {
    if (modalMode === "add") {
      await socialApi.addStudent(stu);
      await onDataMutated(`已新增学生 ${stu.name} (${stu.id})`);
      onSelectStudent(stu.id, true);
    } else {
      await socialApi.updateStudent(stu);
      await onDataMutated(`已更新学生 ${stu.name} (${stu.id})`);
    }
  };

  const confirmDelete = async () => {
    if (!deletingStudent) return;
    const stu = deletingStudent;
    setDeletingStudent(null);
    try {
      await socialApi.removeStudent(stu.id);
      await onDataMutated(`已删除学生 ${stu.name} (${stu.id}) 及其关联边`);
    } catch (err) {
      onToast(String(err), true);
    }
  };

  const handleAddEdge = async () => {
    if (!idA.trim() || !idB.trim()) {
      setEdgeFeedback({ text: "请输入两个学号", ok: false });
      return;
    }
    try {
      await socialApi.addFriendship(idA.trim(), idB.trim());
      setEdgeFeedback({ text: `已建立好友关系：${idA.trim()} ↔ ${idB.trim()}`, ok: true });
      await onDataMutated(`新增好友关系 ${idA.trim()} - ${idB.trim()}`);
    } catch (err) {
      setEdgeFeedback({ text: String(err), ok: false });
    }
  };

  const handleRemoveEdge = async () => {
    if (!idA.trim() || !idB.trim()) {
      setEdgeFeedback({ text: "请输入两个学号", ok: false });
      return;
    }
    try {
      await socialApi.removeFriendship(idA.trim(), idB.trim());
      setEdgeFeedback({ text: `已删除好友关系：${idA.trim()} ↔ ${idB.trim()}`, ok: true });
      await onDataMutated(`删除好友关系 ${idA.trim()} - ${idB.trim()}`);
    } catch (err) {
      setEdgeFeedback({ text: String(err), ok: false });
    }
  };

  const handleCheckEdge = async () => {
    if (!idA.trim() || !idB.trim()) {
      setEdgeFeedback({ text: "请输入两个学号", ok: false });
      return;
    }
    try {
      const ok = await socialApi.hasFriendship(idA.trim(), idB.trim());
      setEdgeFeedback({
        text: ok
          ? `${idA.trim()} 与 ${idB.trim()} 当前已是直接好友`
          : `${idA.trim()} 与 ${idB.trim()} 之间暂无直接好友边`,
        ok,
      });
    } catch (err) {
      setEdgeFeedback({ text: String(err), ok: false });
    }
  };

  const totalPages = Math.max(1, Math.ceil(total / PAGE_SIZE));

  return (
    <div className="flex h-full flex-col gap-3 overflow-hidden">
      {/* Search & O(1) Lookup Card */}
      <div className="rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-3">
        <div className="flex items-center gap-1.5">
          <div className="relative flex-1">
            <Search className="pointer-events-none absolute top-1/2 left-2.5 h-3.5 w-3.5 -translate-y-1/2 text-[#8C93A0]" />
            <input
              type="text"
              value={keyword}
              onChange={(e) => setKeyword(e.target.value)}
              onKeyDown={(e) => {
                if (e.key === "Enter") void handleSearch();
              }}
              placeholder="输入学号、姓名或专业..."
              className="w-full rounded-xl border border-[#E2E6EE] bg-white py-1.5 pr-3 pl-8 text-xs text-[#181A1F] outline-none focus:border-[#2563EB]"
            />
          </div>
          <button
            type="button"
            onClick={() => void handleSearch()}
            className="rounded-xl bg-[#181A1F] px-3 py-1.5 text-xs font-medium text-white hover:bg-[#2C303A]"
          >
            搜索
          </button>
          <button
            type="button"
            onClick={() => void handleExactLookup()}
            title="调用 social_get_student 链地址哈希表 O(1) 精确查找"
            className="flex items-center gap-1 rounded-xl bg-[#EEF4FF] px-2.5 py-1.5 text-xs font-medium text-[#2563EB] hover:bg-[#E0EBFF]"
          >
            <UserSearch className="h-3.5 w-3.5" />
            O(1)精查
          </button>
          {searchMode && (
            <button
              type="button"
              onClick={handleReset}
              title="返回分页列表"
              className="rounded-xl border border-[#E2E6EE] bg-white p-1.5 text-[#5F6672] hover:bg-[#F2F4F7]"
            >
              <RotateCcw className="h-3.5 w-3.5" />
            </button>
          )}
        </div>
        {searchSummary && (
          <p className="mt-2 text-[11px] text-[#5F6672]">{searchSummary}</p>
        )}
      </div>

      {/* Student List Header + Add Button */}
      <div className="flex items-center justify-between px-0.5">
        <span className="text-xs font-semibold text-[#374151]">
          学生列表
          <span className="font-mono-num ml-1.5 font-normal text-[#7A8290]">
            ({searchMode ? `${rows.length} 条结果` : `共 ${total.toLocaleString()} 人`})
          </span>
        </span>
        <button
          type="button"
          onClick={() => {
            setModalMode("add");
            setEditingStudent(null);
            setModalOpen(true);
          }}
          className="flex items-center gap-1 rounded-full bg-[#2563EB] px-3 py-1 text-xs font-medium text-white hover:bg-[#1D4ED8]"
        >
          <Plus className="h-3.5 w-3.5" />
          新增学生
        </button>
      </div>

      {/* Paginated Student Table */}
      <div className="flex min-h-0 flex-1 flex-col overflow-hidden rounded-2xl border border-[#E8EBF0] bg-white">
        <div className="min-h-0 flex-1 overflow-y-auto">
          <table className="w-full border-collapse text-left text-xs">
            <thead className="sticky top-0 z-10 bg-[#F8F9FB] text-[11px] font-medium text-[#6B7280]">
              <tr className="border-b border-[#EBEEF3]">
                <th className="py-2 pr-2 pl-3">学号 / 姓名</th>
                <th className="px-2 py-2">专业</th>
                <th className="px-2 py-2 text-right">度</th>
                <th className="py-2 pr-2.5 pl-1 text-right">操作</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-[#F1F3F6]">
              {loading && rows.length === 0 ? (
                <tr>
                  <td colSpan={4} className="py-8 text-center text-xs text-[#8C93A0]">
                    正在读取数据...
                  </td>
                </tr>
              ) : rows.length === 0 ? (
                <tr>
                  <td colSpan={4} className="py-8 text-center text-xs text-[#8C93A0]">
                    暂无学生记录
                  </td>
                </tr>
              ) : (
                rows.map((stu) => {
                  const isSel = stu.id === selectedId;
                  return (
                    <tr
                      key={stu.id}
                      onClick={() => onSelectStudent(stu.id, true)}
                      onDoubleClick={() => onFocusEgo(stu.id)}
                      className={`cursor-pointer transition-colors ${
                        isSel ? "bg-[#EEF4FF]" : "hover:bg-[#F8F9FB]"
                      }`}
                    >
                      <td className="py-2 pr-2 pl-3">
                        <div className="font-medium text-[#181A1F]">{stu.name}</div>
                        <div className="font-mono-num text-[11px] text-[#7A8290]">
                          {stu.id} · {stu.grade}
                        </div>
                      </td>
                      <td className="max-w-[125px] truncate px-2 py-2 text-[#4B5260]" title={stu.major}>
                        {stu.major}
                      </td>
                      <td className="font-mono-num px-2 py-2 text-right font-medium text-[#374151]">
                        {stu.degree}
                      </td>
                      <td
                        className="py-2 pr-2.5 pl-1 text-right"
                        onClick={(e) => e.stopPropagation()}
                      >
                        <div className="inline-flex items-center gap-0.5">
                          <button
                            type="button"
                            onClick={() => {
                              setModalMode("edit");
                              setEditingStudent(stu);
                              setModalOpen(true);
                            }}
                            title="编辑"
                            className="rounded-lg p-1 text-[#6B7280] hover:bg-[#E9ECF2] hover:text-[#181A1F]"
                          >
                            <Pencil className="h-3.5 w-3.5" />
                          </button>
                          <button
                            type="button"
                            onClick={() => setDeletingStudent(stu)}
                            title="删除学生"
                            className="rounded-lg p-1 text-[#8C93A0] hover:bg-[#FEF2F2] hover:text-[#DC2626]"
                          >
                            <Trash2 className="h-3.5 w-3.5" />
                          </button>
                        </div>
                      </td>
                    </tr>
                  );
                })
              )}
            </tbody>
          </table>
        </div>

        {/* Pagination Bar */}
        {!searchMode && (
          <div className="flex items-center justify-between border-t border-[#EBEEF3] bg-[#FAFBFD] px-3 py-2 text-[11px] text-[#5F6672]">
            <span className="font-mono-num">
              第 {page + 1} / {totalPages} 页
            </span>
            <div className="flex items-center gap-1">
              <button
                type="button"
                disabled={page <= 0 || loading}
                onClick={() => void loadPage(page - 1)}
                className="flex items-center gap-0.5 rounded-lg border border-[#E2E6EE] bg-white px-2 py-1 text-[#374151] hover:bg-[#F2F4F7] disabled:opacity-40"
              >
                <ChevronLeft className="h-3.5 w-3.5" />
                上一页
              </button>
              <button
                type="button"
                disabled={page + 1 >= totalPages || loading}
                onClick={() => void loadPage(page + 1)}
                className="flex items-center gap-0.5 rounded-lg border border-[#E2E6EE] bg-white px-2 py-1 text-[#374151] hover:bg-[#F2F4F7] disabled:opacity-40"
              >
                下一页
                <ChevronRight className="h-3.5 w-3.5" />
              </button>
            </div>
          </div>
        )}
      </div>

      {/* Friendship Edge Maintenance Card */}
      <div className="rounded-2xl border border-[#EBEEF3] bg-[#F8F9FB] p-3">
        <div className="mb-2 flex items-center justify-between">
          <span className="text-xs font-semibold text-[#374151]">好友关系维护（无向边）</span>
          {selectedId && (
            <div className="flex items-center gap-1 text-[10px]">
              <button
                type="button"
                onClick={() => setIdA(selectedId)}
                className="rounded-full bg-white px-2 py-0.5 text-[#5F6672] hover:text-[#2563EB]"
              >
                填入 A
              </button>
              <button
                type="button"
                onClick={() => setIdB(selectedId)}
                className="rounded-full bg-white px-2 py-0.5 text-[#5F6672] hover:text-[#2563EB]"
              >
                填入 B
              </button>
            </div>
          )}
        </div>
        <div className="grid grid-cols-2 gap-2">
          <input
            type="text"
            value={idA}
            onChange={(e) => setIdA(e.target.value)}
            placeholder="学号 A"
            className="font-mono-num rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB]"
          />
          <input
            type="text"
            value={idB}
            onChange={(e) => setIdB(e.target.value)}
            placeholder="学号 B"
            className="font-mono-num rounded-xl border border-[#E2E6EE] bg-white px-2.5 py-1.5 text-xs outline-none focus:border-[#2563EB]"
          />
        </div>
        <div className="mt-2 grid grid-cols-3 gap-1.5">
          <button
            type="button"
            onClick={() => void handleAddEdge()}
            className="flex items-center justify-center gap-1 rounded-xl bg-[#2563EB] py-1.5 text-xs font-medium text-white hover:bg-[#1D4ED8]"
          >
            <Link2 className="h-3.5 w-3.5" />
            加好友
          </button>
          <button
            type="button"
            onClick={() => void handleRemoveEdge()}
            className="flex items-center justify-center gap-1 rounded-xl border border-[#FECACA] bg-white py-1.5 text-xs font-medium text-[#DC2626] hover:bg-[#FEF2F2]"
          >
            <Unlink2 className="h-3.5 w-3.5" />
            删关系
          </button>
          <button
            type="button"
            onClick={() => void handleCheckEdge()}
            className="rounded-xl border border-[#E2E6EE] bg-white py-1.5 text-xs font-medium text-[#374151] hover:bg-[#F2F4F7]"
          >
            查连通
          </button>
        </div>
        {edgeFeedback && (
          <p
            className={`mt-2 rounded-xl px-2.5 py-1.5 text-[11px] ${
              edgeFeedback.ok
                ? "bg-[#ECFDF3] text-[#15803D]"
                : "bg-[#FEF2F2] text-[#DC2626]"
            }`}
          >
            {edgeFeedback.text}
          </p>
        )}
      </div>

      <StudentModal
        open={modalOpen}
        mode={modalMode}
        initial={editingStudent}
        onClose={() => setModalOpen(false)}
        onSubmit={handleAddOrEdit}
      />

      <ConfirmDialog
        open={deletingStudent !== null}
        title="确认删除学生"
        description={
          deletingStudent
            ? `确定要删除学生「${deletingStudent.name} (${deletingStudent.id})」吗？\n其关联的 ${deletingStudent.degree} 条好友关系也会一并移除，此操作无法撤销。`
            : ""
        }
        confirmLabel="确认删除"
        danger
        onConfirm={() => void confirmDelete()}
        onCancel={() => setDeletingStudent(null)}
      />
    </div>
  );
};
