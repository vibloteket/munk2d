# SCRIPT_JDOC: Collect the frozen paired #64 whole-step screen and #52 bundle.
from profile import root, run
import hashlib, json, math, platform, subprocess
from pathlib import Path

D = Path(__file__).parent
sha = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
pin = "e35863e6356332a43ad69be355c1a8c6eca1c8a4"
source = {
    "reference": {"revision": pin},
    "candidate": {"revision": pin + " + quad.patch " + sha(D / "quad.patch")},
}
doc = dict(
    report_schema=1,
    protocol="64 scalar screen; local validation only, strict #42 fails on both; setup not collected (zero placeholder)",
    tier="archived",
    exploratory=True,
    threshold_pct=2,
    source=source,
    environment=dict(
        platform=platform.platform(),
        cpu=4,
        host=subprocess.check_output(["lscpu"], text=True),
        gcc=subprocess.check_output(["gcc", "--version"], text=True),
    ),
    cells=[],
    order=[],
)
scenes = {
    "Pile": ["5", "32"],
    "Heavy": ["2", "32"],
    "Rotor": ["3", "32"],
    "Sandbox": ["4", "32"],
    "Level": ["0", "4"],
}
arms = {"reference": "master", "candidate": "quad"}
for side, arm in arms.items():
    p = root / arm
    source[side]["checksums"] = {
        str(f.relative_to(p)): sha(f)
        for f in [*p.glob("*.csv"), *p.glob("checks/*"), p / "plain"]
    }
for name, args in scenes.items():
    rows = [
        dict(
            name=name,
            profile=window,
            frames=frames,
            group="native-application",
            size=108 if name == "Pile" else int(args[1]),
            mode="scalar",
            paired=True,
            work="matched",
        )
        for window, frames in zip(
            ["startup", "sustained", "disturbance" if name != "Pile" else "late"],
            [240, 120, 120],
        )
    ]
    for side, arm in arms.items():
        check, heap = run(arm + "/heap", args)
        for _ in range(2):
            assert run(arm + "/verify", args) == (check, [])
        for row, v, h in zip(rows, check, heap, strict=True):
            peak, calls = map(int, h.split())
            row[side] = dict(
                status="collected",
                quality="pass",
                validation=json.loads(v),
                peak=peak,
                calls=calls,
                activity="scalar, 1 caller, no helpers",
                expected=16,
                samples=[],
                metrics=dict(
                    frame_count=16 * row["frames"],
                    wall_us_per_frame=[],
                    p99_frame_us=[],
                ),
            )
    for r in rows:
        assert r["reference"]["validation"] == r["candidate"]["validation"]
    doc["cells"].extend(rows)
for name, args in scenes.items():
    for arm in arms.values():
        run(arm + "/plain", args)
    for i in range(1, 17):
        for side in list(arms)[:: 1 if i % 2 else -1]:
            doc["order"].append([name, i, side])
            out, err = run(arms[side] + "/plain", args)
            assert not err
            for row, line in zip(
                [r for r in doc["cells"] if r["name"] == name], out, strict=True
            ):
                cpu, *wall = map(int, line.split())
                n = row["frames"]
                assert len(wall) == n and min(wall) > 0
                a = row[side]
                a["samples"].append(
                    dict(index=i, batch=1, run=cpu * 1e-9, setup=0, wall_ns=wall)
                )
                a["metrics"]["wall_us_per_frame"].append(sum(wall) / n / 1000)
                a["metrics"]["p99_frame_us"].append(
                    sorted(wall)[math.ceil(0.99 * n) - 1] / 1000
                )
(root / "screen.json").write_text(json.dumps(doc, separators=(",", ":")) + "\n")
