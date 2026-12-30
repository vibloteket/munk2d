import csv, math, sys
for path in sys.argv[1:]:
    with open(path) as f:
        rows=list(csv.DictReader(f))
    assert len(rows)==21
    for row in rows:
        hz,it,n,ratio,e,boost,peak,worst,tail,jitter,error,energy,momentum=map(float,row.values())
        assert all(math.isfinite(float(x)) for x in row.values())
        if n==2:
            ok=peak<=4/hz+1e-8 and max(error,energy,momentum)<1e-7
        else:
            ok=peak<.01 and tail<.006 and jitter<(.5 if hz<=64 else .1) and error<(.05 if hz<=64 else .025)
        assert ok==(hz!=16),row
    print(path,'passed, including rejected 16 Hz control')
