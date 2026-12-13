#!/usr/bin/env bash
# SCRIPT_JDOC: Collect a fresh pinned quality pass or one frozen round on Linux/Android.
set -euo pipefail
cd "$(dirname "$0")/../.."
D=benchmarks/matched; p=${1:?host or arm}; r=${2:?0 for probes or 1..5 for timing}
[[ $p == host || $p == arm ]]; [[ $r =~ ^[0-5]$ ]]
b=build/$p; out=build/data/$p; mkdir -p build/data
if [[ $r == 0 ]];then
 mkdir "$out"
 sha256sum "$D"/{protocol.md,v1.json,matched.c,build.sh,CMakeLists.txt,collect.sh,matrix.ts} "$b"/{scalar,simd}/{box,munk}-{q,t} >"$out/inputs.sha256"
else
 sha256sum --quiet -c "$out/inputs.sha256"
 sha256sum --quiet -c "$out/verified.sha256"
fi
file=$out/$r; test ! -e "$file.jsonl"; test ! -e "$file.sh"
echo 'set -e' >"$file.sh"; bun "$D/matrix.ts" "$r" >>"$file.sh"
if [[ $p == host ]]; then
 { date -u; uname -smr; grep -m1 'model name' /proc/cpuinfo; cat /sys/fs/cgroup/cpu.max; taskset -c 4 grep Cpus_allowed_list /proc/self/status; cat /proc/loadavg; } >"$file.meta"
 (cd "$b"; taskset -c 4 sh -s) <"$file.sh" >"$file.jsonl"
else
 remote=$(adb shell 'mktemp -d /data/local/tmp/matched.XXXXXXXX'|tr -d '\r'); [[ $remote =~ ^/data/local/tmp/matched\.[A-Za-z0-9]+$ ]]
 trap 'adb shell "rm -rf $remote"' EXIT
 for mode in scalar simd; do
  adb shell "mkdir $remote/$mode"
  adb push "$b/$mode"/{munk,box}-{q,t} "$remote/$mode/" >/dev/null
 done
 (cd "$b";sha256sum {scalar,simd}/{munk,box}-{q,t}) >"$file.device"
 adb push "$file.device" "$remote/check" >/dev/null; adb push "$file.sh" "$remote/run" >/dev/null
 adb shell "cd $remote && chmod 755 */*-? && sha256sum -c check" >"$file.transfer"
 info(){ adb shell 'date -u; getprop ro.product.model; getprop ro.build.version.release; taskset 80 grep Cpus_allowed_list /proc/self/status; dumpsys battery | grep -m1 temperature'; }
 info >"$file.meta"
 if [[ $r == 0 ]];then adb shell "cd $remote && for f in */*-q; do ./\$f test || exit 1; done" >"$file.test";fi
 adb shell "cd $remote && taskset 80 sh run" >"$file.jsonl"
 info >>"$file.meta"
fi
[[ $(wc -l <"$file.jsonl") == $(($(wc -l <"$file.sh")-1)) ]]
wc -l "$file.jsonl"
