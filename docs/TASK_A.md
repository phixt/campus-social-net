# 成员 A 开发说明书：存储、索引与 CSV 数据层

> **分支名**：`feat/store-a`  
> **你负责的文件**：
> - `ds/hash_table.c`（接口见 [ds/hash_table.h](../ds/hash_table.h)）
> - `ds/adj_list.c`（接口见 [ds/adj_list.h](../ds/adj_list.h)）
> - `core/social_store.c`（接口见 [include/social_api.h](../include/social_api.h)）
> - `core/csv_io.c`（接口见 [include/social_api.h](../include/social_api.h)）
> - `tests/test_ds_a.c`（你的 L1 单元测试）

---

## 1. 任务总览与优先级

由于成员 B 和 C 在联调阶段依赖你的数据加载和邻接表存储，建议按以下顺序推进：

1. **优先完成（M1）**：`ds/hash_table.c` + `ds/adj_list.c` + `tests/test_ds_a.c`；
2. **紧接完成（M2，尽早合入 `main`）**：`core/social_store.c` + `core/csv_io.c`，跑通加载 `data/students_tiny.csv`、`500` 和 `5000` 并校验点数/边数与 [CONTRACT.md](CONTRACT.md) 完全一致。

---

## 2. L1 基础数据结构实现要点

### 2.1 链地址法哈希表（`ds/hash_table.c`）

- **哈希函数**：推荐 64 位 FNV-1a 或 DJB2 字符串哈希，对 `bucket_count` 取模（初始桶数建议向上取 2 的幂或素数，至少 `16`）。
- **键拷贝**：`ht_put` 必须自行 `malloc` 拷贝 `key` 字符串（不要直接保存外部传入指针）；`ht_remove` / `ht_clear` / `ht_destroy` 须完整 `free(node->key)` 和 `free(node)`。
- **自动扩容 Rehash**：当 `(ht->size + 1) * 4 > ht->bucket_count * 3`（负载因子 `> 0.75`）时，桶数组翻倍并重新挂链（**直接重挂原有 `HashNode*`，无需重复拷贝字符串**）。
- **边界情况**：`ht_put` 遇到已存在 key 时覆盖旧 `value` 且 `size` 不变；空表查询/删除不能崩溃。

### 2.2 无向图邻接表（`ds/adj_list.c`）

- **动态扩容**：`adj_ensure_vertex(g, vid)` 当 `vid >= vertex_cap` 时按倍增扩容 `heads` 和 `degrees` 数组，新增槽位必须清零（`NULL` 和 `0`）。
- **无向边维护**：
  - `adj_add_edge(g, u, v)`：
    - `u == v` 返回 `-2`（自环）；
    - 先用 `adj_has_edge(g, u, v)` 判重，若已存在返回 `1`（避免重复边）；
    - 分别在 `heads[u]` 头插 `v`、在 `heads[v]` 头插 `u`，`degrees[u]++`、`degrees[v]++`、`edge_count++`，返回 `0`。
  - `adj_remove_edge(g, u, v)`：从两边链表各删一个节点，`degrees` 各减 1，`edge_count--`。
  - `adj_clear_vertex_edges(g, vid)`：遍历 `heads[vid]` 的每个邻居 `nb`，从 `heads[nb]` 中删除 `vid` 并 `degrees[nb]--`、`edge_count--`，最后释放 `heads[vid]` 整条链并将 `degrees[vid] = 0`。

---

## 3. L2 业务逻辑实现要点

### 3.1 学生与关系 CRUD（`core/social_store.c`）

所有增删改操作都遵循 [core/social_internal.h](../core/social_internal.h) 中的墓碑约定：

- **`social_add_student`**：
  - 校验 `stu->id` 非空且不超长；用 `ht_get(&engine->id_to_vid, stu->id, &vid)` 查重，存在则返回 `SOCIAL_ERR_DUPLICATE`。
  - 分配新 `vid = (int)engine->slot_used`（若 `slot_used == student_cap` 则倍增扩容 `engine->students`），调用 `adj_ensure_vertex(&engine->graph, vid)`。
  - 写入 `students[vid].data = *stu; students[vid].active = 1;`，插入 `id_to_vid`，`slot_used++`、`active_count++`、`engine->dsu_dirty = 1`。
- **`social_remove_student`**：
  - 查不到返回 `SOCIAL_ERR_NOT_FOUND`。
  - 执行：`ht_remove` → `adj_clear_vertex_edges` → `students[vid].active = 0` → `active_count--` → `engine->dsu_dirty = 1`。
  - **切记**：不要挪动数组元素，否则其他顶点的 `vid` 全会错位！
- **`social_update_student`**：
  - 按 `stu->id` 查到 `vid`，更新 `name / gender / major / grade`（保留原好友关系不变）。
- **`social_get_student`（主查找，哈希表 $O(1)$）** vs **`social_get_student_linear`（对比基线，顺序扫描 $O(V)$）**：
  - `social_get_student` 通过 `ht_get` 拿到 `vid`，再调用 `social_fill_student_out(engine, vid, out_stu)`。
  - `social_get_student_linear` **禁止使用哈希表**：直接 `for (size_t i = 0; i < engine->slot_used; ++i)` 线性对比 `active && strcmp(id, student_id) == 0`，供成员 C 在 `social_bench` 里做 500 vs 5000 查找性能对比！
- **`social_add_friendship` / `social_remove_friendship` / `social_has_friendship`**：
  - 通过 `ht_get` 找两端的 `vid_a, vid_b`（任一不存在返回 `SOCIAL_ERR_NOT_FOUND`）；
  - 增删边成功后务必设置 `engine->dsu_dirty = 1`。
- **`social_search_students` / `social_list_students` / `social_list_edges`**：
  - `social_search_students`：用 `strstr` 对 `id / name / major` 做子串匹配，结果建议按 `id` 升序排列。
  - `social_list_edges`：遍历每个有效 `u` 的邻接表，**仅收集 `u < v` 的边**，防止无向边输出两遍！

### 3.2 CSV 导入导出（`core/csv_io.c`）

- 文件打开请统一调用 `social_fopen_utf8(path, "r")` / `social_fopen_utf8(path, "w")`。
- **`social_import_csv`**：
  - 建议先做参数与文件可读性检查，再 `social_engine_clear(engine)` 清空旧数据导入新数据（若追求事务安全，也可导入到临时 `SocialEngine` 成功后再交换内容）。
  - 跳过首行表头（兼容 `\r\n` 和 `\n` 以及 UTF-8 BOM `\xEF\xBB\xBF`）；
  - 逐行切分 5 列 `id,name,gender,major,grade`（学生表）与 2 列 `u_id,v_id`（边表）；
  - 遇到空行、列数不对、重复学号、自环、重复边、悬空边不崩溃，准确统计到 `opt_report` 对应计数项中。
- **`social_export_csv`**：
  - 按 `students.csv`（表头 `id,name,gender,major,grade`）和 `edges.csv`（表头 `u_id,v_id`，仅导出 `u < v`）写出，确保导出后**重新导入能无损还原**相同点数与边数。

---

## 4. 自测与验收清单

- [ ] `tests/test_ds_a.c` 覆盖：
  - 哈希表插入 10,000 个 key 触发多次 rehash、覆盖更新、删除一半后查询剩余与已删 key 均正确；
  - 邻接表动态扩容、加边/判重/自环拒绝、删单边、`adj_clear_vertex_edges` 后无残留悬空边且 `edge_count` 与所有 `degree` 精确一致。
- [ ] 用 `data/students_tiny.csv` + `edges_tiny.csv` 导入后：`students == 14, edges == 17`。
- [ ] 用 `data/students_500.csv` + `edges_500.csv` 导入后：`students == 500, edges == 3800`。
- [ ] 用 `data/students_5000.csv` + `edges_5000.csv` 导入后：`students == 5000, edges == 40000`。
- [ ] 导出再重新导入，点数、边数与任意学生信息完全一致。
- [ ] 零编译警告（MSVC `/W4` 或 GCC `-Wall -Wextra -Wpedantic`）。
