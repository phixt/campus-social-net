# 校园社交网络系统综合测试指南（TEST GUIDE）

本文档汇总本项目的五层测试体系：**L1/L2 CTest 单元测试 → Python 黄金真值全自动对拍 → CLI 交互与批处理验证 → 双规模性能基准 → L4 图形界面（Tauri v2 & Qt6）端到端验收**。

---

## 1. 测试体系总览

| 层级 | 测试工具 / 入口 | 覆盖范围 | 自动化程度 |
| --- | --- | --- | --- |
| **L1 ADT 单测** | `test_ds_a` / `test_ds_b` / `test_ds_c` | 哈希表、邻接表、循环队列、并查集、通用二叉堆边界与压力测试 | 全自动（CTest） |
| **L2 核心单测** | `test_store_a` / `test_core_bc` | CRUD、墓碑删除、事务 CSV、BFS 最短链/Trace、1/2度、Ego、DSU/BFS、小根堆 vs 全排序、PageRank、异常健壮性 | 全自动（CTest） |
| **L3 跨语言对拍** | `tests/verify_with_python.py` | 用独立 Python 算法对 `tiny` / `500` / `5000` 全量比对 `social_cli --json` 输出与导出回读 | 全自动（Python 标准库） |
| **L3 性能基准** | `social_bench` | 500 vs 5000 查找/推荐/连通分量耗时与结果一致性断言 | 全自动 |
| **L4 Tauri v2 端到端** | `cargo test --release` + `campus-social-net-tauri.exe` | Rust FFI 黄金真值与 5000 人并行布局/二进制帧测试、WebGL2 5000 人全图交互、三组面板闭环 | FFI 自动化 + 清单验收 |
| **L4 Qt6 端到端** | `social_gui`（人工/脚本清单） | 三套规模渲染流畅度、三组面板全功能闭环、深浅色主题显示完整性、动画回放 | 清单验收 + 离屏启动冒烟 |

---

## 2. 纯 C 核心与 CLI 自动化测试

### 2.1 编译并运行全部 CTest 单元测试

纯 C 独立构建（验证删除/关闭 GUI 不影响任何核心功能）：

```powershell
$cmake = 'C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe'
$ctest = 'C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/ctest.exe'

& $cmake -S . -B cmake-build-purec -DSOCIAL_BUILD_GUI=OFF
& $cmake --build cmake-build-purec --config Release
& $ctest --test-dir cmake-build-purec -C Release --output-on-failure
```

期望结果：`5/5` 全部 `Passed`（`ds_member_a`, `store_member_a`, `ds_member_b`, `ds_member_c`, `core_member_bc`）。

### 2.2 Python 跨语言全自动对拍（端到端验证 CLI + C 核心）

脚本位于 [tests/verify_with_python.py](../tests/verify_with_python.py)，仅使用 Python 标准库，会独立解析 `data/` 下的三套 CSV，调用 `social_cli --json` 并逐项比对真值（连通分量、孤立点、1/2度好友、Ego 子图、最短路径、推荐、增删改与 CSV 导出回读）：

```powershell
python tests/verify_with_python.py --cli cmake-build-msvc/Release/social_cli.exe
```

### 2.3 CLI 手工抽测与批处理测试

`social_cli` 支持三种模式：
1. **单命令 + JSON 模式**（适合脚本断言）：
   ```powershell
   .\cmake-build-msvc\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd stats --json
   .\cmake-build-msvc\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd path S001 S010 --json
   .\cmake-build-msvc\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd recommend S001 5 --json
   .\cmake-build-msvc\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd components-check
   ```
2. **交互菜单模式**（适合答辩无界面演示）：
   ```powershell
   .\cmake-build-msvc\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --interactive
   ```
3. **批处理模式**（`--batch script.txt`）：按行执行一组命令验证状态连续变更。

### 2.4 双规模性能基准测试（500 vs 5000）

```powershell
.\cmake-build-msvc\Release\social_bench.exe data
```

期望：输出查找、推荐、连通分量三张 Markdown 对比表，且末尾标记全部为 `OK/OK`，进程退出码为 `0`。

---

## 3. Tauri v2 桌面端自动化测试与验收（推荐表现层）

### 3.1 Rust + C11 FFI 集成测试与前端构建校验

```powershell
# 1. 前端 TypeScript 类型检查与 Vite 生产构建
cd tauri-app
pnpm install
pnpm build

# 2. Rust FFI 集成测试（验证 tiny 黄金真值、推荐/分量对拍与 5000 人并行布局/二进制帧编码）
cargo test --manifest-path src-tauri/Cargo.toml --release -- --nocapture

# 3. 构建单文件 Release 可执行程序
pnpm tauri build --no-bundle
```

期望结果：`verify_c11_ffi_contract_and_5000_layout ... ok`，生成单文件 `tauri-app/src-tauri/target/release/campus-social-net-tauri.exe`（仅需同级放 `data/` 即可独立运行）。

### 3.2 Tauri v2 端到端交互重点核查

- [ ] **WebGL2 全图与 Ego 双视图**：`Tiny`、`500`、`5000` 三套数据集均支持直接全图 60fps 缩放/拖拽，右上角状态徽章显示 `WebGL2` 与毫秒级布局耗时；双击任意节点或切至 `Ego 焦点` 可查看 1/2 跳局部子图。
- [ ] **三大功能工作台闭环**：右侧「数据与管理」「图分析」「推荐与评测」三大面板功能清单与下方 4.3–4.5 节一致，重点核查底部悬浮 Trace 播放条与后台线程 500 vs 5000 双规模性能进度条及加速比图。

---

## 4. Qt6 GUI 端到端交互测试清单

### 4.1 启动前准备与离屏冒烟

```powershell
# 构建 GUI（Release）
& $cmake -S . -B cmake-build-msvc -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64 -DSOCIAL_BUILD_GUI=ON
& $cmake --build cmake-build-msvc --config Release --target social_gui

# 正常桌面启动
$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"
.\cmake-build-msvc\Release\social_gui.exe
```

> 若需自动化检查程序能否无崩溃启动（CI/脚本场景），可先设 `$env:QT_QPA_PLATFORM = "offscreen"` 运行 2 秒确认进程存活且无异常退出。

### 4.2 视觉与基础交互验收（重点防系统主题污染）

- [ ] **Windows 深色/浅色系统主题下检查**：菜单栏（文件/帮助）、工具栏、下拉框正文与弹出列表、SpinBox 数值、表格所有单元格文字、子 Tab 背景与文字、底部选中节点详情条，全部清晰可读，无白底白字或黑块错位。
- [ ] **画布交互**：滚轮缩放（锚定鼠标位置）、左键拖拽平移、`+`/`-`/`适应窗口` 按钮、节点悬停 Tooltip、单击选中、双击切 Ego 中心、右键菜单 5 项动作均正常触发。
- [ ] **三套规模切换流畅度**：
  - `Tiny (14人)`：自动进入全图总览，3 个分量与孤立点 `S014` 清晰分离；
  - `500人标准集`：自动进入全图聚类布局，缩放/拖拽流畅，放大后标签平滑显现；
  - `5000人规模集`：自动切换 **Ego 焦点子图模式**（默认度数最高节点 `23261048`），1 跳 / 2 跳切换流畅无卡死；若手动强切全图会弹出防卡顿警告框。

### 4.3 Tab 1：数据管理（成员 A 端到端验收）

- [ ] **分页浏览**：加载 `5000` 后显示 `第 1 / 100 页（共 5000 人）`，上下翻页响应即时。
- [ ] **搜索与 O(1) 精查**：输入姓名/专业关键词可过滤；输入精确学号点「学号精查」立即定位并在画布聚焦。
- [ ] **学生 CRUD**：新增学生（测试空值/含逗号被拦截、重复学号报 `DUPLICATE`）→ 双击行编辑专业/年级 → 删除学生（关联边自动清除，总人数/边数同步减少）。
- [ ] **好友关系维护**：用「选中→A / B」测试添加好友、重复添加报错、自环报错、`查关系`、断开好友，验证画布与度数实时同步。
- [ ] **CSV 导出再导入闭环**：导出到临时目录 → 点击「清空」→ 重新导入刚导出的 CSV，验证人数与边数 100% 还原。

### 4.4 Tab 2：图分析与动画（成员 B 端到端验收）

- [ ] **1/2 度好友**：在 `Tiny` 上查 `S001`，核对 1 度为 `S002, S003, S004`（绿），2 度为 `S005, S006, S007`（橙）。
- [ ] **最短关系链 + Trace 动画**：
  - `Tiny`：`S001 → S010` 跳数 = `4`，点击「播放」「暂停」「单步」「重置」逐帧观看 BFS 蓝边探索与红线路径点亮；
  - `Tiny`：`S001 → S011` 显示不可达（`hops = -1`）；`S001 → S001` 跳数 = `0`；
  - `5000`：任选两个高/中度节点求最短链，画布自动将路径纳入子图并完整点亮红线。
- [ ] **连通分量与孤立点**：开启「BFS 对拍核验」，核对三套数据真值（`Tiny`: 3 分量 / 最大 10 / 孤立 1 `S014`；`500`: 10 / 485 / 6；`5000`: 25 / 4966 / 20）且绿色徽章显示 100% 一致；点击孤立点行可在画布定位。
- [ ] **选做 1（消息传播）**：在 `Tiny` 或 `500` 上以 `S001` 设 `步数=4, 概率=0.65, 种子=42` 播放扩散动画；同参数重跑结果可完全复现。
- [ ] **选做 2（LPA 社群）**：点击「划分社群并着色」，画布按社群配色，表格列出各社群人数；点击「清除着色」恢复默认配色。

### 4.5 Tab 3：推荐、排行与性能（成员 C 端到端验收）

- [ ] **Top-K 好友推荐**：在 `Tiny` 上查 `S001`，结果严格为 `S005(3), S006(2), S007(1)`，勾选全排序对拍显示绿色 100% 一致，画布紫罗兰色高亮候选。
- [ ] **采纳推荐闭环**：点击推荐表内 `+ 加好友`，确认边数 +1、目标学生度数 +1、该候选从推荐列表中消失并自动重算推荐。
- [ ] **排行榜**：
  - `Tiny` 度数 Top-3 为 `S002(4), S003(4), S005(4)`；
  - `5000` 度数 Top-3 为 `23261048(72), 23213042(70), 25262041(70)`；
  - 切换 `PageRank 影响力榜 (20轮)` 正常显示 5 位小数与进度条，点击行可聚焦画布。
- [ ] **500 vs 5000 性能基准**：点击「运行 500 vs 5000 性能基准」，运行期间切换左侧画布缩放/拖拽不卡顿；完成后 6 行对拍均为 `✓ 一致`，加速比柱状图正常绘制，点击「复制 Markdown 表」粘贴到编辑器格式完整。

---

## 5. 解耦红线复核命令

答辩或合并前可执行以下静态检查，确认两套 GUI 层均无违规依赖：

```powershell
# 1. Qt6 GUI：不得包含 ds/、core/、social_internal 或业务排序/容器替代
Select-String -Path gui/*.h,gui/*.cpp -Pattern 'std::sort|QHash|QMap|qSort|ds/|core/|social_internal'
# 期望：无任何输出

# 2. Tauri v2 Rust 层：仅允许通过 ffi.rs 绑定 include/social_api.h，不得引用 core/social_internal.h
Select-String -Path tauri-app/src-tauri/src/*.rs -Pattern 'social_internal|adj_list|hash_table|binary_heap'
# 期望：无任何输出

# 3. 确认所有 Qt GUI 文件为 UTF-8 无 BOM + LF
Get-ChildItem gui/*.h,gui/*.cpp | ForEach-Object {
    $b = [System.IO.File]::ReadAllBytes($_.FullName)
    "{0}: BOM={1} CRLF={2}" -f $_.Name, ($b.Length -ge 3 -and $b[0] -eq 0xEF -and $b[1] -eq 0xBB -and $b[2] -eq 0xBF), ($b -contains 0x0D)
}
```
