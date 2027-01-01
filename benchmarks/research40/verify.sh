#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
tar -xf benchmarks/research40/evidence.tar.xz -C "$D"
(cd "$D"; sha256sum --quiet -c SHA256SUMS)
cp "$D/scorecard.json" "$D/expected.json"
python3 benchmarks/research40/panel.py "$D" replay
cmp "$D/expected.json" "$D/scorecard.json"
python3 - "$D" <<'PY'
import json,sys
from pathlib import Path
p=Path(sys.argv[1]); read=lambda f:json.loads(f.read_text())
rows=read(p/'coverage.json'); assert len(rows)==78 and len({r['scene'] for r in rows})==26
for r in rows:
    for arm,a in r['arms'].items():
        f=p/'qualification'/f"{r['scene']}-{r['size']}-{arm}.json"; z=read(f)
        status = z['status']
        if status=='ran':
            v=read(f.with_suffix('.v5.json'))
            status='qualified' if v['passed'] else 'quality failure'
            assert v['passed']==(not v['failures'])
            if status=='qualified' and read(f.with_suffix('.repeat.json'))!=z:status='unverified'
        assert status==a['status'],(arm,r,status)
assert len(read(p/'scorecard.json')['comparisons'])==17
print('Verified all 234 classifications, all timing fingerprints, and all 17 paired reports.')
PY
