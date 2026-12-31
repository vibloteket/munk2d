#!/bin/bash
# SCRIPT_JDOC: Verify #64 evidence offline without executing native binaries.
set -euo pipefail
D=benchmarks/fresh
(cd "$D" && sha256sum -c SHA256SUMS)
python3 "$D/replay.py" "$D" | cmp - "$D/score.md"
bun benchmarks/tools/report-regressions.ts "$D/screen.json" | cmp - "$D/report.md"
