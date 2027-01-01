#!/usr/bin/env python3
"""Fresh replay, work and sanitizer checks. A failed runtime is not a pass."""
import argparse
import os
from pathlib import Path
import subprocess

p = argparse.ArgumentParser()
p.add_argument('out', type=Path)
p.add_argument('--check-only', action='store_true')
args = p.parse_args()
root = args.out
logs = root / 'qualification'
logs.mkdir(exist_ok=True)
env = dict(os.environ, ASAN_OPTIONS='halt_on_error=1:detect_leaks=1',
           UBSAN_OPTIONS='halt_on_error=1:print_stacktrace=1',
           TSAN_OPTIONS='halt_on_error=1:exitcode=66')


def run(build, scene, n, workers, policy, steps=120, warm=0, strict=1, repeat=0):
    command = [scene, n, workers, steps, warm, policy, strict]
    path = logs / ('-'.join(map(str, [build, *command, repeat])) + '.txt')
    if not args.check_only:
        q = subprocess.run([root / build / 'run', *map(str, command)], env=env,
                           text=True, capture_output=True, timeout=90)
        path.write_text(q.stdout + q.stderr)
        assert q.returncode == 0 and not q.stderr, (path, q.returncode, q.stderr)
    lines = path.read_text().splitlines()
    assert len(lines) == 2 and lines[0].startswith('state=') and lines[1].startswith('runtime '), path
    result = dict(x.split('=') for x in lines[0].split())
    result['tasks'] = tuple(map(int, result['tasks'].split(',')))
    result['wide'] = tuple(map(int, result['wide'].split(',')))
    result['routes'] = int(result['routes'])
    return result


def contract(x):
    return tuple(x[k] for k in ('state', 'peak', 'tail', 'speed', 'spin', 'height', 'pre', 'post', 'remove', 'natural'))


scenes = [('tiny', 3), ('disks', 96), ('pile', 128), ('churn', 256), ('chain', 128),
          ('quality', 96), ('lifecycle', 96), ('custom', 96), ('sleep', 96), ('shared', 96)]
count = 0
for scene, n in scenes:
    steps = 3600 if scene == 'quality' else 120
    for policy in ('scalar', 'avx'):
        reference = run('stock', scene, n, 1, policy, steps)
        for build in ('witness', 'asan', 'ubsan', 'tsan'):
            for workers in ((1, 2, 4, 0) if build == 'witness' else (4, 0)):
                x = run(build, scene, n, workers, policy, steps)
                count += 1
                assert contract(x) == contract(reference), (build, scene, workers, policy, x, reference)
                if workers != 1 and (scene in ('disks', 'pile', 'churn', 'lifecycle', 'sleep') or
                                      (policy == 'scalar' and scene in ('chain', 'quality'))):
                    assert all(x['tasks'][i] > 0 for i in range(1, 2 if workers == 2 else 4)), (scene, x)
                    assert x['routes'] & (8 if policy == 'avx' else 4 if scene in ('pile', 'chain') else 2), x
                    if policy == 'avx':
                        assert x['wide'][1] > 0, x
                if scene in ('tiny', 'custom') or (policy == 'avx' and scene in ('chain', 'shared')):
                    assert x['routes'] == 1 and sum(x['tasks']) == 0, x
                if scene in ('tiny', 'custom') and policy == 'avx':
                    assert x['selected'] == '0', x
                if policy == 'scalar' and scene == 'shared' and workers != 1:
                    assert x['routes'] & 4 and sum(x['tasks'][1:]) == 0, x
                if scene == 'quality':
                    assert all(float(x[k]) <= lim for k, lim in zip(('peak','tail','speed','spin','height'),
                                                                  (.03,.007,.025,.01,.05))), x
        if scene in ('disks', 'pile', 'churn', 'quality') and policy == 'avx':
            value = run('witness', scene, n, 4, 'packet', steps)
            assert contract(value) == contract(reference), value
            ref = run('witness', scene, n, 4, policy, steps, repeat=1)
            assert contract(ref) == contract(reference), ref
    if scene in ('tiny', 'disks', 'pile'):
        x = run('noavx', scene, n, 4, 'avx')
        assert contract(x) == contract(run('stock', scene, n, 1, 'scalar')), x
        assert x['selected'] == '0' and not x['routes'] & 8, x
print(f'PASS: {count} overlay matrix runs plus packet scalar, repeats, stock and AVX2-disabled controls')
