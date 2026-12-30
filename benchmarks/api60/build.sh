set -eu
cd "$(dirname "$0")"
cc -O3 -std=gnu17 -fPIC -shared -DSCOPED192=1 -ffp-contract=off bridge.c ../execution58/scalar.c -lm -o "$1/world.so"
