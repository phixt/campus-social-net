# 组员协作与开发总手册（TEAM GUIDE）

欢迎加入「**校园社交网络分析与好友推荐系统**」3 人小组！本手册帮你 5 分钟理清项目架构、个人任务、本地编译与 Git 协作规范。

---

## 1. 一句话看懂架构与“自研 / AI”解耦原则

我们采用**四层严格隔离架构**：

- **自己实现（纯 C11，答辩核心得分项）**：
  - `ds/`（L1）：5 个自研 ADT——链地址法哈希表、邻接表、循环队列、并查集、通用二叉堆。
  - `core/`（L2）：CSV 读写、增删改查、BFS 最短链、二度好友、连通分量、小根堆 Top-K 推荐、排行榜。
  - `app/` + `tests/`（L3）：纯 C 命令行工具、单元测试、500 vs 5000 性能基准测试。
- **AI 辅助实现（课程外表现层，双前端可选）**：
  - `tauri-app/`（L4 推荐）：Tauri v2（Rust FFI 宿主）+ React/TS + 自研 WebGL2/Canvas2D 画布，单文件免安装、支持 5000 人全图流畅缩放。
  - `gui/`（L4 经典）：C++17 / Qt 6 Widgets 界面、画布与动画播放器。
  - **铁律**：两套表现层都只能通过 `include/social_api.h` 调用纯 C11 核心，**不碰底层数据结构，不写任何课内算法**。

> **答辩优势**：所有数据结构、算法和性能数据都在干净的纯 C11 代码里，每人都能把自己的模块讲透；GUI 只是通过固定 C 接口调用我们的引擎，不会出现“AI 写的界面和自己写的算法搅在一起看不懂”的尴尬。

---

## 2. 三人分工与专属开发说明书

请领取你的角色，并阅读对应的**详细开发说明书**：

| 角色 | 负责核心模块 | 只改哪些文件（防冲突） | 详细说明书 |
| --- | --- | --- | --- |
| **成员 A**（组长 / 存储与数据） | 链地址法哈希表、邻接表、CSV 导入导出、CRUD、查找基线、标准测试数据 | `ds/hash_table.c`<br>`ds/adj_list.c`<br>`core/social_store.c`<br>`core/csv_io.c`<br>`tests/test_ds_a.c` | [docs/TASK_A.md](TASK_A.md) |
| **成员 B**（图分析与正确性验证） | 循环队列、并查集、BFS 最短链(+Trace)、1/2 度好友、Ego 子图、连通分量/孤立点、CLI & 对拍 | `ds/queue.c`<br>`ds/dsu.c`<br>`core/graph_query.c`<br>`app/social_cli.c`<br>`tests/test_ds_b.c` | [docs/TASK_B.md](TASK_B.md) |
| **成员 C**（推荐排行与性能评测） | 通用二叉堆、小根堆 Top-K 推荐、FullSort 基线、度数/影响力排行、500/5000 Bench、主导 AI 接入 GUI | `ds/binary_heap.c`<br>`core/recommend.c`<br>`app/social_bench.c`<br>`tests/test_ds_c.c`<br>`gui/*`（后期 AI 对接） | [docs/TASK_C.md](TASK_C.md) |

- **共同契约文档**（已冻结，所有人必读）：[docs/CONTRACT.md](CONTRACT.md) 与 [include/social_api.h](../include/social_api.h)。
- **禁止私自修改**：不要擅自修改其他成员负责的 `.c` 文件；如果发现 `include/social_api.h` 或 `core/social_internal.h` 需要微调，先在群里说一声，三方同意后由成员 A 统一改并合入 `main`。

---

## 3. 本地环境搭建与编译测试（保姆级）

### 3.1 克隆仓库并切换到自己的开发分支

仓库已提前建好 3 条个人开发分支，克隆后直接切换即可：

```bash
git clone https://github.com/phixt/campus-social-net.git
cd campus-social-net

# 按你的角色任选一条执行（分支已在远程建好，直接 checkout 即可）：
git checkout feat/store-a      # 成员 A
git checkout feat/graph-b      # 成员 B
git checkout feat/recommend-c  # 成员 C
```

> **编码提醒**：仓库已配置 `.editorconfig` 和 `.gitattributes`，请确保你的编辑器（VS Code / CLion / Visual Studio）保存文件为 **UTF-8（无 BOM）+ LF 换行**。

### 3.2 仅编译纯 C 核心与单元测试（开发阶段日常推荐，不需要装 Qt）

无论你用的是 MinGW GCC、Clang 还是 MSVC，都可以直接运行：

```bash
cmake -S . -B build -DSOCIAL_BUILD_GUI=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

运行成功后：
- `build/test_ds_a` / `test_ds_b` / `test_ds_c`：各自的 L1 单元测试
- `build/social_cli`：命令行调试工具
- `build/social_bench`：性能评测程序

> **如果本机没装 CMake，仅想临时单测自己的 L1 数据结构**（MinGW/GCC 示例）：
> ```bash
> gcc -std=c11 -Wall -Wextra -Wpedantic -Ids ds/hash_table.c ds/adj_list.c tests/test_ds_a.c -o test_a.exe && ./test_a.exe
> gcc -std=c11 -Wall -Wextra -Wpedantic -Ids ds/queue.c ds/dsu.c tests/test_ds_b.c -o test_b.exe && ./test_b.exe
> gcc -std=c11 -Wall -Wextra -Wpedantic -Ids ds/binary_heap.c tests/test_ds_c.c -o test_c.exe && ./test_c.exe
> ```

### 3.3 构建图形界面（双表现层可选）

1. **Tauri v2 高性能桌面端（推荐，需 Rust + pnpm）**：
   ```powershell
   cd tauri-app
   pnpm install
   pnpm tauri dev
   ```
   详见 [tauri-app/README.md](../tauri-app/README.md)。

2. **Qt 6 桌面端（需 MSVC + Qt 6，不强求全员安装）**：
   ```powershell
   cmake -S . -B cmake-build-msvc -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64 -DSOCIAL_BUILD_GUI=ON
   cmake --build cmake-build-msvc --config Release
   ```
   详见 [gui/README.md](../gui/README.md) 与综合测试清单 [docs/TEST_GUIDE.md](TEST_GUIDE.md)。

---

## 4. Git 日常协作流程（防翻车指南）

1. **永远只在自己的分支开发**，不要直接往 `main` 强推。
2. **小步频繁提交**，提交信息写清楚改了什么（建议前缀 `feat:` / `fix:` / `test:` / `docs:`），例如：
   - `feat(ds): implement separate chaining hash table with auto-rehash`
   - `feat(graph): implement BFS shortest path with trace buffer`
   - `test(heap): add Top-K min-heap unit tests`
   - *这些干净的 commit 记录在答辩时是最直接的个人工作量证明。*
3. **合并顺序建议**：
   - **里程碑 M1（L1 ADT 自测通过）**：三人各自完成自己的 `ds/*.c` 与 `tests/test_ds_*.c` 并合并进 `main`；
   - **里程碑 M2（A 的存储与 CSV 先合入）**：成员 A 完成 `social_store.c` + `csv_io.c` 合入 `main` 后，B 和 C 执行 `git merge main` 立刻就能加载 `data/students_tiny.csv`、`500` 和 `5000` 进行真数据联调；
   - **里程碑 M3（内核全量验收 + 跑完性能表）**：B 合入 `graph_query.c` + `social_cli.c` + 对拍脚本；C 合入 `recommend.c` + `social_bench.c`，跑出 500 vs 5000 正式实验数据；
   - **里程碑 M4（AI 接入 GUI + 报告与答辩）**：C 牵头用 AI 落地 `gui/`，A/B/C 各自验收自己模块对应的界面功能页，各自撰写报告中对应章节与 PPT 页面。

---

## 5. 答辩每人必准备的 4 项材料（边写代码边记录！）

对照课程答辩要求，请每位同学在开发过程中就顺手记笔记，不要拖到最后一天回想：

1. **ADT 定义与设计思路**：你实现的 1–2 个数据结构内存布局、核心不变量、复杂度分析。
2. **1–2 个真实踩坑与解决方法**：例如“哈希扩容后旧节点野指针”“删点后并查集失效改用懒重建”“Top-K 小根堆平局顺序与全排序不一致”等真实 Bug + 排查过程。
3. **个人增量（Contribution）**：清晰列出你独立完成的模块、优化点或选做功能。
4. **核心代码细节熟背**：老师大概率会随机打开你写的 `.c` 文件问指针、内存释放、边界条件或时间复杂度。
