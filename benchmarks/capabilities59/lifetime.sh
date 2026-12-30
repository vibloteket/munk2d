#!/bin/bash
set -eu
cd "$(dirname "$0")"
d=$(mktemp -d); trap 'rm -rf "$d"' EXIT
cc -O2 -std=gnu17 -fPIC -shared -DSCOPED192=1 -ffp-contract=off lifetime.c ../execution58/scalar.c -lm -o "$d/world.so"
python3 lifetime.py "$d/world.so"
