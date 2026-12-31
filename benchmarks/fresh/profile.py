# SCRIPT_JDOC: Collect paired sampled/plain runs, retaining inclusive DWARF stacks.
import collections, json, statistics, subprocess, tempfile, pathlib, hashlib

P = pathlib.Path
root = P("build/64").resolve()


def run(exe, args, cwd=None):
    p = subprocess.run(
        ["taskset", "-c", "4", root / exe, *args],
        text=True,
        capture_output=True,
        check=True,
        cwd=cwd,
    )
    return p.stdout.splitlines(), p.stderr.splitlines()


def symbols(exe, pcs):
    lines = subprocess.check_output(
        ["addr2line", "-afis", "-e", root / exe],
        input="\n".join(sorted(pcs)) + "\n",
        text=True,
    )
    result = {}
    for line in lines.splitlines():
        if line.startswith("0x"):
            stack = result[format(int(line, 16), "x")] = []
        else:
            stack.append(line.split(" (discriminator")[0])
    return result


def collect(key, args, n, experimental):
    def exe(mode):
        return f"issue56/{mode}/time-U-opt-256" if experimental else "master/" + mode

    if experimental:
        with tempfile.TemporaryDirectory() as d:
            q, _ = run("issue56/plain/panel-U-opt-256", args, d)
            check = [line.split()[:15] for line in q[1:]]
            work = [
                q[0],
                hashlib.sha256(str(check).encode()).hexdigest(),
                [sum(map(int, col)) for col in list(zip(*check))[2:14]],
                sorted(set(x[-1] for x in check)),
            ]
    else:
        work = run(exe("verify"), args)[0]
        assert work == run(exe("verify"), args)[0]
    rows = [
        dict(work=work, plain=[], sampled=[], pcs=collections.Counter())
        for _ in range(1 if experimental else 3)
    ]
    for i in range(n):
        for mode in ["plain", "sampled"] if i % 2 == 0 else ["sampled", "plain"]:
            out, err = run(exe(mode), args)
            if experimental:
                assert [line.split()[:15] for line in out[1:]] == check
                rows[0][mode].append(sum(int(line.split()[-1]) for line in out[1:]))
            else:
                for r, line in zip(rows, out, strict=True):
                    r[mode].append(sum(map(int, line.split()[1:])))
            for line in err:
                j, pc = line.split()
                rows[int(j) - 1]["pcs"][pc] += 1
    syms = symbols(exe("sampled"), set().union(*(r["pcs"] for r in rows)))
    for i, r in enumerate(rows):
        hist = collections.Counter()
        for pc, count in r.pop("pcs").items():
            hist[" ".join(syms[pc])] += count
        r["stacks"] = dict(hist.most_common())
        print(
            key,
            i,
            hist.total(),
            round(
                statistics.median(b / a for a, b in zip(r["plain"], r["sampled"])), 3
            ),
            flush=True,
        )
    return rows


if __name__ == "__main__":
    data = {}
    for name, args, n in [
        ("P", ["P"], 6),
        ("C", ["C"], 16),
        ("B", ["B"], 100),
        ("Pile", ["5", "32"], 6),
        ("Heavy", ["2", "32"], 5),
        ("Sandbox", ["4", "32"], 50),
        ("Rotor", ["3", "32"], 30),
        ("Level", ["0", "4"], 100),
    ]:
        data[name] = collect(name, args, n, len(args) == 1)
        (root / "profiles.json").write_text(json.dumps(data))
