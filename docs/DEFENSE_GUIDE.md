# 校园社交网络分析与好友推荐系统 — 单人主导答辩手册

> 适用场景：**单人主导全流程讲解、演示与答辩问答**。  
> 文档口径：全部结构、数据、复杂度与优化均与当前仓库代码和实测结果严格一致；诚实说明 **AI 辅助表现层落地边界** 与 **已知工程限制**。

---

## 1. 一句话定位与开场白（建议 45 秒）

**定位**：纯 C11 自研内核 + 严格 C ABI 契约 + 跨双栈桌面表现层（Tauri v2 主推 / Qt 6 只读对照）的校园社交网络分析与好友推荐系统。

**推荐开场白**：
> “本项目针对数据结构综合实验题目 2，设计并实现了一个分层解耦的校园社交网络分析系统。底层 **L1/L2 核心（约 3,000 行纯 C11）** 零第三方依赖，自研了链地址哈希表、无向邻接表、循环队列、并查集与通用二叉堆 5 个基础 ADT，并在其上实现了事务型 CSV 导入导出、BFS 最短关系链、并查集连通分量分析、小根堆 Top-K 好友推荐、20 轮幂迭代 PageRank 排行榜，以及消息传播模拟与异步随机洗牌 LPA 社群划分两个选做模块。上层通过冻结的 `include/social_api.h` C ABI 契约与界面彻底解耦——**同时删掉 `gui/` 和 `tauri-app/` 后，核心库、CLI、性能基准和 5 组 CTest 依然能独立编译通过**。本次答辩由我主导全链路讲解，重点汇报核心数据结构设计、算法复杂度对比、跨语言验证体系，以及后续自查修复的关键工程缺陷。”

### 代码体量与职责边界（实测统计）

| 层级 | 目录 | 技术栈 | 代码量（含注释空行） | 核心职责 |
| --- | --- | --- | ---: | --- |
| **L1 基础数据结构** | `ds/` | 纯 C11（零依赖） | 约 1,000 行 | 哈希表、邻接表、循环队列、并查集、通用二叉堆 |
| **L2 核心业务与算法** | `core/` | 纯 C11 | 约 2,000 行（L1+L2 共 2,963 行） | 存储管理、原子 CSV I/O、图查询、推荐、PageRank、传播、LPA |
| **L3 工具与验证** | `app/`, `tests/` | 纯 C11 / Python | `app/` 1,252 行，`tests/` 1,366 行 | CLI、共享基准核 `bench_runner.c`、5 组 CTest、Python 真值对拍 |
| **L4 桌面端（主推）** | `tauri-app/` | Rust FFI + React/TS + WebGL2 | 外壳层（AI 辅助落地） | 5000 人全图 GPU 渲染、二进制快照 IPC、未保存保护、ABI 断言 |
| **L4 桌面端（冻结对照）** | `gui/` | C++17 / Qt 6 Widgets | 外壳层（已冻结只读） | 跨技术栈零修改复用同一 C11 核心的对照证据 |

> **关键说明（诚实口径）**：如老师问及分工与提交记录，应直接如实说明：项目早期按 3 人模块契约（`docs/TASK_A/B/C.md`）拆解并行，但实际集成、核心加固与表现层联调主要由本人（`phixt`）推进完成，`snowd92` 贡献了图分析模块提交，当前仓库已配齐可独立复现的测试、基准与 CI。

---

## 2. 四层解耦架构总览

```mermaid
flowchart TD
    subgraph L4["L4 表现层（仅依赖 include/social_api.h）"]
        TAURI["tauri-app/ (Rust FFI + React + WebGL2, 主推)"]
        QT["gui/ (Qt 6 Widgets, 冻结只读对照)"]
    end

    subgraph ABI["冻结 C ABI 契约"]
        H["include/social_api.h"]
    end

    subgraph L3["L3 无界面验证与基准"]
        CLI["app/social_cli.c"]
        BENCH["app/social_bench.c + app/bench_runner.c"]
        PY["tests/verify_with_python.py"]
        CTEST["tests/test_*.c (5 组 CTest)"]
    end

    subgraph L2["L2 核心业务与算法 (core/)"]
        API["social_api.c (生命周期 / UTF-8 文件与原子替换)"]
        STORE["social_store.c (CRUD / 墓碑 free-list)"]
        CSV["csv_io.c (事务导入 / 原子导出 / UTF-8 校验)"]
        GQ["graph_query.c (BFS / 1-2度 / Ego / DSU / 传播 / LPA)"]
        REC["recommend.c (2-hop 小根堆 Top-K / FullSort / PageRank)"]
    end

    subgraph L1["L1 自研基础数据结构 (ds/)"]
        HT["hash_table (链地址法)"]
        ADJ["adj_list (无向邻接表)"]
        Q["queue (循环队列)"]
        DSU["dsu (路径压缩 + 按秩合并)"]
        HEAP["binary_heap (通用比较器)"]
    end

    TAURI --> H
    QT --> H
    CLI --> H
    BENCH --> H
    PY -.调用.-> CLI
    CTEST --> H
    H --> L2
    STORE --> HT
    STORE --> ADJ
    GQ --> Q
    GQ --> DSU
    GQ --> ADJ
    REC --> HEAP
    REC --> ADJ
```

### 双表现层实测对比（Windows x64 Release）

| 维度 | Tauri v2（`tauri-app/`，主推） | Qt 6（`gui/`，冻结对照） |
| --- | --- | --- |
| C11 核心接入方式 | Rust `cc` 静态编译 `ds/*.c` + `core/*.c`，进程内零开销 FFI | CMake 链接 `social_core` 静态库 |
| 5000 人全图渲染 | WebGL2 实例化渲染 + 二进制 IPC（`647 KB`）+ Rayon 并行布局，60fps 流畅缩放 | CPU `QGraphicsView`，默认降级 Ego 焦点子图 |
| 便携产物体积 | **`8.99 MB` 单文件 `.exe`**（压缩包 `3.22 MB`） | `28.9 MB`（37 个文件） |

---

## 3. 五大自研 L1 数据结构速查（答辩必背）

| ADT | 文件 | 底层结构与关键机制 | 核心操作复杂度 | 解决的问题 |
| --- | --- | --- | --- | --- |
| **链地址哈希表** | `ds/hash_table.c` | FNV-1a/字符串哈希 + 单链表冲突链；负载因子超阈值自动扩容重建桶 | 查找/插入/删除均摊 $O(1)$ | 学号 `id -> vid` 业务主键索引（vs 线性扫描 $O(V)$） |
| **无向图邻接表** | `ds/adj_list.c` | 每顶点一条好友链表，无向边对称插入 `(u,v)` 与 `(v,u)`；`adj_ensure_vertex` 原子扩容防 OOM 状态不一致 | 查度 $O(1)$，遍历邻居 $O(\deg(u))$，空间 $O(V+E)$ | 稀疏校园社交图存储（5000 人 / 40000 边仅占极小内存） |
| **循环队列** | `ds/queue.c` | 连续数组 + `head/tail/count` 取模推进，满时 2 倍扩容重排 | 入队/出队均摊 $O(1)$ | BFS 最短路径、连通分量校验、1/2 度邻域与消息传播 |
| **并查集** | `ds/dsu.c` | `parent[]` + `rank[]` + `size[]`；**路径压缩 + 按秩合并** | `find/union` 均摊 $O(\alpha(V))$ | 连通分量数、最大分量与孤立点统计（配合 `dsu_dirty` 懒重建） |
| **通用二叉堆** | `ds/binary_heap.c` | `void *` 元素 + 元素字节大小 + 比较器回调；支持小根堆 / 大根堆与栈缓冲 `replace_top` | `push/pop/replace_top` 均 $O(\log K)$ | 好友推荐 Top-K 小根堆、度数 / PageRank 排行榜 |

---

## 4. L2 核心算法、工程机制与关键修复亮点

这一节是**单人答辩最能拿高分的部分**——不仅讲“实现了什么”，更讲“发现了什么问题、为什么发生、怎么验证并彻底修好”。

### 4.1 墓碑 + 侵入式 Free-List 槽位复用（存储层）
- **文件**：`core/social_store.c`、`core/social_internal.h`
- **背景**：删除学生时不能挪动其他学生的内部编号 `vid`（否则哈希表、邻接表、并查集全部失效），早期墓碑槽位永不回收导致 `slot_used` 单调增长。
- **方案**：在 `StudentSlot` 中加入侵入式 `int next_free` 构成空闲链表（表头 `free_head`）。删除时移除哈希索引、清空关联边、标记 `active = 0` 并头插进 `free_head`；新增时优先 $O(1)$ 复用空闲槽位，**零额外内存、零搬移**。

### 4.2 事务型 CSV 导入 + 原子导出 + UTF-8 安全防护（I/O 层）
- **文件**：`core/csv_io.c`、`core/social_api.c`、`tests/test_store_a.c`
- **导入事务**：先在临时 `SocialEngine *tmp` 中完整解析校验学生表与边表，全部成功后才 `swap_engine_storage()` 整体切换并重置 `dsu_dirty` 与推荐时间戳，失败则原数据纹丝不动。
- **四重防呆**：
  1. **严格 RFC 3629 UTF-8 校验**：拒绝 Windows Excel 另存 GBK/ANSI 引起的中文乱码、超长编码与代理对（返回 `SOCIAL_ERR_FORMAT`）。
  2. **按 UTF-8 字符边界安全截断**（`social_copy_utf8_safe`）：超长中文字段不会从 3 字节字符中间劈裂。
  3. **表头错位与全坏行拦截**：把边表错选进学生表、或学生表非空却 0 条有效记录时，拒绝提交并保留原图。
  4. **同路径拦截**：规范化比较（Windows 忽略大小写和斜杠方向），阻止学生表与边表指向同一文件。
- **原子导出**：先写入同目录 `*.tmp.<pid>` 临时文件，逐行检查 `fprintf < 0` 并验证 `fflush`/`ferror`/`fclose`；两份都写成功后再通过 `social_rename_utf8`（Windows `MoveFileExW` 带 `MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH`）替换目标文件。失败时自动删除临时文件，**绝不截断/毁坏已有 CSV 文件**。

### 4.3 BFS 最短链 + `SocialTrace` 轨迹解耦 + 懒重建并查集（图分析）
- **文件**：`core/graph_query.c`
- **解耦轨迹**：核心算法接受可选 `SocialTrace *opt_trace`；**基准测试传 `NULL` 实现零额外开销**，桌面端传入句柄录下 `TRAVERSE_EDGE` / `PATH_NODE` / `WAVE_SPREAD` 逐步回放动画。
- **并查集懒重建（`dsu_dirty`）**：任意增删点/边仅将 `dsu_dirty = 1`；真正查询连通分量时才按需重建，重复查询直接复用；同时保留独立 `social_analyze_components_bfs()` 做 100% 一致性对拍。

### 4.4 小根堆 Top-K 好友推荐与严格弱序修复（推荐与排行）
- **文件**：`core/recommend.c`、`docs/CONTRACT.md`
- **2-hop 时间戳去重**：维护 `stamp_arr[]` 与 `common_cnt[]`，每次查询仅递增 `stamp_val`（溢出时归零），避免每次 `memset(0, V)`。
- **去掉每次 $O(\text{slot\_used})$ 分配**：早期 `social_recommend_friends_heap` 每次调用都按全表槽位数 `malloc`；现改为引擎内复用 `rec_cands` 缓冲，仅按当前查询实际遇到的 2-hop 候选动态扩容（且 `ensure_scratch` 原子分配防半扩容状态不一致）。
- **固定大小 $K$ 小根堆**：堆顶保存当前 Top-K 中“最差”的一个（`common_friends` 最小；平局时 `id` 字典序最大），遍历候选时仅在比堆顶更优时 `replace_top`，复杂度 $O(\sum_{u\in N(s)}\deg(u) + C\log K)$，与全表排序基线逐项 100% 一致。
- **严格弱序比较器修复**：排行榜按影响力比较时，早期使用 `fabs(a - b) < 1e-12` 违反传递性（可能破坏堆序不变量）；现改为按 `1e-12` 精度量化为 `int64_t` 键精确比较，严格满足传递性与严格弱序。

### 4.5 亮点案例：LPA 社群划分从“坍缩失效”到正常分簇
- **文件**：`core/graph_query.c`、`tests/verify_with_python.py`
- **发现的问题**：早期 LPA 按 `vid` 升序原地更新标签，且平局固定取最小 `label`，实测导致**灾难性坍缩**——500 人集主分量 **91.5%**、5000 人集主分量 **97.0%** 都被吞入 `community_id = 0`！
- **根因**：固定升序 + 偏小平局打破给编号最小的标签施加了单向雪崩优势。
- **修复**：改为每轮固定种子 **Fisher-Yates 随机洗牌节点访问顺序 + 优先保留当前标签 + 均匀随机平局打破**，并在 `verify_with_python.py` 增加最大社群占比非坍缩断言。
- **实测前后对比**：

| 数据集 | 修复前 | 修复后（20 轮，固定种子） |
| --- | --- | --- |
| `500` 人集 | 主分量 **91.5%** 坍缩入社群 0 | **33 个社群**，最大社群 **100 人（20.0%）** |
| `5000` 人集 | 主分量 **97.0%** 坍缩入社群 0 | **90 个社群**，最大社群 **230 人（4.6%）** |

### 4.6 统一基准核、ABI 布局断言与安全体验闭环（工程化）
- **单一基准事实来源**（`app/bench_runner.{h,c}`）：CLI `social_bench` 与 Tauri Rust 后端共同编译调用同一份 C11 基准核，消除两套基准口径漂移；升级为 **`splitmix64` PRNG + `warmup=1` 预热轮 + `rounds=5` 正式轮中位数/标准差 + 批量计时**（消除单次计时器与 `free()` 噪声）。
- **跨语言 ABI 自动化断言**（`tauri-app/src-tauri/abi_probe.c` + `ffi.rs`）：无需安装庞大的 `libclang`/`bindgen`，在 `cargo test` 中直接对照 `include/social_api.h` 和 `app/bench_runner.h` 校验 **21 个常量/枚举、16 个结构体的 `sizeof`/`_Alignof` 及全部字段的 `offsetof`/大小**。
- **Tauri 安全与防丢数据**：配置最小权限 CSP；二进制图快照 `decodeGraphSnapshot` 严格校验 32B 帧头、`magic`、`version`、`mode`、精确 `byteLength` 及元数据数组长度；Rust 侧 `AtomicBool` 跟踪脏状态，拦截窗口关闭弹系统原生确认框；前端增加 `ConfirmDialog` 保护清空、脏切换预设、脏导入 CSV 与行内删学生。

---

## 5. 最新实测性能与验证结果

### 5.1 500 vs 5000 双规模性能基准（空载 Release 实测）

命令：`.\build\Release\social_bench.exe data`  
口径：`seed=20261218, prng=splitmix64, warmup=1, rounds=5, metric=median`（中位数 ± 样本标准差）

| 评测项 | 数据集 | 优化算法 (ms) | 对比基线 (ms) | 加速比 | 一致性校验 |
| --- | :---: | ---: | ---: | ---: | :---: |
| **查找**（10,000 次，80% 命中，哈希 vs 线性） | 500 | `0.329 ± 0.067` | `11.988 ± 1.700` | **36.40x** | OK |
| **查找**（10,000 次，80% 命中，哈希 vs 线性） | 5000 | `1.232 ± 0.191` | `114.208 ± 25.378` | **92.69x** | OK |
| **推荐**（200 非孤立学生 Top-10，小根堆 vs 全排序） | 500 | `1.789 ± 0.279` | `11.200 ± 1.366` | **6.26x** | OK |
| **推荐**（200 非孤立学生 Top-10，小根堆 vs 全排序） | 5000 | `2.964 ± 1.561` | `158.931 ± 2.474` | **53.61x** | OK |
| **连通分量**（50 轮强制重建，并查集 vs BFS） | 500 | `2.186 ± 0.364` | `2.007 ± 0.250` | `0.92x` | OK |
| **连通分量**（50 轮强制重建，并查集 vs BFS） | 5000 | `55.575 ± 5.149` | `63.407 ± 3.882` | **1.14x** | OK |

> **如何诚实解读连通分量加速比（加分回答）**：在 **50 轮强制全量重建** 场景下，并查集和 BFS 都是 $O(V+E)$ 级别，所以单轮重建加速有限（500 人集几乎持平，5000 人集约 1.14x）；**并查集真正的优势在于增量合并与静态重复查询**——借助 `dsu_dirty` 懒重建，在拓扑未变时重复查询是 $O(1)$ 直接返回，而不是每次重跑 BFS。

### 5.2 三套数据集黄金真值（`docs/CONTRACT.md`）

| 数据集 | 学生数 | 无向边数 | 连通分量数 | 最大分量 | 孤立点 |
| --- | ---: | ---: | ---: | ---: | ---: |
| `tiny` | 14 | 17 | 3 | 10 | 1（`S014`） |
| `500` | 500 | 3800 | 10 | 485 | 6 |
| `5000` | 5000 | 40000 | 25 | 4966 | 20 |

### 5.3 自动化验证矩阵（已接入 `.github/workflows/ci.yml`）

| 层级 | 命令 | 当前结果 |
| --- | --- | --- |
| C11 单元与边界测试 | `ctest --test-dir build -C Release --output-on-failure` | **5/5 通过**（含墓碑复用、UTF-8 截断、原子导出、GBK/错表拦截、严格弱序） |
| 跨语言真值对拍 | `python tests/verify_with_python.py --cli build/Release/social_cli.exe` | **ALL PASSED**（13 组检查，含 LPA 非坍缩断言） |
| 前端类型与构建 | `pnpm build`（`tsc && vite build`） | **通过** |
| Rust FFI 与 ABI 断言 | `cargo test --manifest-path tauri-app/src-tauri/Cargo.toml` | **3/3 通过**（零警告，含 5000 规模布局与共享基准核调用） |

---

## 6. 单人答辩演示脚本（8–10 分钟）

| 时间 | 环节 | 展示内容 / 操作步骤 | 关键讲点 |
| --- | --- | --- | --- |
| `0:00–0:45` | 开场与定位 | 展示架构图（本文 §2）与目录结构 | 四层解耦、纯 C11 零依赖、删前端仍独立通过 |
| `0:45–2:00` | 桌面端 500 → 5000 流畅渲染 | 启动 Tauri 应用：默认 `500` 集 → 切换 `5000` 集拖拽缩放 → 切 `Ego` 视角 | WebGL2 实例化渲染 + 647 KB 二进制快照 + 并行布局 |
| `2:00–3:15` | 存储与安全交互 | 切 `Tiny`：`S001` 精确 O(1) 查找 → 新增/编辑/删学生（展示确认框与顶部「未保存」徽章）→ 演示切预设拦截与导前提示 | 墓碑 free-list、原子 CSV 导出、UTF-8 校验、Rust 原生关窗拦截 |
| `3:15–5:00` | 图分析与动画回放 | 查 `S001 -> S010` 最短链（4 跳）播放 BFS Trace → 跑连通分量（DSU vs BFS 一致）→ 跑 LPA 社群染色（可切 500 集） | `SocialTrace` 零开销解耦、`dsu_dirty` 懒重建、**重点讲 LPA 从 97% 坍缩到 90 社群的修复** |
| `5:00–6:30` | 推荐、排行与双规模基准 | 对 `S001` 跑 Top-10 推荐（`S005(3), S006(2), S007(1)`，勾选全排序对拍）→ 切 PageRank 排行 → 展示 `social_bench.exe data` 实测表 | 复用 `rec_cands` + 大小 K 小根堆、量化严格弱序、共享 C11 基准核与中位数±标准差 |
| `6:30–8:00` | 验证体系与工程收口 | 终端快速跑 `ctest` 与 `verify_with_python.py`（或展示 CI 配置 `ci.yml` 与 `abi_probe.c`） | 独立 Python 真值对拍、跨语言 ABI 布局断言、诚实说明已知边界 |
| `8:00–10:00` | 问答 Q&A | 按下方 §7 回答 | — |

### 纯 CLI 兜底演示命令（防现场投影或显卡异常）

```powershell
# 1. 运行全部 CTest 单元测试
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure

# 2. 运行 Python 独立真值对拍（含 LPA 非坍缩断言）
python tests/verify_with_python.py --cli build/Release/social_cli.exe

# 3. 黄金用例手算核对（Tiny）
.\build\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd path S001 S010
.\build\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd recommend S001 10
.\build\Release\social_cli.exe --students data/students_tiny.csv --edges data/edges_tiny.csv --cmd components

# 4. 运行 500 vs 5000 双规模性能基准
.\build\Release\social_bench.exe data
```

---

## 7. 高频答辩 Q&A 准备（12 题）

1. **为什么不用现成 STL / Python / SQLite，而用纯 C11 手写 5 个数据结构？**
   - 这是数据结构综合实验的核心目标。所有核心 ADT（哈希表、邻接表、循环队列、并查集、二叉堆）均在 `ds/` 中零依赖手写并单独做单元测试；性能基准与 Python 对拍证明其正确性与效率。
2. **哈希表为什么选链地址法而不是开放寻址法？**
   - 社交网络支持动态增删学生；链地址法删除节点无需维护开放寻址探测链的墓碑语义，在高负载下退化更平缓，实现清晰且指针稳定。
3. **删除学生时为什么用墓碑 + free-list 而不直接把最后一个元素挪过来填洞？**
   - 直接挪动元素会改变 `vid` 下标，导致哈希索引、邻接表所有邻居编号和并查集父指针全量失效（$O(V+E)$）。墓碑 + 侵入式 `free_head` 空闲链表保持既有 `vid` 永远不变，复用与删除都是 $O(1)$。
4. **好友推荐为什么用大小 $K$ 的小根堆而不是大根堆或直接快排？**
   - 全排序是 $O(C\log C)$，大根堆建堆+弹 $K$ 仍需把 $C$ 个候选全部入堆（空间 $O(C)$）；大小 $K$ 小根堆把堆顶作为淘汰门槛，空间仅 $O(K)$，时间降到 $O(C\log K)$。在 5000 人集上相比全表排序基线实测加速 **53.61x**。
5. **你对推荐性能做过什么关键优化？**
   - 除了时间戳去重（避免每次 `memset` 整个数组）外，发现早期版本每次调用还 `malloc(slot_used)`；改成复用引擎内 `rec_cands` 动态缓冲后，分配复杂度彻底脱离全图总顶点数 $V$。
6. **排行榜比较器为什么要按 `1e-12` 量化成整数？**
   - 早期用 `fabs(a - b) < 1e-12` 判平局违反严格弱序的**传递性**（$A\approx B, B\approx C$ 不代表 $A\approx C$），理论上可破坏二叉堆堆序；量化为 `int64_t` 后比较就是严格全序关系（再按 `id` 升序兜底）。
7. **LPA 社群划分一开始为什么失效？怎么定位和修的？**
   - Python 对拍早期只检查了 `community_id` 范围没检查分布；审计实测发现 5000 人集 97% 节点都在社群 0。根因是按 `vid` 升序原地更新 + 平局取最小标签产生雪崩。改成固定种子 Fisher-Yates 洗牌 + 保留当前标签 + 随机平局打破后，500 集分出 33 社群（最大 20.0%）、5000 集分出 90 社群（最大 4.6%），并在对拍脚本里固化的非坍缩断言防止回归。
8. **并查集为什么在 5000 人基准里只快了 1.14 倍？**
   - 基准为了公平对比，每轮都增删边强制置 `dsu_dirty = 1` 让并查集**全量重建**，此时二者都是 $O(V+E)$；实际业务中若拓扑未变，并查集走 `dsu_dirty == 0` 懒重建缓存，重复查询复杂度是 $O(1)$。
9. **为什么要做 `bench_runner.c` 而不是直接跑 Rust 里的基准？**
   - 避免两套实现口径漂移；共用一份 C11 基准核，统一用 `splitmix64`、预热 1 轮、正式 5 轮取中位数 ± 标准差、批量计时，CLI 与桌面端数据严格一致。
10. **Tauri 手写 `ffi.rs` 不怕和 `social_api.h` 结构体布局对不上吗？**
    - 我们写了 `tauri-app/src-tauri/abi_probe.c`，在 `cargo test` 里直接用 C11 的 `sizeof`、`_Alignof`、`offsetof` 和常量值逐项核对 Rust 的 `size_of`、`align_of`、`offset_of!`，任一头文件改动都会立刻导致 CI 失败，且不需要依赖 `libclang`。
11. **导入导出 CSV 还有什么限制？怎么保证不会弄丢数据？**
    - 按契约采用 UTF-8 无引号简单逗号分隔格式，不支持带嵌套逗号的 RFC 4180 引号字段（入口校验会拦截字段内逗号和换行）。已通过事务导入 + 原子临时文件替换导出 + 严格 UTF-8 校验 + 同路径/错表/全坏行拦截 + Tauri 脏状态原生关窗弹窗与应用内二次确认，覆盖常见误操作场景。
12. **为什么同时有 Qt 6 和 Tauri 两个前端？是不是过度工程？**
    - 前期为了验证纯 C11 核心跨 C++/Qt6 与 Rust/Tauri 零修改解耦而做了双栈；发现维护成本过高后已经主动止损——将 `gui/`（Qt6）冻结为只读对照版，后续只维护 `tauri-app/`。此外 AI 主要辅助外壳 UI 落地，核心算法、契约、验证与缺陷修复均经本地实测把关。

---

## 8. 已知限制与后续可扩展方向（诚实交代加分）

- `SocialEngine` 内嵌可变 scratch 状态（懒重建并查集与推荐缓冲），**非多线程无锁并发安全**；宿主层通过互斥锁串行化访问（Tauri Rust 端已使用 `Mutex`）。
- CSV 仅支持无引号简单逗号分隔格式（不支持 RFC 4180 嵌套引号字段），已做入口校验与 UTF-8 严格检测。
- 5000 人全图布局（`tauri-app/src-tauri/src/layout.rs`）中度为 0 的孤立点仍按专业锚点排布，后续可独立划出孤立点分区提升可视化准确度。
- `recommend.score` 默认等于 `(double)common_friends` 以保持与契约和全排序基线严格对拍；后续若做加权推荐（如 Jaccard / Adamic-Adar / 同专业加权），应新增独立模式避免破坏默认对拍语义。
