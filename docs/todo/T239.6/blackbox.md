# T239.6 D17: the host rebuilt from the SDK, designed from the black-box angle

Read-only design. All references are to the golden tree `.claude/worktrees/host-golden` (detached at f705946fd) unless they say otherwise.
Nothing was built or run. Every claim below comes from code that was read. Claims about runtime behaviour say so and name the code that implies them.

The angle: the golden host app is the specification. Its frames, its UI snapshots (`hostapi_render`, hostdomain.cc:458-620), its REST answers, its file and
flash effects, and its key transitions are recorded mechanically. Each screen is then written down as data, and the SDK engine generates it from that data.
Every step is proven by an A/B run against the recording that differs in nothing. The source code is read only for two things: to find the seams, and to
cross-check what the recording shows (white-box assist).

---

## 1. What "built with the SDK" means, as something a lint can check

The host counts as built with the SDK when all of the following hold. Each line is a lint or a gate, not a sentence:

1. **No drawing code in the host.** No `lv_`, `trx_box`, `trx_txt` or `lv_obj` call in `host/app/lib/**`. Today it has 606 lines with `lv_` in
   `hostui.cc`, plus 2 in `legacy.cc` and 2 in `coreboot.cc`. New lint: `tools/check_host_nodraw.py`, lint group `host`. The direct-start text on the
   hardware text layer (`ovtext.cc`, not LVGL) is the one exception, and the lint names it.
2. **The host's screens come from a compiled record.** Areas, pages, layouts, row bindings, key table, foot patterns and texts live in `host/app/ui/*.toml`
   and are compiled by an SDK generator, the same way a core's `desc.toml` or `menu.toml` is. Nothing is a hand-written table in host C++. The tables that are
   C++ today become generated: `KEYMAP` (host_core.cc:48-117), `FOOTS` (host_core.cc:218-293, built by `build_foot` :299-322), `PAGES`/`ITEMS`/`ACTIONS` (hostdecl.cc:15-147), and the help
   texts (host_core_rows.cc:968-1030).
3. **All drawing is done by SDK patterns.** Every pixel the host shows is drawn by a function in `app/view/` or `coreapp/src/` (the SDK base, compiled into
   `libtrxbase.a`), called by the SDK screen engine.
4. **The host's own code is operations.** What remains in `host/app/lib` is the host model and its operations: boot, flows, flash, ESP32, media, install, web.
   The engine calls it through the model interface (section 3.2).
5. **The gates are clean.** S1 placement (`check_host_placement.py`), S2 one base (same `libtrxbase.a` sha256 as `vc20.archives`) and S5 privcheck stay green.

## 2. The golden as specification: what is recorded, and how

### 2.1 The A/B seam: the only symbols the instruments may touch

The same instruments must drive the golden (which can never be modified) and every candidate. So they use only symbols that the golden already has, and the
candidate keeps them with the same meaning. This is a frozen interface:

| Symbol | Golden definition | Use |
|---|---|---|
| `hostui_test_init(cfgtext)` | hostui.cc:6230 | fresh start: probe, scan, menu view, wizard if due |
| `hostui_test_key(k)` | hostui.cc:6392 | one key, applied and drawn |
| `hostui_test_pump()` | hostui.cc:6935 | web pump, picture tick, apply updates, refresh |
| `hostui_test_mode(sys,hdmi)`, `hostui_test_video(sys,hdmi)` | hostui.cc:6351, 6268 | output mode |
| `hostui_test_api_init()`, `hostapi_render(out,cap)` | hostui.cc:6416; hostdomain.h ("The v2 snapshot as the UI task renders it now") | REST snapshot |
| `hostapi_apply(in,r)` | hostdomain.h | a remote intent, applied as the service applies one |
| `hostui_test_startup(probe)`, `hostui_test_snap_tick` | hostui.cc:6154, 6161 | power-on sequence (splash, saved menu picture) |
| rig globals: `g_root`, `fb`, `cvw`/`cvh`, `g_vid_*`, `g_pl_*`, `rig_tick`, `rig_on_frame`, `g_bench_wait_hook`, `kb_push`, `g_fk_edid*`, `g_rig_setup_*`, `g_esp_ver_*` | tests/hostapp/host_rig.h:90-131, 489-491; hostsim.cc | tree, frame buffer, clock, fixtures |

`tools/menusim/hostsim.cc` already depends on exactly these symbols (hostsim.cc:18-24, 227, 240-260), so the seam has been in use since T236. The ~117 other
`hostui_test_*` hooks reach into hostui.cc widgets (for example `hostui_test_dump`, hostui.cc:6514, reads `rows[r].box`). The instruments never use them
(see R4).

### 2.2 The recorder: `hostsim --record DIR --walks FILE` (tools tree only)

This is a mode of `tools/menusim/hostsim.cc`. The program comes from the tools tree; the application sources come from `--tree` (run.sh:13-15, as today).
For every step of every walk it writes:

- **`NNNN.<mode>.png`**, the composed output frame (`compose_to`, hostsim.cc:67-80), taken twice:
  - *inc*: the frame buffer as left by the key, not drawn again. This catches stale areas.
  - *full*: after `lv_obj_invalidate` + `lv_refr_now`.

  This is the same pair `same_pictures.sh` compares for cores (same_pictures.sh:2-4).
- **`NNNN.scene.json`**, a generic walk of `lv_screen_active()` and `lv_layer_top()`. For each object that is not hidden and lies on the canvas: class,
  absolute coords, bg colour and opa, border width/colour/side, radius, text, font (pointer mapped to a name table of the montserrat fonts), text colour,
  label long mode, image data sha256, recolor. Child order is kept. It needs only LVGL (vendor/gideon/software/lvgl is pinned), so it runs on both trees.
  It is used for diagnosis and for the describe step (2.4), never as a gate: two different object trees can draw the same pixels.
- **`NNNN.state.json`**, the output of `hostapi_render`. This is the uicore v2 snapshot: screen, title, crumb, areas, items with stable ids, focus, rows,
  path, mode, detail, footer.legend, status.text/bad, picture_pending, header.chips, modal (hostdomain.cc:458-620).
- **`NNNN.fx.txt`**, the effects: the sha256 of every file under the tree root (Flash, Usb0, SD) after the step, the rig's flash-stub state as far as the
  golden rig exposes it as globals (`g_lock_calls`, `g_prot_on`, the ESP model, host_rig.h:629-644, 892), and the number of pixels LVGL flushed for the key.
  That count comes from a flush-callback wrapper the recorder installs; it does not use `inv_pixels()`, which is golden-internal (hostui.cc:5166).

**Clock.** In headless mode the golden rig advances 50 ms per *call* of `rig_tick` (host_rig.h:90-91). A candidate that reads the clock a different number of
times would then see a different time, and timers would drift (the 8 s picture question, note expiry, lazy-build slices). The recorder therefore installs its
own `rig_tick` (hostsim already swaps it, hostsim.cc:197). It returns a recorder-owned time that moves only between steps: +200 ms per key, plus explicit
`wait N` lines in a walk. Both builds then see the same time no matter how often they read it.

Walks use `run.sh`'s syntax (`F3,DOWN,RETURN`, `A|B` queues keys before the last, hostsim.cc:238-256), extended by `wait N`, `intent {json}` (through
`hostapi_apply`), `mode M` and `rest METHOD PATH [body]` (the `/v1/ui/*` routes through `uic_http`, uic.h:256).

### 2.3 The corpus: seeds, an explorer and fixtures

1. **Fixtures.** The sibling trees of `tests/hostapp/render/mktree.py`: the default tree and its `_txp`, `_nosd`, `_cv` and `_wiz` siblings, as listed at
   run.sh:85. Plus the run options `--first-start [update]`, `--esp 1.14|none` and `--edid 50|60` (hostsim.cc:5-10). New siblings are added for the error
   branches the explorer cannot reach: a full medium, a corrupt `.cor`, a corrupt `.txu`, a medium removed in the middle of a flow, and no network.
2. **Seeds** are harvested mechanically from every scripted key sequence that already exists:
   - `tests/hostapp/emu/parity.walk`
   - the flows in `tests/hostapp/emu_host.sh` (`nav`, `back`, `pic_flow`, ..., emu_host.sh:83-140)
   - `tools/menusim/speed_keys*.txt`, `tools/menusim/t299/*`, `tools/menusim/tours/*`
   - the key-driven parts of `tests/hostapp/render/render.cc` scenarios (21 scenario groups, render.cc:4514-4560)
3. **Explorer** (`tools/hostspec/explore.py`). Breadth-first over a key alphabet that is derived from `KEYMAP` (every key it names), plus F2, F4 and F6, plus
   one unmapped key that exercises the `HC_KEY_ANY` branches. It also enumerates the remote intents the snapshot offers: for each item id, select, activate,
   set, back, op and answer.
   - **State identity**: sha256 of the normalised snapshot plus sha256 of the full frame.
   - **Abstraction**: only the first K states of each *shape* are expanded fully (K = 8 for 1080p). A shape is screen + modal kind + focus kind + cursor at
     top/middle/bottom + list empty/one/many + `status.bad`.
   - **Replay**: every path runs from a fresh tree copy, so writes, deletes and formats do not leak into the next path.
   - **Depth**: at most 6 beyond a seed.
   - **Budget**: about 3,000 recorded steps. Every step is replayed in all six modes of hostsim (hostsim.cc:45-49), at about 80 ms per step and mode with
     `-O1` (estimated, not measured).
4. **Determinism control.** The golden is recorded twice and must give byte-identical corpora. A planted change must be found in each of four forms: one
   pixel, one foot word, one suppressed file write, one changed snapshot field. This follows the controls of `parity_walk.py --controls`
   (parity_walk.py:6-12, controls at :10-11).
5. **Coverage.** The corpus is a proof only as far as it reaches. On the golden (gcov, native build) it must cover:
   - every drawing function of hostui.cc (the builders at :1101-2860, :3063-3883, :4051-4640)
   - every `KEYMAP` row (`hc_resolve` hit counter)
   - every `HcFoot`
   - every `hp_page(` site (59 hand-written hints)
   - every note site

   `tools/hostspec/cover.sh` lists what is missing, and each gap gets a fixture or a seed. Anything still missing is written into §5 of the spec by name,
   never left out silently.

The corpus is about 3,000 steps × 6 modes × (2 PNG + 3 small files), roughly 1 GB, so it is kept outside git under `.ci/hostspec/golden-f705946f/`. What is
committed is the corpus definition (walks, fixture generator, seed list, explorer parameters) and `tools/hostspec/golden.sha256`, the digest of every
artifact. Anyone can regenerate the corpus from f705946fd and check it against that digest.

### 2.4 Screens as data, out of the corpus (black box) and out of the tables (white box)

`tools/hostspec/describe.py` reads the corpus and writes one description per screen type, which is the draft for the TOML of section 3.4:

1. **Screen types.** States are clustered by `state.screen`, `modal.kind`, the browser `mode` and the scene *shape*: the object tree with texts and images
   masked.
2. **Static and variable parts.** Objects that are identical (geometry, font, colour, text) in every state of a cluster, per mode, are the page's fixed layout:
   frame, panels, title, sub line, labels. They go out as a geometry table per mode. This is the input for the pattern's style values, and a check on them.
   Variable texts are bound to snapshot fields by value equality: `items[k].title`, `items[k].ver`, `status.text`, `footer.legend`, and the position text
   computed from `rows.first`/`rows.total`. A text that binds to nothing is reported as an unbound field (a model value the snapshot does not carry).
3. **Lists.** A subtree shape that repeats at a constant pitch is a row template: its cells, the field each cell binds to, the pitch and the window size per
   mode.
4. **States** observed per screen: empty, one, many, selected, armed, pick, inspect, ask, busy, error. These become the screen's coverage checklist.
5. **Transitions.** The edges `(state, input) -> state'` are grouped by (screen type, focus kind). Each edge gets an effect class: cursor, page change to type T,
   modal open/close, note, file effect, flash effect.

`tools/hostspec/dumpdecl.cc` is a native program linked against the golden's headless sources only (`host_core.cc`, `hostdecl.cc`, `host_core_rows.cc`; no
LVGL). It prints the tables as TOML:

- `hc_keymap()` with the resolution order of `hc_resolve` (host_core.cc:148-158)
- `FOOTS`, through `hc_foot()`
- `host_decl()`: pages, items, actions, row actions
- the help, title and sub strings of the rows' view model

**Cross-check.** Every black-box edge must be explained by a white-box `KEYMAP` row for the screen's context (`hc_ui_ctx`, host_core_ui.cc:116-150). Every
observed foot must equal a generated `hc_foot`. An edge that no row explains is a behaviour that lives outside the key map. It is listed and kept as an
operation of the host, never dropped.

### 2.5 The comparator and the three gates

- **Gate H (menu simulator, host).** `tools/hostspec/ab.sh --golden <corpus> --tree <candidate>` replays the corpus walks on the candidate. It requires, at
  every step: `inc` and `full` PNG byte-equal (box and first pixel reported, as same_pictures.sh:46-66), state JSON byte-equal, effects equal, and flushed
  pixels per key ≤ golden (the one gate that is "no worse" rather than "same"; see R8). A track iterates on its own screen types (`--select <track>.sel`);
  every merge runs the whole corpus.
- **Gate C (core apps unchanged).** Required for every step that touches `app/view`, `coreapp/src/ui*.cc`, `screens.cc`, `menuctl.cc` or `listwin.h`:
  - `tools/menusim/same_pictures.sh --before <branch base> --after <candidate>` over every core of `run.sh --list`, every mode and the four key files
    (same_pictures.sh:22-24)
  - `tests/coreapp/render/run.sh` against `tests/coreapp/golden`

  The baseline is the commit the branch started from. Core changes that reach integration later re-baseline Gate C, not Gate H.
- **Gate E (ue2emu).** `tests/hostapp/emu/parity_walk.py`, which already compares an old and a new host ELF step by step on PNG and normalised REST state,
  same kit and stick, with determinism controls (parity_walk.py:1-12), is extended:
  - the walks are the emulator-relevant corpus paths: every flow that writes (copy, move, delete, unzip, format, restore, `.txu` update, `.cfw` convert,
    ESP32 flash, patch, guard), the first-start wizard, the update flow, the picture flow, the host→core→host round
  - the full REST surface is asked after each walk: `/v1/ui/{hello,state}`, `/v1/{status,boot,default,video,answer,menu/remove,report,powercycle}`, the ops
    catalogue
  - at the end of each walk, `flash.bin` and the stick work dir must be byte-equal
  - the seven `emu_host.sh` scenarios must pass on the candidate

  The golden `hostapp_emu.elf` is built once from f705946fd and kept with its sha256.

## 3. Target architecture

### 3.1 Layers

| Layer | What it holds | Where |
|---|---|---|
| **SDK base** (libtrxbase.a, every app) | Frame (`trx_shell` with a style), the patterns of section 5, the **screen engine** (route/pages, key table resolution, foot generator, list window, notes and toasts, arm, modal service, lazy build, run loop), the generic UI domain, `listwin`, `LineEdit`, `picklist`, `find`, `tour`, `picmodes`, `uicore` | `app/view/trxview.*`, `app/view/trxpat_*.{h,cc}` (new), `app/view/trxcoach.*` (new), `coreapp/src/scr_*.{h,cc}` (new), the existing files |
| **Host libraries** (host/app/lib, TOML B libraries of host/app/sdk.toml) | The model (`HostModel` implemented over host_core), the host's operations behind every intent (host_core_ui.cc dispatch, nav, cfgov, cm, wifi, picture logic, wizard player), list/field/text providers (host_core_rows.cc minus its literals), flows (format, restore, convert, esp, patch, update, zip, guard), boot (direct phase, start sequence, menu snapshot, rows cache, ovtext), flash, ESP32, media, install, webui | the six libraries of D11.5 plus `webui`; new `bootstart.cc` (in `bootmenu`) takes hostui.cc:4051-4353 and :5292-5934 (behaviour only) |
| **Declarative data** | Route and pages, layouts and their bindings, key table, foot patterns, texts (titles, sub lines, help, hints, notes that are fixed), frame data (product, section, chip source) | `host/app/ui/{route,keys,foots,texts}.toml`, one section file per screen family (section 7); compiled into `host_ui.cc` in the build dir |

### 3.2 The replacement boundary is already in the code

The host was built headless-first (T192.2), so the cut between the screen and the behaviour is an existing set of interfaces:

- **`HcUiEnv`** (host_core_ui.h:24-50): redraw, show, note_out, picture_event/set, start_any/start_core, flow, colors, busy, report, ask, footer, job, power.
- **`HcFlowEnv`** (host_core_flow.h:39-62): draw page, getch/getch_nowait/idle, note, now, plus board access. The flows' pages are `HcPage`
  (host_core_flow.h:15-28).
- **`HcWifiEnv`, `HcCmEnv`, `HcFoEnv`** (host_core_ui.h:45-47).
- **`HostModel`** (hostmodel.h:39-75): view, mode, key; list sources (`rows`, `row`, `cursor`, `focus`); named fields; named texts; arm/confirm/disarm.
- **The rows view model** (`host_core_rows.h`: `HcEntryRow`, `HcMenuTexts`, `HcPanel`, ...) and **`HcWizView`** (host_core_wiz.h).
- **`HostDecl`** (hostdecl.h): pages/items/actions, already declarative and already walked generically by `HostDomain` (hostdomain.cc:458-620).

Everything above that line is hostui.cc (7,026 lines). The SDK engine implements those interfaces in their generic form. Everything below the line stays the
host's operations.

### 3.3 The SDK screen engine (new, in the base)

| Piece | Comes from | Notes |
|---|---|---|
| `ScrDecl`: route (areas with key/title; pages with id, parent, layout string, ctx, foot, note slot, list source), items, actions | `HostDecl` (hostdecl.h) generalized. The route uses the `MenuArea`/`MenuTab` shape (menutree.h:84-110: `layout` string, `page`, `parent`), so the layout grammar is the one a core's `menu.toml` uses | compiled from TOML by `tools/gen_screens.py` |
| `ScrModel` | `HostModel` (hostmodel.h:39-75), renamed, plus `ctx()` (= `hc_ui_ctx`, host_core_ui.cc:116), `chips()`, `wiz()` and `modal()` | the host implements it. A later `MenuCtl` adapter is the convergence path, not part of this work |
| `KeyTab`: rows (ctx, key range, intent, arg) plus an app-supplied stage order | Data format = `KeyRow` (menukeytab.cc:9-16). The host's order is GLOBAL (except PICTURE/FIND/WIZARD) → ctx → LIST if the ctx is a list (`hc_resolve`, host_core.cc:148-158) | the core keeps its `g_rows` and its order (no core change in this work) |
| `FootGen`: segment patterns with `%` key names | moved from host_core.cc:218-322; key names from `name_of`, host_core.cc:173-199 (a name table in data) | the core keeps its literal legends until #377 (D17: wording comes after) |
| Arm (the second press of the same key confirms; any other key disarms) | `HostModel::arm/confirm/disarm` (hostmodel.h:34-37, 69-74) | marked by a flag on the action in keys.toml |
| Modal service: card, pick panel, entry, ask-in-note, getch/idle with the service pumped | `HcFlowEnv` draw/getch/idle; `hostapi_page/pick/entry/ask` (hostdomain.h) | the nested key loops of the flows stay the same (R13) |
| List window and position text | `listwin_fix/page` (listwin.h:5-48, already base); position text unified (P3) | |
| Notes, tone, toast event | `hc_note_set` (host_core_nav.h:108), `hostapi_note` | |
| Lazy build of pages after the first frame, rows cache hook | hostui.cc:539-940, 3883-4050 | the engine schedules; the rows cache (`menurows.cc`) stays `bootmenu` |
| Run loop | hostui_run (hostui.cc:5935-6114) minus its boot steps | the boot steps go to `bootstart.cc` |
| `ScrDomain : UicDomain` | `HostDomain` (hostdomain.cc:453-1466) walking `ScrDecl` over `ScrModel` | REST byte gate (step 6) |

**Why not run the host on `MenuCtl`.** The application-screens route (apphost.cc:296-319: a synthetic `CoreDesc`, `contrib_merge`, `MenuCtl` in app mode)
does exist. But `MenuCtl` (menuctl.cc, 6,461 lines) has core behaviour built in: LEFT as an ESC alias (menukeytab.cc:107), literal foots
(menuctl.cc:4093-4290), headings, scroll memory, toasts in the top bar. Making it reproduce the host bit for bit means options throughout the core's controller.
Every one of them puts the core pictures at risk (Gate C), and D17 forbids changing those. The engine above is "the core app's menu engine" in the sense that
counts: the same building blocks (route shape, layout grammar, `KeyRow`, `listwin`, `LineEdit`, `picklist`, `find`, `tour`, `picmodes`, `uicore`, trxview).
The extra pieces are lifted once into the base. `MenuCtl` moving onto `ScrModel`/`FootGen` is the convergence step that comes after host parity, together
with #377.

### 3.4 The declarative data (schema by example)

```toml
# host/app/ui/route.toml
[frame]
style = "host"                       # the SDK frame style table (P1)
product = "TRX64"
section = "host"                     # hostui.cc:2866, 2874
chips = "chips"                      # list source of the model (HcChip: net, USB, SD, SemVer, app)

[[area]]
key = "F1"
id = "menu"
title = "Boot menu"                  # hostdecl.cc:138

[[area.page]]
id = "menu"
ctx = "menu"
foot = "menu|menu_plain"
note = "note"
layout = "bootlist;rows=entry;pos=1;empty=t.no_cores;status=entry.status"

[[area]]
key = "F8"
id = "settings"
title = "Settings"

[[area.page]]
id = "settings"
ctx = "set"
foot = "set"
layout = "boxsettings;fields=settings.*;help=below;help_lines=4"

[[area.page]]
id = "settings/wifi"
parent = "settings"
ctx = "wifi"
foot = "wm"
layout = "wifipage;info=wifi.state,wifi.net,wifi.addr;fields=wifi.*"

# host/app/ui/keys.toml (dumped from KEYMAP, host_core.cc:48-152)
[[key]]
ctx = "global"
key = "F1"
act = "nav.menu"

[[key]]
ctx = "menu"
key = "RETURN"
act = "entry.start"

[[key]]
ctx = "menu"
key = "r|R"
act = "entry.recheck"

[[key]]
ctx = "edit"
key = "DEL|BACK"
act = "entry.remove"
arm = true

# host/app/ui/foots.toml (dumped from the segment tables and FOOTS, host_core.cc:235-293)
[foot.menu]
ctx = "menu"
seg = [
  "%/% select:cursor.up,cursor.down",
  "% start:entry.start",
  "% configs:config.list",
  "% check entry:entry.recheck",
  "% picture:picture.step",
]
```

**Geometry lives in the SDK style tables, not in the screens' TOML.** That keeps one standard stored once (D16): `app/view/trxstyle_host.inc` and the core's
current constants as `trxstyle_core.inc`. The describe step (2.4) checks the host values against the golden scene graph.

### 3.5 Build changes

- **`tools/app_build.py`** (:363-371). `kind = "host"` takes `[app] ui = [...]`, the TOML files above. `tools/gen_screens.py`, shipped in the SDK package
  beside `descrec.py`, compiles them into `host_ui.cc` in the build dir. `start = "own"` stays: D16 allows the own start, and `hostapp.cc` stays a start
  only, calling `scr_run(&host_decl_gen, &host_model)`.
- **`host-app/target/u64ii/riscv/coreapp/Makefile`** `SRCS_CC`/`SIZED`: the new `app/view/trxpat_*.cc`, `trxcoach.cc` and `coreapp/src/scr_*.cc`. In a core
  app they are gc'd where unreferenced. Every app's size is measured before and after (D11.4 table in §5).
- **`host/app/sdk.toml`**: `hostui.cc` leaves `bootmenu`; `bootstart.cc` and `host_ui.cc` (generated) join it. `tools/check_host_placement.py` learns the
  generated file.
- **`tests/hostapp/srclist.sh` and `tools/menusim/run.sh --host`** (run.sh:79-87): the host source list is read from the TOML B plus the engine and pattern
  sources. `hostui.cc` leaves the explicit list.
- **The package (`app/sdkpkg`, `tools/app_build.py pack-base`)** exports the engine and pattern headers into `base/inc` (D11.2 rule), plus
  `gen_screens.py`. S3 then holds: the host links from the package alone.
- **New lints:** `check_host_nodraw.py` (1.1) and `check_host_uidata.py` (every key/foot/page of the record resolves to an intent the model or the engine
  registers).

## 4. Every host element of inventory §3, and where it lands

| Host element (golden lines) | Lands in | Data | Host operation |
|---|---|---|---|
| Frame: top bar, rail, foot (hostui.cc:2862-2922; `set_foot` :1038-1069) | **P1** `trx_shell` + host frame style | `[frame]` | `chips` provider |
| Views F1/F3/F5/F7/F8, sub-pages Cores/WiFi/Picture (`hd_current_page`, hostdecl.cc:208-221) | engine route; pages with `parent` (the `EK_OPENS` idea) | route.toml | `ctx()` |
| F1 logo row (build_mrow/fill_mrow :1189-1414) | **P11** rich row, layout `bootlist` | row template binds `HcEntryRow` fields | `entry` provider (`hc_row_entry`), icon load (:443-538, `bootmenu`) |
| F1/F5 state pictogram (:1142-1156, menu_pictos.h) | **P11** `trx_picto` with host tints (PIC_GREEN/YELLOW/RED :1143-1145) | - | `pic` field |
| F1 status line (menu_status :1525-1559) | **P6** note with the pictogram tone | `status=entry.status` | `hc_entry_auto_text` (host_core_rows.cc:269) |
| Position "a-b of n" (host_core_rows.cc:221-229 and the three other host writers) | **P3** one text function | `pos=1` | - |
| List window (listwin in host_core_nav.cc, hostui.cc:5218, 6710-6716, host_core_flow_wifi.cc) | `listwin` (base, unchanged) | - | - |
| Zip pick's own window (host_core_flow_zip.cc:196-197) | stays in the flow (parity); goes to `listwin` with #377 | - | flow |
| Selection mark, 4 strips (marks_build :1101-1121) | **P2** `trx_sel_marks` | - | - |
| F5 edit rows + info panel (build_edit :1588-1629, :1335-1414) | **P11** variant `edit`, layout `editlist` | edit.toml | `entry` provider |
| F8 settings rows (build_settings :2203-2294) | **P13** layout `boxsettings` | settings.toml (ex `ITEMS` hostdecl.cc:104-117, help host_core_rows.cc:968-1030) | fields `settings.*`, `set.*` ops |
| F8 power question in the note (host_core_ui.cc:342-350) | **P6** ask-in-note; ctx `set_ask` | keys + foot `set_ask` | `set.power_*` ops |
| Cores and ROMs cells (build_cm :2024-2085; cm_progress :1927-1950) | **P12** layout `cells` | settings_pages.toml | `install` lib (host_core_cm.cc) |
| Cores delete: two Y-only questions (host_core_cm.cc:250, 302) | ctx `cores_ask1/2` + note | keys.toml | `cores.*` ops |
| DEL DEL / F F arm (hostdecl.cc:44, 62, 95) | engine arm | `arm = true` | `HostModel::arm/confirm` |
| F3 File Browser (build_browse :1631-1822) | **P15** layout `browser` | browse.toml (key sentences of :1770-1773 as texts) | `file` provider (hostfs, fileops), `browse.*` ops |
| F3 copy/move/delete progress note (:4742-4751) | **P6** note | text in data | `host_core_flow_fileops.cc` |
| F7 network panels (build_net :1833-1897) | **P14** layout `kvpanels` | net.toml (ITEMS :128-135) | fields `net.*` |
| Rename / Wi-Fi entry panels (:2521-2570, :2787-2793) | **P19** `trx_entrypanel` (model `LineEdit`, already shared) | literal key lines as texts | `hc_rename_job`, wifi flow |
| Wi-Fi pick panel, 3 columns (:2595-2623, :2672-2696) | **P10** `trx_pickpanel` | - | `hc_wifi_aps_pick` |
| Config overlay (:2624-2657, oc_fill :2699-2759) | **P10** variant `overlay` (72 % dimmer, auto/patch badges) | foots `cfg*` | `hc_cfgov_*` |
| Flow page (`HcPage`; fm_* :4354-4612; panel :3140-3160) | **P9** `trx_card` + engine modal service | 59 hint texts stay literal in the flows (parity) | the flows |
| Flow ">" pick lists (zip :193-212, patch :164-179) | card lines (parity) | - | the flows |
| Start panel and confirm (:3063-3084, :4051-4148) | **P16** `trx_startpanel` | hint texts | `bootstart.cc` (start_any, progress, abort keys) |
| Direct start text (ovtext.cc; :5340-5358, 5490-5504) | `bootmenu` (not LVGL) | - | direct phase |
| Splash, saved menu picture (:5725-5838, snap_* :5526-5700) | splash already SDK (`trx_splash_*`); the snapshot logic in `bootmenu` | - | menusnap |
| Picture page (build_pm :2152-2201) | layout `picmodes` (rows name/Hz/tag with **P2**) | - | `picmodes` (shared), `hc_ui_pm` |
| Picture question box (:3131-3139, pq_update :2403-2448) | **P8** `trx_picq` variant `box` | text from `picmodes_confirm` (shared) | picture tick |
| Notes per view at CH-26 | **P6** | - | `hc_note_set` |
| Setup wizard / update flow pages + count boxes (:3085-3115, wz_fill :3196-3317) | **P17** `trx_wizpage` | wizardFlow.toml, updateFlow.toml, tours (already data) | `host_core_wiz.cc` player |
| Coach (:3116-3130, co_* :3320-3850) | **P7** `trxcoach`, one implementation with ui.cc:1286-1620 | - | the resolver callback (`co_resolve` :3464) |
| Search overlay (`trx_find_show`, :5259) | unchanged (shared) | - | `hc_find_state` |
| Colour test (build_colors :2806-2860) | **P18** `trx_testcard` | `HC_COLORS_TEXT` as text | `colors.*` ops |
| Header chips (:1417-1447) | **P1** chips | - | `chips` provider |
| Key words (generator host_core.cc:173-322; literals elsewhere) | **P4** FootGen + keys.toml + foots.toml | - | - |
| Canvas/picture apply (:2309-2520), buffers (:2976-3062) | engine (canvas) + **P8** | - | `hostvideo` (base) |
| Web snapshot/apply, apply_updates, on_key (:5015-5291) | engine run loop | - | webui lib |
| Test hooks (:6115-7026) | the A/B seam (2.1) implemented by the engine; the rest retire with R4 | - | - |

## 5. New and unified SDK patterns, and the parameters that keep both pictures

Rule: a pattern is **lifted** from the host code with its LVGL calls unchanged, and its constants become a style struct. Where the core already draws the
same thing, the two become **one function with one style struct**, the core values being today's constants. If the two drawings differ in structure (not
just constants), the struct gets a `variant` field and both drawings stay until Alex picks the one look in the #377 pass. That is the only way both goldens
can hold, and it is said openly. Each P-row lists the gate that proves it.

| # | Pattern (file) | Parameters (host value source / core value source) | Gates |
|---|---|---|---|
| P1 | `trx_shell(scr, info, route, area, tab, const TrxFrameStyle&)` (trxview.cc:495-560) | `top_h[2]` 40/34 (hostui.cc:122) vs 36/34 (trxview.cc:74); `rail_w` 170 or `nav_w_compact()` (:123, :153) vs 148/124 (:73); `foot_h[2]` 30/40 vs 28/26; `top_bg` surface vs bg; `sep` 1-px box vs border side; brand: product font/x/y (F_TITLE at 14,6 / 10,3) and section ("host", F_TEXT, C_OK, x 100 or measured +6, :2866-2874); rail item y0 14, pitch 42, h 38, accent bar 3 px, keycap 30×22 border 1 at 14,8, label 54,8 F_TEXT, compact one line with dots (:2885-2897); `tab_strip` off; foot label 14,6 dots, compact wrap of 2 lines (:2898-2907); chips holder `CHIPS_W` (:927) | H, C |
| P2 | `trx_sel_marks(par,x,y,w,h,style)` | host MARK_T 2, MARK_BAR 5, accent (hostui.cc:1098-1111) / core `ROW_MARKS` geometry as children of the row (trxview.cc:808-830); `parented` flag | H, C |
| P3 | `trx_pos_text(out,n,first,shown,total,flags)` | flags: empty when everything fits (host_core_rows.cc:223); "(n above, n below)" (ui.cc:404-427); dialog form (ui.cc:1966) | H, C (menuctl.cc:1473-1488, screens.cc:692 move onto it) |
| P4 | `FootGen` (`scr_foot.cc`) | segment table + key-name table (host_core.cc:173-199) | H (core untouched) |
| P5 | `KeyTab` (`scr_keys.cc`) | `KeyRow` rows + stage order function | H (core untouched) |
| P6 | `trx_note(par, style, text, tone)` | host: at CH-26, F_SMALL, tone colours; ask and progress use the same slot (S9 info area, build_settings) / core `foot_line` slot (ui.cc:1244-1251) | H, C |
| P7 | `trxcoach` (`app/view/trxcoach.cc`) | resolver callback (anchor → rect), style: colours, fonts, panel width; `co_apply` bodies (ui.cc:1550, hostui.cc:3714) diffed mechanically, each difference becomes a field | H, C (core tours: `tools/menusim/tours`, T299 layouts) |
| P8 | `trx_picq(style, PicqView)` | `variant` box (hostui.cc:3131-3139, 2403-2448) / pane (ui.cc:2182-2196); text from `picmodes_confirm*` (picmodes.cc:151, 166-177) | H, C |
| P9 | `trx_card(CardView, style)` | lifted fm_apply/fm_draw (hostui.cc:4386-4499): 8 toned lines, frame tone, input, bar + pct, key line inside and/or in the foot (`hint_foot`). `AppDlg`'s card (ui.cc:1939-2092) stays as it is until #377 | H |
| P10 | `trx_pickpanel(PickView, style)` | columns 3 with tone on the last (hostui.cc:2610-2619); `variant` overlay: dimmer opa 72 %, title cut before " - start with", auto and patch badges (:2624-2759) | H |
| P11 | `trx_richrow` + `trx_picto` | icon tile 48 / 32×32 RGB565 or text tile, name, version column shared by the list (`ver_col_w` :1170-1180), type badge L/P, pictogram A8 tinted, auto badge, configs badge (:1128-1135, 1184-1187); variant `edit` (:1335-1414) | H |
| P12 | `trx_cells` | column x per mode (hostui.cc:1915-1918, 2035-2044), head line | H |
| P13 | layout `boxsettings` | pitch fit with a 4-line info area (S9 rule, build_settings :2203-2253), help below, note in the help's place | H |
| P14 | layout `kvpanels` | two panels of 4 key/value lines (:1833-1872) | H |
| P15 | layout `browser` | path, position, rows with mark + `trx_fit_mid` name (trxview.h:134) + size, right panel of 7 lines, message, error (:1631-1822) | H |
| P16 | `trx_startpanel` | title, step, pct, `trx_pbar`, hint, error (:3063-3077, 4051-4131) | H |
| P17 | `trx_wizpage` | 2-px frame panel, 2-column rows with marks, count boxes green "OK"/red number (:3085-3115, 3291-3295) | H |
| P18 | `trx_testcard` | swatches and patterns (:2806-2860) | H |
| P19 | `trx_entrypanel` | title, path/sub, input box with cursor bar, message, key line (:2521-2553, 2787-2793) | H |

## 6. Order of steps, with the A/B gate and the size of each

Sizes are lines touched (moved / new / deleted) and agent sessions. They are estimates from the line spans above, not measurements.

| Step | Content | Gate | Size |
|---|---|---|---|
| **0 Golden kit** | Recorder (2.2), explorer and seeds (2.3), comparator (2.5), coverage (2.3.5), golden corpus + digest | golden×2 identical; 4 planted controls found; coverage report with nothing silently missing | ~1,500 new (C++ 500, py 1,000); 1 agent; corpus run ~1 h |
| **1 Data out of code** | dumpdecl + gen_screens.py; KEYMAP, FOOTS, PAGES/ITEMS/ACTIONS, help/title/sub literals → TOML → generated tables linked in their place | H full (pixels, state, effects identical) | ~800 py, ~1,200 TOML, −900 C++; 1 agent |
| **2 Pure moves** | `hostui.cc` → `hostui_{frame,menu,edit,browse,net,settings,setpages,overlay,flow,picture,wiz,coach,start,loop,test}.cc` + `hostui_int.h`; `ui.cc` co_* → `ui_coach.cc`, picture question → `ui_picq.cc` (no content change) | H full + C (core sources moved) | 0 net (~7,500 moved); 1 agent, short |
| **3 Engine foundation** | `scr_decl/keys/foot/model/modal/notes/lazy/route.{h,cc}`; host input runs through `KeyTab`+`FootGen` (moved from host_core.cc); `ScrModel` (HostModel renamed, `UiModel` implements it); **P2, P3, P6** used by the host lists; frame style struct; **every** new file of step 4 pre-registered as a stub (Makefile SRCS/SIZED, sdk.toml, srclist.sh, menusim, `scr_layouts.inc`, `trxpat.h`); the engine API frozen after review | H full + C | ~1,600 new, −700 host; 1 senior agent; review before freeze |
| **4 Pattern tracks A-K** (parallel, section 7) | Each track lifts one family of drawing from its `hostui_<part>.cc` into SDK patterns/layouts, and the engine draws it from the record. The part file ends empty | per track: H on its screen types while iterating, H full at merge; C for A, B (P3), J, K | A 400, B 600, C 350, D 450, E 250, F 250, G 400, H 350, I 500, J 800, K 350 (moved) |
| **5 Run loop + seam (track M)** | hostui_run → `scr_run`; lazy build, apply_updates, web/API pump; boot steps → `bootstart.cc`; the A/B seam implemented by the engine; `hostui_*.cc` deleted; nodraw lint on | H full + flushed-pixel gate + nodraw lint | ~1,500 moved, ~200 new; 1 agent |
| **6 Generic domain (track L)** | `HostDomain` → `ScrDomain` over `ScrDecl`/`ScrModel`; the host keeps only host routes (web.*, legacy v1 in webui) | state bytes identical over the whole corpus | ~1,000 moved/new, −1,100 host; 1 agent (parallel from step 3) |
| **7 RISC-V + ue2emu** (coordinator) | `tools/dev.sh riscv` once; golden `hostapp_emu.elf` from f705946fd; extended parity walk (2.5 Gate E); `emu_host.sh` 7 scenarios; each core lane's emulator round | E: PNG, REST, flash.bin, stick identical; 7/7 PASS | ~400 py; runs take hours |
| **8 Cut-over** | Lints (S1, nodraw, uidata, S2), size table (D11.4), spec §5, render-bench retirement (R4), one review agent, PR | all lints; size ≤ 1,966,068; review answered | ~300; coordinator |

After step 8 the host has no drawing code. Its remaining code is about 10,000 lines of operations (flows ~4,800; model, nav and providers ~4,000; boot
~1,000) plus about 1,500 lines of TOML. "Thin" here means no layout, no key table and no drawing. The flows that write flash or format media are behaviour,
and they stay code.

## 7. Parallel tracks and their file sets

Steps 2 and 3 exist so that the tracks never share a file. Step 2 splits the two shared drawing files. Step 3 pre-registers every new file, so no track edits
a Makefile, a TOML B, `srclist.sh`, the layout table or the umbrella header.

| Track | Owns (writes only these) | Depends on |
|---|---|---|
| A frame | `hostui_frame.cc`, `app/view/trxstyle_{host,core}.inc`, `trxview.cc` (`trx_shell` only), `host/app/ui/route.toml` `[frame]` | 3 |
| B boot list | `hostui_menu.cc`, `app/view/trxpat_richrow.*`, `trxpat_picto.*`, `coreapp/src/scrlay_bootlist.cc`, `host/app/ui/menu.toml` | 3 |
| C edit | `hostui_edit.cc`, `scrlay_editlist.cc`, `app/view/trxpat_entrypanel.*`, `host/app/ui/edit.toml` | 3; B (P11 variant) |
| D browser | `hostui_browse.cc`, `scrlay_browser.cc`, `host/app/ui/browse.toml` | 3 |
| E network + colours | `hostui_net.cc` (+ colours), `scrlay_kvpanels.cc`, `app/view/trxpat_testcard.*`, `host/app/ui/net.toml` | 3 |
| F settings | `hostui_settings.cc`, `scrlay_boxsettings.cc`, `host/app/ui/settings.toml` | 3 |
| G settings pages | `hostui_setpages.cc` (cm, wm, pm), `scrlay_{cells,wifipage,picmodes}.cc`, `host/app/ui/setpages.toml` | 3 |
| H overlays | `hostui_overlay.cc`, `app/view/trxpat_pickpanel.*`, `host/app/ui/overlays.toml` | 3; C (entry panel) for the Wi-Fi entry |
| I flow card | `hostui_flow.cc`, `app/view/trxpat_card.*`, `coreapp/src/scr_modal.cc` (the backend), `host/app/ui/flows.toml` | 3 |
| J wizard + coach | `hostui_wiz.cc`, `hostui_coach.cc`, `app/view/trxcoach.*`, `coreapp/src/ui_coach.cc`, `host/app/ui/wizard.toml` | 3 |
| K picture | `hostui_picture.cc`, `app/view/trxpat_picq.*`, `coreapp/src/ui_picq.cc` | 3 |
| L domain | `hostdomain.cc`, `coreapp/src/scr_domain.cc`, `hostapi_board.cc` | 3 |
| M loop + boot + seam | `hostui_start.cc`, `hostui_loop.cc`, `hostui_test.cc`, `host/app/lib/bootstart.cc`, `coreapp/src/scr_run.cc`, `app/view/trxpat_startpanel.*` | A-K merged |

Operating rules for the fleet:

- **Parallelism.** A-L run in parallel. B goes before C, and C before H's Wi-Fi entry; the rest have no order.
- **Merges.** Each track has its own worktree and branch off the step-3 head. The coordinator merges one track at a time into the rebuild branch and runs
  H full (plus C where named) after each merge.
- **Mac limit.** Builds and A/B runs share a two-slot lock (`tools/hostspec/slot.sh`, mkdir locks), because the Mac allows at most 2 heavy processes,
  always `nice -n 15`. Agents iterate on their own screen-type selection; only the coordinator runs the full corpus.
- **Engine changes.** A track that needs an engine change asks the coordinator. It does not change the frozen `scr_*.h` itself.
- **Each brief** carries: the D24 rule, the context-limit rule (about 250k: commit, write HANDOVER.md, stop), no `tools/dev.sh`, commits staged by name and
  without Claude trailers, and no push.

## 8. Risks

- **R1 Time.** The rig's clock moves per call (host_rig.h:90). The recorder's own clock (2.2) removes this. If it is not done, every timer-dependent screen
  shows false differences.
- **R2 LVGL structure.** Pixels depend on z-order, label long modes, clipping and partial invalidation. Mitigations: patterns are lifted with their calls
  unchanged, not rewritten; both the `inc` and the `full` frame are compared; the scene diff is used for diagnosis.
- **R3 Coverage.** The explorer cannot reach every error branch. Mitigations: gcov on the golden, the KEYMAP/HcFoot/`hp_page`/note-site lists, new fixture
  trees; whatever stays uncovered is written down by name.
- **R4 The render bench** (render.cc, about 280 KB, 117 hooks into hostui.cc widgets) cannot run against the new code. Its pictures are covered by the corpus;
  its S9 geometry checks become pixels; its performance checks (invalidated pixels, lazy-build steps, double-buffer sync, render.cc:4576-4640) are restated on
  the generic flush counter. The bench is retired in step 8, and that retirement is listed in §5.
- **R5 Core pictures.** Shared files: trxview.cc, ui_coach.cc, ui_picq.cc, menuctl.cc and screens.cc (position text). Gate C is required on every step that
  touches them.
- **R6 REST ids** come from names (`uic_id_make`, uic.h:71). A renamed table entry changes an id. The state byte gate catches it.
- **R7 Emulator determinism.** `parity_walk.py` runs at realtime speed because timers fire between steps at max speed (parity_walk.py:16). Mitigation:
  golden-vs-golden in ue2emu first, as its control (c).
- **R8 Speed and size on the board.** A/B in the simulator does not prove the RISC-V speed. Mitigations: bindings are compiled to indices, not looked up by
  name; the flushed-pixel gate is "≤ golden"; `host.app` is measured against 1,966,068 (342,872 bytes free at 1,623,196, §5 of the spec). The board test is
  Alex's.
- **R9 Merge conflicts.** Removed by steps 2 and 3 and the ownership table; the coordinator merges serially.
- **R10 Bug-for-bug parity.** "ESC" against "<-" stays as it is; D17 puts wording after parity (#377).
- **R11 Engine API churn** while the tracks run. The API is frozen at the end of step 3; any change goes through the coordinator.
- **R12 Integration moves meanwhile.** The golden stays f705946fd. Host-UI changes on integration wait until the rebuild is merged. Core changes re-baseline
  Gate C.
- **R13 Nested key loops.** Flows wait with `getch` inside a key (HcFlowEnv, host_core_flow.h:41-44) while the service is pumped (`hostapi_pump`). The modal
  service keeps that call structure.
- **R14 The power-on sequence** (splash, saved menu picture, direct phase, ovtext) is only partly LVGL. In the simulator it is covered through
  `hostui_test_startup`/`snap_tick` (seam); in ue2emu through fixed-time PNGs from boot.

## 9. Size summary

- **Lines:** about 6,000 moved into the SDK, about 3,000 new (instruments ~1,900; engine ~1,100), about 1,500 TOML, about 2,700 deleted from the host
  (tables, domain, glue).
- **Agents:** 4 sequential steps (0-3), then 12 tracks (A-L), then M, then steps 7-8 by the coordinator.
- **Wall time:** estimated, not measured. Steps 0-3 about 3-4 agent-days. Tracks about 2-3 days wall with 6-8 agents bounded by the two A/B slots. Steps
  5-8 about 2-3 days, of which the emulator runs take hours.

## 10. Points the coordinator settles before the briefs (none is a UX decision; each goes to Alex only if it turns out to be one)

1. The corpus budget (about 3,000 steps × 6 modes) and K = 8 per shape: check them against the first coverage report of step 0.
2. Whether the 60 Hz modes (1080p60, 720p60) are full corpus members or a sample. hostsim draws the same canvas for both rates (hostsim.cc:45-49); the
   Picture page shows the rate in its rows.
3. Where the golden `hostapp_emu.elf` comes from: the integration package of f705946fd (with its sha256), or one `tools/dev.sh riscv` on a ref at f705946fd.
