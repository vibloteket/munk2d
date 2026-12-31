#!/usr/bin/env bash
# SCRIPT_JDOC: Verify #45 checker failure paths on a disposable copy. No new physics runs.
set -euo pipefail
pin=${2:-47e05168}
here=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
cp -r "$1" "$t/data"
cd "$t/data"
check() { bun "$here/check.ts" . "$1" "$pin" >"$t/out" 2>"$t/err"; }
check --reference
rc=0; check --strict || rc=$?
[[ $rc == 1 && ! -s $t/err ]]; grep -q '"race": true' "$t/out"
echo 'Strict check rejected the recorded TSan race.'
reject() {
    local file=$1 edit=$2 expected=${3:-} rc=0
    cp "$file" "$t/original"
    sed -i "$edit" "$file"
    check --reference || rc=$?
    [[ $rc == 1 ]]
    if [[ -z $expected ]]; then grep -q AssertionError "$t/err"
    else grep -Fq "$expected" "$t/out"; fi
    mv "$t/original" "$file"
    echo "Rejected $file: $edit"
}
reject release/status.csv '1d'
reject release/tiny-scalar-45-1.csv '$d'
reject release/tiny-scalar-45-1.csv '2s/0$/NaN/'
reject release/edge51-h2-45-1.csv '2s/,255,255,/,255,0,/'
reject release/tiny-switch-45-1.csv '18s/,4,2,/,4,4,/'
reject release/edge50-avx2-45-1.csv '2s/,450,450,/,450,0,/' 'edge50-avx2-45-1 ordered tick 1 wide'
reject release/chain-scalar-45-2.csv '2s/,[a-f0-9]\{16\},/,0000000000000000,/' 'chain-scalar-45-2 repeat tick 1 body'
reject release/stack-h2-45-1.csv '$s/,[^,]*$/,0.1/' 'stack-h2-45-1 height'
reject thread-51-2.log 's/WorkerThreadLoop/unknown/'
