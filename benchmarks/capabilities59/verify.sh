#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
export d ISA=${ISA:-scalar}
check() {
  set -eu
  cd ../execution58
  SOURCE=../capabilities59/$1.c bash build.sh "$d/$1" "$ISA"
  "$d/$1/run" > "$d/$1/result"
  echo "PASS $1"
}
export -f check
printf '%s\n' arbiters audit batch contact continuation deferred fixes geometry islands joints material migration precision query wake | xargs -P3 -n1 bash -c 'check "$1"' _
cmp precision.csv "$d/precision/result"
bash lifetime.sh
bash quality.sh experimental > "$d/experimental.csv"
cmp experimental.csv "$d/experimental.csv"
python3 limits.py release.csv experimental.csv
bash historical.sh > "$d/historical.txt"
cmp historical.txt "$d/historical.txt"
bash quality.sh release > "$d/release.csv"
cmp release.csv "$d/release.csv"
echo 'PASS lifetime, precision, historical and physical replays'
