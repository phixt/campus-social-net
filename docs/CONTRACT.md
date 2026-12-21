# 模块契约与数据格式规范（CONTRACT - 已冻结 v1.0）

本文档为第一阶段冻结的公共技术契约。三人并行开发前请完整阅读，涉及接口变动须三方同步确认。

## 1. CSV 数据文件规范

数据统一采用 **UTF-8（无 BOM）编码、逗号分隔、LF 换行**，分为两张表：

### 1.1 学生信息表 `students_*.csv`

```csv
id,name,gender,major,grade
26281001,崔文博,M,计算机类,2026
25281001,韩芳,F,计算机科学与技术,2025
```

- `id`：8 位北交大风格学号（`2 位入学年份(23..26) + 3 位入学大类/班号段 + 3 位入学顺序号`；`tiny` 集用 `S001..S014` 便于手算），长度 `1..31`，全局业务主键。
- `name`：姓名（长度 `1..63`）。
- `gender`：`M` / `F` / `Other`（长度 `1..15`）。
- `major`：专业/大类名称（长度 `1..63`）：**2026 级（刚入学）写招生大类名**（如 `计算机类`、`电子信息类`），**2025/2024/2023 级写分流/转专业后的具体专业名**（如 `计算机科学与技术`、`软件工程`、`铁道工程`、`金融科技` 等）。
- `grade`：年级整数（`2023..2026`）。

### 1.2 好友关系表 `edges_*.csv`

```csv
u_id,v_id
23211001,23211004
```

- 表示无向好友关系；导入时须自动忽略并计数：自环（`u_id == v_id`）、重复边、端点不存在的悬空边。
- 跨平台打开文件统一使用 `core/social_internal.h` 提供的 `social_fopen_utf8()`，避免 Windows 中文路径打不开。

### 1.3 已生成的三套标准测试数据集与黄金真值（`scripts/gen_data.py`）

| 数据集 | 文件路径 | 学生数 | 无向边数 | 平均/最大度 | 连通分量总数 | 最大分量 | 其他非孤立分量 | 孤立点数 | Top-3 度数节点 |
| --- | --- | ---: | ---: | ---: | ---: | ---: | --- | ---: | --- |
| **tiny（开发冒烟）** | `data/students_tiny.csv`<br>`data/edges_tiny.csv` | 14 | 17 | 2.43 / 4 | 3 | 10 | `[3]` | 1（`S014`） | `S002(4)`, `S003(4)`, `S005(4)` |
| **500（必做标准）** | `data/students_500.csv`<br>`data/edges_500.csv` | 500 | 3800 | 15.20 / 47 | 10 | 485 | `[4, 3, 2]` | 6 | `23241008(47)`, `23281006(47)`, `24241010(47)` |
| **5000（规模对比）** | `data/students_5000.csv`<br>`data/edges_5000.csv` | 5000 | 40000 | 16.00 / 72 | 25 | 4966 | `[5, 4, 3, 2]` | 20 | `23261048(72)`, `23213042(70)`, `25262041(70)` |

**`tiny` 数据集手算黄金用例（开发调试必过）**：
- `S001` 的 1 度好友：`S002, S003, S004`
- `S001` 的 2 度好友与共同好友推荐真值：`S005(共同好友 3)`, `S006(共同好友 2)`, `S007(共同好友 1)`
- 最短关系链：`S001 -> S010` 跳数为 `4`（如 `S001-S002-S005-S008-S010`）；`S001 -> S011` 不可达（`reachable=0, hops=-1`）；`S001 -> S001` 跳数为 `0`

## 2. 确定性排序与 Tie-Breaking 规则（用于跨算法对拍）

为确保 `Heap Top-K` 与 `FullSort`、以及 `DSU` 与 `BFS` 的输出可以逐项严格对拍，统一约定如下平局规则：

1. **好友推荐（`social_recommend_friends_heap` / `social_recommend_friends_fullsort`）**：
   - 第一关键字：`common_friends` **降序**；
   - 第二关键字：`student.id` 字典序 **升序**（`strcmp(a.id, b.id) < 0` 排前）；
   - `score` 默认填 `(double)common_friends`（便于后续扩展加权策略）。
2. **排行榜（`social_get_leaderboard`）**：
   - `SOCIAL_RANK_BY_DEGREE`：`degree` **降序**，平局按 `student.id` **升序**；
   - `SOCIAL_RANK_BY_INFLUENCE`：`influence` 按 `1e-12` 精度量化为整数键后 **降序**（确保比较器满足严格弱序传递性），平局按 `student.id` **升序**。
3. **影响力（`influence`）计算公式约定**：
   - 采用无向图 **20 轮幂迭代 PageRank**（阻尼系数 $d = 0.85$）：
     - 初始每个有效节点 $PR^{(0)}(v) = \frac{1}{N}$（$N$ 为 `active_count`）；
     - 孤立点（度数为 0）的悬空质量统一均分给所有有效节点：$dangling = \sum_{\deg(u)=0} PR^{(t)}(u)$；
     - 迭代公式：$$PR^{(t+1)}(v) = \frac{1-d}{N} + d \left(\frac{dangling}{N} + \sum_{u \in N(v)} \frac{PR^{(t)}(u)}{\deg(u)}\right)$$
   - 时间复杂度 $O(20 \cdot (V + E))$，5000 人规模下仅需约 1–2 ms，且答辩时数学含义非常清晰。
4. **连通分量统计（`social_analyze_components` / `social_analyze_components_bfs`）**：
   - `component_sizes` 按 **降序** 排列；
   - `isolated_students` 按 `student.id` **升序** 排列。
5. **好友/二度好友/搜索列表**：建议结果按 `student.id` **升序** 返回（便于 CLI/UI 稳定展示与脚本比对）。

## 3. 内核共享状态与同步约定（`core/social_internal.h`）

- **内部顶点编号 `vid`**：成员 A 使用连续数组 `students[0..student_cap-1]`，每个槽位带 `int active`（`1` 有效，`0` 墓碑已删除），有效槽位扫描上界为 `slot_used`。
- **业务主键映射**：成员 A 维护 `HashTable id_to_vid`（`student_id -> vid`）。删除学生时：
  1. 从哈希表删除 `student_id`；
  2. 调用 `adj_clear_vertex_edges(&engine->graph, vid)` 清除所有关联边；
  3. 将 `engine->students[vid].active = 0`、`engine->active_count--`、`engine->dsu_dirty = 1`；
  4. **禁止**移动其他学生的 `vid` 下标。
- **并查集懒重建（`dsu_dirty`）**：成员 A 每次增删点或增删边后将 `engine->dsu_dirty = 1`；成员 B 在 `social_analyze_components` 执行前若见 `dsu_dirty == 1`，则按当前有效顶点与边重建 `engine->dsu` 并置 `dsu_dirty = 0`。
- **推荐计数时间戳（`stamp_arr` / `common_cnt`）**：成员 C 负责按需确保 `scratch_cap >= engine->slot_used`，每次推荐递增 `stamp_val`（若溢出归零重置），避免每次推荐对整个数组 `memset`。

## 4. 性能对比实验设计（实验要求 6）

在 `app/social_bench.c` 中脱离 GUI 独立运行，分别加载 `500` 与 `5000` 两套数据集，使用高精度计时器多次重复取均值：

1. **查找算法对比（成员 A 实现两个接口，成员 C 集成评测）**：
   - `social_get_student()`（链地址法哈希表，$O(1)$）
   - `social_get_student_linear()`（顺序表线性扫描，$O(V)$）
   - 评测方式：随机抽取 10,000 次查询（80% 存在 + 20% 不存在）统计总耗时与单次平均耗时（μs）。
2. **推荐算法对比（成员 C 实现并评测）**：
   - `social_recommend_friends_heap()`（邻接表 2-hop 计数 + 大小 $K$ 小根堆，$O(\sum_{u\in N(s)}\deg(u) + C\log K)$）
   - `social_recommend_friends_fullsort()`（全表扫描共同好友 + 全表排序，$O(V\cdot\bar{d} + V\log V)$）
   - 评测方式：固定随机种子抽取 200 个非孤立学生求 `Top-10` 推荐，统计耗时并**逐项校验两种算法输出 100% 一致**。
3. **（加分对比）连通分量对比（成员 B 实现，成员 C 集成评测）**：
   - `social_analyze_components()`（并查集全量重建）vs `social_analyze_components_bfs()`（BFS 遍历），同时校验统计字段 100% 一致。
