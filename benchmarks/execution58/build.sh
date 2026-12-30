#!/bin/bash
set -eu
out=$1; mkdir -p "$out"
cc=${CC:-cc}; isa=(); obj=(); extra=()
case $2 in
x86) isa=(-DAVX58); extra=(-mavx2);;
arm) isa=(-DNEON58);;
scalar) ;;
*) exit 2;;
esac
flags=(-std=gnu17 -O3 -DSCOPED192=1 -ffp-contract=off -fno-fast-math -fno-lto -DPROFILE=${PROFILE:-0} "${isa[@]}")
if [[ ${SAN:-0} == 1 ]]; then flags+=(-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer); fi
if [[ $2 != scalar ]]; then
 obj=("$out/native.o"); "$cc" "${flags[@]}" "${extra[@]}" -c native.c -o "${obj[0]}"
fi
"$cc" "${flags[@]}" "${SOURCE:-run.c}" scalar.c "${obj[@]}" -lm -o "$out/run"
