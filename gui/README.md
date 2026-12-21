# GUI 层开发与解耦规范（L4 - AI 辅助落地）

本目录仅负责 Qt 6 图形界面表现层（窗口布局、画布渲染、交互事件、动画播放），严格与 L1/L2 纯 C11 核心解耦。

## 给 AI 的强制约束（生成/修改 GUI 代码前必读）

1. **头文件隔离**：本目录内所有 `.cpp/.h` **仅允许 `#include "social_api.h"`**，严禁包含 `ds/` 或 `core/` 下任何头文件。
2. **零课内算法侵入**：严禁在 Qt/C++ 层使用 `std::sort`、`QHash`、`QMap` 或自写循环来替代好友查找、二度好友、最短关系链、连通分量、Top-K 推荐或排行榜计算——一切计算必须调用 `social_api.h` 并仅渲染返回结果。
3. **内存配对释放**：所有通过 `social_api.h` 获得的列表/结果结构体必须调用对应的 `social_*_free()` 释放。
4. **5000 人大规模防卡顿**：
   - 500 人规模可直接布局全图或按专业分组布局；
   - 5000 人规模默认以 **Ego-Network 焦点子图模式** 展示（调用 `social_get_ego_graph(engine, center_id, 2, ...)`），避免全量画 40,000 条边导致界面卡死。
5. **动画回放**：最短关系链与消息传播动画通过 `SocialTrace` + `QTimer` 逐帧播放，不阻塞主线程。

---

## 模块清单与三人验收映射

| 文件 | 职责与验收归属 |
| --- | --- |
| `SocialGuards.h` | RAII 资源守卫，封装 `social_engine_destroy` 与全部 8 个 `social_*_free()` |
| `MainWindow.h/.cpp` | 主窗口布局、顶部快捷数据集加载（`tiny` / `500` / `5000`）、CSV 导入导出、节点摘要栏 |
| `GraphCanvas.h/.cpp` | 交互画布（缩放/拖拽/右键菜单/LOD）、全图布局与 5000 人 Ego 焦点子图、Trace 动画叠加层 |
| `DataPanel.h/.cpp` | **成员 A 验收**：关键词搜索、O(1) 学号精查、分页浏览、学生增删改、好友边增删与连通查询 |
| `AnalysisPanel.h/.cpp` | **成员 B 验收**：1/2 度好友高亮、BFS 最短链 + Trace 逐帧动画、连通分量/孤立点（DSU vs BFS 对拍）、选做消息传播动画与 LPA 社群着色 |
| `RecommendPanel.h/.cpp` | **成员 C 验收**：小根堆 Top-K 推荐（含全排序对拍与一键加好友）、度数/PageRank 排行榜、后台线程 500 vs 5000 性能基准与加速比柱状图 |

---

## 构建与运行（Windows MSVC + Qt 6）

```powershell
# 1. 配置并构建（将 Qt 路径替换为本机安装位置）
cmake -S . -B cmake-build-msvc -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64 -DSOCIAL_BUILD_GUI=ON
cmake --build cmake-build-msvc --config Release

# 2. 启动 GUI（临时把 Qt bin 加入 PATH，或使用下方一键打包脚本）
$env:PATH = "C:\Qt\6.8.3\msvc2022_64\bin;$env:PATH"
.\cmake-build-msvc\Release\social_gui.exe

# 3. 一键构建并打包可独立运行的 Windows x64 免安装测试包（含 Qt6 DLL、MSVC CRT 与 data/）
.\scripts\package_release.ps1 -Version v0.1.0-pre
```

> 纯 C 核心独立验证（不依赖 Qt）：
> ```powershell
> cmake -S . -B cmake-build-purec -DSOCIAL_BUILD_GUI=OFF
> cmake --build cmake-build-purec --config Release
> ctest --test-dir cmake-build-purec -C Release --output-on-failure
> ```
