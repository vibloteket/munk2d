#!/bin/sh
set -eu
cd "$1"
for scene in t d p j l; do
 for hz in 64 128; do
  for v in 0 1; do ./exact $v $scene $((4*hz)) $hz > words$v; done
  cmp words0 words1
  echo "$scene $hz $(wc -c < words0) $(sha256sum words0)"
 done
done
rm words0 words1
