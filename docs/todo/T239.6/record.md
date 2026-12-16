# T239.6 D17: rebuilding the host app from the SDK. Angle: TOP-DOWN, the descriptor first

Read-only design. Tree: `integration` 4660d6b61 (the same host code as the golden f705946fd). Nothing was built, run or changed.
Every claim below names the file and line it was read from. Terms follow inventory.md: "SDK" means `coreapp/src` + `uicore/` + `app/view` + `app/edit`.
"Golden" means the host app of f705946fd (`.claude/worktrees/host-golden`, never modified).

---

## 0. Summary

1. Target: the host becomes an SDK app with its own **menu record** (`host/app/menu/*.toml`, compiled by `tools/descrec.py`, linked into the image as a C array).
   The SDK's **MenuTree/MenuCtl** read that record through a new **"frame" profile** (rail with no tab strip, the record's own key grammar, no close key).
   **SDK patterns** draw it. The host's operations are **host-library ops, states, list sources and page jobs**, registered the way a hooks core registers its ops.
2. The record replaces three hand-written tables that are data already:
   - `hostdecl.cc` (HPage, HItem, HAction; 221 lines)
   - `KEYMAP` (host_core.cc:48-172; 109 `K` and 24 `LET` rows, about 157 HcKey entries)
   - the foot patterns (host_core.cc:218-293, 33 `Foot`s)
   This is step S2. It is proven before any pixel changes: the tables generated from the record equal today's field by field, and the menusim A/B shows 0 differences.
3. The SDK menu engine needs nine features. Each is off unless a record asks for it, so the core apps' goldens and pictures stay unchanged:
   - key rows that name an SDK intent (not only an op)
   - `grammar = "own"`
   - list-source tabs (rich rows)
   - arm by a second key press
   - question variants (shown in the note line, Y-only, two steps, any other key = no)
   - legends generated from the key rows and segment patterns
   - the `[frame]` section (product, section, chips, style, start place)
   - a find-source hook
   - page jobs (`HcJob` and `HcPage` made generic)
4. Proof is in two stages per screen, so an A/B difference always points at one cause:
   - **Draw stage:** a pattern replaces a `hostui.cc` builder. The model is unchanged, so a difference is a drawing difference.
   - **Model stage:** MenuCtl and the host list sources replace host_core navigation. The pattern is unchanged, so a difference is a behaviour difference.
   - Patterns take plain data structs and never read either engine. An adapter fills them: first from `hc_*`, then from MenuCtl.
5. Gates at every step:
   - **P:** menusim pictures. The frame buffer after every key, and the page drawn whole, at 6 modes, for the host key corpus, golden against branch.
   - **M:** a HostModel walk. Every accessor after every key, plus `boot.cfg`, `host.cfg` and the file-tree hash. HostModel is the REST surface (hostdomain.cc:42, 1176).
   - **E:** ue2emu flows (REST transcripts, files, flash bytes) at S6, S7 and S8.
   - **C:** the core apps. `same_pictures.sh` over every core and the four key files, the `tests/coreapp` goldens and keywalks, and the core render bench.
6. Order:
   - S0 harness, golden captured
   - S1 build plumbing
   - S2 descriptor
   - S3 engine features, proven headless on the host record (gate M without pixels)
   - S4 frame pattern
   - S5 thirteen screen patterns in parallel
   - S6 engine switch, area by area
   - S7 flows, overlays, wizard and coach on SDK page jobs
   - S8 cleanup: `hostui.cc` and the host_core navigation code are deleted
7. Size: about 40-55 agent-days, 9-13 calendar days with 5-6 agents. S5 runs 6 agents in parallel, S6 runs 5 agents (one per area).
8. Biggest risk: image size. The host image has 342,872 bytes left in the slot (spec §5, 1,623,196 of 1,966,068). MenuCtl, ui and screens linked into the host must fit there.
   S1 measures this with a link probe. If it does not fit, that is a stop for Alex (the recovery blob is 181,756 bytes of the image).
   Second risk: FileMgr against the host browser. FileMgr reads through CoreFs, NetFs and DiskFs (run.cc:636-637), where a `.d64` is a folder; the host browser lists plain FatFs.
   The design gives FileMgr a "plain" profile. If that profile would change a core's F3 pictures, it is Alex's decision.

---

## 1. What the code says today (the facts this design rests on)

| Fact | Where |
|---|---|
| The build refuses a host app that has a record: `kind == "host" and (desc or a.get("record") or start != "own")` | tools/app_build.py:370-371 |
| Blobs must be `*.app` files | tools/app_build.py:374-375 |
| `--record` is compiled and passed for cores only | tools/sdk_core_app.sh:44-49 |
| `start = "own"` drops `coreapp.cc` from the link | app/lib/appbuild.mk:25 |
| The host TOML B: `kind = "host"`, `start = "own"`, `sources = ["hostapp.cc"]`, seven libraries | host/app/sdk.toml:3-54 |
| The record format (sections 1-25). Key rows (section 18) carry layout or node, lo/hi, `do` = op / decline / swallow, op, value, flags, when, and a legend label | coreapp/src/descrec.h:63-70; tools/descrec.py:1755-1800 |
| Key names in the TOML (`up`, `return`, `esc`, `f1` ...) | tools/descrec.py:1781-1784 |
| `KEYS_MAX = 64`; `[sizes] rec_keys` raises it per app | tools/descrec.py:1766; tools/app_build.py:73 |
| Record without data sections + synthetic CoreDesc + `contrib_merge` + `new MenuCtl` + `set_app_mode(true)`: the route by which something that is not a core gets SDK screens | coreapp/src/apphost.cc:296-327 |
| `app_mode` means no rail (`TrxRoute.app_mode`) and the KS_APP stage | app/view/trxview.h:68-72; coreapp/src/menuintent.h:25 |
| MenuCtl stages, in order: KS_FIND .. KS_MAIN. KS_CORE (the record's key rows) comes before KS_MAIN | coreapp/src/menuintent.h:15-33 |
| The SDK intents, with names for each id (`menu_intent_by_name`) | coreapp/src/menuintent.h:35-82, 121 |
| Fixed entries enter only a TW_SYSTEM tab | coreapp/src/menutree.cc:848-874 |
| States are getters (`state_fn get`), so a host state reads the host model with no copy | coreapp/src/ops.h:130-135, 184 |
| A list view (PL_LIST): rows from a state text, RETURN calls op(index). PickRow has value, label, right, tone, side[3] | coreapp/src/menuctl.h:489-507; coreapp/src/picklist.h:15-26 |
| Shell geometry: rail 148/124, top 36/34, strip 38/34, foot 28/26 | app/view/trxview.cc:73-76 |
| Host geometry: top 40/34, nav 170 (compact: measured), foot 30/40 | host/app/lib/hostui.cc:118-120 |
| Host frame: "TRX64" in montserrat_24, "host" in ok colour at x 100; 5 nav boxes of 38 px at a pitch of 42 with a key box; foot on surface, left-aligned F_SMALL, two lines when compact | host/app/lib/hostui.cc:2861-2922 |
| Host cursor: clamp, no wrap. Page: `sel_page` stops at the ends | host/app/lib/host_core_nav.cc:434-487 |
| MenuCtl cursor: clamp, no wrap | coreapp/src/menuctl.cc:1381-1425 |
| HostModel (the REST boundary) is implemented headless by HcModel; hostdomain reads only HostDecl + HostModel | host/app/lib/host_core_model.cc:58, 599; host/app/lib/hostdomain.cc:42, 321, 387, 426, 1176 |
| Host flows are already stepped jobs whose pages are data (`HcPage`, `HcJob::step`) | host/app/lib/host_core_flow.h:18-62; host/app/lib/host_core_job.h |
| The core app's coach is a copy of the host's (`co_*`) | coreapp/src/ui.cc:1276-1286 |
| The host main loop: steps a job if one runs; service pass; up to 24 keys, then one update and one render | host/app/lib/hostui.cc:5935-5990 |
| The host start: `ultimate_main`, `hostcfg_install_board()`, `hostui_run()` | host/app/lib/hostapp.cc:65-98 |
| menusim builds another tree (`--tree`); `same_pictures.sh` compares the frame buffer after each key, pixel by pixel | tools/menusim/run.sh:9-10; tools/menusim/same_pictures.sh:1-9 |
| hostsim drives the host through `hostui_test_init/key/pump/mode/dump` | tools/menusim/hostsim.cc:15-19 |
| hostui.cc has 120 `hostui_test_*` hooks (912 lines, :6115-7026) used by the render benches | host/app/lib/hostui.cc |

---

## 2. Target architecture

```
                 host/app/menu/*.toml  (the host's menu record: frame, route, nodes, key rows, legends, API catalogue)
                        |  tools/descrec.py (S2 sections 26-28) -> out/apprec.c (const uint8_t app_record[])
                        v
 +-------------------------------- SDK base ---------------------------------+
 | descrec.cc  -> DescRecord -> descrec_app() -> synthetic CoreDesc           |
 | menutree.cc -> MenuTree (areas F1 F3 F5 F7 F8, hidden page tabs)           |
 | menuctl.cc  -> MenuCtl in the frame profile (grammar own, arm, questions,  |
 |                list-source tabs, legends, page jobs, find source)          |
 | menuapp.cc  (new) the machine-less menu runtime: keys (usb, matrix),       |
 |                uicore pump, tick hook, render, job stepping               |
 | ui.cc       shell_info from [frame]; screens.cc dispatches the layouts     |
 | app/view    trx_shell + TrxFrameStyle NAV; the new patterns (one file each)|
 | uicore      UicDomain (unchanged)                                          |
 +----------------------------------------------------------------------------+
                        ^ ops, states, list sources, page jobs (registered by name)
 +------------------------------ host libraries ------------------------------+
 | bootmenu: entries + boot.cfg commands, start, direct boot, snapshot,       |
 |           config overlay source, wizard player                             |
 | hostcore: HostDomain (REST) + HostModel over MenuCtl, host ops of F3/F7/F8,|
 |           fileops/wifi/zip flows, hostfs                                   |
 | install (Cores and ROMs), media (format), flash, esp32, webui: unchanged   |
 |           roles, they gain ops                                             |
 | hostapp.cc: ultimate_main + the startup, then menuapp_run(...)             |
 |           (D16: the own start stays, it is only the start)                 |
 +----------------------------------------------------------------------------+
```

What is SDK base (generic, no core or host name, D24):
- The engine: descrec, menutree, menuctl, menuapp, ui, screens.
- Every pattern (frame style NAV, logo list, entry list, two-panel browser, kv panels, item list with help area, cells, pick panel, entry panel, overlay pick, flow page, start panel, question box, wizard pages, coach, swatches).
- The page-job model (HcJob/HcPage made generic).
- The key-name table (both styles).
- The position text "a-b of n".
- The key sources (USB + C64 matrix).
- The hardware text layer (`ovtext` moves to the base).
- `menu_pictos.h`, which is in the base already.

What is a host library (host/app/lib):
- Everything that knows `boot.cfg`, `host.cfg`, a `.cor`/`.cfw`/`.txu`/`.txp`, the flash, the ESP32, the boot sequence, the REST catalogue mapping (HostDomain), and the flows' logic (`host_core_flow_*`).
- These export ops, states, list sources and page jobs. They draw nothing.
- `host_core_nav.cc`, `host_core_ui.cc`, `host_core.cc` (KEYMAP, foots, `hc_ui_input`), `hostdecl.cc` and `hostui.cc` are gone at the end (S8).
- What of their logic is domain logic (boot.cfg commands `hc_entry_*`, the browser listing `hc_browse_*`, arms as domain state, notes) moves into op handlers.

What is declarative data:
- `host/app/menu/frame.toml`, `route.toml`, `f1.toml`, `f3.toml`, `f5.toml`, `f7.toml`, `f8.toml` and `api.toml`. These are split per area so that agents work on disjoint files.
- `[app] record` takes a list, merged by `descrec.py` (section 7).
- The existing `wizardFlow.toml`, `updateFlow.toml` and `tours/*.toml`.
- `host/app/sdk.toml` with `[app] record = [...]` and `[sizes] rec_keys = 256`.

### 2.1 The engine profile, from the record's `[frame]` section (new record section 26)

```toml
[frame]
product = "TRX64"            # hostui.cc:2865
section = "host"             # hostui.cc:2872, drawn in the ok colour (style nav)
style   = "nav"              # TrxFrameStyle: top 40/34, rail 170/measured, nav item 38 at pitch 42 with key box, foot 30/40 left-aligned, compact two lines
strip   = false              # no tab strip in any area (ui.cc:242 does this today for F7 only, by name)
grammar = "own"              # stages KS_ALIAS, KS_PAGING, KS_VOLUME, KS_MAIN off: only the record's key rows (KS_CORE) and KS_FIND, KS_TOUR, KS_PICK, KS_ENTRY, KS_BUSY, page job
close   = false              # MI_CLOSE / MI_LEAVE do nothing (the host has no menu to close)
start   = "F1"               # goto_spec at open (menuctl.h:129)
chips   = ["host.chip.net", "host.chip.usb", "host.chip.sd", "host.chip.host", "host.chip.app"]   # states whose text is the chip; a "<state>.tone" state colours it (hc_chips, HcChip)
keys    = ["usb", "matrix"]  # menuapp's key sources (hostui.cc:209-247 host_getch_nowait / host_getch)
find    = "host.find"        # the search overlay's rows come from this list source (E8)
tick    = "host.tick"        # called every pass of menuapp (status polling, web pump, picture tick: hostui.cc apply_updates, picture_tick, web_pump)
```

A record with no `[frame]` section (every core) takes none of these paths. That is the rule that keeps the core pictures unchanged.

---

## 3. The host's descriptor (the record)

### 3.1 What it holds, and from where

| Record part | Replaces | Record mechanism |
|---|---|---|
| `[[area]]` F1 "Boot menu", F3, F5, F7, F8, each with one tab; titles from HPage | hostdecl.cc:138-147 (PAGES), `nav_title`, hostui.cc:145-152 | section 1 area/tab (existing); `n` printed, strip off |
| hidden page tabs `settings/wifi`, `settings/cores`, `settings/picture` (parent `settings`), `net/colors` (parent `net`) | `hd_current_page` (hostdecl.cc:208-221), the `wm_mode`, `cm_mode`, `pm_mode`, `cpat` modes (host_core_nav.h HcNav) | MenuTab `page`, `parent` (menutree.h:111-112), layout attr `hidden` |
| `[[node]]` per HItem: kind state/op; attr `id=settings.boot` (the stable REST id), `help=@...`, `step=host.set.step`, `toggle` | hostdecl.cc:104-135 (ITEMS) | section 1 node (existing); `state` = getter of the host library |
| `[[key]]` rows: about 157 HcKey entries, in the order `hc_resolve` walks them | host_core.cc:48-172 | section 18 + E1 (`intent =`), `when` = context states |
| `[[legend]]`: 33 foot patterns, segments `"%/% select"` with the intents they name | host_core.cc:218-293 | new section 27 (E6) |
| `[[action]]`: the API catalogue (name, title, kind, view, src, field, dir, flags, ask, mode, when) | hostdecl.cc:15-101 (HAction), row-action lists | new section 28, read only by HostDomain (host library) and the find source |

### 3.2 How the KEYMAP's semantics become record rows, exactly

`hc_resolve(ctx, key)` (host_core.h:94) walks: the global entries first (not in HCX_PICTURE or HCX_FIND), then the context's own entries, first match wins, then HCX_LIST (`hc_ctx_is_list`).

The generator writes, for each tab (`node = <tab id>`), in this order:
1. The picture-wait rows, `when = "host.ctx.picture"`. `HC_KEY_ANY` becomes `key = "any"`, which is the KEY_ANY of the record (descrec.py:1770).
2. The find rows, `when = "host.ctx.find"`.
3. The global rows, `when = "!host.ctx.modal"`.
4. The context rows, one `when` state per HCX_* context that can stand on this tab. Example: on tab `browse`, these are `host.ctx.browse`, `host.ctx.browse_pick`, `host.ctx.browse_inspect`, `host.ctx.browse_ask` and `host.ctx.browse_ask_reg`.
5. The list defaults (HCX_LIST), each only where the context's own entry does not take the key. The generator drops those rows, as `hc_key_name` does at host_core.cc:207.

The `do` of each row is one of two things:
- **An SDK intent** (E1: `intent = "move", value = -1`; `"page"`; `"area"`; `"back"`), where the trace A/B (gate M) shows that the SDK's intent does what the host's did.
- **A host op** (`op = "host.entry.start"`, flags `pass_key` when the op needs the key), everywhere else.

The op names equal `hc_act_name()` with the prefix `host.` (host_core.h:47-74). So `hc_act_by_name` (REST "intent by id") and the web page's queued intents (`HC_ACT_KEY`, host_core.h:85-89) keep their names. `HC_KEY_NONE` intents (web.start, web.default, web.video) have no key row. They are `[[action]]` entries the service queues.

### 3.3 Example (shape only; the generator writes the real file from the C tables in S2)

```toml
[[area]]
key = "F1"
name = "Boot menu"
  [[area.tab]]
  id = "menu"
  name = "Boot menu"
  widget = "nodes"
  layout = "logolist;rows=host.entries;note=host.note;status=host.menu.status;sub=host.menu.sub;pos=pos"

[[key]]
node = "menu"
key = "up"
intent = "move"
value = -1
when = "host.ctx.menu"

[[key]]
node = "menu"
key = "return"
op = "host.entry.start"
when = "host.ctx.menu"

[[key]]
node = "menu"
key = "del"
op = "host.entry.remove"
arm = true          # E3: the first press arms (the op says the note), the same key on the same row confirms, any other key drops
when = "host.ctx.edit"

[[legend]]
id = "menu"
node = "menu"
when = "host.sel.configs"     # F_MENU; the next legend without `when` is F_MENU_PLAIN
seg = [["%/% select", "intent:move:-1", "intent:move:1"], ["% start", "host.entry.start"], ["% configs", "host.config.list"],
       ["% check entry", "host.entry.recheck"], ["% picture", "host.picture.step"]]
```

Key names in legends come from one SDK table with two styles:
- **host style:** `name_of`, host_core.cc:173-199. `KEY_ESCAPE` and `KEY_BREAK` are both "ESC".
- **core style:** `legend_key_name`, menuctl.cc:4071-4090.

The core's literals stay as they are until #377 (D17: "Changes of wording (#377) come after, once, in the pattern").

---

## 4. Engine changes (each one off without a `[frame]` section or the new record words)

| # | Feature | Files | Behaviour for a core |
|---|---|---|---|
| E1 | A key row may name an SDK intent. Section 18 `do = 3` ("intent"): its `op` word holds the intent name (menu_intent_by_name, menuintent.h:121), its `value` the arg. MenuCtl::core_row_next/run_row_op (menuctl.h:307, 310) make a MenuIntent of it instead of MI_OP | tools/descrec.py (key rows), coreapp/src/descrec.cc, menuctl.cc `run_row_op`/`resolve_from` | no record has `do = 3`: unchanged |
| E2 | `grammar = "own"`: `stage_on` (menuctl.h:305) reports KS_ALIAS, KS_PAGING, KS_VOLUME, KS_MAIN off. Their meaning comes from the record's rows | menuctl.cc | no `[frame]`: unchanged |
| E3 | Arm by a second key press: key row flag `arm` (new KF_ARM 512). The first press calls the op with `phase = 0` (arm; the op's answer is the note, a refusal does not arm) and records key, row index and token. The same key on the same row calls `phase = 1` (yes). Any other key, page change or `rebuild` calls `phase = 2` (no or gone) first, then the key goes on as the host does (`HcKeyArm`, host_core_nav.h:140-152). An API to arm, confirm and disarm by token is added for HostModel::arm/confirm/disarm (hostmodel.h) | menuctl.{h,cc}, menuintent.h, descrec | no row has the flag |
| E4 | Question variants: begin_confirm gains a style struct. `show = "row"` (today) or `"note"` (the text in the tab's note line). `yes = "return"` or a key list (`"yY"`). `others = "back"` (today: `<-` no) or `"any"` (every other key is no, F8 power, F3 replace). `steps = 1` or `2` (Cores delete asks twice, host_core_cm.cc:250, 302). The legend comes from section 27 | menuctl.{h,cc} | default struct = today |
| E5 | List-source tabs: layout attr `rows=<name>` makes `rows()`, `row()` and `item()` read a registered **ListSrc** (new `coreapp/src/listsrc.{h,cc}`: count, row(i, ListRow*), icon(i) -> 32x32 RGB565 + generation, user). `sel_[a][t]` and `first_[a][t]` stay MenuCtl's. RETURN and key-row ops get `index` (as `list_call`, menuctl.h:507). `ListRow` is generic: title, sub, value, ver, tile, badge[2] {text, tone}, picto (0..2, -1 none), def, dim, mark, cells[4] | listsrc.{h,cc} new; menuctl.cc rows/row/item/move | no tab has `rows=` |
| E6 | Legends from section 27: `footer_legend` (menuctl.h:205) takes the first legend of the open tab whose `when` holds, fills each `%` with the key name of the first row that names that intent or op on this tab (host style), and joins segments with four spaces (host_core.cc:299-322). The paging suffix comes from the same section (`hc_foot_page`, host_core.cc:370-377) | menuctl.cc, descrec | no section 27: footer_legend_keys as today |
| E7 | `[frame]` section 26 read into `MenuCtl::frame()`. `ui.cc shell_info` (ui.cc:133-206) takes product, section, chips (states) and style from it, plus the foot as the legend with no `legend_fit` (the host wraps instead, hostui.cc:2898-2907). `build_route` takes `strip = false` | ui.cc, menuctl.h, descrec | no frame: today's code path |
| E8 | Find source: `find_build` takes its rows from the ListSrc named by `[frame] find` (the host's `hc_find_*` sources: HAF_FIND actions and rows) | menuctl.cc find_build | null: today |
| E9 | Page jobs: `HcJob` and `HcPage` become the SDK's `PageJob` and `TrxFlowPage` (new `coreapp/src/pagejob.h`, pure: the bodies of host_core_job.h). `MenuCtl::begin_page_job(PageJob*)`: while it runs, every key goes to `step({key})`, `pump()` steps it with no key (the host's `sj_pump`, hostui.cc:5948), and the pattern draws `page`. The foot shows `page.hint` when `hint_foot` is set | pagejob.h new; menuctl.{h,cc}; host flows include pagejob.h (`typedef` for the old names, so the flow files do not change in S7) | no job: unchanged |

What the record reader gains:
- Sections 26 (frame), 27 (legends) and 28 (actions); `do = 3`; `arm`; the layout attributes are free text already (contrib.h `ui_attr`).
- `descrec_app(const DescRecord&, CoreDesc *out)`: the synthetic CoreDesc of an app record, the code of apphost.cc:296-313 made a function. apphost uses it too.
- The record version stays 6. Sections 26-28 follow the rule of 23-25: "need no core section" (descrec.h:89).

The machine-less runtime `coreapp/src/menuapp.{h,cc}` (new): `menuapp_run(const uint8_t *rec, uint32_t n, const MenuAppEnv *env)`. It does what `hostui_run` does:
- runs the job if one runs
- runs the uicore pass
- takes up to 24 keys, then one update and one render (hostui.cc:5935-5990)
- calls the tick op
- calls `ui_menu_render`

The key sources are a base file `coreapp/src/keyin.{h,cc}`: USB + the C64 matrix (hostui.cc:164-247, `MatrixHost`, `Keyboard_C64`, both Gideon's and in the base already).

---

## 5. Where every host element of inventory section 3 lands

| Host element (inventory section 3) | Lands in | How it keeps the golden picture | Core impact |
|---|---|---|---|
| Frame: top bar + rail + foot (hostui.cc:2862-2922) | SDK `trx_shell` + **TrxFrameStyle NAV** (P1); chips from `[frame] chips` (states of bootmenu/hostcore over `hc_chips`) | the NAV numbers are hostui.cc's (top 40/34, NAV_W 170 / `nav_w_compact`, nav pitch 42, box 38, key box 30x22 at 14,8, foot 30/40 on surface, label 14,6) | CORE style = today's numbers (trxview.cc:73-76) |
| Views F1/F3/F5/F7/F8 | record areas, one tab each, `strip = false`; sub-pages = hidden page tabs | the rail draws 5 entries in route order; V_COLORS has no entry (hidden tab) | none |
| F1 logo row | SDK **logo list** layout (P2) over ListSrc `host.entries` (bootmenu: `hc_row_entry`, host_core_rows.h HcEntryRow) | build_mrow/fill_mrow geometry moved (hostui.cc:1189-1414), version column `ver_col_w` (:1170-1180), badges (:1128-1135, :1184-1187) | no core uses it |
| F1/F5 pictogram green/yellow/red | SDK widget `trx_picto` (P2) from `menu_pictos.h` (already in the base); `ListRow.picto` | the A8 masks and colours of hostui.cc:1142-1156 | none |
| F1 status line | logo-list layout's status line from the state `host.menu.status` (word + tone + `hc_entry_auto_text`) | menu_status (hostui.cc:1525-1559) moved | none |
| Position "a-b of n" | SDK `trx_pos_text(first, count, total, style)`; host style = `hc_pos_text` (host_core_rows.cc:221-229) | used by every host layout; host writers `hc_browse_pos_text`, host_core_cm.cc:171, host_core_wiz.cc:1141 call it | core writers stay (ui.cc:404-427 adds "(n above, n below)"); unification later, #377 |
| List window | `listwin` (base, listwin.h) through MenuCtl `first_`/`page`; the zip pick's own window (host_core_flow_zip.cc:196-197) becomes the SDK pick | same margin 2 | none |
| Selection mark, 4 strips | `trx_row_select` gains a style (frame + left bar of `marks_build`, hostui.cc:1101-1121) | style NAV = the host's strip widths | default = today |
| F5 edit rows + info panel | SDK **entry list** layout (P3) over `host.entries` (edit style), info panel lines from states `host.edit.auto`, `host.edit.menu`; sub line from the tab | build_edit/build_erow/fill_erow moved (hostui.cc:1335-1629); the sub literal stays a state text (hostui.cc:1593) | none |
| F8 settings rows | SDK **item list** layout (P6): record nodes (state + step ops) with the help area under the rows and the note in the help's place (S9) | build_settings/update_settings moved (hostui.cc:2203-2294); pitch rule of S9 | none |
| F8 power question as note + foot | E4 `show = "note"`, `others = "any"`, legend F_SET_ASK | same text (host_core_ui.cc:342-350) | none |
| Cores and ROMs cells | SDK **cells** layout (P7) over ListSrc `host.cm` (install: `hc_cm_line`, `hc_cm_cell`); scan progress in the settings note through the page job's progress hook (`CmFs::progress`, S10) | build_cm/cm_update moved (hostui.cc:2024-2085), the 150 ms draw rule kept in the op | none |
| Cores delete: Y-only double question | E4 `yes = "yY"`, `steps = 2`, `others = "any"` | texts unchanged (host_core_cm.cc:250, 302) | none |
| DEL DEL / F F arm | E3 `arm` on the key rows of `entry.remove`, `browse.delete`, `wifi.forget`; HostModel arm/confirm/disarm over MenuCtl's arm API | the note is the op's answer, as today | none |
| F3 File Browser | SDK **two-panel browser** layout (P4). Model: FileMgr with a **plain profile** from the record (`[browser] fs = "plain"`, no marks, clipboard, viewer or sheet; parent row, "more not shown" row, sizes as `hc_browse_row`), the media level as FileMgr's; the right panel (`HcPanel`: manifest or medium keys, msg, err) from the state group `host.panel.*`; file actions as key rows (A, S, C, M, DEL, F, Z, U, R, P) with ops of bootmenu/hostcore/media/flash; copy/move pick and inspect as `when` states of the browse tab | build_browse/update_browse/browse_right_update moved (hostui.cc:1631-1822) | FileMgr profile default = today. **Fallback**: if the plain profile changes a core picture or `test_*` of FileMgr, the host keeps `hc_browse_*` as ListSrc `host.files` (D2's "F3 from the SDK" then holds for the pattern, not the model): Alex's call |
| F7 network panels | SDK **kv panels** layout (P5): two panels of 4 lines from `HcNetTexts` states | build_net/update_net moved (hostui.cc:1833-1897) | none |
| Rename / WiFi entry panels | SDK **entry panel** pattern (P8) over `LineEdit` (shared already): the host's rename page (`HcRenamePage`) and the WiFi entry (`HcWifiEntry`) become page jobs that draw it | build_rename (hostui.cc:2521-2553), we_draw (:2787-2793) moved; key lines stay op text | the core's `DK_TEXT` card is not touched |
| WiFi pick panel (3 columns) | SDK **pick panel** pattern (P8) over a `PickRow` with `right` and `side[0]` as the 3rd column, tone on the last | wl_fill (hostui.cc:2672-2696) moved | PickRow gains nothing new (right + side exist, picklist.h:15-26) |
| Config overlay (dimmer, auto/patch badges) | SDK **overlay pick** pattern (P9) driven by a page job of bootmenu (`hc_cfgov_pick`, host_core_cfgov.cc:542) | build_wifi_panels :2624-2657, oc_fill :2699-2759 moved | none |
| Flow page (HcPage / FmPage) | SDK **flow page** pattern (P10) over `TrxFlowPage` (E9) | fm_apply/fm_draw/fm_close (hostui.cc:4386-4521) moved, the frame tone, 8 toned lines, pct, bar (`trx_pbar`), key line | the core's AppDlg card is not touched |
| Flow pick lists (">" text lines) | stay page text in the identity phase (they are lines of `HcPage`, drawn by P10) | unchanged text | none |
| Start panel; start confirm | SDK **start panel** + **question box** (P10) driven by bootmenu's start job | build_start :3063-3084, start_screen_* :4051-4119 moved | none |
| Picture question box; Picture page | P10 question box (host style); Picture page = hidden tab `settings/picture` with the SDK pick-modes model (`begin_pick_modes`, picmodes, shared) drawn by the item list layout in its "modes" form | pq_update :2403-2448, build_pm/pm_update :2152-2201 moved | core's `ui_picture_question` (ui.cc:2182-2196) keeps its style |
| Notes (per view at CH-26) | a state per note (`host.note`, `host.nnote`, tone `.tone`) named by the tab's layout (`note=`); each layout draws it where the host does | `hc_note_set` stays the host's (host_core_nav.h:108) | none |
| Setup wizard / update flow pages + count boxes | SDK **wizard pages** pattern (P11: page types picture, folders, roms, tour and the count boxes) drawn from `HcWizView`; the player (host_core_wiz.cc) stays a host page job in this rebuild | build_start :3085-3115, wz_fill :3196-3317 moved | `TOUR_TYPES_CORE` unchanged |
| Coach | SDK **coach** pattern (P12) in app/view: hostui.cc:3320-3850 and ui.cc:1286-1620 made one, with the differences as a style | both call it; host style and core style each reproduce their own today | core style = ui.cc's current numbers, proven by C |
| Search overlay | SDK find (shared already) + E8 source | unchanged drawing | none |
| Splash | shared already (`trx_splash_*`) | unchanged | none |
| Direct start text layer (ovtext) | `ovtext.{h,cc}` moves to the base (no LVGL, hardware text layer); bootmenu calls it | unchanged | none (no core calls it) |
| Colour test | SDK **swatches** pattern (P13), hidden tab `net/colors` | build_colors/update_colors (hostui.cc:2806-2837) moved | none |
| Header chips | `[frame] chips` (E7) | the host chip widget `chip()` (hostui.cc:1417-1447) goes into the NAV frame style | core chips unchanged |
| Key words | E6 legends with host style names; flow hints, WiFi key lines, rename, start hint and progress notes stay op-produced text in this rebuild (identity) | unchanged text | none |

`menurows.cc` (the row cache file `Flash:/menu.rows`), `menukeys.cc` (the C= latch), `menusnap.cc` (the saved picture) and `directboot`/`startfile`/`faststart` are start and data code of bootmenu. They draw nothing (inventory 2.2) and stay host library.

---

## 6. New SDK patterns, and the parameters that keep both pictures

Each pattern is one new file (disjoint for parallel agents), takes a plain struct, never reads MenuCtl or `hc_*`, and has a host style whose numbers are copied from the `hostui.cc` lines named here. A layout (`coreapp/src/layout_<name>.cc`) maps MenuCtl + ListSrc + states into the struct. `screens.cc` gets one dispatch line per layout (one owner, section 9).

| P | Pattern | File(s) | Host parameters (from) | Core use, and its parameters |
|---|---|---|---|---|
| P1 | Frame style NAV: top bar (product F_TITLE, section word in `ok`, chips box CHIPS_W = 770, compact SW - 130, at the right, hostui.cc:927), nav column (box 38 at 14 + 42 i, accent bar 3, key box, title F_TEXT or compact F_SMALL with dots), foot (surface, line on top, left label F_SMALL, compact two lines wrapped between segments) | app/view/trxview.{h,cc} (`TrxFrameStyle`, `trx_shell` reads it), app/view/trxframe_nav.cc | hostui.cc:118-120, 155-167 (`nav_w_compact`), 1417-1447 (chips), 2861-2922 | style CORE = trxview.cc:73-76 and `nav_item`/`tab_item` (:177-209): every core picture unchanged |
| P2 | Logo list + pictogram: icon tile 48 / image 32x32 RGB565, name, version column shared by the list, core-type badge L/P, pictogram, "auto" badge, configs badge or marker, status line, position, empty hint | app/view/trx_logolist.cc, coreapp/src/layout_logolist.cc | hostui.cc:1124-1414, 1508-1586 | none |
| P3 | Entry list + info panel | app/view/trx_entrylist.cc, coreapp/src/layout_entrylist.cc | hostui.cc:1335-1414, 1588-1629 | none |
| P4 | Two-panel browser (left list with mark + name cut in the middle + size; right panel title + 7 key/value lines + msg + err; sub line; note) | app/view/trx_browser2.cc, coreapp/src/layout_browser2.cc | hostui.cc:1631-1822 | none (the core's `build_library`, screens.cc:1077, unchanged) |
| P5 | kv panels (two panels of 4 key/value lines, title, sub, note) | app/view/trx_kvpanels.cc, coreapp/src/layout_kvpanels.cc | hostui.cc:1833-1897 | none |
| P6 | Item list + help area (rows name + value, toggles as text, S9 pitch rule, help under the rows, note in its place; modes form for the Picture page: name + Hz + tag) | app/view/trx_itemlist.cc, coreapp/src/layout_itemlist.cc | hostui.cc:2152-2294 | none |
| P7 | Cells list (head line, up to 24 lines with 3 more cells at fixed columns, position, note) | app/view/trx_cells.cc, coreapp/src/layout_cells.cc | hostui.cc:1915-1918, 2024-2085 | none |
| P8 | Pick panel (3 columns, tone on the last, message, key line in the panel) and entry panel (title, sub, input box with cursor bar, message, key line) | app/view/trx_pickpanel.cc | hostui.cc:2521-2553, 2595-2623, 2658-2696, 2762-2793 | none |
| P9 | Overlay pick (72 % dimmer, panel, title cut before " - start with", one-line rows, badges, message) | app/view/trx_ovpick.cc | hostui.cc:2624-2657, 2699-2759 | none |
| P10 | Flow page (frame tone, title, 8 toned lines, input, pct beside the last line, bar, message, key line), start panel (title, step, pct, bar, hint, error), question box (centred: title, two lines, key line) | app/view/trx_flowpage.cc | hostui.cc:3063-3160, 4051-4119, 4330-4612, 2403-2448 | none (AppDlg cards unchanged) |
| P11 | Wizard pages (panel 2 px frame, title, text, position, two-column rows with marks, green/red count boxes, foot1, foot2, note) | app/view/trx_wizard.cc | hostui.cc:3085-3115, 3196-3317 | none |
| P12 | Coach (transparent root, 4 mark strips, connector, panel title/pos/text/hint, placed by the shared `tour_place`) | app/view/trx_coach.cc | hostui.cc:3116-3130, 3320-3850 | ui.cc:1276-1620 calls it with style CORE (its numbers today) |
| P13 | Swatches (colour test) | app/view/trx_swatches.cc | hostui.cc:2806-2858 | none |

Common rules:
- Fonts and colours are `trx_theme()`'s, as `hostui.cc` uses them now (hostui.cc:95-112).
- Object order and z-order are the builder's own. A pattern builds its objects in the same order as the builder it replaces, so overlaps draw the same.
- The "update in place" behaviour of the builders (`set_txt`/`set_txt_mid` widths kept in user data, hostui.cc:975-1010; `fit1`, :301; lazy build `BSTEP`/`EN`) moves with them. The per-key frame buffer (gate P, without a redraw) then sees the same invalidated areas.

---

## 7. Build changes

1. **tools/app_build.py:**
   - :370-371 allows `kind = "host"` with a record. A host still has no `desc` and `start` stays `"own"` (D11.1 as D16 limits it).
   - New `[app] record = "file.toml"` or a list: the TOML files are merged (in the given order) and compiled with `descrec.py` against the app's `[sizes]` (the `cmd_record` path, :153-159).
   - A host record is written as `out/rec/apprec.c` (`const uint8_t app_record[]; const uint32_t app_record_n;`) and compiled into the link. This is the same idea as `tools/gen_base_ui.py` making `base_ui.inc`, and it works the same for the native menusim build.
   - `--record` stays for cores.
2. **app/lib/appbuild.mk:** `APP_RECORD_C := $(OUT)/rec/apprec.c` added to the objects when set (one line + one rule).
3. **tools/sdk_core_app.sh:44-49:** compiles the host record too (no `--record`; the TOML B names it). The S5 privcheck is unchanged.
4. **host/app/sdk.toml:**
   - `record = ["menu/frame.toml", "menu/route.toml", "menu/f1.toml", "menu/f3.toml", "menu/f5.toml", "menu/f7.toml", "menu/f8.toml", "menu/api.toml"]`
   - `[sizes] rec_keys = 256` (about 157 rows today), `rec_binds` if needed
   - new library `hostmenu` (hostops_*.cc, hostmodel_menu.cc, the ListSrcs)
   - `bootmenu` loses `hostui.cc` in S8
5. **tools/descrec.py and coreapp/src/descrec.cc:** sections 26-28, `do = 3`, the `arm` flag, list merge of several TOML files (the order is the file order), `tools/test_descrec.py`.
6. **tests/hostapp/srclist.sh** (the native host build that menusim and the benches use) gains the base files the host now links (menuctl, menutree, ui, screens, layouts, listsrc, pagejob, menuapp, keyin stubs) and `apprec.c` from the same generator. `tests/coreapp/srclist.sh` gains the new pattern files (the core links the coach).
7. **tools/menusim/hostsim.cc** (this tree) keeps the five entry points it calls (`hostui_test_init/key/pump/mode/dump`, hostsim.cc:15-19). In the new host they live in a test-only `host/app/lib/hostsim_api.cc` over menuapp: init(cfgtext), key(k) through the runtime's key path, pump, mode, and dump = the HostModel walk. They are not in the board image (`[placement] test`).
8. **ci:**
   - `ci/lib.sh link_host_app` is unchanged (it calls `sdk_core_app.sh host`).
   - `tools/check_host_placement.py` learns `hostmenu` and refuses `hostui.cc` after S8.
   - `tools/check_d24.py`: the new base files name no core.
   - `host/layers.txt`: nothing.

---

## 8. Steps, gates and size

Gate legend:
- **P:** menusim pictures, golden against branch, host, modes 1080p, 720p, 800x600, 1024x768, 576p and 480p, the host key corpus (S0), frame buffer after every key + page drawn whole. 0 differing pixels.
- **M:** the HostModel walk after every key of the corpus: `view`, `mode`, `wifi_page`, `cores_page`, `picture_pending`, `find_open`; `rows`/`row`/`cursor` of `entry` and `file`; `field` of every declared field; `text` of path, title, crumb, footer, note and detail; `boot.cfg`, `host.cfg` and the tree hash. Byte-identical text.
- **E:** ue2emu: the 7 flows of emu_host.sh plus the harness's REST transcripts, files and flash image bytes. Identical.
- **C:** core apps. `same_pictures.sh --before host-golden --after <branch>` for every core of `run.sh --list`, modes 1080p, 720p, 576p and 480p, all four key files. `tests/coreapp` goldens and keywalks unchanged. `tests/coreapp/render/run.sh RENDER_CORE=all` reports 0 failed.

| Step | What changes | Gate | Size |
|---|---|---|---|
| **S0** harness (the harness tasks) | the golden's pictures, M dumps and E transcripts captured once and frozen; the corpus covers every context of HcCtx (host_core.h:18-40), every flow and every mode; run golden against golden twice | determinism: 0 differences in both runs | (the harness agents) |
| **S1** build plumbing + size probe | section 7 items 1-4 with an empty record (`[frame]` only); a **link probe**: the host app built with `menuapp.cc` referenced from a never-taken branch (MenuCtl, ui, screens, menutree, filemgr linked) | P, M unchanged (the host still runs `hostui_run`); the size of `host.app` with the probe recorded. **Stop and ask Alex** if it is over 1,966,068 | 0.5 agent-day, ~150 lines |
| **S2** the descriptor | `host/app/menu/*.toml` written by a one-off generator from the C tables. `tools/gen_hostdecl.py` turns the TOML into `hostdecl_gen.inc`, `keymap_gen.inc` and `foot_gen.inc`; `hostdecl.cc`, KEYMAP and FOOTS include them. Unit `tests/hostapp/test_hostrec.cc`: every HPage/HItem/HAction/HcKey/Foot equals the old one, field by field (run against the golden's tables built natively) | the unit, P, M, E (REST catalogue identical); C (no base change yet) | 3 agent-days (2 agents: generator + unit; TOML review), ~1,100 lines TOML, ~350 Python, ~250 C |
| **S3** engine features E1-E9 + menuapp + keyin + descrec sections 26-28 | in the SDK only, all off by default. The host record (S2) is loaded natively into MenuCtl by a **headless walk** (`tests/hostapp/test_hostrec_walk.cc`): the host library's ops, states and list sources are registered over the unchanged host model (`hc_*`), the corpus keys go through MenuCtl, and the M dump is compared with the golden's | **M headless, no pixels** (the engine reproduces the host's transitions); C (core goldens, keywalks, same_pictures: the features are off) | 8-10 agent-days (3 agents: E1/E2/E3/E4/E6 keys and questions; E5/E7/E8 tabs, frame, find; E9 + menuapp + keyin); ~2,500 lines SDK, ~1,200 host ops/ListSrc adapters, ~400 test |
| **S4** frame pattern P1 | `hostui.cc build_ui`/`update_nav`/`set_foot` call `trx_shell` with style NAV; the chips through the frame | P; C (CORE style) | 2 agent-days, ~400 lines |
| **S5** patterns P2-P13 (draw stage, parallel) | each agent moves the builders of one screen into its pattern file and makes the hostui.cc builder a call with the struct filled from `hc_*` (an adapter beside it in hostui.cc) | P on that screen's corpus slice, all modes; C (P12 coach: core style) | 12-15 agent-days (6 agents), ~4,500 lines moved, ~1,000 new |
| **S6** engine switch, area by area (model stage) | `hostapp.cc` starts `menuapp_run`. Each area's layout reads MenuCtl + the ListSrc instead of `hc_nav()`. The pattern is unchanged, only the adapter moves into `layout_*.cc`. `hostmodel_menu.cc` implements HostModel over MenuCtl (replaces HcModel). Order: S6a frame + F7 + colour test; S6b F8 + power question; S6c F8 pages WiFi/Picture/Cores; S6d F5 + rename; S6e F1 + config overlay + start; S6f F3 (browser, pick, inspect, asks) | each sub-step: P + M; S6a, S6e, S6f: E | 10-12 agent-days (one agent per area after S6a; menuctl.cc is not touched in S6), ~2,000 lines host libraries, ~1,500 deleted |
| **S7** flows, overlays, wizard, coach on page jobs | the host flows run as SDK PageJobs (E9); the wizard player as a page job drawn by P11; coach P12 from the tour of the record; find from E8 | P (flow corpus), M, **E full** (format, restore, convert, ESP32, patch, .txu update, unzip, guard; flash bytes) | 5-6 agent-days, ~800 lines |
| **S8** cleanup | delete `hostui.cc` (7,026), `host_core_ui.cc`, `host_core.cc` keymap/foot/resolve, `host_core_nav.cc` navigation parts, `hostdecl.cc`, the S5 adapters. `hostsim_api.cc` replaces the 5 sim hooks. The render benches (`tests/hostapp/render`) re-pointed to the pattern probes or retired in favour of P (decision below). Placement lint; sizes table into spec §5 | P, M, E, C all green from one tree; `tools/dev.sh riscv` + `test` once (coordinator) | 5-6 agent-days, ~10,000 lines deleted, ~1,500 bench edits |

Total about 46-55 agent-days. With 5-6 agents in parallel in S3, S5 and S6, that is 9-13 calendar days.

---

## 9. Parallel tasks with disjoint file sets

| Task | Owns (writes only these) | Starts after | Notes |
|---|---|---|---|
| H-ui (harness) | tools/menusim/ab_host*, tests/hostapp/ab/ | now | gate P, M; must drive both trees through the five hostsim entry points |
| H-emu (harness) | tests/hostapp/emu_ab*.sh, tools/ue2emu_ab* | now | gate E |
| B (build) | tools/app_build.py, app/lib/appbuild.mk, tools/sdk_core_app.sh, host/app/sdk.toml, tests/hostapp/srclist.sh, tools/check_host_placement.py | now | S1; later the list-merge call of R |
| R (record) | tools/descrec.py, tools/test_descrec.py, coreapp/src/descrec.{h,cc}, tests/coreapp descrec units | now | sections 26-28, `do = 3`, arm, list merge, `descrec_app` |
| D (descriptor) | host/app/menu/*.toml, tools/gen_hostdecl.py, host/app/lib/hostdecl.cc, host/app/lib/host_core.cc (tables only), tests/hostapp/test_hostrec.cc | now (works from TOML, not from the binary record) | S2 |
| E-a (engine: keys and questions) | coreapp/src/menuctl.cc functions resolve_from, core_row_next, run_row_op, begin_confirm*, footer_legend*, stage_on; menuintent.h; menukeytab.cc | R's section 18 change | E1, E2, E3, E4, E6 |
| E-b (engine: tabs, frame, find) | coreapp/src/listsrc.{h,cc} (new), menuctl.cc functions rows, row, item, move, page, find_build, open; menutree.{h,cc}; ui.cc shell_info, build_route | R | E5, E7, E8. menuctl.cc is shared with E-a: disjoint functions; merge E-a first, E-b rebases |
| E-c (runtime) | coreapp/src/pagejob.h, menuapp.{h,cc}, keyin.{h,cc} (all new); the menuctl.cc page job block (new functions only) | R | E9 + runtime |
| L (host ops) | host/app/lib/hostops_menu.cc, hostops_browse.cc, hostops_edit.cc, hostops_net.cc, hostops_set.cc, hostlist.cc, hostmodel_menu.cc (all new), tests/hostapp/test_hostrec_walk.cc | D + E-a/E-b interfaces | S3 headless walk, then S6 |
| F (frame) | app/view/trxview.{h,cc}, app/view/trxframe_nav.cc; hostui.cc functions build_ui, update_nav, set_foot, chip, update_chips | B | S4 |
| P2..P13 (one agent per pattern group) | its pattern file(s) under app/view + its `layout_<name>.cc`; in hostui.cc only the builder functions of its screen (the line ranges in section 6) | F merged | S5. Groups for 6 agents: (P2, P3), (P4), (P5, P6, P13), (P7, P8), (P9, P10), (P11, P12) |
| S (layout dispatch) | coreapp/src/screens.cc dispatch lines, coreapp/src/screens.h | — | the coordinator merges one line per layout |
| A1..A6 (S6 areas) | its `layout_*.cc` adapter half, its `hostops_*.cc`, its `host/app/menu/fN.toml` | S5 of its screens, S6a | one per area; menuctl.cc untouched in S6 |

Shared files and how they stay conflict-free:
- **menuctl.cc:** split between E-a, E-b and E-c by function; merged in that order.
- **hostui.cc:** S4 and S5 edit disjoint functions; merged in pattern order.
- **screens.cc:** dispatch lines only.
- **host/app/sdk.toml:** owned by B, others ask.
- Every agent commits only in its own worktree and stages files by name; the coordinator merges.

---

## 10. Risks

1. **Image size** (stop condition).
   - Free in the slot: 342,872 bytes (1,966,068 - 1,623,196, spec §5).
   - The host gains the SDK menu engine: menuctl.cc 6,461 lines, ui.cc 2,523, screens.cc 2,016, menutree, filemgr 1,105, settings, picklist, tour.
   - It loses hostui.cc (7,026 lines) and the host_core navigation code.
   - The net figure is unknown until S1's link probe. Mitigations: `--gc-sections`, FileMgr's viewer and search dropped by the profile. Beyond that, the recovery blob (181,756 bytes) or the slot are Alex's to decide.
2. **RAM.**
   - MenuTree statics: `MENU_MAX_ENTRIES` 640, nodes 320 (menutree.h:56-57).
   - MenuCtl buffers: `CHOOSER_MAX` 300 FileActions (menuctl.h:438).
   - All of this comes on top of the host's 2.5 MB of bss (spec §5) under one heap (`configTOTAL_HEAP_SIZE`). Measure at S1 with the `.bss` of the probe.
3. **Gate P is per key, without a redraw.** Invalidation must match, not only the final page. The patterns keep the builders' in-place updates (section 6, common rules).
   - A difference that vanishes in the whole-page shot is an invalidation difference. It is fixed, not waived (what the person sees is the golden).
4. **Determinism.**
   - Timers: the T229 lazy build passes, the 150 ms scan draw, the toast and note, the 8 s picture wait, the start progress, the arm timeouts.
   - Both builds need the same injected clock. hostsim's `host_rig.h` and the new menuapp must take `now_ms` from the rig.
   - Real time must not leak in through `xTaskGetTickCount` (hostui.cc:262).
5. **SDK grammar leaking into the host:** digits as tabs, '/' and letters as quick seek, `+`/`-` paging, the volume keys, C= ctrl, RUN/STOP close. E2 turns those stages off. The M walk over every context and key class proves it.
6. **REST identity.** HostDomain stays a host library and reads the same declaration (now generated from the record, proven equal in S2) and a HostModel. `hostmodel_menu.cc` must answer exactly as HcModel (host_core_model.cc:58-599). Gate M is that surface.
7. **FileMgr against the host browser.**
   - FileMgr lists through CoreFs over NetFs and DiskFs (run.cc:636-637): images and FTP hosts are folders.
   - The host browser lists plain FatFs (`hostfs_list`).
   - The plain profile must not move a core picture (C). Fallback: the host browse model as ListSrc. That fallback is Alex's call, because D2 says "F3 browser from the SDK".
8. **Two engines during S6.** An area whose adapter reads MenuCtl next to areas that still read `hc_nav()`. The view state has one owner: MenuCtl's area and tab. `hc_nav_go` becomes a `goto` directive of MenuCtl, so there is no second copy.
9. **The render benches and the 120 `hostui_test_*` hooks** go with hostui.cc. Gate P and gate M carry the proof. The pattern probes (`trx_*_probe`) replace the geometry probes S9 and S10 use.
   - Whether the bench tier `hostapp:render` stays, is re-pointed or retires is a test-suite decision (CLAUDE.md: no new CI without Alex) and goes to Alex once, at S8.
10. **Core goldens** (`tests/coreapp/golden`, the keywalks of every core's `ui` tests): E1-E9 add record words and functions but no default behaviour. Any golden change is a defect of the step.
11. **Context size of agents:** hostui.cc is 7,026 lines. S5 hands each agent only its line ranges (section 6). The 250k rule and HANDOVER.md go into every brief.
12. **D24 and placement lints:** new base files are named by what they draw, never "host". Host-only logic stays in host/app/lib (the `hostmenu` library).

---

## 11. Decisions that are Alex's (ask one at a time, and only when hit)

1. S1: the host image with the SDK engine does not fit the slot. What gives: the recovery blob, the slot, or the profile?
2. S6f: FileMgr's plain profile would change a core's F3 picture or behaviour. Does the host keep its browse model as a list source (pattern from the SDK, model not yet)?
3. S8: the host render bench tier is re-pointed to the pattern probes or retired in favour of the A/B gates.

---

## Paths

- Design: this file.
- Inventory: `docs/todo/T239.6/inventory.md`.
- Spec: `docs/specs/T239.6-host-on-sdk.md` (D16, D17).
- Code read: tools/app_build.py, app/lib/appbuild.mk, tools/sdk_core_app.sh, tools/descrec.py, coreapp/src/{descrec.h, menutree.h, menutree.cc, menuctl.h, menuctl.cc, menuintent.h, apphost.cc, coreapp.cc, run.cc, ui.cc, screens.h, screens.cc, picklist.h, filemgr.h, ops.h, core_hooks.h}, app/view/{trxview.h, trxview.cc}, host/app/sdk.toml, host/app/lib/{hostui.cc, hostapp.cc, host_core.h, host_core.cc, host_core_ui.h, host_core_nav.h, host_core_nav.cc, host_core_rows.h, host_core_flow.h, host_core_job.h, hostdecl.h, hostmodel.h, host_core_model.cc}, tools/menusim/{run.sh, same_pictures.sh, hostsim.cc}, tests/hostapp/emu_host.sh.
