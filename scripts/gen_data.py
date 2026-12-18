#!/usr/bin/env python3
"""
生成校园社交网络三套标准测试数据集（UTF-8 无 BOM，LF 换行）：
  1. tiny : 14 名学生、17 条边（人工可手算核对，用于开发调试与回归验收）
  2. 500  : 500 名学生、3800 条边（仿北京交通大学真实大类与专业；2023-2026 级）
  3. 5000 : 5000 名学生、40000 条边（双规模耗时对比与复杂度验证）

核心拟真规则：
  - 按年级(2026 -> 2025 -> 2024 -> 2023) + 专业优先聚类排列
  - 8 位学号：2 位入学年份(23..26) + 3 位入学大类/班号段 + 3 位入学顺序号
  - 2026 级（刚入学）：major 写招生大类名，学号按班高度连号、几乎无流动
  - 2025/2024/2023 级（已分流）：major 写分流后的具体专业名，保留原入学学号，
    并叠加逐届递增的跨大类转专业流动（2025: 7%, 2024: 11%, 2023: 15%）

运行方式（在仓库根目录执行）：
  python scripts/gen_data.py
"""

from __future__ import annotations

import csv
import os
import random
from collections import Counter, defaultdict, deque
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA_DIR = ROOT / "data"

SURNAMES = [
    "张", "王", "李", "赵", "刘", "陈", "杨", "黄", "周", "吴",
    "徐", "孙", "马", "朱", "胡", "郭", "何", "林", "高", "罗",
    "郑", "梁", "谢", "宋", "唐", "许", "邓", "冯", "韩", "曹",
    "彭", "曾", "肖", "田", "董", "潘", "袁", "蔡", "蒋", "余",
    "于", "杜", "叶", "程", "魏", "苏", "吕", "丁", "任", "卢",
    "姚", "沈", "钟", "姜", "崔", "谭", "陆", "范", "汪", "廖",
]

GIVEN_M_1 = [
    "伟", "磊", "洋", "杰", "涛", "明", "超", "强", "浩", "宇",
    "轩", "博", "泽", "铭", "锐", "航", "哲", "晨", "峰", "鑫",
    "凯", "瑞", "阳", "成", "健", "鹏", "辉", "帆", "宁", "翔",
]
GIVEN_M_2 = [
    "子轩", "浩然", "宇航", "天宇", "俊杰", "梓豪", "思远", "嘉诚",
    "明轩", "泽宇", "博文", "一鸣", "致远", "景行", "星宇", "晨曦",
    "嘉豪", "文博", "鸿宇", "彦博", "启航", "奕辰", "沐阳", "峻熙",
    "锦程", "书恒", "正豪", "志远", "泽洋", "昊天", "睿渊", "天佑",
    "旭尧", "皓轩", "承宇", "逸飞", "宏宇", "振宇", "冠宇", "柏然",
]

GIVEN_F_1 = [
    "娜", "敏", "静", "丽", "芳", "燕", "玲", "婷", "雪", "琳",
    "悦", "瑶", "晴", "怡", "涵", "萱", "琪", "馨", "雯", "洁",
    "颖", "彤", "露", "佳", "茜", "微", "萌", "菲", "蕾", "芸",
]
GIVEN_F_2 = [
    "欣怡", "雨桐", "梓涵", "诗涵", "思琪", "佳宁", "若曦", "语嫣",
    "梦瑶", "艺涵", "可馨", "婉清", "清妍", "知夏", "安琪", "嘉怡",
    "书瑶", "曼妮", "乐瑶", "初夏", "婧琪", "雅静", "诗琪", "心怡",
    "子萱", "雨欣", "若汐", "锦绣", "佳琪", "明月", "晨露", "依诺",
    "语桐", "舒雅", "星辰", "宛如", "静姝", "清欢", "念安", "婉仪",
]


@dataclass(frozen=True)
class CategorySpec:
    name: str                        # 2026 级大类名
    weight: float                    # 招生人数权重
    male_prob: float                 # 男生比例
    class_codes: tuple[str, ...]     # 入学 3 位号段（按班分配）
    majors_500: tuple[str, ...]      # 500 人集大二~大四分流专业
    majors_5000: tuple[str, ...]     # 5000 人集大二~大四分流专业
    major_weights_500: tuple[float, ...]
    major_weights_5000: tuple[float, ...]


# 仿照北京交通大学真实招生大类与分流专业（6~8 大类，500 集 12 专业 / 5000 集 18 专业）
CATEGORY_SPECS: tuple[CategorySpec, ...] = (
    CategorySpec(
        name="计算机类",
        weight=3.4,
        male_prob=0.70,
        class_codes=("281", "282", "301", "531", "532"),
        majors_500=("计算机科学与技术", "软件工程", "人工智能", "信息安全", "数据科学与大数据技术"),
        majors_5000=("计算机科学与技术", "软件工程", "人工智能", "信息安全", "数据科学与大数据技术"),
        major_weights_500=(1.4, 1.3, 1.0, 0.85, 0.9),
        major_weights_5000=(1.4, 1.3, 1.0, 0.85, 0.9),
    ),
    CategorySpec(
        name="电子信息类",
        weight=2.1,
        male_prob=0.68,
        class_codes=("211", "212", "213"),
        majors_500=("通信工程", "电气工程及其自动化"),
        majors_5000=("通信工程", "电气工程及其自动化", "电子科学与技术"),
        major_weights_500=(1.1, 1.0),
        major_weights_5000=(1.1, 1.0, 0.8),
    ),
    CategorySpec(
        name="自动化类",
        weight=1.9,
        male_prob=0.72,
        class_codes=("241", "242", "243"),
        majors_500=("轨道交通信号与控制", "自动化"),
        majors_5000=("轨道交通信号与控制", "自动化", "机器人工程"),
        major_weights_500=(1.0, 1.0),
        major_weights_5000=(1.0, 1.0, 0.85),
    ),
    CategorySpec(
        name="交通运输类",
        weight=1.4,
        male_prob=0.56,
        class_codes=("251", "252"),
        majors_500=("交通运输",),
        majors_5000=("交通运输", "交通工程"),
        major_weights_500=(1.0,),
        major_weights_5000=(1.2, 0.9),
    ),
    CategorySpec(
        name="土木类",
        weight=1.0,
        male_prob=0.74,
        class_codes=("231", "232"),
        majors_500=("铁道工程",),
        majors_5000=("铁道工程",),
        major_weights_500=(1.0,),
        major_weights_5000=(1.0,),
    ),
    CategorySpec(
        name="经济管理试验班",
        weight=1.2,
        male_prob=0.43,
        class_codes=("261", "262"),
        majors_500=("金融科技",),
        majors_5000=("经济学", "金融科技"),
        major_weights_500=(1.0,),
        major_weights_5000=(1.0, 1.0),
    ),
    # 以下 2 类仅在 5000 人全校规模启用，共凑齐 18 个真实专业
    CategorySpec(
        name="理科试验班",
        weight=0.8,
        male_prob=0.52,
        class_codes=("271", "272"),
        majors_500=(),
        majors_5000=("信息与计算科学",),
        major_weights_500=(),
        major_weights_5000=(1.0,),
    ),
    CategorySpec(
        name="法学",
        weight=0.6,
        male_prob=0.38,
        class_codes=("291",),
        majors_500=(),
        majors_5000=("法学",),
        major_weights_500=(),
        major_weights_5000=(1.0,),
    ),
)

# 四个在校年级（当前为 2026 秋季学期）：2026 大一、2025 大二、2024 大三、2023 大四
GRADES = [2026, 2025, 2024, 2023]
GRADE_RATIOS = [0.27, 0.26, 0.24, 0.23]

# 各年级跨大类转专业比例 & 退学/休学跳号比例（2026 级高度规律，越早届流动越大）
TRANSFER_PROB = {2026: 0.0, 2025: 0.07, 2024: 0.11, 2023: 0.15}
SERIAL_GAP_PROB = {2026: 0.02, 2025: 0.06, 2024: 0.10, 2023: 0.14}


def write_csv(path: Path, header: list[str], rows: list[tuple]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def analyze_graph(students: list[tuple], edges: list[tuple[str, str]]) -> dict:
    ids = [s[0] for s in students]
    adj: dict[str, set[str]] = {sid: set() for sid in ids}
    for u, v in edges:
        if u == v or u not in adj or v not in adj:
            continue
        adj[u].add(v)
        adj[v].add(u)

    visited: set[str] = set()
    comp_sizes: list[int] = []
    for sid in ids:
        if sid in visited:
            continue
        q = deque([sid])
        visited.add(sid)
        sz = 0
        while q:
            cur = q.popleft()
            sz += 1
            for nxt in adj[cur]:
                if nxt not in visited:
                    visited.add(nxt)
                    q.append(nxt)
        comp_sizes.append(sz)

    comp_sizes.sort(reverse=True)
    isolated = sorted([sid for sid in ids if len(adj[sid]) == 0])
    degrees = [len(adj[sid]) for sid in ids]
    top_deg = sorted(
        [(len(adj[sid]), sid) for sid in ids],
        key=lambda x: (-x[0], x[1]),
    )[:5]

    return {
        "students": len(ids),
        "edges": sum(degrees) // 2,
        "components": len(comp_sizes),
        "largest_component": comp_sizes[0] if comp_sizes else 0,
        "small_components": [c for c in comp_sizes[1:] if c > 1],
        "isolated_count": len(isolated),
        "isolated_sample": isolated[:6],
        "avg_degree": sum(degrees) / len(ids) if ids else 0.0,
        "max_degree": max(degrees) if degrees else 0,
        "top_degree": top_deg,
        "adj": adj,
    }


def generate_tiny() -> dict:
    """14 名学生、17 条无向边，手工可验证的黄金冒烟测试集。"""
    students = [
        ("S001", "张明", "M", "计算机科学与技术", 2024),
        ("S002", "李娜", "F", "计算机科学与技术", 2024),
        ("S003", "王涛", "M", "软件工程", 2024),
        ("S004", "赵敏", "F", "软件工程", 2023),
        ("S005", "刘洋", "M", "人工智能", 2023),
        ("S006", "陈静", "F", "人工智能", 2024),
        ("S007", "杨帆", "M", "信息安全", 2022),
        ("S008", "黄蕾", "F", "信息安全", 2023),
        ("S009", "周杰", "M", "数据科学与大数据技术", 2024),
        ("S010", "吴婷", "F", "数据科学与大数据技术", 2025),
        ("S011", "徐浩", "M", "通信工程", 2023),
        ("S012", "孙悦", "F", "通信工程", 2023),
        ("S013", "马超", "M", "电子科学与技术", 2024),
        ("S014", "林雪", "F", "信息与计算科学", 2025),
    ]
    edges = [
        ("S001", "S002"),
        ("S001", "S003"),
        ("S001", "S004"),
        ("S002", "S003"),
        ("S002", "S005"),
        ("S002", "S006"),
        ("S003", "S005"),
        ("S003", "S007"),
        ("S004", "S005"),
        ("S004", "S006"),
        ("S005", "S008"),
        ("S006", "S009"),
        ("S007", "S008"),
        ("S008", "S010"),
        ("S011", "S012"),
        ("S012", "S013"),
        ("S011", "S013"),
    ]
    write_csv(
        DATA_DIR / "students_tiny.csv",
        ["id", "name", "gender", "major", "grade"],
        students,
    )
    write_csv(DATA_DIR / "edges_tiny.csv", ["u_id", "v_id"], edges)
    stats = analyze_graph(students, edges)

    adj = stats["adj"]
    direct = adj["S001"]
    common: Counter[str] = Counter()
    for f in direct:
        for f2 in adj[f]:
            if f2 != "S001" and f2 not in direct:
                common[f2] += 1
    recs = sorted(common.items(), key=lambda kv: (-kv[1], kv[0]))
    stats["tiny_s001_friends"] = sorted(direct)
    stats["tiny_s001_2hop_recs"] = recs
    return stats


def make_random_name(rng: random.Random, gender: str) -> str:
    surname = rng.choice(SURNAMES)
    if gender == "M":
        given = rng.choice(GIVEN_M_1) if rng.random() < 0.28 else rng.choice(GIVEN_M_2)
    else:
        given = rng.choice(GIVEN_F_1) if rng.random() < 0.28 else rng.choice(GIVEN_F_2)
    return surname + given


def allocate_counts(total: int, weights: list[float]) -> list[int]:
    """按权重将 total 精确分配为整数列表，保证总和等于 total 且每项至少为 1。"""
    w_sum = sum(weights)
    raw = [total * w / w_sum for w in weights]
    counts = [max(1, int(x)) for x in raw]
    diff = total - sum(counts)
    # 按小数部分由大到小补齐或微调
    order = sorted(range(len(weights)), key=lambda i: raw[i] - int(raw[i]), reverse=(diff > 0))
    idx = 0
    while diff != 0:
        pos = order[idx % len(order)]
        if diff > 0:
            counts[pos] += 1
            diff -= 1
        elif counts[pos] > 1:
            counts[pos] -= 1
            diff += 1
        idx += 1
    return counts


def generate_synthetic(
    prefix: str,
    num_students: int,
    target_edges: int,
    is_large: bool,
    isolated_count: int,
    small_comp_sizes: list[int],
    seed: int,
) -> dict:
    rng = random.Random(seed)
    active_cats = [c for c in CATEGORY_SPECS if (c.majors_5000 if is_large else c.majors_500)]
    cat_weights = [c.weight for c in active_cats]

    # 汇总所有可选具体专业（供跨大类转专业使用）
    all_split_majors: list[str] = []
    major_order_map: dict[str, int] = {}
    for c in active_cats:
        major_order_map.setdefault(c.name, len(major_order_map))
        m_list = c.majors_5000 if is_large else c.majors_500
        for m in m_list:
            if m not in all_split_majors:
                all_split_majors.append(m)
            major_order_map.setdefault(m, len(major_order_map))

    grade_counts = allocate_counts(num_students, GRADE_RATIOS)
    forbidden_ids = {"25531322"}

    # 记录结构：(sid, name, gender, current_major, grade, orig_cat_name, orig_class_code, serial_num)
    records: list[dict] = []

    for grade, g_total in zip(GRADES, grade_counts):
        yy = grade % 100
        cat_counts = allocate_counts(g_total, cat_weights)
        gap_prob = SERIAL_GAP_PROB[grade]
        trans_prob = TRANSFER_PROB[grade]

        for cat, c_total in zip(active_cats, cat_counts):
            m_list = cat.majors_5000 if is_large else cat.majors_500
            m_weights = cat.major_weights_5000 if is_large else cat.major_weights_500

            # 1. 入学时按大类下的班级号段顺序编排连续学号
            # 500 人规模每个大类用 1~2 个号段，5000 人规模用全部号段，保证每班连号密度像真班花名册
            used_codes = cat.class_codes if is_large else cat.class_codes[: max(1, min(2, len(cat.class_codes)))]
            per_code_counts = allocate_counts(c_total, [1.0] * len(used_codes))

            enrolled: list[dict] = []
            for code, n_in_code in zip(used_codes, per_code_counts):
                serial = 1
                for _ in range(n_in_code):
                    # 模拟少量休学/未报到跳号（2026 级极少，2023 级略多）
                    if serial > 1 and rng.random() < gap_prob:
                        serial += rng.randint(1, 2)
                    sid = f"{yy:02d}{code}{serial:03d}"
                    while sid in forbidden_ids:
                        serial += 1
                        sid = f"{yy:02d}{code}{serial:03d}"
                    forbidden_ids.add(sid)

                    gender = "M" if rng.random() < cat.male_prob else "F"
                    name = make_random_name(rng, gender)
                    enrolled.append({
                        "id": sid,
                        "name": name,
                        "gender": gender,
                        "grade": grade,
                        "orig_cat": cat.name,
                        "orig_class": f"{yy:02d}{code}",
                        "serial": serial,
                        "major": cat.name,  # 默认大类名（2026 级保持大类）
                    })
                    serial += 1

            # 2. 2025/2024/2023 级：大类分流 + 跨大类转专业
            if grade != 2026:
                if len(m_list) == 1:
                    for rec in enrolled:
                        rec["major"] = m_list[0]
                else:
                    # 局部成片分流（宿舍/同班倾向选相近专业）+ 个人自主选择混合，形成“局部连号 + 断号”
                    idx = 0
                    while idx < len(enrolled):
                        chosen_major = rng.choices(m_list, weights=m_weights, k=1)[0]
                        # 大二刚分流成片略明显，大三大四更分散
                        max_run = 4 if grade == 2025 else (3 if grade == 2024 else 2)
                        run_len = rng.randint(1, max_run)
                        for rec in enrolled[idx : idx + run_len]:
                            if rng.random() < 0.78:
                                rec["major"] = chosen_major
                            else:
                                rec["major"] = rng.choices(m_list, weights=m_weights, k=1)[0]
                        idx += run_len

                # 跨大类转专业：保留原入学学号，major 改为其他大类的热门专业
                other_majors = [m for m in all_split_majors if m not in m_list]
                if other_majors and trans_prob > 0:
                    for rec in enrolled:
                        if rng.random() < trans_prob:
                            rec["major"] = rng.choice(other_majors)

            records.extend(enrolled)

    # 按 年级(2026->2023) + 专业聚类 + 学号升序 排列，像真实教务花名册！
    records.sort(
        key=lambda r: (
            -r["grade"],
            major_order_map.get(r["major"], 999),
            r["id"],
        )
    )

    students = [(r["id"], r["name"], r["gender"], r["major"], r["grade"]) for r in records]

    # 从全校不同年级/专业随机挑选孤立点与小连通分量成员
    all_idx = list(range(len(records)))
    rng.shuffle(all_idx)
    cursor = 0
    isolated_idx = set(all_idx[cursor : cursor + isolated_count])
    cursor += isolated_count

    small_groups: list[list[int]] = []
    for sz in small_comp_sizes:
        small_groups.append(all_idx[cursor : cursor + sz])
        cursor += sz

    main_nodes = all_idx[cursor:]

    edge_set: set[tuple[int, int]] = set()

    def add_edge(u: int, v: int) -> bool:
        if u == v:
            return False
        a, b = (u, v) if u < v else (v, u)
        if (a, b) in edge_set:
            return False
        edge_set.add((a, b))
        return True

    # 1. 小连通分量
    for group in small_groups:
        sz = len(group)
        for i in range(sz):
            add_edge(group[i], group[(i + 1) % sz])
        if sz >= 4:
            add_edge(group[0], group[2])

    # 2. 对主网络按校园真实社交圈建桶
    by_grade_class: dict[tuple[int, str], list[int]] = defaultdict(list)
    by_grade_major: dict[tuple[int, str], list[int]] = defaultdict(list)
    by_grade_orig_cat: dict[tuple[int, str], list[int]] = defaultdict(list)
    by_major: dict[str, list[int]] = defaultdict(list)
    by_grade: dict[int, list[int]] = defaultdict(list)

    for u in main_nodes:
        r = records[u]
        by_grade_class[(r["grade"], r["orig_class"])].append(u)
        by_grade_major[(r["grade"], r["major"])].append(u)
        by_grade_orig_cat[(r["grade"], r["orig_cat"])].append(u)
        by_major[r["major"]].append(u)
        by_grade[r["grade"]].append(u)

    # 2a. 保证主网络 100% 连通（每个同届同专业内部先连随机生成树，再跨专业桥接）
    group_reps: list[int] = []
    for _, nodes in by_grade_major.items():
        if not nodes:
            continue
        shuf = nodes[:]
        rng.shuffle(shuf)
        for i in range(1, len(shuf)):
            add_edge(shuf[i], shuf[rng.randrange(i)])
        group_reps.append(shuf[0])
    for i in range(1, len(group_reps)):
        add_edge(group_reps[i], group_reps[rng.randrange(i)])

    # 2b. 校园社团骨干 / 学生会 Hub（大二大三占比更高）
    hub_pool = [u for u in main_nodes if records[u]["grade"] in (2025, 2024, 2023)]
    hub_count = max(6, len(main_nodes) // 55)
    hubs = rng.sample(hub_pool, min(hub_count, len(hub_pool)))
    base_avg = max(8, (target_edges * 2) // len(main_nodes))
    for h in hubs:
        hr = records[h]
        extra = int(rng.uniform(1.8, 4.0) * base_avg)
        for _ in range(extra):
            p = rng.random()
            if p < 0.40 and len(by_grade_major[(hr["grade"], hr["major"])]) > 1:
                v = rng.choice(by_grade_major[(hr["grade"], hr["major"])])
            elif p < 0.65 and len(by_major[hr["major"]]) > 1:
                v = rng.choice(by_major[hr["major"]])
            else:
                v = rng.choice(main_nodes)
            add_edge(h, v)

    # 2c. 补齐剩余边：2026 级强同班/同号段聚类；2025-2023 级兼顾现专业、大一老同学、学长学姐与社团
    attempts = 0
    max_attempts = target_edges * 30
    while len(edge_set) < target_edges and attempts < max_attempts:
        attempts += 1
        u = rng.choice(main_nodes)
        ru = records[u]
        g = ru["grade"]
        p = rng.random()

        if g == 2026:
            # 大一刚入学：主要认识同班同学（68%）+ 同大类同届（20%）+ 社团/学长（12%）
            if p < 0.68 and len(by_grade_class[(g, ru["orig_class"])]) > 1:
                v = rng.choice(by_grade_class[(g, ru["orig_class"])])
            elif p < 0.88 and len(by_grade_orig_cat[(g, ru["orig_cat"])]) > 1:
                v = rng.choice(by_grade_orig_cat[(g, ru["orig_cat"])])
            else:
                v = rng.choice(main_nodes)
        else:
            # 大二~大四：同届现专业（44%）+ 大一原大类老同学（22%）+ 同专业跨届（18%）+ 全校社团（16%）
            if p < 0.44 and len(by_grade_major[(g, ru["major"])]) > 1:
                v = rng.choice(by_grade_major[(g, ru["major"])])
            elif p < 0.66 and len(by_grade_orig_cat[(g, ru["orig_cat"])]) > 1:
                v = rng.choice(by_grade_orig_cat[(g, ru["orig_cat"])])
            elif p < 0.84 and len(by_major[ru["major"]]) > 1:
                v = rng.choice(by_major[ru["major"]])
            else:
                v = rng.choice(main_nodes)
        add_edge(u, v)

    # 边表按端点学号轻度整理后输出（可读性好，不杂乱）
    edges_out = sorted(
        (students[u][0], students[v][0]) if students[u][0] < students[v][0]
        else (students[v][0], students[u][0])
        for (u, v) in edge_set
    )

    write_csv(
        DATA_DIR / f"students_{prefix}.csv",
        ["id", "name", "gender", "major", "grade"],
        students,
    )
    write_csv(DATA_DIR / f"edges_{prefix}.csv", ["u_id", "v_id"], edges_out)
    _ = isolated_idx
    return analyze_graph(students, edges_out)


def print_summary(name: str, stats: dict) -> None:
    print(f"=== Dataset: {name} ===")
    print(f"  Students          : {stats['students']}")
    print(f"  Undirected Edges  : {stats['edges']}")
    print(f"  Avg / Max Degree  : {stats['avg_degree']:.2f} / {stats['max_degree']}")
    print(f"  Components        : {stats['components']}")
    print(f"  Largest Component : {stats['largest_component']}")
    print(f"  Small Comps (>1)  : {stats['small_components']}")
    print(f"  Isolated Nodes    : {stats['isolated_count']} (sample: {stats['isolated_sample']})")
    print(f"  Top-5 Degree      : {stats['top_degree']}")
    if "tiny_s001_2hop_recs" in stats:
        print(f"  [tiny] S001 1-hop : {stats['tiny_s001_friends']}")
        print(f"  [tiny] S001 2-hop : {stats['tiny_s001_2hop_recs']}")


def main() -> None:
    os.makedirs(DATA_DIR, exist_ok=True)

    s_tiny = generate_tiny()
    s_500 = generate_synthetic(
        prefix="500",
        num_students=500,
        target_edges=3800,
        is_large=False,
        isolated_count=6,
        small_comp_sizes=[4, 3, 2],
        seed=20261218,
    )
    s_5000 = generate_synthetic(
        prefix="5000",
        num_students=5000,
        target_edges=40000,
        is_large=True,
        isolated_count=20,
        small_comp_sizes=[5, 4, 3, 2],
        seed=20269918,
    )

    print_summary("tiny", s_tiny)
    print_summary("500", s_500)
    print_summary("5000", s_5000)


if __name__ == "__main__":
    main()
