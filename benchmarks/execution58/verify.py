import csv,statistics as st
for host,isa,n in [('x86','avx2',4),('arm','neon',2)]:
 rows=list(csv.reader(open(host+'.csv')));assert len(rows)==92
 seen={}; keys=set()
 for r in rows:
  assert len(r)==22
  phase,v,s,t,h,k=r[:6]; key=s,t,h
  assert v in ('0','1') and s in 'tdpjl' and 0<=float(r[14])<.05 and int(r[12])>0
  assert (*key,phase,v) not in keys;keys.add((*key,phase,v))
  assert k==(isa if v=='1' and s!='t' else 'scalar')
  assert (int(r[6])>0)==(k==isa)
  assert int(r[6])*n+int(r[7])==7*sum(i*int(r[7+i]) for i in range(1,5))
  assert seen.setdefault(key,r[8:15])==r[8:15],(host,key,r)
  assert (phase=='profile')==(int(r[18])>0 and int(r[19])>0)
 assert len(seen)==16
 for s in 'tdpjl':
  q={(r[0],r[1]):list(map(int,r[15:])) for r in rows if r[2]==s}
  def times(v,j):return [q[str(i),v][j] for i in range(1,7)]
  def delta(j):return [100*(b/a-1) for a,b in zip(times('0',j),times('1',j))]
  def med(v,j):return st.median(times(v,j))/(768000 if j<2 else 1000 if j==2 else 1)
  print(host,s,*(round(med(v,0),3) for v in '01'),*(round(st.median(delta(j)),2) for j in [0,1,2]),sum(x<0 for x in delta(0)),*[round(q['profile',v][j]/768000,3) for j in [3,4] for v in '01'],*[int(med(v,5)) for v in '01'])
