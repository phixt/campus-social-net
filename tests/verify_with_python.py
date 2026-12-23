#!/usr/bin/env python3
"""成员 B 的全自动对拍脚本（仅用 Python 标准库）。

用法：
    python tests/verify_with_python.py --cli build/social_cli.exe

它通过 social_cli 的 --cmd ... --json / --batch 接口取回结果，
再用 Python 自己从 CSV 算出的 BFS/集合真值逐项比对。
"""
from __future__ import annotations

import argparse
import csv
import json
import os
import random
import subprocess
import sys
import tempfile


class CheckFail(Exception):
    pass


def check(cond, msg):
    if not cond:
        raise CheckFail(msg)


def load_dataset(root, tag):
    sp = os.path.join(root, "data", "students_%s.csv" % tag)
    ep = os.path.join(root, "data", "edges_%s.csv" % tag)
    with open(sp, encoding="utf-8", newline="") as f:
        ids = [row["id"] for row in csv.DictReader(f)]
    adj = {i: set() for i in ids}
    with open(ep, encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            u, v = row["u_id"], row["v_id"]
            if u == v or u not in adj or v not in adj:
                continue
            adj[u].add(v)
            adj[v].add(u)
    return ids, adj


def ref_components(ids, adj):
    seen = set()
    sizes = []
    for s in ids:
        if s in seen:
            continue
        stack = [s]
        seen.add(s)
        c = 0
        while stack:
            u = stack.pop()
            c += 1
            for v in adj[u]:
                if v not in seen:
                    seen.add(v)
                    stack.append(v)
        sizes.append(c)
    sizes.sort(reverse=True)
    iso = sorted(i for i in ids if not adj[i])
    return {
        "component_count": len(sizes),
        "isolated_count": len(iso),
        "largest_component": sizes[0] if sizes else 0,
        "component_sizes": sizes,
        "isolated_students": iso,
    }


def ref_dist(adj, src):
    """BFS 单源最短路：返回 {节点: 跳数}。"""
    from collections import deque
    d = {src: 0}
    q = deque([src])
    while q:
        u = q.popleft()
        for v in adj[u]:
            if v not in d:
                d[v] = d[u] + 1
                q.append(v)
    return d


def ref_second(adj, sid):
    d = ref_dist(adj, sid)
    return sorted(x for x, dd in d.items() if dd == 2)


def ref_ego(adj, center, hops):
    d = ref_dist(adj, center)
    nodes = {x for x, dd in d.items() if dd <= hops}
    edges = set()
    for u in nodes:
        for v in adj[u]:
            if v in nodes and u < v:
                edges.add((u, v))
    return nodes, edges


class Cli:
    def __init__(self, cli, root):
        self.cli = cli
        self.root = root

    def _base(self, tag):
        return ["--students", os.path.join(self.root, "data", "students_%s.csv" % tag),
                "--edges", os.path.join(self.root, "data", "edges_%s.csv" % tag)]

    def query(self, tag, cmd, *args):
        argv = [self.cli] + self._base(tag) + ["--cmd", cmd] + [str(a) for a in args] + ["--json"]
        p = subprocess.run(argv, capture_output=True, text=True, encoding="utf-8", errors="replace")
        if p.returncode != 0:
            raise CheckFail("command failed rc=%d: %s\nstderr=%s" % (p.returncode, " ".join(argv), p.stderr[:500]))
        out = p.stdout.strip()
        try:
            return json.loads(out)
        except Exception as e:
            raise CheckFail("invalid json for %s: %r (%s)" % (" ".join(argv), out[:300], e))

    def batch(self, tag, lines):
        fd, path = tempfile.mkstemp(suffix=".txt", prefix="b_verify_")
        try:
            with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as f:
                f.write("\n".join(lines) + "\n")
            argv = [self.cli] + self._base(tag) + ["--batch", path, "--json"]
            p = subprocess.run(argv, capture_output=True, text=True, encoding="utf-8", errors="replace")
            if p.returncode != 0:
                raise CheckFail("batch failed rc=%d: %s" % (p.returncode, p.stderr[:500]))
            outs = [json.loads(x) for x in p.stdout.splitlines() if x.strip()]
            if len(outs) != len(lines):
                raise CheckFail("batch output lines %d != commands %d" % (len(outs), len(lines)))
            return outs
        finally:
            try: os.unlink(path)
            except OSError: pass


CONTRACT_TRUTH = {
    "tiny": {"component_count": 3, "isolated_count": 1, "largest_component": 10,
             "component_sizes": [10, 3, 1], "isolated_students": ["S014"]},
    "500": {"component_count": 10, "isolated_count": 6, "largest_component": 485,
            "component_sizes": [485, 4, 3, 2, 1, 1, 1, 1, 1, 1]},
    "5000": {"component_count": 25, "isolated_count": 20, "largest_component": 4966,
             "component_sizes": [4966, 5, 4, 3, 2] + [1] * 20},
}


def check_components(cli, root, tag):
    ids, adj = load_dataset(root, tag)
    want = ref_components(ids, adj)
    got = cli.query(tag, "components")
    check(got == want, "%s components != python truth" % tag)
    got_bfs = cli.query(tag, "components-bfs")
    check(got_bfs == want, "%s components-bfs != python truth" % tag)
    chk = cli.query(tag, "components-check")
    check(chk.get("equal") is True, "%s components-check equal != true" % tag)
    check(chk.get("dsu") == want and chk.get("bfs") == want, "%s components-check payload" % tag)
    t = CONTRACT_TRUTH[tag]
    for k, v in t.items():
        check(want[k] == v, "%s contract mismatch %s: %r vs %r" % (tag, k, want[k], v))
    check(sum(want["component_sizes"]) == len(ids), "%s sizes sum" % tag)
    print("  [OK] %s components: cc=%d largest=%d iso=%d" % (tag, want["component_count"], want["largest_component"], want["isolated_count"]))


def check_tiny_golden(cli, root):
    ids, adj = load_dataset(root, "tiny")
    r = cli.query("tiny", "friends", "S001")
    check([x["id"] for x in r["friends"]] == ["S002", "S003", "S004"], "tiny S001 friends")
    r = cli.query("tiny", "second", "S001")
    check([x["id"] for x in r["second_degree"]] == ["S005", "S006", "S007"], "tiny S001 second")
    r = cli.query("tiny", "path", "S001", "S010")
    check(r["reachable"] == 1 and r["hops"] == 4 and r["node_count"] == 5, "tiny S001->S010")
    check(r["path"][0] == "S001" and r["path"][-1] == "S010", "tiny path endpoint")
    check(all(r["path"][i + 1] in adj[r["path"][i]] for i in range(len(r["path"]) - 1)), "tiny path edges")
    r = cli.query("tiny", "path", "S001", "S011")
    check(r["reachable"] == 0 and r["hops"] == -1 and r["node_count"] == 0, "tiny S001->S011 unreachable")
    r = cli.query("tiny", "path", "S001", "S001")
    check(r["reachable"] == 1 and r["hops"] == 0 and r["node_count"] == 1, "tiny S001->S001")
    st = cli.query("tiny", "stats")
    check(st == {"students": 14, "edges": 17}, "tiny stats 14/17 got %r" % st)
    print("  [OK] tiny golden friends/second/path/stats")


def check_friends_second(cli, root):
    rng = random.Random(20241217)
    plans = {"tiny": None, "500": 20, "5000": 15}
    for tag, n in plans.items():
        ids, adj = load_dataset(root, tag)
        sample = ids if n is None else rng.sample(ids, n)
        lines = []
        for s in sample:
            lines.append("friends %s" % s)
            lines.append("second %s" % s)
        outs = cli.batch(tag, lines)
        for i, s in enumerate(sample):
            fr = outs[2 * i]
            se = outs[2 * i + 1]
            wf = sorted(adj[s])
            ws = ref_second(adj, s)
            check([x["id"] for x in fr["friends"]] == wf and fr["count"] == len(wf), "%s friends %s" % (tag, s))
            check([x["id"] for x in se["second_degree"]] == ws and se["count"] == len(ws), "%s second %s" % (tag, s))
        print("  [OK] %s friends/second: %d students" % (tag, len(sample)))


def check_paths(cli, root):
    rng = random.Random(13579)
    for tag, n in (("tiny", None), ("500", 40), ("5000", 25)):
        ids, adj = load_dataset(root, tag)
        if n is None:
            pairs = [(a, b) for a in ids for b in ids]
        else:
            pairs = [(rng.choice(ids), rng.choice(ids)) for _ in range(n)]
            pairs += [(a, a) for a in rng.sample(ids, min(3, len(ids)))]
        outs = cli.batch(tag, ["path %s %s" % p for p in pairs])
        for (a, b), r in zip(pairs, outs):
            d = ref_dist(adj, a)
            want = d.get(b, -1)
            check(r["reachable"] == (1 if want >= 0 else 0), "%s %s->%s reachable" % (tag, a, b))
            check(r["hops"] == want, "%s %s->%s hops %r vs %r" % (tag, a, b, r["hops"], want))
            if want >= 0:
                p = r["path"]
                check(len(p) == want + 1 and r["node_count"] == want + 1, "%s %s->%s path len" % (tag, a, b))
                check(p[0] == a and p[-1] == b, "%s %s->%s path ends" % (tag, a, b))
                check(all(p[i + 1] in adj[p[i]] for i in range(len(p) - 1)), "%s %s->%s path not connected" % (tag, a, b))
                check(r["trace_count"] >= want + 1, "%s %s->%s trace_count" % (tag, a, b))
            else:
                check(r["node_count"] == 0 and r["path"] == [], "%s %s->%s unreachable fields" % (tag, a, b))
        print("  [OK] %s shortest paths: %d pairs" % (tag, len(pairs)))


def check_ego(cli, root):
    cases = {"tiny": [("S001", 1), ("S001", 2)], "500": [], "5000": []}
    rng = random.Random(24680)
    for tag in ("500", "5000"):
        ids, _adj = load_dataset(root, tag)
        for c in rng.sample(ids, 2):
            cases[tag].append((c, rng.choice([1, 2])))
    for tag, cs in cases.items():
        if not cs: continue
        ids, adj = load_dataset(root, tag)
        for c, h in cs:
            r = cli.query(tag, "ego", c, h)
            nodes, edges = ref_ego(adj, c, h)
            got_nodes = {x["id"] for x in r["nodes"]}
            got_edges = {tuple(sorted(e)) for e in r["edges"]}
            want_edges = {tuple(sorted(e)) for e in edges}
            check(got_nodes == nodes, "%s ego nodes %s h=%d" % (tag, c, h))
            check(got_edges == want_edges, "%s ego edges %s h=%d" % (tag, c, h))
            check(r["node_count"] == len(nodes) and r["edge_count"] == len(edges), "%s ego counts" % tag)
    print("  [OK] ego graph samples")


def check_dirty_rebuild(cli, root):
    ids, adj = load_dataset(root, "tiny")
    adj2 = {k: set(v) for k, v in adj.items()}
    adj2["S006"].remove("S009"); adj2["S009"].remove("S006")
    want_after = ref_components(ids, adj2)
    outs = cli.batch("tiny", ["components", "remove-edge S006 S009", "components", "add-edge S006 S009", "components", "remove-student S010", "components", "components-bfs", "add-student S010 X M X 2024"])
    check(outs[0]["component_count"] == 3, "before remove cc==3")
    check(outs[2] == want_after, "after remove-edge != python truth: %r vs %r" % (outs[2], want_after))
    check(outs[4]["component_count"] == 3, "after add-edge restore cc==3")
    adj3 = {k: set(v) for k, v in adj.items() if k != "S010"}
    for k in list(adj3): adj3[k].discard("S010")
    want_rm = ref_components([i for i in ids if i != "S010"], adj3)
    check(outs[6] == want_rm, "after remove-student != python truth")
    check(outs[7] == want_rm, "after remove-student bfs != dsu")
    print("  [OK] dsu_dirty lazy rebuild after remove-edge/remove-student")


def check_optional(cli, root):
    ids, adj = load_dataset(root, "tiny")
    a = cli.query("tiny", "broadcast", "S001", "3", "0.6", "42")
    b = cli.query("tiny", "broadcast", "S001", "3", "0.6", "42")
    check(a == b, "broadcast same seed is reproducible")
    check(all(s["kind"] == 3 and 1 <= s["depth"] <= 3 for s in a["steps"]), "broadcast trace kinds/deps")
    check(all(s["to"] in adj[s["from"]] for s in a["steps"]), "broadcast edges follow adjacency")
    z = cli.query("tiny", "broadcast", "S001", "3", "0", "7")
    check(z["spread_count"] == 0, "broadcast prob 0 spreads none")
    one = cli.query("tiny", "broadcast", "S001", "3", "1", "7")
    check(one["spread_count"] > 0, "broadcast prob 1 spreads")
    c = cli.query("tiny", "communities", "15")
    check(c["count"] == len(ids) and c["community_count"] > 0, "communities count fields")
    cids = {x["student_id"] for x in c["items"]}
    check(cids == set(ids), "communities cover every student")
    check(all(0 <= x["community_id"] < c["community_count"] for x in c["items"]), "community ids in range")
    check(len({x["community_id"] for x in c["items"]}) == c["community_count"], "community ids all used")

    # 检验 500/5000 大规模数据集的 LPA 社群划分未坍缩进单一社群，且重复调用结果确定
    for tag, max_ratio in (("500", 0.50), ("5000", 0.50)):
        t_ids, _ = load_dataset(root, tag)
        c1 = cli.query(tag, "communities", "20")
        c2 = cli.query(tag, "communities", "20")
        check(c1 == c2, "%s communities must be deterministic" % tag)
        check(c1["count"] == len(t_ids), "%s communities count" % tag)
        counts = {}
        for item in c1["items"]:
            cid = item["community_id"]
            check(0 <= cid < c1["community_count"], "%s community id range" % tag)
            counts[cid] = counts.get(cid, 0) + 1
        check(len(counts) == c1["community_count"], "%s community ids contiguous" % tag)
        largest_comm = max(counts.values())
        ratio = largest_comm / len(t_ids)
        check(ratio < max_ratio, "%s LPA collapsed: largest community %d/%d (%.1f%%)" % (tag, largest_comm, len(t_ids), ratio * 100.0))
        check(c1["community_count"] > CONTRACT_TRUTH[tag]["component_count"], "%s LPA should split giant component" % tag)
    print("  [OK] optional broadcast + communities sanity & non-collapse")


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception:
        pass
    ap = argparse.ArgumentParser()
    ap.add_argument("--cli", default=None)
    ap.add_argument("--root", default=None)
    args = ap.parse_args()
    root = os.path.abspath(args.root or os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    cli = args.cli
    if not cli:
        for cand in ["build/social_cli.exe", "build/social_cli", "build/Release/social_cli.exe", "social_cli.exe"]:
            p = os.path.join(root, cand)
            if os.path.exists(p):
                cli = p
                break
    if not cli or not os.path.exists(cli):
        print("FAIL: social_cli not found; pass --cli PATH")
        return 2
    c = Cli(cli, root)
    steps = [check_tiny_golden, check_components, check_friends_second, check_paths, check_ego, check_dirty_rebuild, check_optional]
    try:
        print("[verify_with_python] cli = %s" % cli)
        for fn in steps:
            if fn is check_components:
                for tag in ("tiny", "500", "5000"): check_components(c, root, tag)
            else:
                fn(c, root)
    except CheckFail as e:
        print("FAIL:", e)
        return 1
    print("[verify_with_python] ALL PASSED")
    return 0


if __name__ == "__main__":
    sys.exit(main())
