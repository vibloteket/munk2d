#!/usr/bin/env bash
# SCRIPT_JDOC: Collect one previously unrun frame-v1 validation (0) or timing round (1–4).
set -euo pipefail
cd "$(dirname "$0")/../.."
D=benchmarks/frame; B=build/frame; r=${1:?round}; [[ $r =~ ^[0-4]$ ]]
if [[ $r == 0 ]];then
 test ! -e $B/inputs.sha256
 sha256sum "$D"/{protocol.md,cases.tsv,frame.h,run.c,build.sh,instrument.ts,collect.sh,matrix.ts} benchmarks/{munkbench.c,matched/matched.c} "$B"/{control,profile,memory,cpSpaceStep.c,cpContactSolver.c} build/native/src/libchipmunk.a >$B/inputs.sha256
else
 sha256sum --quiet -c $B/inputs.sha256
 sha256sum --quiet -c $B/validated.sha256
fi
base=$B/$r; test ! -e "$base.sh"; test ! -e "$base.jsonl"
bun "$D/matrix.ts" "$r" >"$base.sh"
metadata(){ date -u; taskset -c 4 grep Cpus_allowed_list /proc/self/status; cat /proc/loadavg /sys/fs/cgroup/cpu.stat; }
metadata >"$base.meta"
taskset -c 4 bash -e "$base.sh" >"$base.jsonl"
metadata >>"$base.meta"
[[ $(wc -l <"$base.jsonl") == $(($(wc -l <"$base.sh")*3)) ]]
wc -l "$base.jsonl"
