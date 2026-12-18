# 模块契约与数据格式规范（CONTRACT）

本文档用于冻结三人并行开发前的公共约定，减少合并冲突并保证 L2（自研纯 C 内核）与 L4（AI 辅助 Qt6 GUI）彻底解耦。

## 1. CSV 数据文件规范

数据统一采用 **UTF-8（无 BOM）编码、逗号分隔、LF 换行**，分为两张表：

### 1.1 学生信息表 `students.csv`

```csv
id,name,gender,major,grade
20240001,张伟,M,计算机科学与技术,2024
20240002,李娜,F,软件工程,2023
```

- `id`：唯一学号字符串（长度 1..31，不含逗号与空白），作为全局业务主键。
- `name`：姓名（长度 1..63）。
- `gender`：`M` / `F` / `Other`（长度 1..15）。
- `major`：专业名称（长度 1..63）。
- `grade`：年级整数（如 `2022`..`2025`）。

### 1.2 好友关系表 `edges.csv`

```csv
u_id,v_id
20240001,20240002
```

- 表示无向好友关系；导入时须自动忽略/统计自环（`u_id == v_id`）、重复边、以及端点不存在的悬空边。

### 1.3 两套标准测试数据集要求

1. **中小规模（`data/students_500.csv`, `data/edges_500.csv`）**：
   - 学生数 `>= 500`，无向好友边 `>= 3000`；
   - 包含明显院系/专业聚簇（便于推荐与社群演示），同时故意保留 `5~10` 个孤立点与 `2~3` 个独立小连通分量（便于连通分量与孤立点验收）。
2. **大规模性能集（`data/students_5000.csv`, `data/edges_5000.csv`）**：
   - 学生数 `5000`，无向好友边 `30000 ~ 50000`（平均度数约 `12~20`），同样包含社群聚簇与少量孤立点。

## 2. 内核共享状态与同步约定（`core/social_internal.h`）

- **内部顶点编号 `vid`**：成员 A 使用连续数组 `students[0..student_cap-1]`，每个槽位带 `int active`（`1` 有效，`0` 墓碑已删除）。
- **业务主键映射**：成员 A 维护 `HashTable id_to_vid`（`student_id -> vid`）。删除学生时从哈希表移除键、在邻接表中清空其全部关联边、将 `active` 置 `0`（不移动其他学生的 `vid`）。
- **并查集懒重建（`dsu_dirty`）**：成员 A 每次增删顶点或增删边后，只需将 `engine->dsu_dirty = 1`；成员 B 在连通分量查询前检查 `dsu_dirty`，若为 `1` 则按当前有效顶点与边重建 `DSU` 并清零。
- **推荐计数时间戳（`stamp_arr` / `stamp_val`）**：成员 C 在计算共同好友时递增 `stamp_val`，避免每次查询对 `O(V)` 数组执行 `memset`。

## 3. 性能对比实验设计（要求 6）

在 `app/social_bench.c` 中脱离 GUI 独立运行，使用高精度计时器多次取均值，分别在 **500 人** 与 **5000 人** 数据集上对比：

1. **查找算法对比（成员 A 提供实现）**：
   - `social_get_student()`（链地址法哈希表，$O(1)$）
   - `social_get_student_linear()`（顺序表线性扫描，$O(V)$）
2. **推荐算法对比（成员 C 提供实现）**：
   - `social_recommend_friends_heap()`（邻接表 2-hop 计数 + 大小 $K$ 小根堆，$O(\sum_{u\in N(s)} \deg(u) + C\log K)$）
   - `social_recommend_friends_fullsort()`（全表扫描共同好友 + 全表排序，$O(V\cdot\bar{d} + V\log V)$）
3. **（可选加分）连通分量对比（成员 B 提供实现）**：
   - `social_analyze_components()`（并查集）vs `social_analyze_components_bfs()`（BFS 遍历），同时做结果一致性对拍。
