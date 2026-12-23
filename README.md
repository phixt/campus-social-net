# 校园社交网络分析与好友推荐系统（Campus Social Network）

数据结构综合实验（题目 2）3 人协作工程。采用 **“纯 C11 自研核心 + 严格 C ABI 契约 + 双表现层（Tauri v2 & Qt 6）”** 的四层解耦架构。

## 1. 分层与解耦铁律

| 层级 | 目录 | 语言 / 技术栈 | 归属 | 规则 |
| --- | --- | --- | --- | --- |
| **L1 基础数据结构** | `ds/` | 纯 C11 | 成员自研 | 链地址哈希表、邻接表、循环队列、并查集、二叉堆；零第三方依赖 |
| **L2 核心算法与数据** | `core/` | 纯 C11 | 成员自研 | CSV 读写、CRUD、BFS 最短链、二度好友、连通分量、小根堆 Top-K 推荐、PageRank 排行榜 |
| **L3 命令行与基准测试** | `app/`, `tests/` | 纯 C11 / Python | 成员自研 | 脱离 GUI 独立运行全部功能、跨语言对拍与 500/5000 性能基准测试 |
| **L4 图形界面（主推）** | `tauri-app/` | Tauri v2 (Rust FFI) + React/TS + WebGL2 | AI 辅助落地 | 仅通过 `include/social_api.h` 静态链接纯 C11 核心；支持 5000 人全图 GPU 流畅渲染 |
| **L4 图形界面（冻结对照）** | `gui/` | C++17 / Qt 6 Widgets | AI 辅助落地（已冻结） | 仅作跨栈解耦对照与历史归档，不再同步新增功能；仅允许 `#include "social_api.h"` |

> **解耦验收底线**：同时删除 `gui/` 与 `tauri-app/` 后，纯 C11 核心、CLI、Bench 与全部 5 组 CTest 单元测试依然可独立编译并 100% 通过。两套完全不同技术栈的前端零修改共用同一份 C11 引擎，直接证明核心层解耦彻底。

### 双表现层对比（Windows x64 Release 实测）

| 维度 | Tauri v2 桌面端（`tauri-app/`，推荐） | Qt 6 桌面端（`gui/`） |
| --- | --- | --- |
| **C11 集成方式** | Rust `cc` 静态编译 `ds/*.c` + `core/*.c`，进程内零开销 FFI | CMake 链接 `social_core` 静态库 |
| **5000 人全图渲染** | 自研 WebGL2 实例化渲染 + 二进制 IPC（`647 KB`）+ 并行布局（`~21 ms`），全图 60fps 流畅缩放 | CPU `QGraphicsView`，默认降级 Ego 焦点子图 |
| **便携发布体积** | **`8.99 MB` 单文件 `.exe`** + `data/`（压缩包 **`3.22 MB`**，零外部 DLL） | `28.9 MB`（37 个文件，压缩包 `12.8 MB`） |
| **跨平台扩展** | 原生支持后续拓展 Android（ARMv8）移动端与多桌面平台 | 需为各平台配置 Qt6 工具链 |

## 2. 三人技术分工（无纯演示组员）

- **成员 A（存储、索引与数据工程）**
  - L1：`ds/hash_table.*`（链地址法哈希表）、`ds/adj_list.*`（无向图邻接表）
  - L2：`core/social_store.c`（CRUD、墓碑管理、顺序查找对比基线）、`core/csv_io.c`（CSV 导入导出与校验）
  - 工程：`data/` 500 人与 5000 人标准 CSV 生成；维护 `include/social_api.h` 与 CMake
- **成员 B（图分析引擎与自动化校验）**
  - L1：`ds/queue.*`（循环队列）、`ds/dsu.*`（并查集：路径压缩 + 按秩合并）
  - L2：`core/graph_query.c`（BFS 最短链 + Trace 轨迹、1/2 度好友、Ego 子图、并查集连通分量/孤立点 + BFS 校验；选做：消息传播事件队列 / LPA 社群划分）
  - 工程：`app/social_cli.c` 与自动化对拍测试脚本 `tests/verify_with_python.py`
- **成员 C（推荐排行引擎与性能评测）**
  - L1：`ds/binary_heap.*`（通用比较器二叉堆：小根堆 / 大根堆）
  - L2：`core/recommend.c`（时间戳去重 + 大小 K 小根堆 Top-K 推荐、全表排序对比基线、度数/20 轮 PageRank 排行榜）
  - 工程：`app/social_bench.c`（500 vs 5000 耗时对比）；主导按 `social_api.h` 契约对接表现层 UI

> 三人各自负责自己模块在 GUI 中的联调验收、实验报告章节及答辩展示。

## 3. 快速构建与运行

### 方式一：仅构建纯 C 核心 + CLI + Bench + 单元测试（MinGW / GCC / MSVC 通用）

```bash
cmake -S . -B build -DSOCIAL_BUILD_GUI=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

### 方式二：构建 Tauri v2 高性能桌面端（推荐，需 Rust + Node/pnpm + MSVC）

```powershell
cd tauri-app
pnpm install

# 开发模式（热重载）
pnpm tauri dev

# 运行 Rust + C11 FFI 集成测试（验证 tiny 真值与 5000 人并行布局/二进制帧）
cargo test --manifest-path src-tauri/Cargo.toml --release -- --nocapture

# 构建单文件 Release 可执行程序（输出 src-tauri/target/release/campus-social-net-tauri.exe）
pnpm tauri build --no-bundle
```

> 便携分发仅需将 `campus-social-net-tauri.exe` 与仓库 `data/` 目录同级放置即可运行，无需附带第三方 DLL。

### 方式三：构建 Qt 6 传统桌面端（需 MSVC + Qt 6）

```powershell
cmake -S . -B cmake-build-msvc -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64 -DSOCIAL_BUILD_GUI=ON
cmake --build cmake-build-msvc --config Release

# 一键打包可独立运行的 Qt6 Windows x64 便携测试包
.\scripts\package_release.ps1 -Version v0.1.0-pre
```

## 4. 项目文档导航

- 全员协作总手册（环境、编译、Git 分支与答辩准备）：[docs/TEAM_GUIDE.md](docs/TEAM_GUIDE.md)
- 冻结的技术契约、CSV 格式与三套测试集真值：[docs/CONTRACT.md](docs/CONTRACT.md)
- 五层综合测试与端到端验收指南：[docs/TEST_GUIDE.md](docs/TEST_GUIDE.md)
- 个人开发说明书：[成员 A（存储与 CSV）](docs/TASK_A.md) ｜ [成员 B（图分析与 CLI）](docs/TASK_B.md) ｜ [成员 C（推荐排行与评测）](docs/TASK_C.md)
- 单人主导答辩手册（架构、算法、修复亮点、演示脚本与 Q&A）：[docs/DEFENSE_GUIDE.md](docs/DEFENSE_GUIDE.md)
- L4 表现层说明：[Tauri v2 桌面端说明](tauri-app/README.md) ｜ [Qt 6 桌面端解耦规范（已冻结对照）](gui/README.md)

## 5. 已知限制与工程边界

为便于复现评测与代码审查，列出当前版本的已知边界：

- **双表现层策略**：`gui/`（Qt 6）已冻结为只读对照版，用于证明纯 C11 核心可跨 C++/Qt6 与 Rust/Tauri 零修改复用；后续仅维护 `tauri-app/`。
- **并发与引擎状态**：`SocialEngine` 内嵌用于懒重建与推荐去重的 scratch 状态，非多线程无锁并发安全；多线程调用需由宿主层加互斥锁（Tauri Rust 端已通过 `Mutex` 串行化）。
- **CSV 输入约束**：按 [docs/CONTRACT.md](docs/CONTRACT.md) 约定采用 UTF-8（无 BOM 或带 BOM）简单逗号分隔格式，不支持 RFC 4180 带引号嵌套逗号字段；内核已实现严格 UTF-8 校验、同路径/错表/全坏行拦截、字符边界安全截断与临时文件原子导出。
- **工程门禁与安全**：已落地墓碑 `free-list` 槽位复用、共享 C11 基准核（`app/bench_runner.c`）、Tauri 二进制帧校验与 CSP、跨语言 ABI 布局断言（`abi_probe.c`）、脏状态关窗确认及 GitHub Actions CI（`.github/workflows/ci.yml`）。
