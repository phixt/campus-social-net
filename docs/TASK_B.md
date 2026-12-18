# 成员 B 开发说明书：图分析引擎、CLI 与正确性对拍

> **分支名**：`feat/graph-b`  
> **你负责的文件**：
> - `ds/queue.c`（接口见 [ds/queue.h](../ds/queue.h)）
> - `ds/dsu.c`（接口见 [ds/dsu.h](../ds/dsu.h)）
> - `core/graph_query.c`（接口见 [include/social_api.h](../include/social_api.h)）
> - `app/social_cli.c`（控制台交互与脚本测试入口）
> - `tests/test_ds_b.c`（你的 L1 单元测试）
> - （建议新增）`tests/verify_with_python.py`（全自动对拍脚本）

---

## 1. 任务总览与优先级

1. **阶段 M1（立刻开工，不依赖任何人）**：完成 `ds/queue.c`、`ds/dsu.c` 和 `tests/test_ds_b.c`，通过全部边界测试；
2. **阶段 M2（等待或先按 `social_internal.h` 写好 `graph_query.c`）**：实现 1/2 度好友、Ego 子图、BFS 最短链（含 Trace）、并查集连通分量/孤立点及 BFS 交叉校验；
3. **阶段 M3**：完善 `app/social_cli.c` 与自动化对拍脚本，实现 1 项选做扩展（推荐“消息传播模拟”或“LPA 社群划分”，答辩极加分）。

---

## 2. L1 基础数据结构实现要点

### 2.1 循环队列（`ds/queue.c`）

- 维护 `data, capacity, head, tail, size`，入队时 `tail = (tail + 1) % capacity`，出队时 `head = (head + 1) % capacity`。
- **倍增扩容关键细节**：当 `size == capacity` 扩容到 `new_cap = capacity * 2` 时，**不能直接 `realloc` 了事**！必须按队列逻辑顺序把 `data[(head + i) % capacity]` 依次搬运到新数组 `[0..size-1]`，然后重置 `head = 0, tail = size`。
- 这是一个非常经典的循环队列易错点，也是答辩很好的提问准备素材。

### 2.2 并查集（`ds/dsu.c`）

- `dsu_reset(dsu, n)`：若 `n > capacity` 先扩容，再初始化 `parent[i] = i`, `rank[i] = 0`, `comp_size[i] = 1`。
- `dsu_find(dsu, x)`：实现**路径压缩**（推荐迭代两趟压缩，防止极端链式结构递归爆栈）。
- `dsu_union(dsu, x, y)`：实现**按秩合并**，并将合并后的 `comp_size[root] = comp_size[rx] + comp_size[ry]` 同步维护好。

---

## 3. L2 图关系查询与分析实现要点（`core/graph_query.c`）

所有函数先通过 `ht_get(&engine->id_to_vid, student_id, &vid)` 查内部顶点号，不存在则返回 `SOCIAL_ERR_NOT_FOUND`。

### 3.1 1 度好友、二度好友与 Ego 子图

- **`social_get_friends`**：遍历 `adj_neighbors(&engine->graph, vid)` 收集所有有效邻居，按 `student.id` 升序排列返回。
- **`social_get_second_degree_friends`**：
  - 分配 `visited`（或深度数组 `dist`）标记 `vid` 为 0、1 度好友为 1；
  - 遍历所有 1 度好友的邻居 `w`，若 `w` 未访问且有效，则标记为 2 并收集；
  - **关键约束**：绝对不能包含自己（`vid`）和 1 度好友，且同一个二度好友只能出现一次！结果按 `student.id` 升序排列。
- **`social_get_ego_graph(engine, center_id, max_hops, out_nodes, out_edges)`**：
  - 使用 `IntQueue` 从 `center_vid` 做深度不超过 `max_hops`（限制 `1 <= max_hops <= 3`，常用 1 或 2）的 BFS，收集所有入队节点到 `out_nodes`；
  - 再遍历这些节点的所有邻接边 `(u, v)`：仅当 `v` 也在子图集合内且 `u < v` 时，加入 `out_edges`（避免重复边与子图外悬空边）。
  - *这个接口是 5000 人规模下 GUI 流畅交互的核心支撑！*

### 3.2 任意两人最短关系链（`social_shortest_path`）

- 特殊情况：`src_vid == dst_vid` 直接返回 `reachable = 1, hops = 0, node_count = 1`。
- 标准无权图 BFS（使用自研 `IntQueue`）：
  - 维护 `dist[]`（初始 `-1`）和 `parent[]`（初始 `-1`）；
  - 每当探索到未访问邻居 `v`：记录 `dist[v] = dist[u] + 1`, `parent[v] = u`，若 `opt_trace != NULL` 调用 `social_trace_append(opt_trace, SOCIAL_TRACE_TRAVERSE_EDGE, id_u, id_v, dist[v])`；
  - 一旦 `v == dst_vid` 即可提前终止搜索；
  - 逆序沿 `parent[]` 还原完整路径并翻转，同时若 `opt_trace != NULL` 追加 `SOCIAL_TRACE_PATH_NODE` 步骤供 GUI 高亮。
  - **性能注意**：当 `opt_trace == NULL` 时零轨迹分配开销。

### 3.3 连通分量与孤立点统计（并查集 + BFS 交叉校验）

- **`social_analyze_components`（并查集主实现）**：
  - 检查 `engine->dsu_dirty`：若为 `1`，调用 `dsu_reset(&engine->dsu, engine->slot_used)`，遍历所有有效顶点 `u` 的邻接边（`u < v`）执行 `dsu_union(&engine->dsu, u, v)`，然后置 `engine->dsu_dirty = 0`。
  - 遍历所有 `active == 1` 的顶点 `u`：
    - 若 `adj_degree(&engine->graph, u) == 0`，计入 `isolated_students`；
    - 若 `dsu_find(&engine->dsu, u) == u`，说明 `u` 是一个连通分量的根，记录 `dsu_component_size(&engine->dsu, u)` 到 `component_sizes`。
  - 按 [CONTRACT.md](CONTRACT.md) 规则：`component_sizes` 降序，`isolated_students` 按 `id` 升序。
- **`social_analyze_components_bfs`（BFS 对拍与耗时对比实现）**：
  - 用 `IntQueue` 对每个未访问的有效顶点跑 BFS，统计出的 `component_count / isolated_count / largest_component / component_sizes / isolated_students` 必须与并查集版本 **100% 一致**。

### 3.4 选做加分功能（强烈建议完成至少 1 个，纯 C 实现非常短）

1. **`social_simulate_broadcast`（事件队列消息传播模拟，约 50 行 C）**：
   - 用 `IntQueue` 存当前波次感染节点，每轮按 `spread_prob`（固定 `seed` 的线性同余伪随机，保证跨平台结果可复现）向未收到消息的好友传播，最多 `max_steps` 轮；
   - 每次传播写入 `out_trace`（`SOCIAL_TRACE_WAVE_SPREAD`，`depth = step`），GUI 拿到后就能直接播放酷炫的“校园消息扩散波纹动画”！
2. **`social_detect_communities`（LPA 标签传播社群划分，约 60 行 C）**：
   - 初始每个有效节点标签 `label[u] = u`，每轮把每个节点标签更新为邻居中出现次数最多的标签（平局取最小标签），迭代 `max_iters` 轮（如 15 轮）或提前收敛，重新编号输出连续的 `community_id`（GUI 可据此给不同社群上色！）。

---

## 4. L3 控制台与自动化对拍（`app/social_cli.c` + `tests/`）

- 建议 `social_cli` 同时支持：
  1. **交互菜单模式**（无参数启动）：导入 CSV、查学生、查 1/2 度好友、最短关系链、连通分量、Top-K 推荐、排行榜、增删改查导出；
  2. **子命令 / 批处理模式**（如 `social_cli --students ... --edges ... --cmd components`）：便于 Python 脚本直接调用并与标准图库/暴力脚本自动对拍，几秒内验证 500/5000 数据的 100% 正确性。

---

## 5. 自测与验收清单

- [ ] `tests/test_ds_b.c` 覆盖：
  - 循环队列反复入队出队使 `head > tail` 绕回后再触发扩容，出队顺序完全正确；
  - 并查集合并 10,000 个元素、检查连通性与 `dsu_component_size` 准确无误。
- [ ] 在 `tiny` 数据集上验证：
  - `S001` 1 度好友 = `[S002, S003, S004]`；二度好友 = `[S005, S006, S007]`；
  - `S001 -> S010` 跳数 = `4`；`S001 -> S011` 不可达；`S001 -> S001` 跳数 = `0`；
  - 连通分量 = `3`（大小 `[10, 3, 1]`），孤立点 = `1`（`S014`）。
- [ ] 在 `500` 与 `5000` 数据集上：`social_analyze_components` 与 `social_analyze_components_bfs` 输出完全一致，且与 [CONTRACT.md](CONTRACT.md) 表格真值 100% 吻合。
- [ ] 删除某条关键桥边或删除学生后，再次调用 `social_analyze_components`，验证 `dsu_dirty` 懒重建生效。
