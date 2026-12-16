# T239.6 D17: build plan. The host is rebuilt from the SDK, and every step is A/B zero against f705946fd

Read-only planning. Every file:line refers to the golden tree `.claude/worktrees/host-golden` (f705946fd) unless it says otherwise. Inputs:
`inventory.md`, `record.md` (top-down), `patterns.md` (bottom-up), `blackbox.md` (black box), and the code where the three disagree (§1).
Nothing was built or run. All sizes are estimates, not measurements.

---

## 0. The choice, and why (five lines)

**A combination.** The engine and the data follow `record.md`. The drawing follows `patterns.md`. The gates follow `blackbox.md`, and D18 settles F3.

1. D17 names "the core app's menu engine and patterns", and D16 says "1 standard, stored once". Only `record.md` runs the host the way every core runs: a TOML record compiled by `descrec.py`, then MenuTree and MenuCtl, then SDK layouts. blackbox's `ScrEngine` would be a second engine, and patterns' `pages.toml` a second declarative system.
2. MenuCtl already does what the host's key map needs: record key rows with `when` states (stage `KS_CORE`, menuctl.cc:5073, 5087-5103), ops through `m_call`, and `goto` directives (menuctl.cc:5292-5330). The 157 KEYMAP entries become record rows mapped 1:1 to host ops, so the switch changes no behaviour, and the host model stays the REST surface unchanged.
3. The drawing is moved by `patterns.md`'s pure refactor. `hostui.cc` is split into `.inc` slices (board object byte-identical), and each builder moves onto an SDK pattern whose look constants are the golden's numbers. Seven draw agents work on disjoint files while the three engine agents run in parallel.
4. Every A/B difference has exactly one cause:
   - the draw stage (patterns change, model unchanged)
   - the run-loop switch (MenuCtl, pictures unchanged)
   - area layouts (the data path changes, the pattern is unchanged)

   Exhaustive unit equivalence (key resolution, foots, tables) runs before any pixel run.
5. blackbox supplies the gates' rigour: a clock owned by the step, the golden recorded twice, planted controls, and coverage of every KEYMAP entry, foot, builder and flow page. D18 makes F3 an SDK browser component over the host's own listing, so no FileMgr profile is needed and no question goes to Alex.

---

## 1. What is taken from each design, and what is not (read in the code)

| Topic | Taken | Not taken, and why (code) |
|---|---|---|
| Engine | record: MenuTree/MenuCtl in a `[frame]` profile, with the record's key rows in `KS_CORE` | blackbox's new `ScrDecl/ScrModel/KeyTab` engine. Its objection is LEFT-as-ESC and literal foots. Those live in the stages `KS_ALIAS` and `KS_MAIN` (menukeytab.cc:107-128), and `stage_on` switches stages per state (menuctl.cc:5063-5083). One `grammar = "own"` switch turns them off for a record that asks for it; a core record never asks |
| Who owns host state | **The host model** (`hc_nav`, `HcModel`, `HostDomain`), as D3 places it ("host service: commands, key queue, model, page declaration" = host library). MenuCtl resolves keys, routes tabs, draws and generates foots | record's S6 step `hostmodel_menu.cc` (HostModel re-implemented over MenuCtl) and the SDK intents for host keys. Both add risk to REST bytes and cursor rules, and D17's parity does not need them. They are listed in §11 |
| Engine features | Only what the 1:1 host-op mapping needs: own grammar, rows for any tab, a pre-key op, legends, list-source tabs, `[frame]`, page jobs plus the modal wait, and the runtime (§5) | record's E1 (intent rows), E3 (arm), E4 (question variants) and E8 (find source). The host's arm, Y-only questions and search stay host-model behaviour, reached by host-op rows under `when` states (host_core_ui.cc:884-952 does them today) |
| Host data | record: `host/app/menu/*.toml` compiled by `descrec.py` (new sections 26 frame, 27 legends, 28 actions) and linked as `apprec.c`. KEYMAP, FOOTS and HostDecl are filled from the record at start | blackbox's `gen_screens.py` and patterns' `gen_host_pages.py` (second generators). record's bridge generator `gen_hostdecl.py` is not needed: the model needs KEYMAP at run time anyway (`hc_act_in_ctx`, `hc_back_act`, host_core.cc:160-170), so the record reader replaces the table for good |
| Drawing | patterns: H0 `.inc` split with object identity, look structs whose constants are each side's golden numbers, G-U for pure functions, the coach unified for both apps, the frame drawn by `trx_shell` with a style | blackbox step 2 (split into `.cc` files: statics become externs, so the object is no longer identical). patterns W4 (`trxpage` + `pages.toml`: the record's layout strings do this job). patterns W5 (core widgets as looks: no host pixel; §11) |
| F3 | D18: an SDK two-panel browser pattern plus a generic list-source layout. The listing stays the host's (`hostfs`, `hc_browse_*`; `hostfs` is `hostcore`, D14) | record's FileMgr "plain" profile. FileMgr lists through CoreFs/NetFs/DiskFs, where a `.d64` is a folder (run.cc:636-637): a behaviour change for the host and a risk to core F3 pictures |
| Gates | blackbox: step-owned clock (the rig clock moves 50 ms per *call*, host_rig.h:90-91), golden×2, planted controls, gcov coverage, flushed pixels ≤ golden. Implemented in the in-progress `same_host.sh` and `ab_emu.sh` | blackbox's explorer and ~1 GB corpus. Key files plus a coverage report are enough: a gap gets a key-file run or a fixture tree |

---

## 2. The frozen A/B seam (no step changes its meaning)

The instruments drive the golden and every candidate through the same symbols. These are the ones `hostsim.cc` uses today, together with those the UI harness added (worktree `t2396-harness-ui`, hostsim.cc diff):
- `hostui_test_init`, `_key`, `_pump`, `_mode`, `_video`, `_dump`, `_api_init`, `_startup`, `_snap_tick`
- `_job_active`, `_job_state`, `_job_step`, `_job_async`, `_ui_task`, `_api_pass`
- `hostapi_render`, `hostapi_apply`
- the rig globals of `tests/hostapp/host_rig.h`

Until S6a they live in `hostui.cc`. From S6a on they live in `host/app/lib/hostsim_api.cc` (placement `test`, over `menuapp`). The rig may gain stubs; it never changes an existing one.
`run.sh --host --tree T` compiles the sources that T's own `tests/hostapp/srclist.sh` names (run.sh:78-80, 121). A candidate therefore adds files without touching the tools tree.

---

## 3. Gates

| Gate | Command (run from the tools tree = integration once S0a has merged; always `nice -n 15`) | Zero means | Who |
|---|---|---|---|
| **H** host UI | `tools/menusim/same_host.sh --before .claude/worktrees/host-golden --after <wt> --all-modes [--keys-file host_keys_<slice>.txt]`, then the same with `--redraw-each` | exit 0 in both (pixels per step as the display holds them, and drawn whole; snapshot JSON per step; effects; flushed pixels ≤ golden) | agent: its slice files. Coordinator: every key file at every merge |
| **C** core apps | `tools/menusim/same_pictures.sh --before .claude/worktrees/host-golden --after <wt> --mode 1080p --mode 720p --mode 576p --mode 480p $(tools/menusim/run.sh --list)`. Add `--keys-file core_keys_tour.txt --keys-file core_keys_app.txt` for frame, coach and apphost steps | "0 with differences" | agent, when the step changes a file a core compiles. Coordinator at every wave end |
| **R** core records | every core's record compiled by `tools/descrec.py` in both trees (S3 puts this into `tools/test_descrec.py`) | bytes identical | S3, EA, EB, EC |
| **U** unit equivalence | a native test that links the golden body or table (copied verbatim as `old_*`) and the new code, over enumerated or exhaustive input | identical output for every input | the step that moves a pure function or table |
| **E** behaviour | `tests/hostapp/ab_emu_images.sh` once on the golden (sha256 kept) and on the candidate; `tests/hostapp/ab_emu.sh --before <golden imgs> --after <cand imgs> --out <dir>` | exit 0 (frames, REST, console, every medium file, flash image) | coordinator: S6a, S6d, S6e, S7 wave end, S8 |
| **B** build | `tools/dev.sh riscv --branch <b>` | `host.app` ≤ 1,966,068; `.bss` and every core app's size recorded in spec §5 | coordinator: S1 probe, S6a, S8 |
| **L** lints | `tools/check_host_placement.py`, `tools/check_d24.py`, `tests/hostapp/pages_lint.sh`, `tools/check_host_cut.py`, `python3 tools/check_todo.py` | as on the golden | every step it touches |

### 3.1 Harness acceptance (S0a and S0b are done only when every line holds)

**S0a `same_host.sh` (worktree `t2396-harness-ui`):**
1. The golden against the golden gives exit 0 twice in a row: all key files, all six modes, both frame kinds.
2. Four planted controls are each found: one pixel, one foot word, one snapshot field, one suppressed file write.
3. The clock is owned by the step: time moves only between steps (+N ms per key and per pass), never per read. Today the rig clock moves 50 ms per call (host_rig.h:90-91), so a candidate that reads the clock a different number of times would drift.
4. Effects per step: the sha256 of the rig's file tree and the rig's flash-stub state.
5. Flushed pixels and flush calls per step. The gate is "≤ golden"; more is a finding.
6. Key files per slice, so an agent can run its own: `host_keys_{frame,menu,edit,browse,net,set,setpages,panels,flow,wiz,start}.txt`. The start file covers startup, splash, the saved menu picture and the direct-boot text.
7. `host_coverage.md` from gcov on the golden native build. It names, for each of these, whether a key file reaches it: every KEYMAP entry (`hc_resolve` hits), every `Foot` (host_core.cc:218-293), every builder of hostui.cc, every `hp_page(` site and every note site. Each gap gets a run or a fixture tree, or is named.
8. The golden side is cached (`.ci/menusim/abcache`). A cross-agent two-slot lock covers `same_host.sh` and `same_pictures.sh`, because the Mac allows at most 2 heavy processes.
9. The core key files `core_keys_tour.txt` (a core tour, for the coach) and `core_keys_app.txt` (application screens, app mode, for the frame and apphost).

**S0b `ab_emu.sh` (worktree `t2396-harness-emu`):**
1. The golden against the golden gives exit 0 twice. The `--selftest` planted differences are found.
2. The walk covers:
   - every writing flow: copy, move, delete, unzip, format, restore, `.txu` update, `.cfw` convert, ESP32 flash, patch, guard
   - the first-start wizard, the update flow, the picture flow, and the host→core→host round
   - the REST surface: `/v1/ui/{hello,state}`, `/v1/{status,boot,default,video,answer,menu/remove,report,powercycle}`, and the ops catalogue
3. The flash image and every medium file are compared at the end of each scenario.

---

## 4. Steps

One rebuild branch, `t2396-host-sdk` (worktree exists). Each agent branches off its head in its own worktree. The coordinator merges one branch at a time, then runs gate H on everything (plus C at wave ends). "Agent" = a candidate for one agent, sized to stay under 250k tokens of context.

### Step list (one line each)
- **S0a** UI harness to acceptance §3.1. (agent, in progress)
- **S0b** Emulator harness to acceptance §3.1. (agent, in progress)
- **S1** Build plumbing for a host record, host-side file pre-registration, link probe. The coordinator runs one riscv build; over the slot is a stop. (agent)
- **S2** H0: `hostui.cc` into verbatim `.inc` slices with hooks per slice, the core coach into `ui_coach.cc`, list globs, flatten helper. Object identity. (agent)
- **S3** Record format (sections 26-28, `node = "*"`, list merge) and engine interface freeze: frozen headers, stubs, SDK file pre-registration, layout registry line in `screens.cc`. (agent)
- **S4** Host record: `host/app/menu/*.toml` dumped from the golden tables; KEYMAP, FOOTS and HostDecl filled from the record at start, proven field by field. (agent)
- **D1a** Shared primitives I: `trxfit`, `trxmark`, `trxpos`; the host's helpers and the host's four position writers switched. (agent)
- **D1b** Shared primitives II: page head, note line, status line, pictogram, badge, cell row, kv panel, card shell; every host caller switched. (agent)
- **D2** Frame: `TrxFrameStyle` in `trx_shell` (CORE = today, NAV = host); the host's frame, rail, chips and foot drawn by it. (agent)
- **D8** Start sequence out of `hostui.cc` into the host library `bootstart.cc` (behaviour move, no drawing change). (agent)
- **D3** F1 and F5 rows: logo list and entry list patterns. (agent)
- **D4** F3 and F7: two-panel browser and kv-panels patterns. (agent)
- **D5** F8 family: item list with help area, field page (Wi-Fi), modes (Picture), cells (Cores and ROMs), swatches (colour test). (agent)
- **D6** Cards: flow page, start panel, start confirm, picture question box, entry panel, pick panel, overlay pick. (agent)
- **D7** Wizard panel, and one coach for both apps. (agent)
- **EA** Engine: own grammar, rows for any tab, pre-key op, legends from section 27 with the host-style key names. (agent)
- **EB** Engine: list-source tabs, `[frame]` into `shell_info`, layout registry and the `ext` bridge layout. (agent)
- **EC** Engine: page jobs, modal wait service, `menuapp_run`, `keyin`, `descrec_app` (apphost uses it). (agent)
- **L** Host ops and states over the host model; `hc_ui_input` split into pre-key, raw and act halves; exhaustive resolve and legend equivalence units. (agent)
- **S6a** Run-loop switch: `hostapp.cc` → `menuapp_run(record)`; every tab on the `ext` bridge; seam in `hostsim_api.cc`. Gates H full, E, B. (agent)
- **S6b** F7 and colour test on SDK layouts (`kvpanels`, `swatches`) with host list sources; bridge removed for them. (agent)
- **S6c** F8, power question, Wi-Fi, Picture, Cores and ROMs on SDK layouts (`itemlist`, `fieldpage`, `cells`). (agent)
- **S6d** F1 and F5 on SDK layouts (`logolist`, `entrylist`). Gate E. (agent)
- **S6e** F3 (normal, pick, inspect, asks) on the SDK layout `browser2`. Gate E. (agent)
- **S7a** Flow page, start panel, confirm and picture question as runtime page jobs and modals; `HcFlowEnv`/`HcUiEnv` over the runtime. (agent)
- **S7b** Config overlay, Wi-Fi pick and entry, rename as runtime modals. (agent)
- **S7c** Wizard, update flow and coach through the runtime; coach anchors from the SDK layouts. (agent)
- **S8** Cleanup: delete `hostui.cc`, the bridge, and the key and foot code in `host_core*`; re-point five unit tests; settle render-hostapp; no-draw lint; then the coordinator's full gates, riscv, `dev.sh test`, review, PR. (agent + coordinator)
- **S9** Core side onto the shared primitives (`trxfit`, `trxmark`, `listwin`, `trxpos`): one body each. (agent)

### Wave 0 (from now, in parallel)

| Step | What | Owns (writes only these) | After | Gate | Size |
|---|---|---|---|---|---|
| S0a | §3.1 S0a | `tools/menusim/{hostsim.cc,run.sh,same_host.*,host_keys_*.txt,core_keys_*.txt,host_coverage.md,slot.sh}`, `tools/menusim/same_pictures.sh` (lock and cache only) | now | §3.1 | 1 d left |
| S0b | §3.1 S0b | `tests/hostapp/{ab_emu.sh,ab_emu_images.sh,emu/ab_emu.py,emu/ab_emu.walk}` | now | §3.1 | 1 d left |
| S1 | `tools/app_build.py:370-371` accepts `kind = "host"` with `[app] record` (one file or a list; still no `desc`, still `start = "own"`), compiled by `descrec.py` against `[sizes]` into `out/rec/apprec.c`; `app/lib/appbuild.mk` gets the object; `tools/sdk_core_app.sh:44-49` compiles the host record; `host/app/sdk.toml` gets `record = [...]`, `[sizes] rec_keys = 256` and the **pre-registered empty host files** of §9 (in `bootmenu`); `tests/hostapp/srclist.sh` names the same and builds `apprec.c` natively. **Link probe** (branch only, never merged): `hostapp.cc` references `new MenuCtl`, `ui_menu_render`, `screens_render`, `menu_build_for` and `contrib_merge` in a branch that is never taken | the files named | now | H zero (the record is linked, nothing reads it); B on the probe: `host.app` size and `.bss`. **Over 1,966,068: stop, Alex** | 0.5-1 d |
| S2 | H0a: `hostui.cc` `#include`s contiguous verbatim slices `hostui_{help,rows,frame,menu,edit,browse,net,set,setpages,panels,flow,wizpanel,coach,start,loop}.inc`, with the `HOSTUI_RENDER_TEST` hooks (hostui.cc:6115-7026) split per slice into `hostui_<slice>_test.inc`. H0b: move stray parts (e.g. `wz_*` at :1967-2022) into their slice, with forward declarations. `coreapp/src/ui.cc` coach (`co_*`, ui.cc:1286-1620) moved verbatim into `coreapp/src/ui_coach.cc`. Globs: `tests/hostapp/srclist.sh` and `tests/view/run.sh` take `app/view/*.cc`; the core Makefile adds `$(wildcard …/app/view/*.cc)`. `tests/hostapp/hostui_flat.sh` expands the includes for every text reader (run.sh mutants :134-151, :419-425, `pages_lint.sh`, `check_host_cut.py`, `neutral.py`, `check_public_tree.py`) | `host/app/lib/hostui.cc`, `hostui_*.inc` (new), `coreapp/src/ui.cc` (coach part only), `ui_coach.cc` (new), core Makefile (glob line + `ui_coach.cc`), `tests/view/run.sh`, the text readers named, `tests/hostapp/hostui_flat.sh`; `tests/hostapp/srclist.sh` glob line (after S1 merges) | now | board object of hostui.cc with debug info stripped: byte-identical (H0a); equal disassembly per function (H0b); H zero; C (ui.cc moved) | 0.5 d |
| S3 | `tools/descrec.py`, `coreapp/src/descrec.{h,cc}`: section 26 `[frame]`, section 27 `[[legend]]`, section 28 `[[action]]`; key rows with `node = "*"` (any tab); `[app] record` lists merged in file order. Frozen headers with stub bodies that keep today's behaviour: `coreapp/src/{listsrc,legend,pagejob,menuapp,keyin,layouts}.h`, the new `menuctl.h` members, the `TrxFrameStyle` declaration hook. Pre-registered SDK files (§8.2) in the core Makefile (`SRCS_CC`, `SIZED`), `tests/coreapp/srclist.sh` and `tests/hostapp/srclist.sh` (separate lines; S1 merges first). One registry dispatch line in `screens.cc`; layouts self-register in the table of `layouts.h` | the files named, `tools/test_descrec.py` | now | R (every core record byte-identical); `test_descrec.py`; C; H zero | 1.5 d |
| S4 | A native one-off dumper (`tools/hostmenu_dump.cc`, linked against the golden's headless `host_core.cc`, `hostdecl.cc`, `host_core_rows.cc`) writes `host/app/menu/{frame,route,keys,legends,api,f1,f3,f5,f7,f8}.toml`. Key rows follow `hc_resolve`'s order (host_core.cc:148-158): global rows with `when = "!host.ctx.modal"` (not PICTURE, FIND, WIZARD); then each context's rows `when = "host.ctx.<x>"`; then the list defaults `when = "host.ctx.list"`. Every row is `op = "host.<hc_act_name>"`, `node = "*"`; `HC_KEY_ANY` = `key = "any"`; `HC_KEY_NONE` rows kept. New host library `hostrec.cc` fills `KEYMAP`, `FOOTS` and `HostDecl` (pages, items, actions) from the linked record at start; the C tables in `host_core.cc` and `hostdecl.cc` are removed. Unit `tests/hostapp/test_hostrec.cc`: every HcKey (in order), Foot, HPage, HItem and HAction from the record equals the golden's, field by field | `host/app/menu/*.toml`, `tools/hostmenu_dump.cc`, `host/app/lib/hostrec.cc`, `host_core.cc` (tables only), `hostdecl.cc`, `tests/hostapp/test_hostrec.cc` | S3 schema (day 1); merge after S1 and S3 | U; H zero (REST snapshot identical) | 1.5 d |

### Wave 1a (after S2 has merged; the gate needs S0a)

| Step | What | Owns | After | Gate | Size |
|---|---|---|---|---|---|
| D1a | `app/view/trxfit.{h,cc}`, `trxmark.{h,cc}`, `trxpos.{h,cc}` (§6.1); `hostui_help.inc` helpers (`set_txt`, `set_txt_mid`, `fit1`, `set_col`, `set_hidden`, `marks_build`/`marks_show`) call them; host position writers host_core_rows.cc:221-229, host_core_nav.cc:209-222, host_core_cm.cc:171, host_core_wiz.cc:1141 call `trx_pos_text` | the files named, their U tests | S2 | U (cut modes over names × widths; window; positions ≤ 200 with all flags); H on all key files | 0.7 d |
| D8 | the start sequence (`hostui_start.inc`: startup :5725-5838, `start_screen_*` behaviour :4051-4353, direct phase :5292-5934 minus the loop) into the host library `host/app/lib/bootstart.cc` with a small header; drawing calls stay in `hostui` through callbacks | `hostui_start.inc`, `bootstart.{h,cc}` (pre-registered by S1) | S2 | H (`host_keys_start.txt`, first-start runs) | 1 d |
| D1b | `app/view/trxhead.{h,cc}` (page head, note line, status line), `trxrows.{h,cc}` (`trx_picto`, `trx_badge`), `trxcols.{h,cc}` (cell row), `trxpanel.{h,cc}` (kv panel), `trxcard.{h,cc}` (card shell only), §6.1; every host call site of these in the slices switched | the new files; call sites in `hostui_{menu,edit,browse,net,set,setpages,panels,flow,wizpanel}.inc` | D1a | H all key files | 1.5 d |
| D2 | `app/view/trxview.{h,cc}`: `TrxFrameStyle` (§6.2); `trx_shell` draws its parts through it (CORE = trxview.cc:71-77, 177-209, 282-313, 515-575: unchanged); `app/view/trxframe_nav.cc` (NAV); `hostui_frame.inc` (`build_ui` :2862-2922, `update_nav` :2924-2935, `set_foot` :1038-1069, `chip`/`update_chips` :1417-1447) calls `trx_shell` with NAV | `trxview.{h,cc}`, `trxframe_nav.cc`, `hostui_frame{,_test}.inc` | D1a | H (all key files); **C on every core × 4 modes + `core_keys_app.txt`** (the riskiest core step) | 1.5 d |

### Wave 1b (after D1a and D1b; in parallel with each other and with wave 2)

Each agent replaces its builders with calls of its pattern. An adapter beside the builder fills the pattern's data struct from `hc_*`. The update-in-place rules (`set_txt` widths, lazy `BSTEP`/`EN` groups, hostui.cc:1485-1504) move into the pattern unchanged. Each agent keeps its slice's `_test.inc` hooks compiling.

| Step | Pattern files (app/view) | Owns in the host | Gate | Size |
|---|---|---|---|---|
| D3 | `trx_logolist.{h,cc}`, `trx_entrylist.{h,cc}` | `hostui_rows.inc`, `hostui_menu.inc`, `hostui_edit.inc` (+ `_test`) | H `host_keys_{menu,edit}.txt` | 1.5 d |
| D4 | `trx_browser2.{h,cc}`, `trx_kvpanels.{h,cc}` | `hostui_browse.inc`, `hostui_net.inc` (+ `_test`) | H `host_keys_{browse,net}.txt` (trees `_cv`, `_txp`; pick, inspect) | 1.5 d |
| D5 | `trx_itemlist.{h,cc}`, `trx_fieldpage.{h,cc}`, `trx_cells.{h,cc}`, `trx_swatches.{h,cc}` | `hostui_set.inc`, `hostui_setpages.inc` (+ `_test`) | H `host_keys_{set,setpages}.txt` (scan progress) | 1.5 d |
| D6 | `trx_flowpage.{h,cc}` (flow page, start panel, confirm, picture question box), `trx_pickpanel.{h,cc}` (pick, entry), `trx_ovpick.{h,cc}` | `hostui_flow.inc`, `hostui_panels.inc` (+ `_test`) | H `host_keys_{flow,panels}.txt` | 2 d |
| D7 | `trx_wizard.{h,cc}`, `trx_coach.{h,cc}` (one coach; `coreapp/src/ui_coach.cc` calls it with CORE look) | `hostui_wizpanel.inc`, `hostui_coach.inc` (+ `_test`), `coreapp/src/ui_coach.cc` | H `host_keys_wiz.txt` + `--tour-layouts` equal; **C + `core_keys_tour.txt`** | 1.5 d |

### Wave 2 (engine; after S3 has merged, in parallel with wave 1)

| Step | What (§5) | Owns | After | Gate | Size |
|---|---|---|---|---|---|
| EA | F-own, F-any, F-prekey, F-legend; `coreapp/src/legend.{h,cc}`: the bodies of `Seg`/`Foot`/`build_foot`/`hc_seg_text`/`hc_foot_page` (host_core.cc:213-377) as a pure generator with the key-name table as a parameter (host words = `name_of`, host_core.cc:173-199) | `menuctl.cc` functions `stage_on`, `core_row_next`, `resolve_from`, `footer_legend*`; `menuintent.h`; `legend.{h,cc}` | S3 | U (every golden `hc_foot` string, every context, equals `legend.cc`'s output on the same segments); R; C | 2 d |
| EB | F-list, F-frame, layout registry, `layout_ext.cc` (the bridge) | `listsrc.{h,cc}`; `menuctl.cc` functions `rows`, `row`, `item`, `open`; `menutree.{h,cc}`; `ui.cc` `shell_info`, `build_route`; `layouts.h`, `layout_ext.cc` | S3; F-frame after D2 | units; R; C + `core_keys_app.txt` | 2.5 d |
| EC | F-job, F-modal, F-run; `descrec_app()` (apphost.cc:296-313 as a function; apphost.cc calls it) | `pagejob.h`, `menuapp.{h,cc}`, `keyin.{h,cc}`; the page-job block of `menuctl.cc` (new functions only); `apphost.cc` | S3 | units; R; C + `core_keys_app.txt` | 2.5 d |
| L | Host ops: `host.<act>` for every `HcAct` (`hostops.cc`); states `host.ctx.*`, `host.view`, `host.note`, chips (`hoststates.cc`). `hc_ui_input` (host_core_ui.cc:878-) split into `hc_ui_prekey(k)` (arm drop, note expiry), `hc_ui_raw(ctx,k)` (FIND, WIZARD coach, typed entry: :884-912) and `hc_ui_act(ctx,act,rawk)` (:913-); `hc_ui_input` stays as their composition. Units: **exhaustive resolve equivalence** (every `HcCtx` × every key code and every `HC_ACT_KEY`: MenuCtl's resolution over the host record = `hc_resolve`/`hc_ui_input`'s act), and **legend equivalence** (every context: F-legend over the record = golden `hc_foot`) | `host/app/lib/{hostops,hoststates}.cc`, `host_core_ui.cc`, `tests/hostapp/test_hostops.cc` | S4; EA merged for the units | U; H zero (the split is behaviour-neutral) | 2 d |

### Wave 3 (after waves 1a, 1b and 2, and S0b)

| Step | What | Owns | Gate | Size |
|---|---|---|---|---|
| S6a | `hostapp.cc` keeps its start (D16) and then calls `bootstart` and `menuapp_run(app_record, &env)`. `frame.toml`: `product = "TRX64"`, `section = "host"`, `style = "nav"`, `grammar = "own"`, `prekey = "host.prekey"`, `chips = [...]`, `keys = ["usb", "matrix"]`, `tick = "host.tick"` (apply_updates, picture tick, web pump), `close = false`. Every tab's layout is `ext`, and `env.draw_tab` calls the wave-1 adapters. `menuapp`'s view follows the state `host.view`; the host's F-keys stay host ops. `hostsim_api.cc` implements the seam (§2) over `menuapp`. `hostui_loop.inc` (`hostui_run` :5935-6114) is deleted. HostModel and HostDomain are unchanged | `host/app/lib/hostapp.cc`, `hostui.cc`, `hostui_loop.inc`, `hostsim_api.cc`, `host/app/menu/{frame,route}.toml` | **H full** (every key file, six modes, both frame kinds, flush ≤ golden); **E**; **B** | 2.5 d |
| S6b | F7 and colour test: `coreapp/src/layout_kvpanels.cc`, `layout_swatches.cc`; host list source and states in `hostlist_net.cc`; `f7.toml` layouts; `hostui_net.inc` adapter deleted | the files named | H `host_keys_net.txt` | 1 d |
| S6c | F8 family: `layout_itemlist.cc`, `layout_fieldpage.cc`, `layout_cells.cc`; `hostlist_set.cc`; `f8.toml`; `hostui_set.inc`, `hostui_setpages.inc` adapters deleted | the files named | H `host_keys_{set,setpages}.txt` | 1.5 d |
| S6d | F1 and F5: `layout_logolist.cc`, `layout_entrylist.cc`; `hostlist_menu.cc` (`hc_row_entry`, icons, status line, position); `f1.toml`, `f5.toml`; `hostui_{rows,menu,edit}.inc` adapters deleted | the files named | H `host_keys_{menu,edit}.txt`; **E** at merge | 1.5 d |
| S6e | F3: `layout_browser2.cc`; `hostlist_browse.cc` (`hc_browse_row`, `hc_browse_panel`, modes normal, pick, inspect and asks as states); `f3.toml`; `hostui_browse.inc` adapter deleted | the files named | H `host_keys_browse.txt`; **E** at merge | 1.5 d |

A layout (in `coreapp/src`, generic name, D24) reads MenuCtl, its ListSrc and its states, then fills the same pattern struct the wave-1 adapter filled. The pictures are therefore unchanged by construction, and gate H proves it.

### Wave 4 (after S6a; in parallel with S6b-S6e, disjoint files)

| Step | What | Owns | Gate | Size |
|---|---|---|---|---|
| S7a | Flow page, start panel, start confirm and picture question drawn by the runtime (F-job, F-modal) with `trx_flowpage`. `HcFlowEnv` (host_core_flow.h:39-62) and the matching `HcUiEnv` members (host_core_ui.h:24-50) are implemented over the runtime in `hostmodal.cc`; nested `getch` loops keep their structure. `hostui_flow.inc` deleted | `host/app/lib/hostmodal.cc`, `hostui_flow.inc` | H `host_keys_flow.txt`; **E** (every writing flow) at wave end | 1.5 d |
| S7b | Config overlay (`trx_ovpick`), Wi-Fi pick and entry, rename (`trx_pickpanel`) as runtime modals over `hc_cfgov_pick` (host_core_cfgov.cc:542), the Wi-Fi flow and `hc_rename_job`. `hostui_panels.inc` deleted | `hostmodal_pick.cc`, `hostui_panels.inc` | H `host_keys_panels.txt` | 1.5 d |
| S7c | Wizard and update flow (`trx_wizard` over `HcWizView`; the player `host_core_wiz.cc` stays host) and the coach (`trx_coach`; anchors come from the SDK layouts' `anchor()` in `layouts.h`, frozen in S3). `hostui_{wizpanel,coach}.inc` deleted | `hostmodal_wiz.cc`, the two slices | H `host_keys_wiz.txt` + `--tour-layouts` equal; **E** (first start, update) | 2 d |

### Wave 5

| Step | What | Owns | Gate | Size |
|---|---|---|---|---|
| S8 | Delete: what is left of `hostui.cc` (hooks only), `hostui_*.inc`, `layout_ext.cc`, `MenuAppEnv::draw_tab`, `build_foot`/`hc_seg_text`/`hc_foot_page`/`name_of` in `host_core.cc` (now `legend.cc`), and the key part of `hc_ui_input`. The five unit tests that call `hc_ui_input`/`hc_resolve`/`hc_keymap` are re-pointed to `hc_ui_act` or to the MenuCtl resolution over the record. `render-hostapp` (ci/render.sh:88; `render.cc` is the only user of the 117 white-box hooks): each scenario group is mapped to a `same_host` key-file run, and its speed checks (render.cc:4576-4640) to the flushed-pixel gate. The part is then retired (coordinator decision, recorded in §3; nothing dropped silently). Lints: new `tools/check_host_nodraw.py` (lint group `host`: no LVGL drawing call or `trx_` drawing primitive in `host/app/lib`; `trx_lv_yield_layer` in legacy.cc:626 and coreboot.cc:256 is the port, not drawing; `ovtext` is the hardware text layer); `descrec.py` refuses the layout `ext`; `check_host_placement.py` and `hostrows.py` learn the new files; `check_d24.py` green. Spec §5: per-scenario rows and the size table (D11.4) | the files named, `tests/hostapp/*` (five tests), `ci/render.sh`, lints | coordinator: **H, C, E full; B; `tools/dev.sh test --branch t2396-host-sdk` EXIT 0**; review agent; PR to `integration` | 2 d + coordinator |
| S9 | One body each: `trxview.cc` `set_label_w`/`row_marks`/`trx_window` on `trxfit`/`trxmark`/`listwin`; core position writers (ui.cc:404-427, menuctl.cc:1473-1488, screens.cc:688-698, ui.cc:1966-1967) on `trxpos` | the functions named | U; **C** (all cores × 4 modes + tour + app) | 1 d |

S9 can start once EA, EB and D2 have merged (it shares `trxview.cc`, `ui.cc` and `menuctl.cc` with them). It runs in parallel with waves 3-4.

**Size:** about 44 agent-days (estimated). Critical path S2 → D1a → D1b → D6 → S6a → S7c → S8, about 11-14 calendar days with up to six agents. The two A/B slots set the pace more than the coding does.

---

## 5. Engine features (only these; each is off without a `[frame]` section, so gate R and gate C hold)

| Id | Feature | Where |
|---|---|---|
| F-own | `[frame] grammar = "own"`: `stage_on` reports `KS_ALIAS`, `KS_VIEWER`, `KS_SEARCH_IDLE`, `KS_SHEET`, `KS_APP*`, `KS_PAGING`, `KS_VOLUME` and `KS_MAIN` off (menuctl.cc:5063-5083). Only `KS_CORE` (the record's rows), `KS_BUSY`, `KS_PICK` and `KS_ENTRY` stay on | menuctl.cc |
| F-any | A key row with `node = "*"` matches on every tab (`core_row_next`, menuctl.cc:5087-5103). This keeps the host's context rows from being copied onto nine tabs | descrec, menuctl.cc |
| F-prekey | `[frame] prekey = "<op>"`: called with the key before resolution (the host's arm drop and note expiry) | menuctl.cc |
| F-legend | `footer_legend` (menuctl.cc:4055) takes the first section-27 legend of the open tab whose `when` holds. It fills each `%` with the key name of the first key row naming that op on this tab, using the legend's name table (host words), joins segments as host_core.cc:299-322 does, and adds the paging suffix when the ListSrc says it is paged (`hc_foot_page`, :370-377). The core's literal legends stay (#377) | menuctl.cc, legend.{h,cc} |
| F-list | layout attribute `rows=<name>`: `rows()`, `row()` and `item()` read a registered `ListSrc` (count, row(i, ListRow*), icon(i) as RGB565 32x32 + generation, `sel()`, `first(rows)`, `paged()`). When the ListSrc has `sel`, MenuCtl reads the cursor from it (the host's cursor stays the host model's). RETURN and key-row ops get the index | listsrc.{h,cc}, menuctl.cc |
| F-frame | section 26 read into `ui.cc shell_info` (ui.cc:133-206): product, section, chips (states), style NAV (D2), foot = legend with the style's overflow (wrap in two lines at a joiner, hostui.cc:1038-1069; no `legend_fit`), no tab strip (`build_route`, ui.cc:221-253), content `KEEP_VIEWS` | ui.cc, menuctl.h |
| F-job | `HcJob`/`HcPage` (host_core_job.h, host_core_flow.h:18-33) made generic as `PageJob`/`TrxFlowPage` (pagejob.h; host files keep their names by `typedef`). While a job runs, keys go to `step`, and `pump` steps it with no key | pagejob.h, menuctl.cc |
| F-modal | the wait service: `getch`, `getch_nowait` and `idle` pump the UI service and draw, so the flows' nested key loops (HcFlowEnv, host_core_flow.h:41-44) keep their structure | menuapp.cc |
| F-run | `menuapp_run(rec, n, env)`. Each pass: step the job if one runs, run the uicore pass, take up to 24 keys, then one update and one render (hostui.cc:5935-5990), and call the tick op. The time comes from `env->now_ms` (the rig injects it; no `xTaskGetTickCount` read, hostui.cc:262). `keyin.{h,cc}` reads USB and the C64 matrix (hostui.cc:164-247) | menuapp.{h,cc}, keyin.{h,cc} |
| (bridge) | the layout `ext` calls `env->draw_tab(tab, step)`. It exists from S6a to S8, and S8's lint refuses it | layout_ext.cc |

Not built: intent rows, arm, question variants, find source (record E1, E3, E4, E8). The host model keeps those behaviours, and host-op rows reach them (§1).

---

## 6. New SDK patterns and their parameters (app/view; D18: SDK base)

Every pattern takes a **look** struct and a plain **data** struct. It never reads MenuCtl or `hc_*`, and its fonts and colours are `trx_theme()`'s. It builds its objects in the order the builder did, so overlaps draw the same, and it keeps the builder's update-in-place rules. Look constants are named for what they look like, not for who uses them (D24).

### 6.1 Shared primitives (D1a, D1b)
| Pattern | Parameters | Host value (golden) | Core value (golden) |
|---|---|---|---|
| `trxfit`: `trx_lbl_set`, `trx_lbl_set_cut(TrxCut)`, `trx_lbl_col`, `trx_obj_hidden` | room in user data; cut `LONGER_SIDE` / `BALANCED` / `QUARTER(q)` | `set_txt` hostui.cc:975-995, `set_txt_mid` :999-1035, `fit1` :292-307, `set_col`/`set_hidden` :1071-1091 | `set_label_w` trxview.cc:611-616, `trx_fit_mid` :668-700 (S9) |
| `trxmark`: `trx_marks`, `_show`, `_y` | `TrxMarkLook{frame, bar, role, order}`; z = the caller's call position | BOLD {2, 5, FRAME_FIRST} hostui.cc:1099-1121; moving mark :1741-1756 | THIN {1, 3, BAR_FIRST} trxview.cc:592-609 (S9) |
| `trxpos`: `trx_pos_text(out, n, TrxPosSpec)` | first, count, total, skip_up, fits (EMPTY/ITEMS/HIDE_SINGLE), plus, above_below, sep | host_core_rows.cc:221-229, host_core_nav.cc:209-222, host_core_cm.cc:171 (HIDE_SINGLE), host_core_wiz.cc:1141 | ui.cc:404-427, menuctl.cc:1473-1488, screens.cc:688-698, ui.cc:1966-1967 (S9) |
| `trxhead`: page head, note line, status line | title F_TITLE at CX0 14/8; sub F_SMALL 46/38; pos box 200/160/130 at 22/14; note y CH-26 (CH-24/20 Network, WiFi); status word in pictogram colour + muted tail at measured x | hostui.cc:940-947, 1511-1514, 1592-1595, 2029-2033; notes :1519, 1870, 2121; status :1525-1559 | - |
| `trxrows`: `trx_picto`, `trx_badge` | A8 masks (`menu_pictos.h`, base already); colours 0x35C25F / 0xF2B01E / 0xE5484D; badge w, h, text, bg, ink, border, align | hostui.cc:1142-1156; badges :1128-1135, 1184-1187, 1216-1223; count box :3291-3295 | - |
| `trxcols`: `trx_cols_row`, `trx_cols_set` | box (none / bg + border), h, cells ≤ 4 {x, w, font, role, align, cut}, marks look and z (FIRST/LAST/NONE), text y rule | settings :2206-2243, WiFi fields :2094-2118, modes :2154-2169, cells :2035-2044, file rows :1664-1671, AP :2610-2619, config rows :2699-2759 | - |
| `trxpanel`: `trx_kv_panel`, `trx_kv_set` | border box, pad 7/6, pitch 22/19, key x 12 muted, value x 160/126 or after the longest key | :1640-1650, 1833-1872, 2101-2111 | - |
| `trxcard` (shell) | place CENTER / CONTENT_SCRIM / FIXED; w and h rules; bg; border width and role (tone per page); veil none / 72 % / transparent root; title slot; key-line slot; foot takeover | :3140-3160, 3063-3084, 3131-3139, 2624-2657, 3085-3115 | - |

### 6.2 Frame (D2)
`TrxFrameStyle`:
- `top_h[2]`, `rail_w` (fixed[2] or measured, ≥ 132), `foot_h[2]`; background roles; separator as a border side or a 1 px box
- product: font, x, y[2]; section: font, role, x rule FIXED(100) / MEASURED_GAP(6)
- chips holder width, font, pad, h, y[2], border, tone rule
- rail item: y0, pitch, h, accent w; key style RIGHT_TEXT / LEFT_BOX{x[2], w[2], h}; label font, x and y [2]
- rail footer text; tab strip on/off; foot label x, y[2], font, align, overflow; content CLEAN_PANE / KEEP_VIEWS

The two constants:
- **CORE** (trxview.cc:71-77, 177-209, 282-313, 501-505, 515-575): top 36/34, rail 148/124, foot 28/26.
- **NAV** (hostui.cc:118-124, 153-167, 927, 1417-1447, 2861-2922):
  - top 40/34 on surface; "TRX64" at 14,6 / 10,3; "host" in ok at x 100 or measured +6
  - chips F_SMALL, pad 18, h 24, y 8/5, holder 770 / SW-130
  - rail 170 / measured; items at 14+42i, h 38; key box 30/28 × 22 at 14/8; label F_TEXT/F_SMALL at 54/42
  - foot 30/40 with a top line; label F_SMALL at 14,6 with dots, or 10,4 wrapped in two lines

### 6.3 Screen patterns (D3-D7)
| Pattern | Data | Look constants from (golden) |
|---|---|---|
| `trx_logolist` | rows {name, tile, icon565, ver, ctype, pic, def, cfgmark, cfgbadge}, sel, first, pos, empty hint, status | h 38, pitch 40, text x 70, tile 48 / image 32x32, version column `ver_col_w` :1159-1180, right group, marks BOLD built last :1224; hostui.cc:1137-1328, 1508-1586 |
| `trx_entrylist` | rows {name, path, ver, pic, def, cfgbadge}, info lines 2, sub | h 56, pitch 60, x 12; :1330-1414, 1588-1629 |
| `trx_browser2` | path, pos, empty, rows {mark, name, size}, sel, right panel {title, 7 kv, msg, err}, sub, note | :1631-1822 (name cut LONGER_SIDE) |
| `trx_kvpanels` | 2 × {title, 4 kv}, sub, note | :1833-1897 |
| `trx_itemlist` | rows {name, value}, help text, note-in-help; modes form {name, Hz, tag} | pitch shrinks to fit 4 help lines (S9 rule) :2203-2294; modes :2152-2201 |
| `trx_fieldpage` | 3 state lines, NS_N rows {name, value}, sub, note | :2090-2143 |
| `trx_cells` | head line, ≤ 24 lines × 4 cells at CM_COL_X, pos, note | :1915-1918, 2024-2085 (the 150 ms draw rule stays in the host op) |
| `trx_swatches` | text | :2806-2858 |
| `trx_flowpage` | FLOW {title, tone, 8 toned lines, input, pct, bar, msg, key line, hint_foot}; START {title, step, pct, bar, hint, err}; CONFIRM {title, text, keys}; PICQ {title, 2 lines, keys} | FLOW 740/CW-20, frame 3 in tone, title at 20,12, lines 58+28i/24i, pct at fw-140, input 236, msg 282, bar 330 h 10, keys 380 (:3140-3160, 4330-4612); START 600×190 at y 130 (:3063-3077, 4051-4119); CONFIRM 600×200 at 150, border C_HOST (:3078-3084); PICQ 560/SW-40, border 3, PQ_P 28/24 (:3131-3139, 2403-2448) |
| `trx_pickpanel` | PICK {title, sub, rows {a, b, c, tone}, msg, keys}; ENTRY {title, sub, input + cursor, msg, keys} | :2595-2623, 2672-2696, 2762-2785; :2521-2553, 2787-2793 |
| `trx_ovpick` | title (cut before " - start with"), rows {name, auto, patch}, msg | 72 % dimmer; :2624-2657, 2699-2759 |
| `trx_wizard` | title, text, pos, rows {a, b, mark}, counts {ok, bad}, foot1, foot2, note | transparent root, panel 2 px C_OK in the content area; :3085-3115, 3196-3317 |
| `trx_coach` | marks rect, connector, panel {title, pos, text, hint}; `TrxCoachResolver{resolve(anchor, keys, TRect*), sel_obj()}` | look HOST {hint WARN} hostui.cc:3116-3130, 3320-3850; CORE {hint MUTED, title one line} ui.cc:1286-1620 (now ui_coach.cc). Placement is the shared `tour_place` |

### 6.4 Layouts (coreapp/src; generic names; pre-registered by S3)
`layout_{logolist,entrylist,browser2,kvpanels,itemlist,fieldpage,cells,swatches}.cc` and `layout_ext.cc` (the bridge until S8). API in `layouts.h`:
- `build_step(par, step) -> done`: the steps are the builder's `BSTEP` groups, so T229's lazy build does the same work per pass
- `update()` in place
- `show/hide`
- `anchor(name, TRect*)` for the coach

---

## 7. The host record (host/app/menu, compiled by descrec.py)

| File | Holds | From (golden) |
|---|---|---|
| `frame.toml` | section 26 (§4 S6a) | hostui.cc:2861-2922, 209-247 |
| `route.toml` | areas F1, F3, F5, F7, F8, one tab each; hidden page tabs `settings/wifi`, `settings/cores`, `settings/picture` (parent `settings`) and `net/colors` (parent `net`) | hostdecl.cc:138-147, 208-221 |
| `f1/f3/f5/f7/f8.toml` | each tab's layout string, e.g. `logolist;rows=host.entries;status=host.menu.status;note=host.note`; the bridge `ext` until its area's S6 step | builders and `hc_*` texts |
| `keys.toml` | about 157 rows in `hc_resolve` order, `node = "*"`, `op = "host.<act>"`, `when = "host.ctx.<x>"` | host_core.cc:48-117 (KEYMAP), :148-158 (order) |
| `legends.toml` | section 27: the 33 foots as segments naming ops, `when` per context | host_core.cc:218-293 |
| `api.toml` | section 28: the API catalogue (HAction and the row actions) | hostdecl.cc:15-136 |

`host/app/sdk.toml`: `record = ["menu/frame.toml", "menu/route.toml", "menu/f1.toml", "menu/f3.toml", "menu/f5.toml", "menu/f7.toml", "menu/f8.toml", "menu/keys.toml", "menu/legends.toml", "menu/api.toml"]`, `[sizes] rec_keys = 256` (others as the compile needs).

---

## 8. Build changes

1. `tools/app_build.py`: :370-371 accepts `kind = "host"` with `[app] record` (a file or a list; no `desc`; `start = "own"`). The record is compiled through the `cmd_record` path (:153-159) against `[sizes]` into `out/rec/apprec.c` (`app_record[]`, `app_record_n`). `--record` stays for cores (S1).
2. Pre-registered files, so that no later step edits a shared list:
   - **SDK (S3)**: in the core Makefile `SRCS_CC` + `SIZED`, `tests/coreapp/srclist.sh` and `tests/hostapp/srclist.sh`:
     - `coreapp/src/{listsrc,legend,menuapp,keyin}.cc`
     - `layout_{ext,logolist,entrylist,browser2,kvpanels,itemlist,fieldpage,cells,swatches}.cc`
     - headers `{listsrc,legend,pagejob,menuapp,keyin,layouts}.h`
   - **Host (S1)**: in `host/app/sdk.toml` `bootmenu` and `tests/hostapp/srclist.sh`:
     - `host/app/lib/{hostrec,hostops,hoststates,bootstart,hostmodal,hostmodal_pick,hostmodal_wiz}.cc` and `hostlist_{menu,browse,set,net}.cc`
     - `hostsim_api.cc` in `[placement] test` (native only)
   - **app/view patterns**: by glob (S2), so new files need no list edit. Their headers go to the package's `base/inc` by the D11.2 rule.
3. `app/lib/appbuild.mk`: the `apprec.c` object. `tools/sdk_core_app.sh:44-49`: compiles the host record (S1).
4. `tools/descrec.py`, `coreapp/src/descrec.{h,cc}`: sections 26-28, `node = "*"`, list merge. The record version stays (sections 26-28 need no core section, like 23-25, descrec.h:89) (S3).
5. No change to `ci/lib.sh link_host_app` (it calls `sdk_core_app.sh host`). `host/layers.txt`: nothing. S8 retires the `render-hostapp` part in `ci/render.sh`.

---

## 9. What stays host library (D24; host/app/lib, TOML B `bootmenu` and the existing libraries)

- **Model and operations:** `host_core*.cc` (nav, rows, cfgov, cm, wiz player, txp, flows), `hostops.cc`, `hoststates.cc`, `hostlist_*.cc` (ListSrcs over `hc_*`), `hostrec.cc` (KEYMAP, FOOTS and HostDecl from the record), `HostDomain` + `HcModel` (REST, unchanged), `hostmodal*.cc` (`HcFlowEnv`/`HcUiEnv` over the runtime).
- **Start and boot:** `hostapp.cc` (start only, D16), `bootstart.cc`, `directboot`, `startfile`, `menusnap` (saved picture), `menurows` (row cache), `menukeys` (C= latch), `ovtext` (hardware text layer; not LVGL, no core uses it).
- **Unchanged libraries:** `install`, `media`, `flash`, `esp32`, `webui`, `hostcore`.

Nothing of `host/app/lib` draws after S8. A behaviour only the host has (arm, Y-only questions, power question in the note, the search model, the wizard player) stays here, reached by host-op key rows. A drawing need is an SDK pattern (D18).

---

## 10. Definition of done (all of it, from one tree, golden f705946fd)

1. **UI A/B zero:** `same_host.sh --before host-golden --after <final> --all-modes` over every key file, as held and `--redraw-each`: exit 0, flushed pixels ≤ golden. `host_coverage.md` shows every KEYMAP entry, foot, builder, `hp_page` site and note site reached, or names it with its proof by gate E.
2. **Behaviour A/B zero:** `ab_emu.sh` golden images against final images, every scenario of §3.1 S0b: exit 0 (frames, REST, console, media files, flash image).
3. **Core apps unchanged:** `same_pictures.sh` over every core of `run.sh --list`, 4 modes, every key file plus `core_keys_{tour,app}.txt`: "0 with differences". Every core record byte-identical.
4. **Built from the SDK:**
   - `host/app/sdk.toml` names the record `host/app/menu/*.toml`, compiled by `descrec.py` and run by MenuTree/MenuCtl through `menuapp_run`; `hostapp.cc` is the start only.
   - Every tab's layout is an SDK layout, and every modal is an SDK pattern drawn by the runtime.
   - `check_host_nodraw.py` is green, `descrec.py` refuses `ext`, and the `ext` hook is deleted.
   - `hostui.cc` is gone; KEYMAP, FOOTS and HostDecl have no hand-written table.
   - `check_host_placement`, `check_d24` and `libtab privcheck` are green.
   - Marks, fit, position text, window, frame and coach exist once, for both apps (D2, D7, S9).
5. **Build and tests:** `tools/dev.sh riscv`: `host.app` ≤ 1,966,068, with `.bss` and every core app's size before and after in spec §5. `tools/dev.sh test --branch t2396-host-sdk`: EXIT 0, including the re-pointed host units.
6. **Records:** spec §5 has one row per gate with its report line. The §11 items are recorded in §4, and the render-hostapp decision in §3. A review agent has read the diff and its findings are answered. PR to `integration`.

---

## 11. Not in this plan (the coordinator records these in spec §4; none changes a host pixel or answer)

1. MenuCtl owning the host's cursor and view, SDK intents (move, page, area, back) for host keys, and HostModel over MenuCtl. This is the convergence after parity: the host's state stays its model (D3).
2. FileMgr as the host's F3 model. D18's own SDK browser component replaces it.
3. The core's own widgets (`trx_row`, `trx_setting_row`, `trx_status_row`, `trx_kv_row`, `trx_head`) as looks of `trxcols`, `trxpanel` and `trxhead`, and the core's legends on `legend.cc` (patterns W5). Wording and look: #377 (D17: "Changes of wording come after, once, in the pattern").
4. The board test is Alex's, after the PR.

## 12. Stops and decisions

| When | What | Who |
|---|---|---|
| S1 probe, S6a, S8 (gate B) | `host.app` > 1,966,068, or `.bss` growth that leaves the host heap short: stop. Options: the recovery blob (181,756 bytes of the image), the slot, or the profile | **Alex**, the only interruption |
| S8 | render-hostapp: its scenarios mapped to `same_host` runs and its speed checks to the flush gate, then retired | coordinator, recorded in §3 (a test-suite change, not UX) |
| any step | a difference a step cannot remove without changing the golden behaviour | stop and report; never waived |

## 13. Risks and where the steps contain them

- **Clock drift between builds:** §3.1 S0a item 3. Before S6a the run loop is the golden's; F-run takes `now_ms` from the env.
- **Core pixels:** shared files change only in S2, S3, D2, D7, EA, EB, EC and S9. Each runs gates C and R. Features are off without `[frame]`; CORE look = today's numbers.
- **Per-key frames and invalidation:** patterns keep the builders' object order, in-place updates and `BSTEP` groups. Gate H compares the frame as held and drawn whole, and flushed pixels ≤ golden (board speed).
- **REST bytes:** HostDomain and HcModel are unchanged. HostDecl from the record is proven field by field (S4), and the snapshot JSON is in gate H at every step.
- **Key resolution:** exhaustive unit (L) over every context × key × intent-key before S6a.
- **Image size and RAM:** probe first (S1), then gate B at S6a and S8.
- **Merge conflicts:** `.inc` slices (S2); pre-registered files (S1, S3); one owner per file per wave (§4); the coordinator merges one branch at a time.
- **Nested flow loops:** F-modal keeps their structure (S7a).
- **Integration moves on:** the golden stays f705946fd. Host-UI changes on integration wait for this PR. Core changes on integration re-baseline gate C only.

## 14. Every agent brief says

- Its step's rows in §4, its owned files (writes nothing else), its gate commands, and "A/B zero or stop and report".
- Read the code before running anything. The golden tree is never modified.
- Agents run no `tools/dev.sh`. The agent runs only the units it adds or changes (unit and happy path).
- Mac: A/B runs only through the two-slot lock, `nice -n 15`, no Vivado. Clean room: never open Gideon's UltiSID, Copper, lp_filter or sampler VHDL.
- D24: no host or core name in `coreapp/src` or `uicore`. Host behaviour goes in `host/app/lib`, drawing in `app/view` patterns.
- Commit only in its own worktree, stage by name (never `git add -A` / `commit -a`), no Co-Authored-By and no Claude-Session line, never push. Run `python3 tools/check_todo.py` before a commit.
- Context limit about 250k: finish the step, commit, write `HANDOVER.md` (done / next / paths / open; not committed) in the worktree, stop.
- Return one row per gate with its report line.
