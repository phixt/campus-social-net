# 校园社交网络分析与好友推荐系统（Campus Social Network）

数据结构综合实验（题目 2）3 人协作工程。采用 **“纯 C11 自研核心 + 严格 C API 契约 + AI 辅助 Qt6 表现层”** 的四层解耦架构。

## 1. 分层与解耦铁律

| 层级 | 目录 | 语言 | 归属 | 规则 |
| --- | --- | --- | --- | --- |
| **L1 基础数据结构** | `ds/` | 纯 C11 | 成员自研 | 链地址哈希表、邻接表、循环队列、并查集、二叉堆；禁止 STL/Qt 容器 |
| **L2 核心算法与数据** | `core/` | 纯 C11 | 成员自研 | CSV 读写、CRUD、BFS 最短链、二度好友、连通分量、小根堆 Top-K 推荐、排行榜 |
| **L3 命令行与基准测试** | `app/`, `tests/` | 纯 C11 / Python | 成员自研 | 脱离 GUI 独立运行全部功能、自动化对拍与 500/5000 性能测试 |
| **L4 图形界面（可选网络）** | `gui/` | C++17 / Qt6 | AI 辅助落地 | **仅允许 `#include "social_api.h"`**；禁止在 GUI 层实现排序/查找/推荐/BFS |

> **解耦验收底线**：删除 `gui/` 目录后，核心工程依然可独立编译，且 100% 通过所有数据结构、算法与双规模性能测试。

## 2. 三人技术分工（无纯演示组员）

- **成员 A（存储、索引与数据工程）**
  - L1：`ds/hash_table.*`（链地址法哈希表）、`ds/adj_list.*`（无向图邻接表）
  - L2：`core/social_store.c`（CRUD、墓碑管理、顺序查找对比基线）、`core/csv_io.c`（CSV 导入导出与校验）
  - 工程：`data/` 500 人与 5000 人标准 CSV 生成；维护 `include/social_api.h` 与 CMake
- **成员 B（图分析引擎与自动化校验）**
  - L1：`ds/queue.*`（循环队列）、`ds/dsu.*`（并查集：路径压缩 + 按秩合并）
  - L2：`core/graph_query.c`（BFS 最短链 + Trace 轨迹、1/2 度好友、Ego 子图、并查集连通分量/孤立点 + BFS 校验；选做：消息传播事件队列 / 社群划分）
  - 工程：`app/social_cli.c` 与自动化对拍测试脚本
- **成员 C（推荐排行引擎与性能评测）**
  - L1：`ds/binary_heap.*`（通用比较器二叉堆：小根堆 / 大根堆）
  - L2：`core/recommend.c`（时间戳去重 + 大小 K 小根堆 Top-K 推荐、全表排序对比基线、度数/影响力排行榜）
  - 工程：`app/social_bench.c`（500 vs 5000 耗时对比）；主导按 `social_api.h` 契约对接 AI 生成的 `gui/`

> 三人各自负责自己模块在 GUI 中的联调验收、实验报告章节及答辩展示。

## 3. 快速构建

### 方式一：仅构建纯 C 核心 + CLI + Bench + 单元测试（MinGW / GCC / MSVC 通用）

```bash
cmake -S . -B build -DSOCIAL_BUILD_GUI=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

### 方式二：构建完整工程（含 Qt 6 GUI，需 MSVC + Qt 6）

```powershell
cmake -S . -B cmake-build-msvc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
cmake --build cmake-build-msvc
```

## 4. 协作文档与任务说明书（新人必读）

- 全员协作总手册（环境、编译、Git 分支与答辩准备）：[docs/TEAM_GUIDE.md](docs/TEAM_GUIDE.md)
- 冻结的技术契约、CSV 格式与三套测试集真值：[docs/CONTRACT.md](docs/CONTRACT.md)
- 个人开发说明书：[成员 A（存储与 CSV）](docs/TASK_A.md) ｜ [成员 B（图分析与 CLI）](docs/TASK_B.md) ｜ [成员 C（推荐排行与评测）](docs/TASK_C.md)
- AI 辅助 Qt6 GUI 解耦红线：[gui/README.md](gui/README.md)
