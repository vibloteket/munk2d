# SCRIPT_JDOC: Recompute #64 stack attribution and paired admission from retained data.
import collections, json, math, re, sys
from pathlib import Path
from statistics import median


def phase(s):
    def at(file, lo, hi):
        return any(lo <= int(k) <= hi for k in re.findall(file + r":(\d+)", s))

    if s.startswith("??"):
        return "unknown"
    if (
        "fixtures.h:" in s
        or at("spaceV84.h", 1542, 1543)
        or "finish59 " in s
        or at("cpSpaceStep.c", 275, 297)
        or at("cpSpaceStep.c", 508, 522)
        or "land " in s
    ):
        return "dispatch"
    if (
        "cpCollision.c:" in s
        or "cpCheckPointGreater " in s
        or "query168 " in s
        or "shapes.h:" in s
        and "orient " not in s
        or "projection.h:" in s
        or "plane " in s
        or "domain21 " in s
    ):
        return "geometry"
    if (
        "CacheData " in s
        or "cpShapeCacheBB " in s
        or "cpShapeUpdateFunc " in s
        or "orient " in s
        or at("one196.h", 38, 43)
        or at("spaceV84.h", 1722, 1727)
    ):
        return "transform"
    if (
        "cpBBTree.c:" in s
        or "QueryReject" in s
        or at("cpSpaceStep.c", 257, 260)
        or "eligible72 " in s
        or "ordinaryScan " in s
        or "stage168 " in s
        and not "save168 " in s
    ):
        return "scan"
    if re.search(
        "cpArbiterApplyImpulse|applyImpulse |solveBlock |packetPair |integrate54 ", s
    ):
        return "solve"
    if re.search(
        "prepare54 |deliver54 |visit59 |consume168 |save168 |pair54 |write29 |cpArbiter|cpSpaceCollideShapes |cpSpaceArbiter|arbiterSet|cpHashSet",
        s,
    ):
        return "prep"
    return "other"


def pct(a, b):
    return 100 * (b / a - 1)


def stats(sample, n):
    v = sample["wall_ns"]
    assert len(v) == n and min(v) > 0
    return sum(v), sample["run"], sorted(v)[math.ceil(0.99 * n) - 1]


def main(root):
    print(
        "| Control | Window | Samples | Probe Δ wall % | Transform | Scan | Geometry | Prep | Dispatch | Solve | Other | Unknown |"
    )
    print("|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
    for name, rows in json.loads((root / "profiles.json").read_text()).items():
        for i, row in enumerate(rows):
            c = collections.Counter()
            for s, n in row["stacks"].items():
                c[phase(s)] += n
            win = (
                "all"
                if len(rows) == 1
                else [
                    "startup",
                    "sustained",
                    "late" if name == "Pile" else "disturbance",
                ][i]
            )
            print(
                f"| {name} | {win} | {c.total()} | {median(map(pct, row['plain'], row['sampled'])):+.1f} |",
                " ".join(
                    f"{100 * c[k] / c.total():.1f} |"
                    for k in "transform scan geometry prep dispatch solve other unknown".split()
                ),
            )
    doc = json.loads((root / "screen.json").read_text())
    assert len(doc["cells"]) == 15
    print(
        "\n| Scene | Window | Wall % | CPU % | Exploratory p99 % | Wall wins | Peak B | Step allocs | Miss |"
    )
    print("|---|---|---:|---:|---:|---:|---:|---:|---|")
    stop = False
    for r in doc["cells"]:
        a, b = r["reference"], r["candidate"]
        n = r["frames"]
        assert a["validation"] == b["validation"]
        ratios = []
        for i, (x, y) in enumerate(zip(a["samples"], b["samples"], strict=True), 1):
            assert x["index"] == y["index"] == i
            ratios.append(list(map(pct, stats(x, n), stats(y, n))))
        assert len(ratios) == 16
        w, c, t = map(median, zip(*ratios))
        wins = sum(q[0] < 0 for q in ratios)
        miss = []
        if (
            r["name"] in ("Pile", "Heavy")
            and r["profile"] == "sustained"
            and (w > -3 or c > -3 or wins < 13)
        ):
            miss.append("target")
        if w > 2:
            miss.append("wall")
        if c > 2:
            miss.append("CPU")
        if t > 5:
            miss.append("p99")
        if b["peak"] > a["peak"] or b["calls"] > a["calls"]:
            miss.append("heap")
        stop |= bool(miss)
        print(
            f"| {r['name']} | {r['profile']} | {w:+.2f} | {c:+.2f} | {t:+.2f} | {wins} | {b['peak']} | {b['calls']} | {', '.join(miss) or '—'} |"
        )
    print("\nDecision:", "STOP" if stop else "eligible for wider investigation")


if __name__ == "__main__":
    main(Path(sys.argv[1]))
