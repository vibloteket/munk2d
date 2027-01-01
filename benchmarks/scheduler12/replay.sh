#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
out=$(realpath -m "${1:?empty scratch directory}")
mkdir -p "$out"
[[ -z $(ls -A "$out") ]] || { echo 'scratch is not empty' >&2; exit 2; }
tar -xf "$here/evidence.tar.xz" -C "$out"
(cd "$out"; sha256sum --status -c SHA256SUMS)
python3 "$here/qualify.py" --check-only "$out"
# Stage only the exact frozen sources next to the scorer; later reporting
# files were not in the ledger. The original scorer checks their hashes.
source=$(mktemp -d); trap 'rm -rf "$source"' EXIT
cp "$here"/{api.h,build.sh,overlay.ts,qualify.py,run.c,scheduler.inc,timing.py} "$source/"
python3 "$source/timing.py" --check-only "$out" >"$out/recomputed.json"
cmp "$out/summary.json" "$out/recomputed.json"
echo 'PASS checksums, qualification controls and complete paired timing replay.'
