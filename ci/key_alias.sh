#!/usr/bin/env bash
# One-time migration of the bitstream cache when the key function changes, so that no gateware is built again for it. Run on the builder, in a checkout
# of the commit that carries the change BEFORE its first push, with the cache mounted. For every entry the tree has today (host, aux, core-<id>, mono-<id>:
# the names of ci/keys.sh, with the build options of ci/vivado.env) it computes the old name and the new one; where an entry of the old name exists and the
# new one does not, it copies it under the new name (a copy without its pins/, not a link: cache_gc works per entry). Nothing is built, nothing deleted;
# run it again at will. Valid only when the checkout's gateware content equals the content the old entries were built from.
#   ci/key_alias.sh                 T215 D3: old = CODE_HASH_DOCS=keep (normalised, documentation files in the key), new = this checkout's keys
#   ci/key_alias.sh --old <commit>  T302 D2: old = the key code of <commit> (its ci/ and tools/, unpacked into a temp folder by git archive) run over this
#                                   checkout (ci/keys.sh --data, the way the builder runs its trusted key code, T239.1 D14); new = this checkout's key code.
#                                   <commit> is the commit the change was made on (its key code named the entries in the cache).
#   env CI_BIT_CACHE (default /cache/multicore/bit)
# Test caches (apptests-ok, render-ok, sims-ok, trxapps) are not migrated: they are cheap and re-run once.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
source "$ROOT/ci/lib.sh"
cache="${CI_BIT_CACHE:-/cache/multicore/bit}"
usage() { echo "usage: ci/key_alias.sh [--old <commit>]" >&2; exit 2; }

old_code=""
case "${1:-}" in
  "") ;;
  --old)
    [ $# = 2 ] && [ -n "$2" ] || usage
    sha="$(git -C "$ROOT" rev-parse --verify -q "$2^{commit}")" || { echo "key_alias: no commit $2" >&2; exit 1; }
    old_code="$(mktemp -d)"; trap 'rm -rf "${old_code:?}"' EXIT
    git -C "$ROOT" archive "$sha" ci tools | tar -x -C "$old_code" || { echo "key_alias: the key code of $2 could not be unpacked" >&2; exit 1; }
    echo "key_alias: old names from the key code of ${sha:0:12}, new names from this checkout" ;;
  *) usage ;;
esac

# the entry names come from ci/keys.sh (build options of ci/vivado.env, the same names the pipeline uses)
keys() { "$ROOT/ci/keys.sh"; }
if [ -n "$old_code" ]; then old_keys() { "$old_code/ci/keys.sh" --data "$ROOT"; }; else old_keys() { CODE_HASH_DOCS=keep keys; }; fi

# each key run is captured first, so a failing one ends this script here (set -e); a process substitution would hide its exit status
t="$(old_keys)"; old=(); while IFS= read -r l; do if [ -n "$l" ]; then old+=("$l"); fi; done <<< "$t"
t="$(keys)";     new=(); while IFS= read -r l; do if [ -n "$l" ]; then new+=("$l"); fi; done <<< "$t"
[ "${#old[@]}" = "${#new[@]}" ] && [ "${#new[@]}" -gt 0 ] || { echo "key_alias: ${#old[@]} old and ${#new[@]} new keys" >&2; exit 1; }
# both lists are in the order of ci/keys.sh; an entry pairs only with the entry of the same target (its name without the key)
for i in "${!old[@]}"; do
  [ "${old[$i]%-*}" = "${new[$i]%-*}" ] || { echo "key_alias: entry $((i + 1)) is ${old[$i]} in the old names and ${new[$i]} in the new: nothing copied" >&2; exit 1; }
done
n=0; failed=0
for i in "${!old[@]}"; do
  if [ "${old[$i]}" = "${new[$i]}" ]; then echo "same      ${new[$i]}"; continue; fi
  if [ -f "$cache/${new[$i]}/DONE" ]; then echo "present   ${new[$i]}"; continue; fi
  if [ -e "$cache/${new[$i]}" ]; then echo "PARTIAL   ${new[$i]} exists without DONE: skipped, look at it by hand (nothing removed)"; continue; fi
  if [ -f "$cache/${old[$i]}/DONE" ]; then
    # pins/ is not copied: every run that uses an entry re-pins it (pin_entry, ci/lib.sh) and the janitor (ci/cache_gc.py) reads pins per entry;
    # a copied pin would keep the new entry alive for a branch that may already be gone, and the old entry keeps its own pins until it ages out
    tmp="$cache/${new[$i]}.tmp.$$"; rm -rf "$tmp"
    if ! ( cp -R "$cache/${old[$i]}" "$tmp" && rm -rf "$tmp/pins" && mv "$tmp" "$cache/${new[$i]}" ); then
      echo "FAILED    ${old[$i]} -> ${new[$i]}: copy did not finish, partial copy removed"; rm -rf "$tmp"; failed=$((failed + 1)); continue
    fi
    echo "migrated  ${old[$i]} -> ${new[$i]}"; n=$((n + 1))
  else echo "no entry  ${old[$i]} (builds as before)"; fi
done
echo "key_alias: $n entries migrated, $failed failed"
[ "$failed" = 0 ]
