#!/bin/bash
# SCRIPT_JDOC: Build the two pinned #64 profile controls on Linux x86-64.
set -euo pipefail
D=$PWD/benchmarks/fresh
W=$PWD/build/64
mkdir -p "$W"
if [[ ! -d $W/issue56 ]]; then
  git show a9619bc9504c04bdc1c47c2ff6a736319e0bf1fb:evidence.tar.xz | tar xJ -C "$W" --wildcards 'issue56/benchmarks/*' 'issue56/build/pins/*'
fi
(
 cd "$W/issue56"
 export ARMS=U CAPACITIES=256 KINDS=opt MODES='time panel'
 sed 's/flags=(-O3/flags=(-g -no-pie -O3/' benchmarks/issue56/build.sh > plain.sh
 bash plain.sh plain
 sed -e '/^common=/i sed -i '\''/include <time.h>/a #include "sample.h"\n/int ok = matched/i active64=1;\n/int ok = matched/a active64=0;'\'' "$out/gen/panel.c"' -e "s|common=(|common=(-iquote $D |" plain.sh > sampled.sh
 MODES=time bash sampled.sh sampled
)
mkdir "$W/master"
git archive e35863e6356332a43ad69be355c1a8c6eca1c8a4 | tar x -C "$W/master"
bash "$D/master.sh" master
