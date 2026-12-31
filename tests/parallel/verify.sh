#!/usr/bin/env bash
# SCRIPT_JDOC: Validate #45 archived results offline without running simulation binaries.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
(cd "$here"; sha256sum -c SHA256SUMS)
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
tar -xJf "$here/evidence.tar.xz" -C "$t"
for pin in 47e05168 e35863e6; do
  bun "$here/check.ts" "$t/$pin" --reference "$pin" > "$t/summary.json"
  cmp "$t/$pin/summary.json" "$t/summary.json"
  bash "$here/negative.sh" "$t/$pin" "$pin"
done
for pin in 47e05168 49cbdfbc e35863e6; do
  for pair in 50-2 51-1; do
    printf 'bodies=%s threads=%s\ncompleted\nexit=0\n' "${pair%-*}" "${pair#*-}" | cmp - "$t/boundary/$pin/thread-$pair.log"
  done
  f="$t/boundary/$pin/thread-51-2.log"
  for marker in 'WARNING: ThreadSanitizer: data race' 'SUMMARY: ThreadSanitizer: data race' WorkerThreadLoop RunWorkers cpArbiterApplyImpulse cpHastySpaceStep main\ thread; do
    grep -Fq "$marker" "$f"
  done
  grep -qx 'exit=66' "$f"
done
echo 'Both matrices reproduced; TSan race verified on three pins with clean controls.'
