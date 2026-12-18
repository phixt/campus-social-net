# 成员 C 开发说明书：通用二叉堆、Top-K 推荐、性能评测与 GUI 对接

> **分支名**：`feat/recommend-c`（后期 GUI 对接可单开 `feat/gui`）  
> **你负责的文件**：
> - `ds/binary_heap.c`（接口见 [ds/binary_heap.h](../ds/binary_heap.h)）
> - `core/recommend.c`（接口见 [include/social_api.h](../include/social_api.h)）
> - `app/social_bench.c`（500 vs 5000 双规模性能基准测试程序）
> - `tests/test_ds_c.c`（你的 L1 单元测试）
> - `gui/*`（阶段 M4 主导按 `gui/README.md` 驱动 AI 生成 Qt6 界面并完成联调）

---

## 1. 任务总览与优先级

1. **阶段 M1（立刻开工，不依赖任何人）**：完成通用二叉堆 `ds/binary_heap.c` 和 `tests/test_ds_c.c`；
2. **阶段 M2**：完成 `core/recommend.c` 的全部 3 个核心接口（小根堆 Top-K 推荐、全排序对比基线、度数/PageRank 影响力排行榜）；
3. **阶段 M3**：完善 `app/social_bench.c`，跑通 500 vs 5000 两组数据的**查找对比 + 推荐对比 + 连通分量对比**，输出可直接贴进实验报告的实测耗时表；
4. **阶段 M4**：把冻结后的 `include/social_api.h` 与 `gui/README.md` 交给 AI 生成 Qt6 界面，自己负责总装联调与“推荐/排行/性能”面板验收（A、B 各自验收其对应面板）。

---

## 2. L1 通用二叉堆实现要点（`ds/binary_heap.c`）

- 堆元素按字节数组 `unsigned char *data` 连续存放，第 `i` 个元素地址为 `h->data + i * h->elem_size`。
- 节点交换用临时缓冲区（如小对象栈缓冲或临时 `malloc(elem_size)`）+ `memcpy`，无需针对每种业务结构体重写一遍堆代码。
- **核心不变量**：对任意子节点 `c` 及其父节点 `p = (c - 1) / 2`，满足 `h->cmp(elem(p), elem(c)) <= 0`（优先级更高的靠近下标 `0`）。
- **`heap_replace_top(h, elem)`**：直接把 `elem` 拷到堆顶 `0` 号位，然后执行一次 `sift_down(0)` 即可，比 `pop + push` 少一半比较次数，专门服务于 Top-K 维护。

---

## 3. L2 推荐与排行榜实现要点（`core/recommend.c`）

### 3.1 共同好友 Top-K 推荐——小根堆版（`social_recommend_friends_heap`）

> **题目硬性红线**：**必须用堆实现，不得全表排序！**

推荐采用**两步高效算法**：

1. **步骤一：二度遍历 + 时间戳数组统计共同好友**
   - 检查并按需扩容 `engine->stamp_arr` 与 `engine->common_cnt` 至 `engine->slot_used`；
   - 递增 `stamp_val`（防止溢出：若 `stamp_val >= INT_MAX - 2` 则 `memset` 清零重置为 `1`）；
   - 定义两个标记值：`forbidden = stamp_val`（标记自己与 1 度好友），`cand_mark = stamp_val + 1`（`stamp_val += 2`）；
   - 先标记目标 `target_vid` 及所有 1 度好友 `u` 为 `forbidden`；
   - 维护一个临时候选下标数组 `candidates[]`，遍历每个 1 度好友 `u` 的每个邻居 `w`：
     - 若 `stamp_arr[w] == forbidden` 或 `!active`：跳过；
     - 若 `stamp_arr[w] != cand_mark`：说明首次见到候选人 `w`，置 `stamp_arr[w] = cand_mark`、`common_cnt[w] = 1`，并将 `w` 记入 `candidates[]`；
     - 否则 `common_cnt[w]++`。
   - **复杂度亮点**：完全不扫描非二度节点，也不用每次 $O(V)$ `memset`！
2. **步骤二：大小为 `top_k` 的小根堆筛选 Top-K**
   - 候选结构体：`typedef struct { int vid; int common; const char *id; } RecCand;`
   - **小根堆比较器（让“最差候选”浮在堆顶）**：
     - `a.common != b.common` 时，`a.common < b.common` 返回负值（共同好友少的更差、更靠近堆顶）；
     - `a.common == b.common` 时，`strcmp(a.id, b.id) > 0` 返回负值（ID 字典序更大的更差、优先被淘汰）。
   - 遍历 `candidates[]`：
     - 若 `heap_size < top_k`：`heap_push`；
     - 否则若当前候选 **优于** 堆顶（`cmp(top, cur) < 0`）：调用 `heap_replace_top` 替换堆顶！
   - 最后依次 `heap_pop` 出堆中剩余的 $\le K$ 个元素，**逆序**填入 `out_list->items`，即可得到严格按 `(common 降序, id 升序)` 排列的 Top-K 推荐！

### 3.2 对比基线——全表扫描 + 全表排序版（`social_recommend_friends_fullsort`）

为了在 `social_bench` 中与小根堆版做**真实且公平的对比**：
- 遍历全图所有有效顶点 `w`（排除自己和 1 度好友），统计 `w` 与 `target_vid` 的共同好友数（例如标出 `target` 的 1 度好友后扫描 `w` 的邻接表计数），收集所有共同好友 `> 0` 的候选人；
- 对全量候选人执行全表排序（按 `common 降序, id 升序`），最后截取前 `top_k` 个返回。
- **验收要点**：在 `tiny`、`500`、`5000` 上任意用户调用两个接口，返回列表必须**逐项 100% 一致**！

### 3.3 度数 / 影响力排行榜（`social_get_leaderboard`）

- 当 `rank_by == SOCIAL_RANK_BY_INFLUENCE` 时，按 [CONTRACT.md](CONTRACT.md) 第 2.3 节公式执行 **20 轮 PageRank 幂迭代**（$d = 0.85$，正确处理孤立点悬空质量）。
- 同样使用你的自研 `BinaryHeap`（大小 `top_k` 的小根堆，若 `top_k == 0` 或 `top_k >= active_count` 则输出全部并按堆排降序）输出结果。

---

## 4. L3 双规模性能评测程序（`app/social_bench.c`）

`app/social_bench.c` 已内置高精度计时函数 `now_ms()`，请实现以下 3 组评测并按 Markdown 表格格式打印（可直接复制到实验报告）：

1. **查找对比（500 人 vs 5000 人）**：固定种子随机抽样 10,000 次查询，对比 `social_get_student`（哈希表）vs `social_get_student_linear`（线性扫描），计算加速比。
2. **推荐对比（500 人 vs 5000 人）**：固定种子随机抽样 200 个非孤立学生求 `Top-10` 推荐，对比 `social_recommend_friends_heap` vs `social_recommend_friends_fullsort`，同时**现场断言两者返回结果完全一致**，输出耗时与加速比。
3. **连通分量对比（500 人 vs 5000 人）**：重复 50 轮对比 `social_analyze_components`（每次强制 `dsu_dirty = 1` 测全量构建）与 `social_analyze_components_bfs`，并断言统计值一致。

---

## 5. L4 主导 AI 落地 Qt6 GUI（阶段 M4）

等 M3 纯 C 内核全部通过测试后，再启动 GUI 制作：

1. 将 [include/social_api.h](../include/social_api.h) 和 [gui/README.md](../gui/README.md) 完整提供给 AI，要求其仅基于 `social_api.h` 实现 Qt 6 界面：
   - 左侧/中部：关系图画布（500 人支持总览布局，5000 人支持搜索定位 + `social_get_ego_graph` 1/2 度焦点子图，支持鼠标滚轮缩放、拖拽、点击节点弹出详情 + 1/2 度好友高亮）；
   - 右侧分标签页：
     - Tab 1（成员 A 验收）：CSV 导入导出、学生/关系 CRUD、搜索表；
     - Tab 2（成员 B 验收）：最短关系链（含 `SocialTrace` 逐步动画）、连通分量/孤立点统计、选做消息传播动画或社群着色；
     - Tab 3（成员 C 验收）：Top-K 好友推荐、度数/影响力排行榜、性能对比结果展示。
2. **验收底线**：代码审查 `gui/` 中不得出现任何 `ds/` 或 `core/` 的 `#include`，且界面内无私自实现的排序/寻路/推荐逻辑。

---

## 6. 自测与验收清单

- [ ] `tests/test_ds_c.c` 覆盖：小根堆、大根堆、自定义结构体比较器、`heap_replace_top`、Top-10 筛选 10,000 个随机数与参考排序结果完全一致。
- [ ] 在 `tiny` 数据集上：`S001` 的 Top-3 推荐结果严格为 `S005(3), S006(2), S007(1)`；度数 Top-3 为 `S002(4), S003(4), S005(4)`。
- [ ] 在 `500` 与 `5000` 数据集上随机抽 200 个用户，`social_recommend_friends_heap` 与 `social_recommend_friends_fullsort` 返回 100% 一致，且小根堆版在 5000 人规模下显著更快。
- [ ] `social_bench` 在 Release 模式下稳定输出完整对比表格（用于实验报告与答辩 PPT）。
