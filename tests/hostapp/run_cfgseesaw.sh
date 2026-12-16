#!/usr/bin/env bash
# T304: the settings seesaw of the stock firmwares (cfgseesaw.cc, the config sectors in flashfw.cc) against a flash and a RAM disk that lose their power at every
# operation (test_cfgseesaw). S6 is a persistence and flash operation (T174 D5.4): its decisions have a control each, a mutant that has to go red.
#   tests/hostapp/run_cfgseesaw.sh [scratch dir]          (run.sh calls it with its own)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
source "$ROOT/tests/hostgen.sh"
H="$ROOT/host/app/lib"; HB="$ROOT/coreapp/src"
HS="$ROOT/host-app/software"
T="${1:-}"
if [ -z "$T" ]; then T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT; fi
if [ ! -f "$HS/io/flash/flash.h" ]; then
  echo "SKIPPED test_cfgseesaw: vendor/gideon/software is missing (tools/gideon_sources.sh)"
  exit 0
fi
[ -f "$T/sha256.o" ] || cc -c -w -I"$H" -I"$HB" -o "$T/sha256.o" "$HB/sha256.c"
mkdir -p "$T/cs"
INC=(-I"$H" -I"$HB" -I"$HS/io/flash" -I"$HS/components" -I"$HS/infra" -I"$HS/system" -I"$HS/api" -I"$HS/filesystem")
TST="$ROOT/tests/hostapp/test_cfgseesaw.cc"
srcs=("$H/cfgseesaw.cc" "$H/flashfw.cc" "$HB/corefolder.cc")
# -O1: the models copy 16 MiB of flash per power cut (the canary below the store included); unoptimised, one run took 100 s instead of 1.4 s (2026-12-13)
c++ -std=gnu++14 -O1 -Wall -Wno-unused-function "${INC[@]}" -o "$T/cs/test_cfgseesaw" "$TST" "${srcs[@]}" "$T/sha256.o" 2>&1
"$T/cs/test_cfgseesaw"

cs_ctl() {   # name, sed expression on cfgseesaw.cc
  local name="$1" expr="$2" bad="$T/cs/mut_$1.cc"
  sed -e "$expr" "$H/cfgseesaw.cc" > "$bad"
  cmp -s "$bad" "$H/cfgseesaw.cc" && { echo "CONTROL $name: the sed changed nothing" >&2; exit 1; }
  c++ -std=gnu++14 -O1 -w "${INC[@]}" -o "$T/cs/mut_$name" "$TST" "$bad" "$H/flashfw.cc" "$HB/corefolder.cc" "$T/sha256.o" 2>&1
  if "$T/cs/mut_$name" > "$T/cs/mut_$name.log" 2>&1; then echo "CONTROL $name: the bench PASSED against the mutant" >&2; exit 1; fi
  grep -q '^FAIL' "$T/cs/mut_$name.log" || { echo "CONTROL $name: it failed without a red check" >&2; exit 1; }
  echo "control $name: fails as it must ($(grep -c '^FAIL' "$T/cs/mut_$name.log") check(s) red)"
}
# S6: the record of the same core goes before its sectors are erased (D3) - a record left over a half-erased store saves it as that core's file
cs_ctl cs_record_kept 's/        if (rec\[0\] \&\& !cs_rec_save(fs, "")) {/        if (false) {/'
# S6 (review): a stock firmware removes the record of another core first, also when no sector is written - a record it cannot remove refuses the start
cs_ctl cs_record_stays 's/    if (rec\[0\] \&\& strcmp(rec, cor_path)) {/    if (false) {/'
# S6: the new file is whole beside the old one before the old one goes - removing the old file first loses it when the cut comes in the write
cs_ctl cs_old_file_first 's/    fs->remove(t);                                           \/\/ a half CS_TMP of an earlier cut/    fs->remove(f);/'
