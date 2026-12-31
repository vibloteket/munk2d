#!/bin/bash
# SCRIPT_JDOC: Apply the research-only shortcut in an isolated archive.
set -euo pipefail
mkdir build/64/quad
git archive e35863e6356332a43ad69be355c1a8c6eca1c8a4 | tar x -C build/64/quad
patch -d build/64/quad -p1 < benchmarks/fresh/quad.patch
bash benchmarks/fresh/master.sh quad
diff -r build/64/{master,quad}/checks
