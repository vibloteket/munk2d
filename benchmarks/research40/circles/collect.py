#!/usr/bin/env python3
"""Matched FallingCircles diagnostics and offline replay."""
import fcntl
import json
from pathlib import Path
import statistics as st
import subprocess as sp
import sys

root = Path(sys.argv[1]).resolve()
replay = sys.argv[2:] == ['--replay']
raw = root/'runs'
base = {'master': 'c149aef359842cc9', 'c196': 'b26dd58cfdee1251'}
plan = [('master-plain','c196-plain'), ('c196-plain','c196-reject'),
        ('c196-plain','c196-phase'), ('master-plain','master-phase'),
        ('master-plain','master-plain'), ('c196-plain','c196-plain')]

def statline(p, field):
    return [int(x) for x in p.read_text().splitlines() if x.startswith(field+' ') for x in x.split()[1:]]

def execute(name):
    p = sp.run(['taskset','-c','4',root/name], capture_output=True, text=True, timeout=30, check=True)
    assert not p.stderr, p.stderr
    return p.stdout

def cpu():
    return Path('/proc/stat').read_text() + '\n' + Path('/sys/fs/cgroup/cpu.stat').read_text()

if not replay:
    raw.mkdir()
    with (root.parent/'munkbench-research40.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        for name in ('c196-witness','c196-reject-witness'):
            (raw/f'{name}.json').write_text(execute(name))
        for i in range(6):
            for k,(a,b) in enumerate(plan):
                order=[(0,a),(1,b)]
                (raw/f'{i}-{k}-before.txt').write_text(cpu())
                for j,name in order[::1 if i%2==0 else -1]:
                    (raw/f'{i}-{k}-{j}.json').write_text(execute(name))
                (raw/f'{i}-{k}-after.txt').write_text(cpu())

def load(p, name):
    v = json.loads(p.read_text())
    assert v['signature'] == base[name.split('-')[0]] and len(v['frames'])==1300
    assert 0<sum(v['frames'])<=v['wall'] and v['cpu']>0, p
    return v

w = [load(raw/f'c196-{k}.json','c196') for k in ('witness','reject-witness')]
assert w[0]['trace']==w[1]['trace'] and w[0]['trace']!='cbf29ce484222325'
assert w[0]['counts'][:2]==w[1]['counts'][:2] and w[0]['counts'][3]==w[1]['counts'][3]
assert w[0]['counts'][0]+w[0]['counts'][1]==w[0]['queries'] and w[0]['solved']==w[0]['counts'][3]
assert w[0]['routes']==w[1]['routes']==[0,1300,0,0,0] and w[1]['counts'][2]>0
results=[]
for k,(a,b) in enumerate(plan):
    pairs=[[load(raw/f'{i}-{k}-{j}.json',name) for j,name in enumerate((a,b))] for i in range(6)]
    deltas=[100*(sum(y['frames'])/sum(x['frames'])-1) for x,y in pairs]
    phases=[st.median(v[k]/1300/1000 for v in [pair[1]['phase'] for pair in pairs]) for k in range(6)]
    sibling=[]; throttle=[]
    ratios=[v['cpu']/v['wall'] for pair in pairs for v in pair]
    for i in range(6):
        p,q=[raw/f'{i}-{k}-{edge}.txt' for edge in ('before','after')]
        dx=[y-x for x,y in zip(statline(p,'cpu5'),statline(q,'cpu5'))][:8]
        if sum(dx):sibling.append(1-(dx[3]+dx[4])/sum(dx))
        throttle.append(statline(q,'nr_throttled')[0]-statline(p,'nr_throttled')[0])
    results.append(dict(a=a,b=b, us=[st.median(sum(pp[j]['frames'])/1300/1000 for pp in pairs) for j in range(2)],
        wall_pct=st.median(deltas), range=[min(deltas),max(deltas)], orders=[st.median(deltas[i::2]) for i in range(2)],
        cpu_pct=st.median(100*(y['cpu']/x['cpu']-1) for x,y in pairs), phase_us=phases,
        sibling_peak_pair=max(sibling,default=None), throttle=sum(throttle), cpu_wall=[min(ratios),max(ratios)], clock_ok=all(.97<=v<=1.01 for v in ratios), counts=pairs[0][1]['counts']))
for r in results:
    sham=[s for s in results if s['a']==s['b'] and s['a']==r['a']]
    r['supported']=r['clock_ok'] and r['throttle']==0 and all(s['clock_ok'] and not s['throttle'] and abs(s['wall_pct'])<3 for s in sham)
print(json.dumps({'witnesses': [{k:v for k,v in x.items() if k not in ('frames','wall','cpu')} for x in w], 'pairs':results},indent=2))
