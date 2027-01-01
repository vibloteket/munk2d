#!/usr/bin/env python3
"""Capture every cell; admit timing only after v5 and repeat qualification."""
import argparse
import concurrent.futures
import fcntl
import hashlib
import json
import math
import os
from pathlib import Path
import random
import statistics as stat
import subprocess as sp

ap=argparse.ArgumentParser()
ap.add_argument('directory',type=Path)
ap.add_argument('mode',choices=('qualify','time','replay'))
a=ap.parse_args(); d=a.directory.resolve(); q=d/'qualification'; t=d/'timing'
profiles=('smoke','reference','extended'); arms=('master','c69','c196')

def read(p): return json.loads(p.read_text())
def write(p,obj): p.write_text(json.dumps(obj,indent=2)+'\n')
def cell(name, size, arm): return q/f'{name}-{size}-{arm}.json'
def execute(arm,name,size,mode,affinity=False):
    cmd=(['taskset','-c','4'] if affinity else [])+[d/arm,name,str(size),mode,'avx2']
    try:
        p=sp.run(cmd,capture_output=True,text=True,timeout=240)
        z=json.loads(p.stdout)
        assert not p.stderr and p.returncode==0 and z['size']==size and z['benchmark']==name
        return z
    except (ValueError, AssertionError, sp.TimeoutExpired) as e:
        return {'benchmark':name,'size':size,'status':'execution error','reason':str(e),
                'stderr':p.stderr if 'p' in locals() else ''}

def compare(base,cand):
    r=sp.run(['bun','benchmarks/research40/compare.ts',base,cand],capture_output=True,text=True,timeout=30)
    assert r.returncode in (0,1) and not r.stderr,r.stderr
    result=json.loads(r.stdout);assert result['passed']==(r.returncode==0)
    return result

def assess(z,path,base,arm):
    if z['status']!='ran': return z['status'],z.get('reason',f"step refused at frame {z.get('failed_frame')}")
    report=compare(base,path)
    write(path.with_suffix('.v5.json'),report)
    if not report['passed']:
        f=report['failures'];return 'quality failure',f"v5: {f[0]['metric']} at {f[0].get('step','final')} ({len(f)} failures)"
    return 'qualified',''

def qualify():
    q.mkdir(); catalog=sp.check_output([d/'master','catalog'],text=True)
    assert len(catalog.splitlines())==26
    (d/'catalog.csv').write_text(catalog)
    todo=[]
    for ln in catalog.splitlines():
        n,steps,*sizes=ln.split(',')
        for s in sorted(set(map(int,sizes))):
            for arm in arms: todo.append((n,s,arm))
    def run(job):
        name,size,arm=job
        p=cell(name,size,arm);z=execute(arm,name,size,'qualify')
        write(p,z)
        if z['status']=='ran':
            # Keep the actual repeat, not just the classification.
            v=execute(arm,name,size,'qualify');write(p.with_suffix('.repeat.json'),v)
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:list(pool.map(run,todo))
    out=[]
    for ln in catalog.splitlines():
        n,steps,*sizes=ln.split(',')
        for profile,s in zip(profiles,map(int,sizes)):
            row={'scene':n,'profile':profile,'size':s,'steps':int(steps),'arms':{}}
            for arm in arms:
                p=cell(n,s,arm);z=read(p)
                status,reason=assess(z,p,cell(n,s,'master'),arm)
                if status=='qualified' and read(p.with_suffix('.repeat.json'))!=z:status,reason='unverified','same-build repeat differs'
                row['arms'][arm]={'status':status,'reason':reason}
            out.append(row)
    write(d/'coverage.json',out)


def markets():
    cells={}
    for r in read(d/'coverage.json'):
        # Equal-sized reference/extended cases reuse one campaign.
        if r['profile']=='smoke':continue
        n,s=r['scene'],r['size']
        good=[b for b in arms if r['arms'][b]['status']=='qualified']
        if 'master' not in good or len(good)<2:continue
        cells[n,s]=good
    return cells

def schedule(cells):
    # Four chronological pairs per order; denominator-only control per pair.
    todo=[];rng=random.Random(40026)
    for i in range(8):
        block=[]
        for (n,s),good in cells.items():
            pairs=[('master',x) for x in good if x!='master']
            if len(good)==3:pairs.append(('c69','c196'))
            for x,y in pairs:
                block += [(n,s,x,y,i,False),(n,s,x,y,i,True)]
        rng.shuffle(block);todo+=block
    return todo

def nm(job,j):
    n,s,x,y,i,sham=job
    return t/f'{n}-{s}-{x}-{y}-{i}-{int(sham)}-{j}.json'

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def timing():
    t.mkdir(); jobs=schedule(markets());write(t/'ledger.json',jobs)
    write(t/'pins.json',{f:sha(d/f) for f in (*arms,'coverage.json','catalog.csv')})
    stats=Path('/sys/fs/cgroup/cpu.stat')
    with (d.parent/'munkbench-research40.lock').open('a') as lock:
        fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
        (t/'before.txt').write_text(stats.read_text());(t/'cpu.txt').write_text(Path('/proc/cpuinfo').read_text())
        for job in jobs:
            n,s,x,y,i,sham=job
            for j in (0,1) if i%2==0 else (1,0):
                k=x if sham or j==0 else y
                z=execute(k,n,s,'time',True)
                assert z['status']=='ran' and z['signature']==read(cell(n,s,k))['signature'],z
                write(nm(job,j),z)
        (t/'after.txt').write_text(stats.read_text())


def metrics(z):
    f=z['frames_ns'];n=z['steps'];e=z['elapsed_ns'];c=z['cpu_ns']
    assert len(f)==n and min(f)>0 and sum(f)<=e and all(z[k]>=0 for k in ('rss_kib','setup_ns','import_ns'))
    return {'wall':sum(f)/n,'p99':sorted(f)[math.ceil(.99*n)-1],'cpu':c/n,'rss':z['rss_kib'],
            'setup':z['setup_ns'],'import':z['import_ns'],'cpu_wall':c/e}

def score():
    cells=markets();jobs=schedule(cells)
    assert [list(x) for x in jobs]==read(t/'ledger.json')
    assert len(list(t.glob('*-[01].json')))==len(jobs)*2
    for k in ('coverage.json','catalog.csv'):assert read(t/'pins.json')[k]==sha(d/k)
    count={}
    for r in read(d/'coverage.json'):
        for k,v in r['arms'].items():
            count.setdefault(k,{}).setdefault(v['status'],0);count[k][v['status']]+=1
    groups={}
    for job in jobs:
        n,s,x,y,i,sham=job
        pair=[]
        for j in range(2):
            arm=x if sham or j==0 else y
            z=read(nm(job,j))
            assert z['signature']==read(cell(n,s,arm))['signature'], (job,j)
            pair.append(metrics(z))
        groups.setdefault((n,s,x,y,sham),{})[i]=pair
    rows=[]
    for (n,s,x,y,sham),v in groups.items():
        if sham:continue
        sh=groups[n,s,x,y,True]
        res={'scene':n,'size':s,'reference':x,'candidate':y}
        bound=all(.85<=p['cpu_wall']<=1.05 for g in (v,sh) for pp in g.values() for p in pp)
        for k in ('wall','p99','cpu','rss','setup','import'):
            mr={'a':stat.median(v[i][0][k] for i in range(8)), 'b':stat.median(v[i][1][k] for i in range(8))}
            if k in ('wall','p99','cpu'):
                delta=[100*(v[i][1][k]/v[i][0][k]-1) for i in range(8)]
                ds=[100*(sh[i][1][k]/sh[i][0][k]-1) for i in range(8)]
                mr.update(delta=stat.median(delta),wins=sum(z<0 for z in delta),range=[min(delta),max(delta)],
                          sham=stat.median(ds),orders=[stat.median(delta[i::2]) for i in range(2)],
                          supported=bound and max(abs(stat.median(u)) for u in (ds,ds[::2],ds[1::2]))<=5)
            res[k]=mr
        rows.append(res)
    write(d/'scorecard.json',{'coverage_counts':count,'comparisons':sorted(rows,key=lambda r: (r['scene'],r['size'],r['reference'],r['candidate']))})

if a.mode=='qualify':qualify()
if a.mode=='time':timing()
if a.mode in ('time','replay'):score()
