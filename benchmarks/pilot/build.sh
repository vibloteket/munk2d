#!/bin/bash
set -eu
cc -O3 -std=gnu99 -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-parameter -Wno-switch -DCP_AVX2_CONTACT_SOLVER=1 -DMUNK2D_VERSION='"2.4.1"' -Iinclude benchmarks/pilot/probe.c build/src/libchipmunk.a -lm -o build/probe
