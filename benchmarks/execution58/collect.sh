#!/bin/sh
set -eu
cd "$1"
for scene in t d p j l; do
 for hz in 64 128; do
  for v in 0 1; do
   TRACE58=1 ./run $v $scene $((4*hz)) $hz > trace$v
   printf 'check,%s,' "$v"; tail -1 trace$v
   sed '$d' trace$v > states$v
  done
  cmp states0 states1
 done
 for v in 0 1; do
  printf 'profile,%s,' "$v"; ./profile $v $scene 768 64
 done
 for i in 1 2 3 4 5 6; do
  for v in $((i%2)) $((1-i%2)); do
   printf '%s,%s,' "$i" "$v"; ./run $v $scene 768 64
  done
 done
done
for v in 0 1; do
 printf 'long,%s,' "$v"; ./run $v l 19200 64
done
