# 校园社交网络分析系统 — Tauri v2 高性能桌面端（L4 表现层）

本目录为基于 **Tauri v2（Rust FFI 宿主）+ React / TypeScript + WebGL2/Canvas2D 分层渲染** 重写的 L4 图形表现层，与仓库原有纯 C11 核心（L1 `ds/`、L2 `core/`、L3 `app/` & `tests/`）**完全解耦**。

## 1. 解耦与架构说明

- **零修改纯 C11 核心**：`src-tauri/build.rs` 使用 `cc` crate 直接将仓库根目录的 `ds/*.c` 与 `core/*.c` 按 C11 标准静态编译进原生二进制；删除整个 `tauri-app/` 目录后，原有纯 C11 工程与 `ctest` 仍可 100% 独立编译运行。
- **严格遵循 `include/social_api.h` 契约**：`src-tauri/src/ffi.rs` 与 `engine.rs` 仅绑定 `include/social_api.h` 公开的 C ABI，全部 8 类结果结构体均以 Rust `Drop` RAII 守卫配对释放。
- **高性能传输与渲染**：
  - 5000 节点 + 40,000 边全图在 Rust 侧使用 `rayon` 多核并行计算纯视觉 2D 布局，并通过 Tauri v2 `ipc::Response` 以紧凑小端二进制帧（`CSNG`）直接传输到前端构造 `Float32Array` / `Uint32Array`，规避大规模 JSON 序列化开销。
  - 前端画布采用 **自研 WebGL2 实例化渲染（底图边+节点各一次 Draw Call）+ Canvas2D 叠加层（高亮、Trace 动画与 LOD 碰撞避让标签）+ 空间网格 O(1) 拾取**，零外部图算法库依赖，支持 5000 人全图 60fps 平移缩放与 Ego 焦点子图切换。

## 2. 开发与构建

```powershell
# 进入 tauri-app 目录
cd tauri-app

# 安装前端依赖
pnpm install

# 启动热重载桌面开发模式
pnpm tauri dev

# 运行 Rust + C11 FFI 集成测试（验证 tiny 黄金真值与 5000 人布局/二进制编码）
cargo test --manifest-path src-tauri/Cargo.toml --release -- --nocapture

# 构建单文件 Release 可执行程序（位于 src-tauri/target/release/campus-social-net-tauri.exe）
pnpm tauri build --no-bundle
```

> 便携运行时，只需将 `campus-social-net-tauri.exe` 与仓库 `data/` 目录同级放置，即可自动识别 `tiny / 500 / 5000` 三套标准数据集。
