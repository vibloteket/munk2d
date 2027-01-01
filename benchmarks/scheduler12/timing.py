#!/usr/bin/env python3
"""Collect paired complete steps with fresh processes; replay with --check-only."""
import argparse
import fcntl
import hashlib
import json
import math
import os
from pathlib import Path
import random
import subprocess

ap = argparse.ArgumentParser()
ap.add_argument('out', type=Path)
ap.add_argument('--check-only', action='store_true')
args = ap.parse_args()
root = args.out.resolve()
raw = root / 'timing'
raw.mkdir(exist_ok=True)
steps, warm, reps = 256, 64, 6
case = [('tiny', 3), ('disks', 64), ('disks', 256), ('disks', 1024), ('disks', 4096),
        ('pile', 256), ('churn', 1024), ('chain', 256)]
items = [(s, n, k) for s, n in case for k in ('scalar', 'avx') if s != 'chain' or k == 'scalar']
st, opt = ('stock', 1), ('opt', 1)
contrasts = [('sham', opt, opt), ('dormant', st, opt), ('2', opt, ('opt', 2)), ('4', opt, ('opt', 4))]
ledger = []
for s, n, k in items:
    for key, a, b in contrasts + ([('hasty', st, ('stock', 1))] if k == 'scalar' and
                                                              (s in ('tiny', 'pile') or n == 1024 and s == 'disks') else []):
        for r in range(reps):
            record = [(a[0], a[1], k), (b[0], b[1], 'hasty' if key == 'hasty' else k)]
            ledger.append((s, n, k, key, r, record))
ledger.sort(key=lambda t: t[4])
rng = random.Random(120045)
for r in range(reps):
    start = r*(len(ledger)//reps)
    stop = (r+1)*(len(ledger)//reps)
    block = ledger[start:stop]
    rng.shuffle(block)
    ledger[start:stop] = block


def first(text):
    fields = dict(x.split('=') for x in text.splitlines()[0].split())
    assert len(fields['state']) == 16
    return fields


def run(cpus, build, s, n, k, workers, strict):
    q = subprocess.run(['taskset', '-c', cpus, root/build/'run', s, str(n), str(workers),
                        str(steps), str(warm), k, str(strict)], text=True, capture_output=True, timeout=30)
    assert q.returncode == 0 and not q.stderr, (s,n,k,workers,q.stderr)
    return q.stdout


def warm_path(s,n,k,build,workers):
    return raw / f'preflight-{s}-{n}-{k}-{build}-{workers}.txt'


def cpustat():
    return dict((k, int(v)) for k,v in map(str.split, Path('/sys/fs/cgroup/cpu.stat').read_text().splitlines()))


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def plan_files():
    return {f.name: digest(f) for f in Path(__file__).parent.iterdir()
            if f.is_file() and f.suffix not in ('.md','.json','.xz')}


def get_cpus():
    cores, chosen = set(), []
    for cpu in sorted(os.sched_getaffinity(0)):
        topology = Path(f'/sys/devices/system/cpu/cpu{cpu}/topology/thread_siblings_list').read_text().strip()
        if topology not in cores:
            cores.add(topology)
            chosen.append(cpu)
        if len(chosen) == 4:
            break
    assert len(chosen) == 4, 'four separate physical cores required'
    return ','.join(map(str,chosen))


def preflights(cpus):
    for s,n,k in items:
        todo = [('stock',1,k),('opt',1,k),('opt',2,k),('opt',4,k),('witness',2,k),('witness',4,k)]
        if any(t[0:4]==(s,n,k,'hasty') for t in ledger):
            todo.append(('stock',1,'hasty'))
        ref = None
        for binary,w,policy in todo:
            path = warm_path(s,n,policy,binary,w)
            if not args.check_only:
                path.write_text(run(cpus,binary,s,n,policy,w,2))
            x = first(path.read_text())
            if ref is None: ref=x['state']
            assert x['state']==ref, (path,x,ref)
            if binary=='witness':
                task=list(map(int,x['tasks'].split(',')))
                if s=='tiny':
                    assert not sum(task) and x['routes']=='1' and x['selected']=='0', (path,x)
                else:
                    assert all(task[i]>0 for i in range(w)), (path,x)
                    if k=='avx': assert int(x['wide'].split(',')[1])>0, (path,x)


def timing_name(s,n,k,key,r,i):
    return raw / f'frame-{s}-{n}-{k}-{key}-{r}-{i}.txt'


def collect():
    cpus = get_cpus()
    metadata = {'cpus': cpus, 'steps':steps, 'warm':warm, 'sources':plan_files(),
                'binaries':{b:digest(root/b/'run') for b in ('opt','stock','witness')},
                'cpu_max':Path('/sys/fs/cgroup/cpu.max').read_text().strip(),
                'model':next(l.split(':',1)[1].strip() for l in Path('/proc/cpuinfo').read_text().splitlines() if l.startswith('model name')),
                'before':cpustat()}
    lockfile = root.parent / 'munk2d-scheduler12.timing.lock'
    with lockfile.open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX|fcntl.LOCK_NB)
        (raw/'meta.json').write_text(json.dumps(metadata,indent=2)+'\n')
        (raw/'ledger.json').write_text(json.dumps(ledger,indent=2)+'\n')
        preflights(cpus)
        metadata['timing_before']=cpustat()
        for s,n,k,key,r,arms in ledger:
            for i in ([0,1] if r%2==0 else [1,0]):
                binary,w,policy = arms[i]
                timing_name(s,n,k,key,r,i).write_text(run(cpus,binary,s,n,policy,w,0))
        metadata['after']=cpustat()
        (raw/'meta.json').write_text(json.dumps(metadata,indent=2)+'\n')


def load(s,n,k,key,r,i):
    path = timing_name(s,n,k,key,r,i)
    data = path.read_text().splitlines()
    assert len(data)==steps+2 and data[1].startswith('runtime '), path
    d = dict((k,int(v)) for k,v in (x.split('=') for x in data[1].split()[1:]))
    frames = list(map(int,data[2:]))
    assert sum(frames)==d['step'] and 0<min(frames) and d['step']<=d['elapsed'] and d['hwm']>0, path
    d |= {'mean':d['step']/steps, 'p99':sorted(frames)[math.ceil(.99*steps)-1], 'cpu_per_frame':d['cpu']/steps}
    return d


def score():
    from statistics import median
    meta=json.loads((raw/'meta.json').read_text())
    assert json.dumps(ledger)==json.dumps(json.loads((raw/'ledger.json').read_text())), 'ledger changed'
    assert meta['sources']==plan_files(), 'source hash mismatch'
    assert len(list(raw.glob('frame-*.txt')))==2*len(ledger), 'frame record count mismatch'
    preflights(meta['cpus']) if args.check_only else None
    summary=[]
    for s,n,k in items:
        keys=sorted({x[3] for x in ledger if x[0:3]==(s,n,k)})
        for key in keys:
            pairs=[(load(s,n,k,key,r,0),load(s,n,k,key,r,1)) for r in range(reps)]
            out={'scene':s,'n':n,'policy':k,'contrast':key}
            for metric in ('mean','p99','cpu_per_frame','hwm','heap','stacks','startup'):
                a,b=(median(x[metric] for x in group) for group in zip(*pairs))
                out[metric]={'a':a,'b':b}
                if metric in ('mean','p99','cpu_per_frame'):
                    diff=[100*(y[metric]/x[metric]-1) for x,y in pairs]
                    out[metric] |= {'delta':median(diff),'wins':sum(v<0 for v in diff),
                                    'orders':[median(diff[::2]),median(diff[1::2])],
                                    'range':[min(diff),max(diff)]}
            wf=first(warm_path(s,n,k,'witness',4 if key=='4' else 2).read_text())
            if key in ('2','4'):
                out['batches_per_frame']=int(wf['batches'])/(warm+steps)
                out['witness_tasks']=list(map(int,wf['tasks'].split(',')))
            summary.append(out)
        row=[x for x in summary if (x['scene'],x['n'],x['policy'])==(s,n,k)]
        sham=next(x for x in row if x['contrast']=='sham')
        for x in row:
            x['valid_control']=all(abs(sham[f]['delta'])<=5 for f in ('mean','p99'))
            x['supports_followup']=x['contrast'] in ('2','4') and x['valid_control'] and x['mean']['delta']<=-10 and x['mean']['wins']==6 and x['p99']['delta']<=5
    output={'meta':meta,'rows':summary}
    print(json.dumps(output,indent=2))


if not args.check_only:
    assert not list(raw.glob('frame-*')), 'use a fresh directory, never overwrite a measured run'
    collect()
score()
