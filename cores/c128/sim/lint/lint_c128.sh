#!/bin/sh
# lint_c128.sh <tree with cores/c128> <label> <defines...>: yosys read + hierarchy (top, arbiter, map) + proc; prints warnings/errors
W="$(cd "$(dirname "$0")/../../../.." && pwd)"   # the repository root, for vendor/icepi
T=$1; L=$2; shift 2
D=""; for d in "$@"; do D="$D -D$d"; done
X=$T/cores/c128
yosys -p "read_verilog -sv $D -I$W/vendor/icepi -I$W/vendor/icepi/vicii-kawari/hdl -I$X $W/vendor/icepi/vicii_kawari.vh $W/vendor/icepi/vicii-kawari/hdl/common.vh $X/c64_top_c128.v $X/c64_bus_arbiter_c128.v $X/c128_map.v; hierarchy -top c64_top_c128; proc" > $L.log 2>&1
echo "rc=$? $L"
grep -iE "warning|error|implicit" $L.log | sed "s#$T##g; s#$W##g" | sort | uniq -c > $L.warn
wc -l < $L.warn
