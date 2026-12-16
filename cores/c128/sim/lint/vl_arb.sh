#!/bin/sh
# vl_arb.sh <tree> <label> <defines>: verilator --lint-only -Wall of c64_bus_arbiter_c128 (+ c128_map, c64_pla_c128, the MMU stub)
T=$1; L=$2; shift 2; D=""; for d in "$@"; do D="$D -D$d"; done
X=$T/cores/c128
S=$(dirname "$0")
verilator --lint-only -Wall -Wno-fatal $D --top-module c64_bus_arbiter_c128 $X/c64_bus_arbiter_c128.v $X/c128_map.v $X/c64_pla_c128.v $S/mmu8722_stub.v > $L.vl 2>&1
echo "rc=$? $L"
grep -E "^%(Warning|Error)" $L.vl | sed -E "s#$T##g; s#$(cd "$S/../../../.." && pwd)##g; s#:[0-9]+:[0-9]+:#:#" | sort | uniq -c > $L.vlw
wc -l < $L.vlw
