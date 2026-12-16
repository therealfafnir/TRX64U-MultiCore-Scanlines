# T239.6 D17 - the host on the SDK, bottom-up: patterns first, then declarative pages

Angle: BOTTOM-UP. Every pattern that the host and the core app both draw becomes ONE SDK implementation. That implementation
takes the parameters that both looks need. The host's builders move onto those widgets one at a time, and the A/B result
must be zero after each move. After that, the host's page code is replaced by declarative pages. Last comes the input side,
where this design meets the menu engine.

Read-only design. Golden = `.claude/worktrees/host-golden` (f705946fd). Every file:line below is in that tree. "Host" =
`host/app/lib`. "SDK" = `app/view`, `coreapp/src`, `uicore`, `app/edit`. Nothing was built or run.

---

## 0. The idea in one paragraph

The host's look and the core's look are not two designs. They are two parameter sets of the same widgets.
- A selection is four strips in both apps: 1 px frame with a 3 px bar in the core (`row_marks`, trxview.cc:592-609), 2 px
  frame with a 5 px bar in the host (`marks_build`, hostui.cc:1099-1111).
- A label in both apps is as wide as its text + 4, up to its room. The core does this in `set_label_w` (trxview.cc:611-616),
  the host in `set_txt` (hostui.cc:975-995). It is the same rule, written twice.
- "a-b of n" has 8 writers (inventory §1 row 4, §3).
- The coach panel is the same objects with one colour changed (ui.cc:1286-1303 against hostui.cc:3116-3130).

So each SDK pattern gets a small **look struct**, plus named look constants. Each constant reproduces one side's golden
pixels exactly. The names describe what a constant looks like, not who uses it (D24: no core or app names in generic code).
The core app keeps calling with its constant. The host switches to the SDK widget with its own constant. Both goldens
stay untouched, and the code exists once. Wording (#377: "ESC" against "<-") and look changes come afterwards, once, in a
constant (D17: "Changes of wording come after, once, in the pattern").

---

## 1. The gates every step uses (strictly deterministic, programmatic)

| Gate | What | Tool (built by the harness tasks, not here) | Equal means |
|---|---|---|---|
| **G-U** unit equivalence | a pure function moved into the SDK | a native test links the golden body (copied verbatim as `old_*`) and the new SDK function and runs enumerated or exhaustive inputs | byte-equal output for every input |
| **G-H** host UI A/B (menu simulator) | the host menu | `tools/menusim/run.sh --host --tree <T>` headless. It runs on the bench's tick (hostsim.cc:197: the wall clock only in the window), so it is deterministic. It needs `--shots DIR` (frame buffer after every key, as menusim.cc:360 does for cores), `--stats` (flushed pixels and flush calls per key, menusim.cc:236-267) and the `hostui_test_dump` text per key (hostui.cc:6514). It runs over a **catalogue** of key paths that reaches every element of inventory §3, on every mktree tree (`_cv`, `_txp`, `_nosd`, `_wiz`, `--first-start`), in all 6 modes (hostsim.cc:45-50) | 0 pixels differ, the dump text is equal, flushed px and flush calls per key are equal (Mac times are not compared) |
| **G-C** core UI A/B | every core app's menu | `tools/menusim/same_pictures.sh --before host-golden --after <T> --mode 1080p --mode 720p --mode 576p --mode 480p <the 20 lane cores + shared-table cores>` with its four key files. Add key files for dialog card, bar card, message pane, picture question, coach and an application's screens (app mode) | `same_pictures: N runs, 0 with differences` |
| **G-E** emulator A/B | flows, REST, files, flash | `tests/hostapp/emu_host.sh` on golden and after (`tools/dev.sh emu`, builder) | every scenario PASS on both; every PNG pair pixel-equal; `flash.bin` byte-equal after each flow; the uicore state JSON at each step equal; files written (`boot.cfg`, `host.cfg`, `menu.rows`, reports with the time stamps masked) equal |
| **G-L** lints (seconds, local) | structure | `tools/check_host_placement.py`, `tools/check_d24.py`, `tests/hostapp/pages_lint.sh`, `tools/check_host_cut.py`, `tools/check_host_keys.py` | as on golden |
| **G-B** build (coordinator only, agents run no `tools/dev.sh`) | images | `tools/dev.sh riscv` | `host.app` links and fits 1,966,068; each core app's size before/after recorded in §5 (as D11.4) |

Rules for running them:
- The golden side of G-H/G-C/G-E is computed **once** and cached, keyed by f705946fd + catalogue hash. Each step runs only
  the "after" side.
- The Mac allows at most 2 heavy processes: G-H/G-C runs go through one lock (two slots, `nice -n 15`). G-E runs on the builder.
- Per step, the agent runs G-U (when it applies), G-L and G-H/G-C on the catalogue subset that touches its slice. At the end
  of each wave, the coordinator runs the full G-H, G-C, G-E and G-B once.

---

## 2. Target architecture

```
SDK base (app/view, compiled into libtrxbase.a, D16 "1 standard, stored once")
  trxview.cc        primitives, theme, splash, find (as today)
  trxfit.*          label fit/cut rules, set-if-changed helpers                      (wave 1)
  trxpos.*          "a-b of n" in all its variants                                   (wave 1)
  trxlegend.*       foot generator: Seg/Foot patterns + key-name tables + fit rules  (wave 1)
  trxmark.*         selection strips                                                 (wave 1)
  listwin.h         one list-window rule (+ margin parameter)                        (wave 1, git mv from coreapp/src)
  trxframe.*        top bar + chips + rail + foot (trx_shell draws through it)        (wave 2)
  trxrows.*         icon row, pictogram, badge, count box                            (wave 2)
  trxhead.*         page head (title/sub/pos), note line, two-part status line       (wave 2)
  trxcard.*         overlay cards: flow page, start, confirm, picture question,
                    entry, pick, config overlay, wizard panel, core dialog/bar/message (wave 2/3)
  trxcoach.*        the coach panel (both apps)                                      (wave 3)
  trxcols.*         a row of N cells (boxed or flat) + help area                     (wave 3)
  trxpanel.*        key/value panel, list panel (header, pos, rows, moving mark)     (wave 3)
  trxpage.*         declarative page renderer: slots of the widgets above, bound to a source (wave 4)
  menu_pictos.h     the 22x22 A8 masks (git mv from coreapp/src)

Host libraries (host/app/lib; D3: "host service: commands, key queue, model, page declaration" = host library)
  host_core*        the model and the key map (unchanged; it already makes every text, inventory §4)
  hostui.cc         the start, the run loop, keys, direct boot, menu picture, web pump (D11.1/D16: the start may stay)
  hostpages.cc      the page source: binds page slots to hc_* calls (wave 4)
  hostui_coach.cc   the coach resolver (it looks into the host's objects; the drawing is trxcoach)
  ovtext.cc, menusnap.cc, menurows.cc   outside LVGL, or data (unchanged)

Declarative data (host/app)
  pages.toml        the host's pages: slots, looks, binds (wave 4). Generated into hostpages_table.inc by
                    tools/gen_host_pages.py, committed, with a --check lint (precedent: coreapp/base_ui.toml ->
                    tools/gen_base_ui.py, tools/menusim/run.sh:63-66)
  hostdecl.cc       pages/items/actions for the API (unchanged; pages.toml names its HPage ids)
```

Wave 6 (§6) puts the host's pages and keys on the SDK engine (MenuTree areas, hidden tabs, layouts, key table). Waves 1-5 keep
the host's input path `on_key -> hc_ui_input -> KEYMAP -> HcAct` (hostui.cc:5271-5288, host_core.cc:48). D3 places that path
in a host library.

---

## 3. The SDK patterns: API, look parameters, and the constants that keep both goldens

Each constant is the golden code's numbers, copied. "C" = core look (today's SDK code path), "H" = host look (today's hostui).
`[a/b]` = full canvas / compact (`trx_compact()`, trxview.cc:94).

### 3.1 trxfit - labels that change in place (wave 1)
- `trx_lbl(par, x, y, text, font, col, room, mode)`. Modes: `AUTO` (`trx_txt` without a width), `DOTS` (`trx_txt` with w),
  `FIT1` (one line, user data = room, width follows the text: host `fit1` hostui.cc:301-307 + `line1` :292-296).
- `trx_lbl_set(l, s)`: width = min(text + 4, room), text only if changed. This is host `set_txt` (hostui.cc:975-995) and
  core `set_label_w` (trxview.cc:611-616). Same rule, now one body.
- `trx_lbl_set_cut(l, s, TrxCut)`: `TRX_CUT_LONGER_SIDE` = host `set_txt_mid` (hostui.cc:999-1035: room = user data - 4,
  one character off the longer side per try). `TRX_CUT_BALANCED` = `trx_fit_mid` (trxview.cc:668-700: drop around the middle).
  `TRX_CUT_QUARTER(q)` = `trx_fit_name`. The two mid-cut algorithms differ, so both are kept as modes. A G-U enumeration over
  names × widths proves each mode against its golden body.
- `trx_lbl_col(l, c)`, `trx_obj_hidden(o, h)`: change only when different. Host `set_col`/`set_hidden` (hostui.cc:1071-1091)
  and the core's inline checks follow the same rule.

### 3.2 trxpos - "a-b of n" (wave 1)
`trx_pos_text(out, n, const TrxPosSpec&)` with spec fields:
- `first, count, total`
- `skip_up` (".." row not counted)
- `fits`: `EMPTY` | `ITEMS` ("N items") | `HIDE_SINGLE` ("1-1 of 1" says nothing)
- `plus` ("+" for a cut list), `above_below` (" (n above, n below)"), `sep` (" of " | " / ")

The 8 writers, each one spec:
- hc_pos_text host_core_rows.cc:221-229
- hc_browse_pos_text host_core_nav.cc:209-222
- hc_cm_pos host_core_cm.cc:~165-173 (HIDE_SINGLE)
- wizard host_core_wiz.cc:1141
- ui.cc pos_text :404-427 (above_below)
- MenuCtl::pos_text menuctl.cc:1473-1488 (skip_up, plus, ITEMS)
- screens.cc pos_text :688-698 (" / ")
- the dialog ui.cc:1966-1967

Gate: G-U over first/count/total ≤ 200, all flags.

### 3.3 trxlegend - one generator for the foot (wave 1 for the host, wave 5 for the core)
- Move `Seg`/`Foot`/`build_foot`/`hc_seg_text`/`hc_foot_page` (host_core.cc:213-377: Seg :218, FOOTS :287, hc_seg_text :337, hc_foot_page :370) into the SDK as
  `TrxLegendSeg{pat, act[3]}` + `trx_legend_build(out, cap, segs, n, const TrxLegendStyle&, key_name_fn, ctx)`.
- `TrxLegendStyle`: `joiner` (host "    "; core "   ", and "  " inside a segment), `page_suffix` (host
  `"    %s/%s page"`, host_core.cc:370-377; core `"  +/- PAGE"`, menuctl.cc:4066), `fit` (`DOTS` | `WRAP2_AT_JOINER` = host
  `set_foot` hostui.cc:1038-1069 | `CUT_AFTER_BACK` = core `legend_fit` ui.cc:70-90).
- Key names are a table parameter (`TrxKeyNames`):
  - `TRX_KEYNAMES_WORDS` = host `name_of` (host_core.cc:173-199: ESC, DEL, PGUP...).
  - `TRX_KEYNAMES_TABLE` = core `legend_key_name` (menuctl.cc:4071-4090: R/S, CTRL+x).
  - The core's literal "<-" goes in as a third table in wave 5.
- The host keeps `KEYMAP` and its Foot tables in host_core.cc (its key map is host-library data). The generator asks
  `key_for(ctx, act)` through a callback.
- Two or three tables live side by side until #377 decides the one word (D17).

### 3.4 listwin - one window rule (wave 1)
`listwin_fix`/`listwin_page` (coreapp/src/listwin.h, margin 2) and `trx_window` (trxview.cc:1401-1427, TRX_SCROLL_MARGIN 2)
are the same T209 D3 rule written twice. The clamp order and sel<0 differ. The zip pick has a third copy with margin 0
(host_core_flow_zip.cc:193-197).
- One body in `app/view/listwin.h` (git mv): `trx_win_fix(sel, n, rows, &first, margin, TrxWinOrder)`.
- G-U compares old against new over n ≤ 64, rows ≤ 30, every sel and first. If `trx_window` turns out to be ≡ `listwin_fix`,
  there is one mode. If not, two orders are kept.
- `trx_window` becomes a wrapper. `trx_window_h` (variable height) stays as it is.

### 3.5 trxmark - the selection (wave 1)
- `trx_marks(lv_obj_t *mk[4], par, x, y, w, h, const TrxMarkLook&)`, `trx_marks_show(mk, on)`,
  `trx_marks_y(mk, y, look)` (the browser's moving mark, hostui.cc:1741-1756: dy {0, h-2, 0, 0}).
- `TrxMarkLook{frame, bar, col_role, order}`:
  - `TRX_MARK_THIN` = {1, 3, accent, BAR_FIRST} (trxview.cc:592-609). `trx_row_select`/`retext` rely on children 0..3,
    so the order is part of the look.
  - `TRX_MARK_BOLD` = {2, 5, accent, FRAME_FIRST} (hostui.cc:1099-1111).
- z-order stays the caller's choice: marks are built where the caller calls them. They are first in core rows and in host
  settings rows (hostui.cc:2240: "first: the labels draw over the frame"), and last in host logo rows (hostui.cc:1224).

### 3.6 trxframe - top bar, chips, rail, foot (wave 2)
`TrxFrameLook` fields:
- bars: `top_h[2]`, `rail_w` (fixed[2] or measured), `foot_h[2]`; background roles of top/rail/foot; separator as a border
  side or as a 1 px box
- product: font, x, y[2]
- section: font, colour role, x rule (`FIXED(100)` | `MEASURED_GAP(6)`)
- activity word on/off
- chips: holder width, font, padding, height, y[2], border, tone rule (ok/muted bool | TrxTone)
- rail item: y0, pitch, h, accent width, key style `RIGHT_TEXT` (trxview.cc:178-191) | `LEFT_BOX{x[2], w[2], h}`
  (hostui.cc:2887-2897), label font[2], x[2], y[2], one line when compact
- rail footer text (core "R/S CLOSE")
- tab strip on/off
- foot label: x, y[2], font, `align LEFT|RIGHT`, overflow (`trxlegend` fit)
- content `CLEAN_PANE` (core: `lv_obj_clean(g_content)` on a frame keep, trxview.cc:501-505) | `KEEP_VIEWS` (host: views
  are built once, lazily (T229), and shown or hidden: hostui.cc:1477-1504, 2953-2974)

Constants:
- `TRX_FRAME_SHELL`: topbar 36/34, rail 148/124, footer 28/26 (trxview.cc:71-77, 282-313, 515-575).
- `TRX_FRAME_VIEWS`: top 40/34 in surface, line box at TOP_H-1, "TRX64" title font at 14,6 / 10,3, "host" in ok at x 100 or
  measured+6. Chips: F_SMALL, pad 18, h 24, y 8/5, bordered, ok/muted, holder CHIPS_W 770/SW-130 at SW-CHIPS_W-10. Rail
  170/measured (≥132, hostui.cc:153-167), items at 14+i*42 h 38, key box 30/28 x 22 at 14/8, label F_TEXT/F_SMALL at 54/42.
  Foot 30/40 surface with line, label F_SMALL at 14,6 dots, or 10,4 wrap two lines (hostui.cc:122-124, 2862-2907).

`trx_shell` keeps its caching (`static_key`/`top_key`/`frame_patch`, trxview.cc:217-493) and draws its parts through
trxframe with `TRX_FRAME_SHELL`. The host calls `trx_frame_build(scr, TRX_FRAME_VIEWS, route{5 areas, 0 tabs}, info)` once,
then `trx_frame_nav(i, on)` (update_nav :2924-2935), `trx_frame_chips(...)` on a signature change (:1432-1447) and
`trx_frame_foot(text)`.

### 3.7 trxrows - icon row, pictogram, badge (wave 2)
- `trx_picto(par, x, y, kind)` / `trx_picto_set(o, kind)`: 22x22 A8 masks (menu_pictos.h, moved to app/view), recoloured.
  Colours `TRX_PICTO_COL[3]` = 0x35C25F/0xF2B01E/0xE5484D (hostui.cc:1142-1156). A state vocabulary of the SDK that does
  not exist today (inventory §1 row 12).
- `trx_badge(par, x, y, w, h, text, bg, ink, border_col, align)`: "auto" (C_HOST bg), the config badge (bordered), the type
  square (TB_BG 0x5B49C8, TB_INK 0xEDE9FF), the wizard's count box (hostui.cc:1216-1223, 3100-3103).
- `trx_icon_row` + `TrxIconRowData{name, tile, icon565, ver, ctype, pic, def, cfgmark, cfgbadge, sub}` +
  `TrxIconRowLook`:
  - `TRX_ICONROW_LOGO` = h 38, pitch 40, text x 70, 48 px tile / 32x32 image, version column shared by the list, right group
    picto|type|version|auto|marker; marks BOLD built last (hostui.cc:1137-1328).
  - `TRX_ICONROW_TWOLINE` = h 56, pitch 60, x 12, name + path, right group version|picto|auto|cfg badge (hostui.cc:1330-1414).
  - Both keep the compact widths BADGE_W/DEF_W/CFG_W/LROW_VER_W/TB_W.
- `trx_icon_col_w(vers[], n, font, max)` is the one version-column rule (`ver_col_w` :1159-1180).

### 3.8 trxhead - page head, note, status line (wave 2)
- `trx_page_head(par, look, title, sub, sub_compact, &pos)`. `TRX_HEAD_PAGE` = title F_TITLE at CX0, 14/8; sub F_SMALL at
  46/38 (one line, CW wide in compact); pos right-aligned in a 200/160/130 box at 22/14 (hostui.cc:940-947, 1511-1514,
  1592-1595, 2029-2033). The core's `trx_head` (trxview.cc:1119) becomes a second look in wave 5.
- `trx_note_line(par, look)` + `trx_note_set(l, text, tone)`. y = CH-26, or CH-24/20 on Network and WiFi
  (hostui.cc:1519, 1870, 2121). The core's status line (ui.cc:889) becomes a look in wave 5.
- `trx_status2(l1, l2, word, word_col, tail)`: the boot menu's "state word - RETURN starts with ..." at the measured x
  (hostui.cc:1525-1559).

### 3.9 trxcard - every panel over the screen (wave 2 core and flow, wave 3 host panels)
- `trx_card_build(look)` returns a `TrxCard` handle with slots: title, lines[8] with tone, pct beside line 0, input box (with
  a cursor bar or "_"), list rows (trxcols look or `trx_row`), pos, buttons (YES/NO/OK with `trx_btn`), seconds counter,
  message, bar (`trx_pbar` or two boxes), key line, foot takeover.
- `TrxCardLook`:
  - place: `CENTER_CANVAS` | `CONTENT_SCRIM` (solid over the content area, hostui.cc:3142) | `FIXED(x,y)` | `FOOT` (core bar card)
  - w rule, h rule (fixed | sized to lines | the core's computed height ui.cc:1916-1926), bg, border w, border role
    (frame tone per page), radius
  - veil: none | 50 % bg (ui.cc:2031-2035) | 72 % dimmer (config overlay) | transparent root (wizard, coach)
  - fonts and pitches of every slot
- Page changes go through `TrxPage`/`trx_page_hide` (trxview.h:270-277). `pages_lint.sh` reads trxcard.cc too.
- Constants with their golden places:

| Constant | Golden code |
|---|---|
| `TRX_CARD_FLOW` | FmPage: 740/CW-20 wide, frame 3 in tone, title 24 at 20,12, 8 lines at 58+i*28/24, pct at fw-140, input at 236, msg 282, bar 330 h 10, key 380 (hostui.cc:3050-3160, 4330-4521) |
| `TRX_CARD_START` | 600x190 at y 130 (hostui.cc:3063-3077, 4051-4119) |
| `TRX_CARD_CONFIRM` | 600x200 at 150, border C_HOST (hostui.cc:3078-3084) |
| `TRX_CARD_PICQ` | 560/SW-40, border 3 C_HOST, PQ_P 28/24 (hostui.cc:3131-3139, 2403-2448) |
| `TRX_CARD_ENTRY` | rename and Wi-Fi entry (hostui.cc:2521-2553, 2787-2793) |
| `TRX_CARD_PICK` | Wi-Fi APs, 3 columns, tone on c (hostui.cc:2595-2623, 2672-2696) |
| `TRX_CARD_CFGOV` | 72 % dimmer, one-line rows, auto/patch badges (hostui.cc:2624-2657, 2699-2759) |
| `TRX_CARD_WIZ` | transparent root, panel 2 px C_OK in the content area (hostui.cc:3085-3115, 3196-3317) |
| `TRX_CARD_DIALOG` | AppDlg question card (ui.cc:1911-2000) |
| `TRX_CARD_BAR` | AppDlg progress card (ui.cc:2058-2097) |
| `TRX_CARD_MESSAGE` | message pane / picture question (ui.cc:2145-2196) |

### 3.10 trxcoach (wave 3)
- One `co_build`/`co_wrap`/`co_apply`/`co_draw`. Today they exist twice: ui.cc:1286-1620 and hostui.cc:3116-3130,
  3320-3850. Both use the shared `tour_place`.
- `TrxCoachLook{hint_role: WARN (host co_hint, hostui.cc:3129) | MUTED (ui.cc:1302), title_one_line (ui.cc:1298) | free}`.
- What each app looks into stays per app, behind `TrxCoachResolver{resolve(anchor, keys, TRect*), rows(...), sel_obj()}`.
  The core's resolver is ui.cc `co_resolve` :1359. The host's is hostui.cc:3384-3605, which moves to host
  `hostui_coach.cc`.

### 3.11 trxcols - a row of N cells, and the help area (wave 3)
- `trx_cols_row(par, x, y, w, look)` returns a `TrxColsRow{box, cell[], mk[4]}`. `trx_cols_set(r, i, text, tone)`.
- `TrxColsLook`:
  - box: none | bg+border
  - h
  - cells[≤4]: x, w, font, colour role, align, cut (none | `TRX_CUT_LONGER_SIDE`)
  - marks look and z (FIRST | LAST | NONE)
  - text y rule (centred | fixed | the settings rule hostui.cc:2235-2236 that lets the label start 1 px up at 480p)
- Constants with their golden places:

| Constant | Golden code |
|---|---|
| `TRX_COLS_SETTING` | settings rows (2206-2243: pitch shrinks to fit 4 help lines) |
| `TRX_COLS_FIELD` | WiFi static rows (2094-2118) |
| `TRX_COLS_MODES` | Picture rows, 3 cells, tag in C_HOST (2154-2169) |
| `TRX_COLS_CELLS` | Cores and ROMs, 4 unboxed cells at CM_COL_X (2035-2044, 2063-2076) |
| `TRX_COLS_FILE` | browser rows: mark, name with the middle cut, size, at pitch 26 (1664-1671) |
| `TRX_COLS_AP` | Wi-Fi pick rows (2610-2619) |
| `TRX_COLS_CFG` | config overlay rows |

- `trx_help_area(par, look)`: text under the rows, y follows the row count, the note shown in its place
  (hostui.cc:2245-2249, 2286-2293).
- The core's `trx_row`/`trx_setting_row`/`trx_status_row` become looks of trxcols in wave 5, not before.

### 3.12 trxpanel - key/value panel and list panel (wave 3)
- `trx_kv_panel(par, x, y, w, n, look)` + `trx_kv_set(p, i, key, value, tone)`.
  - `TRX_KV_COLUMN` = host: box with border, pad 7/6, pitch 22/19, key x 12 muted, value x 160/126, or after the longest
    key (browser, hostui.cc:1640-1650). Used by F7 (1833-1872), WiFi (2101-2111) and the browser's right panel (1673-1691).
  - The core's `trx_kv_row` (trxview.cc:1304-1311, value right-aligned) becomes `TRX_KV_RIGHT` in wave 5.
- `trx_list_panel(par, x, y, w, h, look)`: header line (path in F_TEXT ok colour, width given up to the pos), pos right,
  empty text, rows `TRX_COLS_FILE`, moving `TRX_MARK_BOLD` (hostui.cc:1631-1663, 1788-1822).

### 3.13 trxpage - declarative pages (wave 4)
```
struct TrxSlot { uint8_t widget;          // HEAD, NOTE, STATUS2, ICONLIST, COLSLIST, LISTPANEL, KVPANEL, HELP, BOX, TEXT
                 const void *look;        // a constant of 3.6-3.12
                 int16_t x, y, w, h;      // or a rule id (CX0, CW, "below slot k", "fit rows to help(4)")
                 const char *bind; };     // the source's name for the data
struct TrxPageSpec { const char *id; const TrxSlot *slot; uint8_t n; const char *parent; };
class TrxPageSource { public: virtual int count(const char *bind); virtual bool row(const char *bind, int i, TrxRowData *);
                      virtual void cell(const char *bind, TrxCellData *); virtual int sel(const char *bind);
                      virtual int first(const char *bind, int rows); virtual const char *foot(const char *page); };
bool trx_page_build_step(lv_obj_t *par, const TrxPageSpec&, TrxPageSource&, int step);   // T229 steps: one slot or one row per step
void trx_page_update(const TrxPageSpec&, TrxPageSource&);                                 // in place: only what differs
lv_obj_t *trx_page_obj(const char *page, int slot, int i, int part);                      // the benches' probes (hostui_test_*)
```
The build steps are the same object groups as today's `BSTEP` blocks (hostui.cc:1485-1504), so the lazy build of T229 does
the same work per pass.

---

## 4. Every host element of inventory §3 and where it lands

| Host element (golden) | Lands in | Look / parameters | Wave |
|---|---|---|---|
| Frame: top bar + rail + foot (hostui.cc:2862-2922) | trxframe | `TRX_FRAME_VIEWS`, route of 5 areas without tabs, `KEEP_VIEWS` | 2 |
| Views F1/F3/F5/F7/F8, sub-pages over F8 | trxpage specs in pages.toml (parent = settings); wave 6: MenuTree areas + hidden tabs | - | 4 (6) |
| F1 logo row (1189-1328) | trxrows `trx_icon_row` | `TRX_ICONROW_LOGO` | 2 |
| F1/F5 pictogram (1142-1156) | trxrows `trx_picto` | `TRX_PICTO_COL` | 2 |
| F1 status line (1525-1559) | trxhead `trx_status2` | word in picto colour, tail muted at measured x | 2 |
| Position "a-b of n" (4 host + 4 SDK writers) | trxpos | one spec per writer (3.2) | 1 |
| List window (listwin in host_core_nav, wifi; zip's own) | listwin.h (app/view) | margin 2, zip margin 0 | 1 |
| Selection mark (1099-1121) | trxmark | `TRX_MARK_BOLD` | 1 |
| F5 edit rows (1330-1414), info panel (1596-1599) | trx_icon_row; info = BOX slot + 2 FIT1 lines | `TRX_ICONROW_TWOLINE` | 2 |
| F8 settings rows, help, note in help's place (2203-2294) | trxcols + `trx_help_area` | `TRX_COLS_SETTING` | 3 |
| F8 power question as note + foot (host_core_ui.cc:342-350) | drawing = note + foot legend (trxhead, trxlegend); model = host library (wave 6: SDK `ask` pattern) | F_SET_ASK | 3 / 6 |
| Cores and ROMs cell list (2024-2085), scan progress note (1927-1950) | trxcols cells; progress = note text | `TRX_COLS_CELLS` | 3 |
| Cores delete: two questions, only Y = yes | model stays host_core_cm.cc; wave 6: SDK ask with `yes_keys = {Y}`, `twice` | - | 6 |
| DEL DEL / F F arm | model `hc_arm_*` stays host; wave 6: SDK `ArmKey` (second press confirms) | - | 6 |
| F3 File Browser (1631-1822) | trxpanel list panel + kv panel; sub line via trxhead | `TRX_COLS_FILE`, `TRX_KV_COLUMN` | 3 |
| F7 network panels (1833-1897) | trxpanel kv panel ×2 + note | `TRX_KV_COLUMN` | 3 |
| Rename / Wi-Fi entry panels (2521-2553, 2787-2793) | trxcard | `TRX_CARD_ENTRY` | 3 |
| Wi-Fi pick panel (2595-2623, 2672-2696) | trxcard + trxcols | `TRX_CARD_PICK`, `TRX_COLS_AP` | 3 |
| Config overlay (2624-2657, 2699-2759) | trxcard + trxcols + badges | `TRX_CARD_CFGOV`, `TRX_COLS_CFG` | 3 |
| Flow page HcPage/FmPage (3140-3160, 4330-4521, 4589-4612) | trxcard; HcPage stays the declarative model of a flow (host_core_flow.h:18-33) | `TRX_CARD_FLOW` | 2 |
| Flow pick lists (">" lines; zip 193-212, patch 164-179) | lines of the flow card (pixels unchanged); the zip window goes on listwin margin 0 | - | 1 (window) |
| Start panel (3063-3077, 4051-4119) | trxcard | `TRX_CARD_START` | 2 |
| Start confirm (3078-3084) | trxcard | `TRX_CARD_CONFIRM` | 2 |
| Picture question box (3131-3139, 2403-2448) | trxcard | `TRX_CARD_PICQ` | 3 |
| Picture page (2152-2201) | trxcols + head + note | `TRX_COLS_MODES` | 3 |
| Notes at CH-26 (per view) | trxhead `trx_note_line` | y per page | 2/3 |
| Setup wizard / update flow (3085-3115, 3196-3317) | trxcard + trxcols + badges; tour page types stay in the shared `tour.h` | `TRX_CARD_WIZ` | 3 |
| Wizard count boxes (3291-3295) | trxrows `trx_badge` | green "OK" / red number | 3 |
| Coach (3116-3130, 3320-3850) | trxcoach; resolver = host `hostui_coach.cc` | `TRX_COACH` hint WARN | 3 |
| Search overlay | already `trx_find_show` | - | - |
| Splash | already `trx_splash_*` | - | - |
| Direct start text layer (ovtext.cc:30-37, hostui.cc:5340-5358) | stays a host library (outside LVGL; D24: host-only) | - | - |
| Colour test (2806-2837) | host library page built from SDK primitives (a test of the host's own HDMI path, no pattern) | - | 4 |
| Header chips (1417-1447) | trxframe chips | `TRX_FRAME_VIEWS` chips | 2 |
| Key words (generator host_core.cc:213-377; literals elsewhere) | trxlegend; the host's 59 flow hints and Wi-Fi/rename literals stay page data (they are sentences; wording = #377) | `TRX_KEYNAMES_WORDS`, joiner 4 | 1 |

---

## 5. Build changes

1. **H0 (enabler, wave 0) - unity split of hostui.cc.** hostui.cc keeps its includes, start, run loop, keys, direct boot,
   menu picture and web pump. It `#include`s contiguous verbatim slices:
   - `hostui_help.inc` (palette, geometry, label/mark helpers: lines 98-185, 277-330, 930-1126)
   - `hostui_rows.inc` (1128-1414), `hostui_frame.inc` (1416-1505, 2862-2975), `hostui_menu.inc` (1506-1630)
   - `hostui_browse.inc` (1631-1823), `hostui_net.inc` (1824-1898), `hostui_set.inc` (1899-2295)
   - `hostui_panels.inc` (2395-2860), `hostui_flow.inc` (3036-3084, 3131-3160, 4051-4671)
   - `hostui_wiz.inc` (3085-3130, 3163-3882)
   - the `HOSTUI_RENDER_TEST` hooks (6113-7026) split per slice into `hostui_<slice>_test.inc`, still included at the end

   Steps H0a (pure slicing in file order) and H0b (move the stray parts, e.g. the `wz_*` helpers at 1967-2022, into their
   slice with forward declarations).

   Proof: the board object of hostui.cc with debug info stripped is byte-identical (the hooks are compiled out on the board).
   The bench object has the same functions with equal disassembly per function. G-H is zero. (No `__FILE__`/`__LINE__` in
   hostui.cc; the one `static_assert` at 5251 has no code.)

   Followers of the split:
   - a flatten helper `tests/hostapp/hostui_flat.sh` (expands the includes into one file) for every reader that treats
     hostui.cc as text: the sed mutants `t137_ctl` (tests/hostapp/render/run.sh:134-151), `test_hostui_start`
     (run.sh:419-425), `pages_lint.sh`, `tools/check_host_cut.py`, `tests/hostapp/neutral.py`, `tools/check_public_tree.py`
   - `host/app/sdk.toml`: the .inc files in the `headers` of the library that holds hostui.cc (line 15-16)
   - `tools/check_host_placement.py`
2. **One edit in H0 so later waves need no shared list edits:**
   - `tests/hostapp/srclist.sh:16` takes `$ROOT/app/view/*.cc` instead of naming `trxview.cc`
   - the core app Makefile (trxview.cc at line 225) adds `$(notdir $(wildcard $(PATH_SW)/../../app/view/*.cc))`
   - `tests/view/run.sh:21` globs `app/view/*.cc`

   The core srclist already takes every .cc of `app/view` (tests/coreapp/srclist.sh:10). New SDK files are archived by
   `app_build.py split` (unsized: no sized header). Their headers go to the package's `base/inc` automatically (D11.2).
3. `menu_pictos.h` and `listwin.h` move from `coreapp/src` to `app/view` with `git mv`. Remove them from `SDK_EXTRA_HDRS`
   (Makefile:358): a base source now includes them.
4. Wave 4: `host/app/pages.toml` → `tools/gen_host_pages.py` → `host/app/lib/hostpages_table.inc` (committed, `--check` in
   lint group `host`). `hostpages.cc` goes into the library `bootmenu` of `host/app/sdk.toml`. No change to `app_build.py`:
   the table is a compiled host-library source, not a `--record`, so the rule at app_build.py:370 stays.
5. Sizes: the patterns move into the base archive. In core apps, `--gc-sections` drops what they do not call, as §5 measured
   for the D3 rows (+0.04 %). G-B records host and every core app per wave.

---

## 6. The steps in order, each with its gate and size

Size = lines touched (new + changed + removed) / agent-days. Every step ends with G-L and the G-H subset of its slice, plus
G-C whenever an SDK file the core compiles changed. The coordinator runs the full G-H/G-C/G-E/G-B at the end of each wave.

| # | Step | Gate | Size |
|---|---|---|---|
| **W0** | Harness ready (other tasks: hostsim `--shots/--stats/--dump`, catalogue, golden cache, G-C key files, `ab_emu`) | golden against golden = 0 differences, twice in a row (determinism) | - |
| H0a/H0b | Unity split + list globs (§5.1-2) | object identity + G-H + G-C zero | ~7,100 moved, ~25 script lines / 0.5 d |
| **W1** T1 | trxpos, 8 writers switched | G-U, G-H, G-C | ~150 / 0.3 d |
| W1 T2 | trxfit + trxmark + listwin (git mv, unified rule, zip window). Host helpers' bodies in hostui_help.inc call the SDK; core `set_label_w`/`row_marks`/`trx_window` call the SDK | G-U (cut modes, window), G-H, G-C | ~400 / 0.7 d |
| W1 T3 | trxlegend (generator moved out of host_core.cc; host name table; host fit `WRAP2_AT_JOINER`) | G-U (every HCF_* foot string equal, FOOTS host_core.cc:287), G-H | ~250 / 0.4 d |
| **W2** W-frame | trxframe; `trx_shell` draws through it; host build_ui/update_nav/chips/foot switched | G-H, **G-C on all 20 cores × 4 modes + app mode** (the riskiest core step) | ~650 / 1.5 d |
| W2 W-icon | trxrows (icon row, picto, badge) + trxhead (head, note, status2); host menu and edit pages switched | G-H | ~800 / 1.5 d |
| W2 W-card | trxcard with FLOW/START/CONFIRM (host) and DIALOG/BAR/MESSAGE (core, ui.cc:1911-2196 moved in) | G-H (every flow page of the catalogue), G-C (dialog, bar, message, picture question key files) | ~1,100 / 2 d |
| **W3** W-coach | trxcoach, both apps; resolvers stay per app (host one in hostui_coach.cc) | G-H (wizard tours, `--tour-layouts` equal, hostsim.cc:11), G-C (a core tour) | ~700 / 1.5 d |
| W3 P-settings | trxcols (SETTING, FIELD, MODES, CELLS) + help area; settings, WiFi, Picture, Cores and ROMs switched | G-H (S9/S10 paths, scan progress via `--shot-scan`) | ~650 / 1.2 d |
| W3 P-browse | trxpanel (kv, list panel, FILE rows); browser and network switched | G-H (`_cv`/`_txp` trees, pick copy/move, inspect) | ~550 / 1 d |
| W3 P-panels | card looks PICQ/ENTRY/PICK/CFGOV/WIZ; picture question, rename, Wi-Fi panels, config overlay, wizard panel switched | G-H (wizard first start and update, T198 overlay, rename) | ~700 / 1.5 d |
| **wave end** | full G-H, G-C, **G-E**, G-B: the host draws only through SDK patterns; hostui.cc's `lv_*` calls (606 today, inventory top) are reduced to the start and the run loop | all zero | - |
| **W4** D0 | trxpage renderer + gen_host_pages.py + pages.toml + hostpages.cc; first page F7 Network | G-H, G-L (`gen --check`) | ~900 / 2 d |
| W4 D1 | F1 + F5 as specs; their build/update code deleted; hooks rewritten on `trx_page_obj` | G-H, the render unit's probes keep passing | ~500 / 1 d |
| W4 D2 | F3 as spec (modes normal/pick/inspect = bind variants) | G-H | ~450 / 1 d |
| W4 D3 | F8 + WiFi/Cores/Picture sub-pages + colour test as specs | G-H | ~650 / 1.2 d |
| **wave end** | G-H, G-C, G-E, G-B; hostui.cc page code gone (≈1,450 lines of build/update/rows) | all zero | - |
| **W5** C1-C4 | "1 standard": the core's own widgets become looks of the same patterns. C1 `trx_row`/`trx_setting_row`/`trx_status_row` → trxcols; C2 `trx_kv_row`/`trx_head`/status line → trxpanel/trxhead; C3 core legends (menuctl.cc:4093-4290, ui.cc:1990-1995, 2192) → trxlegend with the core's name table; C4 (optional) core layouts as trxpage specs | G-U (every core legend state), G-C | C1 M ~600, C2 S ~250, C3 M ~400, C4 L |
| **W6** | Engine (where this design meets the top-down one; §6.1) | G-H, G-E, G-C | XL |

Waves 0-4: about 17-20 agent-days. With 3-4 agents in parallel, about 6-8 calendar days. The A/B queue (2 Mac slots) sets
the pace more than the coding.

### 6.1 Wave 6: the engine
When it starts, every widget, text, window and legend is already shared and proven. Moving the input side is then a
question of who calls the widgets:
- The host's KEYMAP rows become SDK key-table rows (`KeyRow`, menukeytab.cc) with host intents.
- The host's views become MenuTree areas, and its sub-pages hidden tabs opened by rows (`EK_OPENS`). The synthetic-descriptor
  route of apphost.cc:296-319 is the precedent, with app mode off.
- pages.toml slots become layouts registered beside screens.cc's.
- The host-only behaviours become SDK patterns: arm key (DEL DEL, F F), Y-only double question, note-and-foot question.

The host model (host_core*) stays the host library (D3). Risk: MenuCtl (6,461 lines) carries core assumptions (CoreDesc,
settings layers, sessions). Each behaviour difference shows up in G-H/G-E. This wave is the same work the top-down design
plans, so it should be planned once, with that design.

---

## 7. Parallel split: exclusive file sets per wave

A file belongs to exactly one task within a wave. Shared lists were turned into globs in H0. Everything else is read-only
for the task.

| Wave | Task | Exclusive files |
|---|---|---|
| 0 | H0 | host/app/lib/hostui.cc, hostui_*.inc (new), host/app/sdk.toml, tests/hostapp/{srclist.sh, hostui_flat.sh, pages_lint.sh, neutral.py, render/run.sh}, tools/{check_host_cut.py, check_host_placement.py, check_public_tree.py}, coreapp Makefile (glob line), tests/view/run.sh |
| 1 | T1 pos | app/view/trxpos.{h,cc}, host_core_rows.cc, host_core_nav.cc, host_core_cm.cc, host_core_wiz.cc, coreapp/src/{menuctl.cc, screens.cc, ui.cc}, tests (its unit) |
| 1 | T2 fit/mark/window | app/view/{trxfit,trxmark}.{h,cc}, app/view/listwin.h (git mv), app/view/trxview.{h,cc}, hostui_help.inc, host_core_flow_zip.cc, host_core_flow_wifi.cc, host_core_nav.h |
| 1 | T3 legend | app/view/trxlegend.{h,cc}, host_core.cc, host_core.h |
| 2 | W-frame | app/view/trxframe.{h,cc}, app/view/trxview.{h,cc}, hostui_frame.inc, hostui_frame_test.inc |
| 2 | W-icon | app/view/{trxrows,trxhead}.{h,cc}, app/view/menu_pictos.h (git mv), hostui_rows.inc, hostui_menu.inc (+ their _test.inc), coreapp Makefile SDK_EXTRA_HDRS line |
| 2 | W-card | app/view/trxcard.{h,cc}, coreapp/src/ui.cc, hostui_flow.inc (+ _test.inc), tests/hostapp/pages_lint.sh |
| 3 | W-coach | app/view/trxcoach.{h,cc}, coreapp/src/ui.cc, hostui_wiz.inc → coach part, host/app/lib/hostui_coach.cc (new), host/app/sdk.toml |
| 3 | P-settings | app/view/trxcols.{h,cc}, hostui_set.inc (+ _test.inc) |
| 3 | P-browse | app/view/trxpanel.{h,cc}, hostui_browse.inc, hostui_net.inc (+ _test.inc) |
| 3 | P-panels | app/view/trxcard.cc (new looks only), hostui_panels.inc, hostui_wiz.inc → wizard part (+ _test.inc) |
| 4 | D0 | app/view/trxpage.{h,cc}, tools/gen_host_pages.py, host/app/pages.toml, host/app/lib/{hostpages.cc, hostpages_table.inc}, hostui_net.inc, host/app/sdk.toml, ci/lint.sh (group host) |
| 4 | D1 / D2 / D3 | pages.toml is split by page (`host/app/pages/{menu,edit,browse,settings}.toml`, joined by the generator, so each task owns its file) + its hostui_<slice>.inc + its _test.inc + its bind section `hostpages_<page>.cc` |

In wave 3, W-coach and P-panels both touch `hostui_wiz.inc`. H0b puts the coach (3320-3850) and the wizard panel (3196-3317)
into two files, `hostui_coach.inc` and `hostui_wizpanel.inc`, so the sets are disjoint. In wave 1, T1 and T2 do not overlap
in the SDK: T1 edits ui.cc/menuctl.cc/screens.cc, T2 edits trxview.cc.

Commits: each task commits in its own worktree and stages by name, with no Co-Authored-By or Claude-Session lines. The
coordinator merges a wave's branches and runs the wave gates once.

---

## 8. Risks

1. **The core's pictures drift** when `trx_shell`, `question_card` or the coach move into shared code. Mitigations:
   - verbatim moves first, with the core constant equal to the old code path
   - G-C on all 20 cores × 4 modes plus app mode, dialog, message and coach key files
   - the core's own row/kv/head widgets are consolidated only in wave 5
2. **Board speed drifts unseen.** A/B pixels cannot see a widget that rebuilds where it used to retext. Mitigation: G-H and
   G-C compare flushed pixels and flush calls per key (`--stats`). The host's tuned in-place rules (`fit1`/`set_txt` widths,
   T101; resident panels and `TrxPage`, T167; lazy steps, T229) are kept inside the patterns, not re-invented.
3. **z-order and child order.** Overlaps of same-coloured strips are pixel-neutral, but labels over frames are not
   (hostui.cc:2240). `trx_row_select`/`retext` depend on child indices. Mitigation: the order is part of the look, and the
   call position stays with the caller.
4. **Lazy build and timed emulator pictures.** ue2emu shoots at fixed waits (emu_host.sh:77, 135). If the build order
   changes, a frame in the middle of a build can differ. Mitigation: the renderer's steps equal today's `BSTEP` groups, and
   G-E compares every PNG.
5. **The 912 lines of `hostui_test_*` hooks and the render unit** (1,450 hook calls in tests/hostapp/render/render.cc) read
   statics. Mitigation: the hooks move per slice in H0, and each task rewrites the hooks of its slice on the pattern objects.
   The render unit must keep passing (coordinator, once per wave).
6. **Text readers of hostui.cc** (sed mutants "the sed changed nothing → exit 1", run.sh:139; check_host_cut S2; pages_lint)
   would silently read less. Mitigation: they read the flattened file (H0).
7. **Six modes and compact variants** double many constants (`[full/compact]`). Mitigation: G-H runs all 6 modes on every
   step that touches geometry.
8. **Catalogue gaps.** Some flow pages (restore, ESP32, guard, update) may not be reachable by keys over the mktree trees.
   Their looks are then proven by the render unit and G-E only. The harness must report the coverage per inventory §3 row.
9. **Two key-name tables in the SDK** (WORDS for the host, TABLE/"<-" for the core) until #377. This is intended (D17) and
   documented in trxlegend.h.
10. **The SDK base grows.** Each wave measures every core app (G-B). Patterns used only by the host are gc'd in core apps.
11. **Mac load.** 3-4 agents but 2 heavy slots. Mitigation: the golden side is cached, only "after" runs, catalogue subsets
    per step, one lock.
12. **Wave 6** may reveal MenuCtl behaviours that do not fit the host. It is planned with the top-down design, and waves 0-5
    stand on their own: the host then draws entirely with SDK patterns and declarative pages.

---

## 9. What the coordinator decides before W1 (technical, not UX)
- Accept the unity split (H0) as the enabler for disjoint files, or work serially on one hostui.cc.
- Where the pattern files live: `app/view` (proposed: it is the shared view layer in the base archive and outside D24's
  generic dirs, check_d24.py:49), or `coreapp/src`.
- Whether wave 6 is planned together with the top-down design (proposed), since both designs end in the same engine work.
