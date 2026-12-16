#!/usr/bin/env bash
# T167 5.9: every page change of an overlay panel of the host app goes through TrxPage / trx_page_hide() (app/view/trxview.h).
#   pages_lint.sh [hostui.cc]   exit 1 and a line per breach
# Since T239.6 the panels are SDK components (trxview.cc, trxpick.cc, wizpanel.cc, coach.cc) and the host shows them; the lint reads
# the host and those files together:
#  - each panel's build function makes its root and hides it through trx_page_hide();
#  - no file shows or hides a panel by a bare flag change (trx_lbl_hide or lv_obj_*_flag on a panel's root);
#  - the functions that change a panel's page open a TrxPage scope (the host's and the components' own);
#  - the host shows the panels it opens itself through TrxPage.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HOST="${1:-$ROOT/host/app/lib/hostui.cc}"
FILES=("$HOST" "$ROOT/app/view/trxview.cc" "$ROOT/app/view/trxpick.cc" "$ROOT/coreapp/src/wizpanel.cc" "$ROOT/coreapp/src/coach.cc")
bad=0
fail() { echo "FAIL pages_lint: $*" >&2; bad=1; }
# the body of function $2 in file $1 (from its header line to the first "}" in column 0)
body() { awk -v f="$2" '$0 ~ "^(static )?[a-z]+ \\*?" f "\\(" {on=1} on {print} on && /^}/ {exit}' "$1"; }
n=0
for spec in trxpick.cc:trx_pick_build_panel trxpick.cc:trx_cfgov_build_panel trxpick.cc:trx_entry_build trxview.cc:trx_flow_build \
            trxview.cc:trx_qbox_build trxview.cc:trx_start_build trxview.cc:trx_confirm_build wizpanel.cc:wizpanel_build coach.cc:coach_build; do
  file="${spec%%:*}"; fn="${spec##*:}"
  src=""; for f in "${FILES[@]}"; do [ "$(basename "$f")" = "$file" ] && src="$f"; done
  b="$(body "$src" "$fn")"
  [ -n "$b" ] || { fail "$fn is not in $file"; continue; }
  n=$((n + 1))
  echo "$b" | grep -Eq -- "->root = trx_box\(" || fail "$fn makes no panel root"
  echo "$b" | grep -Eq "trx_page_hide\([a-z]+->root\)" || fail "$fn does not hide its panel through trx_page_hide()"
done
# the overlay panels: the host's names for them, and the components' own roots (pg->root is the Picture page, a page of a view, not a panel)
PANELS_HOST="(rn|wl|oc|we|cf|wz|pq)_root|st\.root|fm\.root|co_o\.root"
grep -nE "(trx_lbl_hide|lv_obj_(set|add|remove)_flag)\([[:space:]]*($PANELS_HOST)[[:space:]]*[,)]" "$HOST" &&
  fail "$(basename "$HOST"): a panel is shown or hidden by a bare flag change"
for f in "${FILES[@]:1}"; do
  grep -nE "(trx_lbl_hide|lv_obj_(set|add|remove)_flag)\([[:space:]]*[a-z]+->root[[:space:]]*[,)]" "$f" | grep -v "pg->root" &&
    fail "$(basename "$f"): a panel root is shown or hidden by a bare flag change"
done
grep -Eq "show_overlay" "$HOST" && fail "show_overlay is back: a panel is shown by a TrxPage scope"
# the page-changing functions open the scope: the host's questions and the components' page changes
for spec in "$HOST:confirm_full" "$HOST:rn_draw" "$ROOT/app/view/trxview.cc:trx_start_open" "$ROOT/app/view/trxview.cc:trx_start_step" \
            "$ROOT/app/view/trxview.cc:trx_flow_apply" "$ROOT/app/view/trxview.cc:trx_qbox_show" "$ROOT/coreapp/src/coach.cc:coach_draw"; do
  f="${spec%:*}"; fn="${spec##*:}"
  body "$f" "$fn" | grep -Eq "TrxPage [a-z_]+\(" || fail "$fn does not open a TrxPage"
done
# the panels the host opens itself
for r in rn_root wl_root oc_root we_root cf_root wz_root; do
  grep -Eq "TrxPage [a-z_]+\($r[,)]" "$HOST" || fail "$r is never shown through a TrxPage"
  grep -Eq "trx_page_hide\($r\)" "$HOST" || fail "$r is never hidden through trx_page_hide()"
done
[ "$bad" = 0 ] && echo "pages_lint: $n overlay panels, all page changes through TrxPage"
exit "$bad"
