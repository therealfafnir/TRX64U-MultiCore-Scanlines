# T299 — A wizard flow runs at the occasion it is written for (a new installation, an update, a core), played by one player in the SDK, and it explains by showing

**Status:** DONE (2026-12-15): released in 0.3.3; the board round of 0.3.3 passed (§5, 2026-12-15). D23 went to T314 (#369, 0.3.4). History: IN PROGRESS (2026-12-13), asked by Alex, for 0.3.3 (D10: all of P1-P12); onboarding design by the UX agent 2026-12-12 (§3), decided in D4-D16; scenarios S1-S5 written 2026-12-13; no open question (Q11: D15).
**Repo:** TRX64U-MultiCore — the host application (`host/app/lib/`), the generic core app and the SDK (`coreapp/src`, `app/sdkpkg`), the flow files.
**Issue:** [#344](https://github.com/Jondalar/TRX64U-MultiCore/issues/344) (0.3.3; part 1 was #104/#308, T294)
**Number:** T299 (registry: the table in `TODO.md`).
**Origin:** Alex, 2026-12-12, about T294 (translated): "T294: the wizard is a 'config' file plus the 'player', right? What matters to me is
that at a fresh install we have one wizard and at an update we can show and ask other things that relate to it. The cores should be able to use it
too. So an SDK function. Does not have to be 0.3.2, then 0.3.3."
Alex, 2026-12-12, during the board test of T294 (translated): "The wizard should also explain how it works. So smaller overlays over the menu,
markings, and so on. Let the UX agent extend the spec." and "The wizard should have everything to do an onboarding. How does the menu work?
Finding ROMs? Creating folders? Explanatory." These lead to P6-P12.
**Depends on:** T294 (the flow file `wizardFlow.toml` and its player in the host, 0.3.2; T294 D9: by itself only after a new installation).
**Milestone:** M3.

---

## §1 The problem

T294 builds one flow (`wizardFlow.toml`) and one player in the host: six steps, shown by itself once after a new installation (D9) and from
F8 > Setup. An update shows nothing, and a core cannot run a flow at all.

T294's pages are pictures of text. Page 3 describes the folder layout, page 5 lists the keys of four views in a table, and the person is
not on any of these views while reading. Whoever has read page 5 still has to find F5 on the rail, find `A auto` in the key bar and guess which
row is meant. The wizard does not yet teach the menu; it describes it.

Parts:
- **P1 Flows per occasion.** A flow names the occasion it is for: a new installation (T294's flow), an update of the host (from one version to
  another), started by hand (F8). The host picks the flow that fits the occasion.
- **P2 The update flow.** At the first start after an update the host shows and asks what relates to that update: new or changed settings and
  defaults (for example T294 D7's consequence: a host `System` of NTSC 60 Hz now makes cores NTSC), new cores in the package and the ROMs they need.
- **P3 The player as an SDK function.** The core app and every core built from the SDK can run a flow from its own `.cor`/TOML (for example at a
  core's first start: its ROMs, its folders, a setting to choose), with the same step types as the host.
- **P5 Steps that act on the boot menu** (board test of T294, 2026-12-12): show the boot menu, set the auto core, and take the cores into the menu
  (how many there are, which go in). T294's page 5 only explains the boot menu; it changes nothing. P5 is carried by P8 (show, set Auto, and, D11,
  leading the person through F3 and A to take a core in; the wizard adds none itself).
- **P4 One set of step types.** `info`, `picture`, `folders`, `roms` and what P2 and P3 need are defined once and shared by host and cores.
- **P6 Coach marks.** A step can put a small panel over the LIVE page and mark one real element of it: a row of the boot menu, a rail item, a key
  of the key bar, a row of F8 Settings. The person sees the element in the place where it will be later.
- **P7 Do-it steps.** A step can wait for the person to press a real key (F5, then A) and goes on when the host has done what the key does. The
  person learns by doing, in the real menu.
- **P8 Tour: how the menu works.** Boot menu, configs (RIGHT), the auto core (F5, A), the cores in the menu (F3, A), Boot behaviour (F8), C= at
  power-on, the search (C= + SPACE). Carries P5.
- **P9 Tour: finding ROMs.** Which ROMs a core needs and where they go, how to read F8 > Cores and ROMs, VICE's file names (T289).
- **P10 Tour: the core folders.** The folder layout of one core (T240): what `roms/`, `saves/` and `configs/` are for, shown in the real File Browser.
- **P11 Anchors and tours are generic data.** The elements a step can mark are named by a small grammar the host and the core app both
  resolve; the tours are TOML; no core name is in code (T192 D24). A core can ship a tour of its own menu (P3).
- **P12 Replay.** Each tour can be started by itself later, not only inside the first-start run.

## §2 Scenarios — what proves it is solved

S1-S5 prove P1-P4 (written 2026-12-13 by the building agent); S10-S31 were the UX agent's proposal for P5-P12, adjusted to D11-D14 (S23). Pictures come
from the menu simulator (`tools/menusim/run.sh --host`, tree `_wiz` of `tests/hostapp/render/mktree.py`, `--mode 480p|720p|1080p`), the emulator
(`tests/hostapp/emu_host.sh`, ue2emu), a host unit (`tests/hostapp/`), a core app unit (`tests/coreapp/`; units: happy path, no mutation tests:
coordinator brief 2026-12-12) or a named board step. A tour is judged with the `ux-review` skill (R1-R11) on the pictures before it goes to a person.

| # | Solves | Scenario | Proof |
|---|---|---|---|
| S1 | P1 | A flow file names its occasions (`occasion = ["new", "hand"]`, `["update"]`; a file without the key is for `new` and `hand`, so T294's files keep running). For each occasion the host plays the first flow whose list holds it: `/Flash/trx/wizardFlow.toml`, `/Flash/trx/updateFlow.toml`, then the built-in ones. An occasion name the reader does not know refuses the file as an unknown `type` does | `test_tour` (parser: the list, the default, an unknown name with its line); `test_wizard` (the pick per occasion over files and built-ins: a `wizardFlow.toml` that says `update` plays at the update, the built-in new flow at the new installation) |
| S2 | P1, P2 | `[Setup] Wizard = update` at a boot: the direct phase writes `none` before it decides (as for `new`, T294 S1) and the menu comes up with page 1 of the update flow, once; the next boot shows nothing; F8 > Setup still plays the `hand` flow | `test_hostcfg` (`update` due, marked, not due at the next start); `test_directboot` (the setup case with `update`); menusim `--first-start update` picture of page 1 |
| S3 | P2 | The update flow shows what relates to the update: its text (what changed in the release, e.g. the host's `System` that makes cores NTSC, T294 D7), the ROM page of every core (a new core of the package that misses a ROM is red), the Done page. The updater writes `update` (D15) | `test_wizard` (the built-in update flow parses: its steps and types); menusim pictures of its pages at 480p and 720p; D15: `test_hostcfg` (the updater's write into the `host.cfg` of 0.3.2 and of 0.3.1, the host's own write: due once, then none), `test_hostjobs` (the `.txu` install marks the occasion once after a verified write, never otherwise) |
| S4 | P3 | The reader, the step list, the coach state machine and the anchor grammar are one module under `coreapp/src` (`tour.h`, no LVGL, no FreeRTOS) that the host and the core app link. A core plays a tour from a file of its own (D13) at its first start (no settings file yet) and from a row of its menu (D12), over its live menu; no per-core code | `test_tour` run in both unit runners (`tests/hostapp/run.sh`, `tests/coreapp/run.sh`: the same cases pass); core app unit `test_coretour` (the tour file found beside the `.cor` and in its `.cor`, played at the first start, not at the second, opened from the row); `check_d24` rc 0; board step B2 |
| S5 | P4 | One set of step types, defined once in `tour.h`: `info`, `picture`, `folders`, `roms`, `tour` (plays a tour file as one step), `mark`, `do`. An app names the types it plays (the host: all; the core app: `info`, `mark`, `do`); a flow with a type the app does not play is refused with its line and the app's built-in flow runs, as T294 does for an unknown type | `test_tour` (the type table; the host set takes a `roms` step, the core app set refuses it with `line N: type "roms" is not a step here (info, mark, do)`) |
| S10 | P6 | A mark is a 3 px frame around the rectangle of the live element, grown by 3 px and cut to the content area; it covers nothing of the element's text (R2) | menusim pictures, one per anchor kind (`nav`, `key`, `row`, `part`, `item`, `status`, `title`, §3); unit `test_tour` (its recorded placements, `tests/coreapp/tour_layouts.inc`) (placement function over rectangles: the frame's inner rectangle is the element's) |
| S11 | P6 | The panel never covers the mark, the status line (an unmarked step may lie over it, round 2 R4), the key bar or the header chips, at any anchor of S10 (R2), and stays 12 px inside the content area; it goes beside the mark only where it covers no label, else to the free place (the middle of the largest empty band, a corner) that covers the least label area; a connector never crosses a line of text (coordinator, 2026-12-13, review) | unit `test_tour` (its recorded placements, `tests/coreapp/tour_layouts.inc`) over the rectangles of the 3 modes (for each anchor: panel rectangle does not meet the mark, the status line, the bar, the chips) and over the real screens of every coach step (`tests/coreapp/tour_layouts.inc`, recorded by the menu simulator); menusim pictures of the wireframes of §3 |
| S12 | P6 | The mark follows the element at 480p, 720p and 1080p (R7) and when the list scrolls or the view is built again; the panel keeps to the content area at 480p | menusim pictures of the same step at `--mode 480p`, `720p`, `1080p` (each opened); unit: the anchor is resolved again at each wizard revision; ue2emu picture at 1080p and 480p where the emulator offers the mode (say so when it does not) |
| S13 | P6 | A flow file with an anchor, a `wait` or a `goto` the host does not know (or may not use, S17) is not refused: the step runs as a plain panel without the mark, page text and key bar say nothing odd, the console prints `[host] wizardFlow.toml line N: <why>; the step runs without it` | `test_wizard` (parser: unknown anchor kind, unknown name, a name on the deny list; the step list is the same length); menusim picture of the unmarked panel |
| S14 | P6 | An anchor that is known but not on the screen now (a row past the window, `part:config` on a core without configs, a boot menu with no row): the step runs unmarked, the panel is centred in the content area and shows the step's own text, which carries the empty case (`Where no row has a C, no core has a config yet.`); no marker of the player's (coordinator, 2026-12-13, review) | menusim pictures with the empty menu (`_wiz` without entries) and a 1-row menu; unit for the resolver's `false` |
| S15 | P7 | A `do` step that waits for `entry.default` (A on F5): the real key makes the entry the auto entry, the step goes on by itself, the next step marks the row that now carries `auto` | `test_tour` (the coach key table: the waited intent ends the step); `test_coretour` (the waited F8 acts for real, the step goes on by itself); menusim key walk over the host's coach: the waited key goes on (picture) (coordinator, 2026-12-13: no host unit through `hc_ui_input`) |
| S16 | P7 | A step that waits can always be left and skipped: RETURN skips it (no action), LEFT goes back, ESC ends the wizard; a key that is not the waited one does nothing and the panel says which key to press | `test_tour` (each key in a wait step: RETURN next, LEFT back, ESC end, a waited and a passed key, any other key the hint); `test_coretour` (a key the step does not take: the hint, nothing moves; LEFT back; RETURN skips); menusim key walk over the host's coach with a wrong key (picture of the hint) |
| S17 | P7 | A real action that costs data or starts a machine can never be waited for or passed through: `entry.start`, `entry.remove`, `browse.delete`, `browse.format`, `browse.update`, `browse.restore`, `browse.convert`, `cores.delete` and every `web.*`; RETURN in a coach step goes on and does not start the core | `test_wizard` (a `wait` naming each denied intent degrades as in S13); `test_tour` (RETURN in a coach step is the tour's next, never the view's); `test_coretour` (RETURN on a `mark` step goes on, the view stays) |
| S18 | P7 | A wait fires only when the intent was not refused: A on a file that is not a core (browser) leaves the step waiting and the host's note stays readable (status line not covered) | `test_tour` (`tour_waited`: an intent that was refused does not end the step); menusim key walk over the host's coach (note and panel together) |
| S19 | P6, P7 | While a coach step is up the key bar names exactly the keys that work in it: the waited key's segment (taken from the view's own bar), the passed cursor keys, `RETURN next` (`skip` on a wait), `LEFT back`, `ESC ends`; the view's own bar is back when the step ends (R10) | `test_coretour` (the foot of a `mark` step and of a `do` step, word for word); menusim key walk over the host's coach: pictures of the bar on a `mark` step and a `do` step |
| S20 | P8 | The menu tour walks F1 (row, state circle, `RIGHT configs`), F5 (`A auto`), F8 (`Boot behaviour`), then the text-only steps C= at power-on and the search; each step shows the real view with the mark on the element the text names | menusim pictures of every step at 720p and 480p (tree `_wiz`); ue2emu flow `T299 menu tour` (first start, the whole tour with the keys a person presses, pictures `t299-menu-*.png`) |
| S21 | P5, P8 | Set the auto core in the tour: after A on F5 the chosen entry carries `auto`, `boot.cfg` names it, the Done page lists `Auto core: <name>`; at the next power-on with Boot behaviour `Auto` that core starts | `test_wizard` (the result row); ue2emu flow (`boot.cfg`); board step B1: tour, power-cycle by Alex, the auto core starts |
| S22 | P5, P8 | Set Boot behaviour in the tour: RIGHT on `Boot behaviour` (F8) steps the real setting (`set.inc`), the panel names the value now in force, the Done page lists it | ue2emu flow (the stored value read back after the keys; the store the F8 row writes); menusim picture |
| S23 | P5 | D11: the menu tour leads the person through taking a core into the menu and adds none itself: a `do` step marks F3 on the rail and waits for `nav.browse`; a `mark` step brings the File Browser into `cores/` of the first medium that has cores and marks the selected row; a `do` step marks `A add` in the key bar and waits for `browse.add` (UP/DOWN pass); the person's own A adds the core; a `do` step waits for F1 and the next step marks the new row. No step type adds a core (a flow with `type = "menu"` is refused as an unknown type) | `test_wizard` (the menu tour's waits on `nav.browse` and `browse.add`, `test_wizard.cc:144-149`; the type `menu` refused, `:195`); menusim key walk F3, DOWN, A, F1 (pictures before and after A) |
| S24 | P9 | The ROM tour opens the real F8 > Cores and ROMs page, marks the first core's line, then the `missing` part of it, then names the folder `<core>/roms/` and says that VICE's names work (T289); the wording agrees with the wizard's ROM page (D10: both stay) | menusim pictures at 480p and 720p (`_wiz`: C128 with a missing ROM, a core with `no folder yet`); `test_wizard` (the text and the first missing core come from `cm_rom_list`, not from the TOML) |
| S25 | P9 | A machine with no missing ROM gets the variant that says so and does not mark a `missing` part that is not there (S14) | menusim picture with a tree whose cores have all ROMs |
| S26 | P10 | The folder tour shows the File Browser inside the first core folder that has its three sub-folders (`$core`), marks `roms/`, `saves/` and `configs/` one after the other, and each panel says what it is for; with no such folder it shows the text only (S14) and the page of T294 stays the way to make them | menusim pictures with `_wiz` (folders present) and with a tree without folders; `test_wizard` (the browser path is built with `corefolder_dir`/`corefolder_sub`, as T294's folder step) |
| S27 | P12 | F8 > Setup starts the whole run or one tour by itself; a tour started by itself ends at its last step and writes nothing but what its `do` steps did | menusim: F8, Setup, the pick, one tour (pictures: no Done page after a single tour); no unit test checks that a single tour writes no `[Setup]` |
| S28 | P11 | Anchors are grammar, not code: no core name and no page name beyond the intents' names is in the resolver; a new anchor kind needs no change in a core's code | `check_d24` rc 0, `check_core_names` ok (lint); `test_tour` (the anchor grammar, `test_tour.cc:68`) |
| S29 | P3, P11 | A core plays a tour of its own menu: a tour file of the core (D13) carries steps of the same keys; the core app plays it over its live menu with `item:<node id>` anchors; ESC ends it; no per-core code in `coreapp/` | host unit for the shared flow module (same parser tests as the host); `tests/ui` feature with a core profile (`# core: <profile>`, keys, pictures of a marked row of that core's menu, 960x540 and 480p); `check_d24` rc 0; board step B2: the core's tour at its first start |
| S30 | P6 | RAM and redraw: a key in a coach step redraws the four frame strips and the panel's labels only; the panel is one `TrxPage`; the resident LVGL objects are counted and written in §5 | `pages_lint.sh` (panels count 10, all page changes through `TrxPage`); the render bench's object count; menusim `--stats` for the key (R8) |
| S31 | P1, P7 | The wizard's page 1 text says what is true: with `do` steps "Nothing changes until you pick a change on a page and press RETURN" is false (`host/app/wizardFlow.toml:18`); the text names the steps that change something | menusim picture of page 1; `test_wizard` (the built-in flow equals the generated `.inc`) |

## §3 Decision

- **D1 (Alex, 2026-12-12): flows per occasion and the player as an SDK function, for 0.3.3.** Quoted under Origin.
- **D2 (Alex, 2026-12-12): host.cfg names the pending occasion.** Alex (translated): "Can't we set a flag in the config file?" and then
  "Better would be: Wizard = new / update / none." T294 D20 builds the item `[Setup] Wizard` with these three values for 0.3.2: `new` is written by
  the boot that creates host.cfg and plays the new-installation flow; `none` is the default; `update` exists but nothing sets or plays it in 0.3.2.
  This spec decides who sets `update` (P2) and which flow plays it.

- **D3 (Alex, 2026-12-12): the boot menu steps of P5 come with this spec in 0.3.3, not in 0.3.2.** Asked in the board test of T294 (Alex,
  translated: "what the wizard does not do at all is show the boot menu, set Auto, the number of cores / take cores into the menu"):
  extend T294 for 0.3.2 or take them into T299 for 0.3.3? Alex: "0.3.3 with T299".
- **D10 (Alex, 2026-12-13, sprint refinement, translated): the whole spec in 0.3.3, P1-P12.** Asked: all of it, or P1-P4 now and the onboarding (P5-P12) as a
  spec of its own for 0.3.5. Alex: "All of it. I hate this splitting." The UX agent's design for P5-P12 is the plan, with D4-D9; Q7-Q10 are asked one at a time.
- **D11 (Alex, 2026-12-13, Q7, translated): "The wizard should take no cores into the menu at all." Then: "The wizard should explain how it is done! So how one
  takes a core into the menu. Lead through the screens."** The wizard adds no core by itself (the step type `menu` of P8 is out). The menu tour (P8) leads the
  person through the real screens - F3, the core in the list, A - with coach marks (P6) and do-it steps (P7); the person's own A takes the core in (D5).
- **D12 (Alex, 2026-12-13, Q8: "C"):** a core's own tour (P3) plays by itself at the core's first start (no settings file yet) and from a row of the core's
  menu, as the host does with its flow (D8).
- **D13 (Alex, 2026-12-13, Q9: "B"):** one file per tour, `/Flash/trx/tours/<name>.toml`; the wizard's flow file lists the tours it plays. Each tour starts by
  itself (P12), a core carries its tour as a file of its own in its `.cor` (P3), and no single file meets the limits of 12 steps and 8192 bytes.
- **D14 (Alex, 2026-12-13, Q10: "A"):** both stay (T294 D10): the wizard's ROM page shows the state of every core; the ROM tour then leads through
  F8 > Cores and ROMs, the page the person comes back to, and explains VICE's file names (T289).
- **D15 (Alex, 2026-12-13, Q11: "Der Updater", translated: "The updater"):** asked who sets `[Setup] Wizard = update` so that the update tour plays once after
  an update. The updater writes it when it installs an update; the host does not compare versions. Both installers write it: the host's `.txu` install
  (9.3 of the manual) after the write was verified, and the updater of the update package (`update_trx.cc`) into an existing `/Flash/trx/host.cfg` (a flash
  without one is a new installation: the host's first start makes the file with `new`). The host clears it as it clears `new` (S2: the direct phase writes
  `none` before the flow plays). A manual copy of files to the SD card shows no tour.
- **D15.1 (Alex, 2026-12-14, after the board found that a `.txu` installed by a 0.3.2 host writes no update mark): D15 becomes (c), both.** Asked: also
  let the new host keep the version that ran last in `host.cfg` `[Setup]` and show the update flow itself at the first start of another version, so
  that every update path (`.txu` through an older host, a copy by hand) gets it. Answer: "Ja, Host prüft selbst" ("Yes, the host checks itself"). The
  updater's mark stays.
- **D16 (Alex, 2026-12-13, the question of §5 whether T239.3 D11 needs an exception, translated: "Exception like the diag core"):** a core's tour stays a
  TOML file read at run time (the copy on the card first, then the file in the `.cor`, D13). It is the third exception to T239.3 D11, beside the diag core's
  test files and the host's wizard flow (T294); T239.3 D11 names it.

### Design (proposal, UX agent 2026-12-12)

Everything below is a proposal. It is read from the code as of 2026-12-12 (file:line in each item); nothing is built. The decisions that are
Alex's are in §6.

**Why this shape (read, 2026-12-12).**
- Every action of the host menu is already an intent with a name (`HC_ACT_LIST`, `host/app/lib/host_core.h:48-67`: `nav.edit`, `entry.default`,
  `browse.add`, `config.list`, `set.inc` ...). A key resolves to one in its context (`hc_resolve`, key map `host_core.cc:50-90`; `A` in the Edit menu is
  `ENTRY_DEFAULT`, `host_core.cc:88`). The service reaches the same intents. So "the person pressed A on F5" is one fact the model already has: the intent
  `entry.default` ran.
- Every key bar is built from segments, each tied to the intents whose key it names (`struct Seg`, `host_core.cc:216-224`; `F_MENU`, `F_BROWSE`
  `host_core.cc:233-254`), joined by four spaces. So "the key bar's `A auto`" has an identity: the segment of intent `entry.default`.
- The rail's five items are objects of the screen (`nav_box[NAV_N]`, `hostui.cc:954`); the declared rows of F8 have declared names
  (`settings.boot`, `settings.cores`, `hostdecl.cc:101-111`); the search overlay already opens "the page of a hit and selects its row" (manual
  4.4.4).
- The F keys are on the rail, not in the key bar (`docs/manual/04-boot-menu.md:8-16`, picture `boot720.png`). A mark on "F5" is a mark on the rail item
  `F5 Edit menu`.
- A small panel over a live page exists twice: the T192.4 search overlay (`hostui.cc:4577`, `trx_find_show`) and the config overlay
  (`hostui.cc:2608-2625`, with a 72 % dimmer, `oc_root` opacity 184). A panel with a four-strip frame exists once: the list selection
  (`marks_build`, `hostui.cc:1094`). The wizard's own panel is full-page with an opaque backdrop (`hostui.cc:3063-3066`, D17 of T294). A coach step needs no
  backdrop: the page is the subject.
- Every key is the wizard's while it is open (`HCX_WIZARD`, `host_core_ui.cc:827`); no F key and no view key reaches the page below. A do-it step
  must let exactly some of them through.

**Two kinds of page, one player.** A step of type `info`, `picture`, `folders`, `roms` is a panel page as in T294, but since D17 a panel in the content area over the live page (rail, header and key bar show; no backdrop). A step of
type `mark`, `do` or `menu` is a coach page: the live view under it, a mark and a small panel. The counter stays "Setup n/N" over the steps of the run
(T294 D4); the steps of one tour (key `tour`, below) count as one step. A tour played by itself shows its position inside the tour at the panel's right edge (`2/7`);
inside a whole run the panel shows the run's counter only (D20).

**Anchors.** A step names the element by a string `kind` or `kind:name`. The grammar is small and the names are the host's existing names. The
resolver is the screen's (it has the objects); the model only carries the string, so no LVGL is in the shared module.

| Anchor | Element | Resolved from | Example |
|---|---|---|---|
| `nav:<intent>` | the rail item whose key is that view's | `nav_box[]`, `hostui.cc:954`; names `nav.menu`, `nav.browse`, `nav.edit`, `nav.net`, `nav.settings` | `nav:nav.edit` |
| `key:<intent>` | the segment of the key bar that names that intent | the footer's `Seg` table (`host_core.cc:216-254`) and the label's text, measured per line with `lv_text_get_size` as `set_foot` does (`hostui.cc:1031`; the compact bar wraps between segments) | `key:entry.default` |
| `row:sel`, `row:#<n>`, `row:<name>`, `row:$cells` | the selected row, the n-th visible row, the visible row with that name, `$cells`: the first line of Cores and ROMs that has cells (a core's, not the heading) | the page's row objects (`Row`, `hostui.cc:1217`, `:1353`); a row not in the window is not found (S14) | `row:#1`, `row:roms` |
| `part:<tag>` | one part of the selected row: `auto`, `config`, `state`, `path` | the parts the row family builds (the `auto` badge, the `C` column, the pictogram, the path line); a part the row lacks is not found | `part:auto` |
| `item:<declared name>` | an F8 row by its declared name | the table `hostdecl.cc:101-111` | `item:settings.boot` |
| `status` | the status line under the list | the page's status label | `status` |
| `title` | the page title | the page's title label | `title` |

No `area:` anchor: an element that fills the page cannot be marked without the panel covering what it points at (S10, S11). A whole list is marked
by its first row.

An anchor, a `wait` or a `goto` the host does not know is data, not an error: the step runs as a plain panel (S13). Contrast: a `type` the host does not
know still refuses the whole file (T294 design, `wizard.cc:243` reads `type`; a flow with a new type on an older host runs the built-in flow and page 1 says
so); a flow written for 0.3.3 therefore degrades cleanly on 0.3.2.

**Flow TOML: new keys and step types.** The reader's subset stays (`[[step]]`, `key = "string"`, `key = ["a", "b"]`, comments; T294 design).

| Key | Used by | Meaning |
|---|---|---|
| `type = "mark"` | step | a coach page: panel and mark, RETURN goes on |
| `type = "do"` | step | a coach page that waits for the person's key (below) |
| `type = "menu"` | step | an action step as `folders`: the cores in `cores/` that are not in the boot menu, two choices (`yes`, `no`, as T294 D11) |
| `tour = "<name>"` | any step | consecutive steps with the same name are one tour: one number in "Setup n/N", a position at the panel's right edge, a name for F8 > Setup (P12) |
| `anchor = "<anchor>"` | `mark`, `do` | the element (table above); none: a centred panel (C= at power-on is not on the screen) |
| `goto = "<name>"` | `mark`, `do`, `menu` | the view the step needs, brought up by the player when the step is entered and again when the person comes back with LEFT: `nav.*`, `set.cores_open`, a declared name (`settings.boot` selects its row), or `browse:<path>` (the File Browser inside a folder; `$core` is the first core that has its three folders, as in T294's folder step). Only intents that change what is shown, never one that writes |
| `wait = ["<intent>", ...]` | `do` | the step goes on when one of these intents ran (not refused) from the person's key; names are `HC_ACT_LIST` names |
| `allow = ["<intent>", ...]` | `do`, `mark` | intents that pass through to the view without ending the step (typically `cursor.up`, `cursor.down`) |
| `hint` | `do` | the panel's line when another key is pressed ("Press A to continue."); default: `Press <key> ...` made from the first `wait` name's key |
| `title`, `text` | all | as T294 |

A flow file of the T294 six steps keeps running unchanged: the old step types and keys are untouched, and the raise of the limits (S31, §6) is the only change
the reader needs for the tours.

**Keys in a coach step.** Context `HCX_WIZARD` stays, with a coach state. The keys:

| Key | Action |
|---|---|
| RETURN | next step (on a `do` step: skip, nothing is done); never the view's RETURN (never `entry.start`) |
| LEFT | back (the previous step's `goto` is played again) |
| ESC, RUN/STOP | ends the wizard, as on every page (T294 D4, D16) |
| the waited key (`wait`) | goes through to the view and acts; the step goes on when the intent ran and its note is not a failure |
| `allow` keys | go through to the view, the step stays |
| any other key | nothing happens; the panel's hint line says which key to press |

The player resolves the key in the view's context, not in `HCX_WIZARD`: `act = hc_resolve(view_ctx, key)`; if `act` is in `wait` or `allow` it is
handed to the normal handler (`host_core_ui.cc`, the branch after `:827`); then the player is told the intent and its outcome. The outcome is a new field of
`HcUiResult` (`host_core_ui.h:84` has none): `done`, false when the intent refused (its note tone is warning or bad; `hc_ui_note` carries the tone). The
intents of S17 are refused at parse time. F keys are not passed unless they are the waited intent: the person cannot wander off the tour by accident, ESC is the
way out.

**The key bar in a coach step.** The view's own bar names keys the tour blocks (`C rename` on F5 while the step waits for `A`). R10: each context owns
its foot and names exactly the keys that work in it. So the player replaces the bar: the segment of the waited intent (taken from the view's `Seg`
table, so its words are the view's), the passed keys, then `RETURN next` (`RETURN skip` on a `do` step), `LEFT back`, `ESC ends`. A `key:<intent>` anchor
marks that segment in this bar. The status line of the view stays and is never covered.

**The coach panel: placement rules.** The panel is one overlay object group in the overlay container, shown and hidden with `TrxPage` (T167 rule,
`hostui.cc:1086`; `pages_lint.sh` keeps it).
1. Mark = the element's rectangle grown by 3 px on every side, cut to the content area (right of the rail, between the header and the key bar), frame 3 px, in
   cyan (the colour of the `host` label in the header). The selection mark of lists is violet (`marks_build`): a mark in the same colour would read as a
   second cursor (R11: a device must carry information).
2. Panel width: the text's widest line plus 40 px, at most 400 px at 960 px; at 480p at most the content width minus 16 px. Text: at most three lines of
   `F_SMALL`, at most 5 lines with the title; the title is `Setup n/N - <title>`, the tour position at its right edge.
3. Candidate sides in this order: below the mark, right of it, above it, left of it; gap 10 px; the panel is cut inside the content area. A candidate is
   valid when it meets neither the mark, nor the status line, nor the key bar, nor the header chips. Of the valid candidates the one that covers the fewest
   visible labels wins, ties by the order above. (`lv_obj_get_coords` of the screen's labels; no knowledge of what a label means.) For the folder tour this
   puts the panel over the right-hand info pane, for the ROM tour under the marked line (wireframes below).
4. No valid candidate: the panel is centred in the content area at its smallest size, no connector, and the mark stays (it is never covered because rule 3
   keeps a candidate away from it; centring is used only when the anchor is not found, S14).
5. A connector, 2 px, cyan, from the panel's edge to the mark's nearest edge. It is the only arrow; there is no bitmap and no animation.
6. No dimmer. The page under the panel stays at full brightness (the config overlay's 72 % dimmer repaints the whole content area for each change; a key in a
   coach step repaints four strips and the panel, S30).
7. The anchor is resolved again whenever the wizard's revision changes, the view is built again or the canvas is laid out again for another output mode (the start-up case is
   `trx_splash_relayout`, `hostui.cc:2319`), so the mark follows at 480p, 720p and 1080p (S12).

**Wireframes** (960x540 canvas; 1 character = 10 px across, 1 line = about 20 px down; the key bar is drawn one line high; `####` the mark, `====` the coach
panel, `:` the connector, `[[ ]]` the marked key).

Step M1 of the menu tour: a mark on the selected row of the boot menu (`anchor = "row:sel"`, `goto = "nav.menu"`).

```
+--------------------------------------------------------------------------------------------------+
| TRX64 host                                  app 0.3.3  host 0.3.3  [SD] [USB]  LAN 192.0.2.189   |
+-------------------+------------------------------------------------------------------------------+
|                   | Boot menu                                                                    |
| > F1 Boot menu    | Pick a core.                                                                 |
|                   |                                                                              |
|   F3 File Browser | ############################################################################ |
|                   | # Com  Commodore 128                           auto    1.0  P  (ok)        # |
|   F5 Edit menu    | ############################################################################ |
|                   |             ^                                                                |
|   F7 Network      |             :                                                                |
|                   |   +==========================================+                               |
|   F8 Settings     |   | Setup 5/6 - Boot menu                2/7 |                               |
|                   |   |                                          |                               |
|                   |   | Each row is a core you can start.        |                               |
|                   |   | The circle at the right is its state:    |                               |
|                   |   | green starts, yellow needs a check       |                               |
|                   |   | with R, red does not start.              |                               |
|                   |   |                                          |                               |
|                   |   +==========================================+                               |
|                   |                                                                              |
|                   |                                                                              |
|                   |                                                                              |
|                   | hash ok                                                                      |
|                   |                                                                              |
+-------------------+------------------------------------------------------------------------------+
| RETURN next    LEFT back    ESC ends                                                             |
+--------------------------------------------------------------------------------------------------+
```

Step M4: a `do` step on the Edit menu, the mark on the key `A auto` in the key bar (`anchor = "key:entry.default"`, `wait = ["entry.default"]`,
`allow = ["cursor.up", "cursor.down"]`). The bar is the player's.

```
+--------------------------------------------------------------------------------------------------+
| TRX64 host                                  app 0.3.3  host 0.3.3  [SD] [USB]  LAN 192.0.2.189   |
+-------------------+------------------------------------------------------------------------------+
|                   | Edit menu                                                                    |
|   F1 Boot menu    | Order, auto entry and names. Boot behaviour: F8.                             |
|                   |                                                                              |
|   F3 File Browser | +--------------------------------------------------------------------------+ |
|                   | | Auto: Commodore 128      Menu: /Flash/boot.cfg                           | |
| > F5 Edit menu    | +--------------------------------------------------------------------------+ |
|                   |                                                                              |
|   F7 Network      | +--------------------------------------------------------------------------+ |
|                   | | Commodore 128   /SD/cores/c128.cor                 auto  (ok)  1.0       | |
|   F8 Settings     | +--------------------------------------------------------------------------+ |
|                   |                                                                              |
|                   | +--------------------------------------------------------------------------+ |
|                   | | Apple IIe   /SD/cores/apple2.cor                   (ok)  1.0             | |
|                   | +--------------------------------------------------------------------------+ |
|                   |         +==========================================+                         |
|                   |         | Setup 5/6 - Boot menu                4/7 |                         |
|                   |         |                                          |                         |
|                   |         | Press A to make the selected core the    |                         |
|                   |         | auto core. It starts at power-on when    |                         |
|                   |         | Boot behaviour is Auto.                  |                         |
|                   |         +==========================================+                         |
|                   |                 :                                                            |
+-------------------+------------------------------------------------------------------------------+
| UP/DOWN select    [[A auto]]  RETURN skip    LEFT back    ESC ends                               |
+--------------------------------------------------------------------------------------------------+
```

Step R1 of the ROM tour on F8 > Cores and ROMs (`goto = "set.cores_open"`, `anchor = "row:#1"`). The panel sits under the marked line and covers other
cores' lines, which the step is not about.

```
+--------------------------------------------------------------------------------------------------+
| TRX64 host                                  app 0.3.3  host 0.3.3  [SD] [USB]  LAN 192.0.2.189   |
+-------------------+------------------------------------------------------------------------------+
|                   | Cores and ROMs                                                1-17 of 20     |
|   F1 Boot menu    | Each core keeps its ROMs and saves in a folder beside its .cor.              |
|                   | Cores (folder beside the .cor, its ROM files, its saves)                     |
|   F3 File Browser | ############################################################################ |
|                   | # SD amiga.cor        ROMs 0/1   saves 0   missing Kickstart               # |
|   F5 Edit menu    | ############################:############################################### |
|                   |                 +==================================================+         |
|   F7 Network      |                 | Setup 4/6 - ROMs                     1/3         |         |
|                   |                 |                                                  |         |
| > F8 Settings     |                 | ROMs 0/1: one ROM file is needed, none is there. |         |
|                   |                 | The names after missing are the files the core   |         |
|                   |                 | looks for. Any one of them works.                |         |
|                   |                 |                                                  |         |
|                   |                 +==================================================+         |
|                   |   SD c128.cor         ROMs 0/1   saves 0   missing boot0.rom                 |
|                   |   SD c264.cor         ROMs 0/2   saves 0   missing kernal.bin, ...           |
|                   |   SD coleco.cor       no folder yet                                          |
|                   |   SD ddt_novic.cor    no ROMs    saves 0                                     |
|                   |                                                                              |
|                   |                                                                              |
|                   |                                                                              |
|                   |                                                                              |
+-------------------+------------------------------------------------------------------------------+
| RETURN next    LEFT back    ESC ends                                                             |
+--------------------------------------------------------------------------------------------------+
```

Step F2 of the folder tour in the File Browser (`goto = "browse:$core"`, `anchor = "row:roms"`). The panel takes the right side: it covers the browser's
info pane, not the rows `saves/` and `configs/` of the next steps.

```
+--------------------------------------------------------------------------------------------------+
| TRX64 host                                  app 0.3.3  host 0.3.3  [SD] [USB]  LAN 192.0.2.189   |
+-------------------+------------------------------------------------------------------------------+
|                   | File Browser                                                                 |
|   F1 Boot menu    | Media and files. A adds to the menu, C copy, M move, DEL delete.             |
|                   |                                                                              |
| > F3 File Browser | +---------------------------------+  +-------------------------------------+ |
|                   | | /SD/cores/c128/                 |  |                                     | |
|   F5 Edit menu    | |                                 |  | +================================+  | |
|                   | | > ..                            |  | | Setup 3/6 - Core folders   2/4 |  | |
|   F7 Network      | |#################################|  | |                                |  | |
|                   | |# > roms                        #|<-- | roms/ holds the ROM files of   |  | |
|   F8 Settings     | |#################################|  | | this core. A missing file is   |  | |
|                   | | > saves                         |  | | named on F8 > Cores and ROMs.  |  | |
|                   | |                                 |  | +================================+  | |
|                   | | > configs                       |  |                                     | |
|                   | |                                 |  |                                     | |
|                   | | * c128.cfg                1 KiB |  |                                     | |
|                   | |                                 |  |                                     | |
|                   | |                                 |  |                                     | |
|                   | |                                 |  |                                     | |
|                   | |                                 |  |                                     | |
|                   | +---------------------------------+  +-------------------------------------+ |
|                   |                                                                              |
|                   |                                                                              |
+-------------------+------------------------------------------------------------------------------+
| RETURN next    LEFT back    ESC ends                                                             |
+--------------------------------------------------------------------------------------------------+
```

**The tours (the texts are proposals; English UI text, no internal terms).** Each is a sequence of the steps above in the flow file; the player has no
text of its own.

Menu tour (P8, carries P5), `tour = "Boot menu"`:
- M0 `menu` (P5): "3 cores are on the card but not in the boot menu: coleco, ddt_novic and snes." Choices `Put them into the boot menu` / `Leave them out`. Later:
  "F3 adds a core, F5 removes one."
- M1 `mark`, `goto = "nav.menu"`, `anchor = "row:sel"`: "Each row is a core you can start. The circle is its state: green starts, yellow needs a
  check with R, red does not start. RETURN starts the core; here RETURN goes on."
- M2 `mark`, `anchor = "key:config.list"` (absent when the selected core has no configs, S14): "RIGHT opens the configs of a core that has some, marked
  C. A config is a saved set of the core's settings."
- M3 `do`, `anchor = "nav:nav.edit"`, `wait = ["nav.edit"]`: "Press F5. The Edit menu orders the boot menu."
- M4 `do`, `anchor = "key:entry.default"`, `wait = ["entry.default"]`, `allow = ["cursor.up", "cursor.down"]`: "Press A to make the selected core the auto core. It
  starts at power-on when Boot behaviour is Auto."
- M5 `mark`, `anchor = "part:auto"`: "The auto tag moved to this core." (the row that now carries it).
- M6 `do`, `goto = "settings.boot"`, `anchor = "item:settings.boot"`, `wait = ["set.inc", "set.dec", "set.activate"]`: "Boot behaviour decides what happens at power-on.
  RIGHT changes it: Auto starts the auto core, Last the core you used last, Menu shows this menu."
- M7 `mark`, no anchor: "Hold C= while you switch the board on to see the boot menu, whatever Boot behaviour says."
- M8 `mark`, no anchor: "C= + SPACE opens the search: it finds any page or row of the menu by its name."

ROM tour (P9), `tour = "ROMs"`, after the wizard's own ROM page (T294 D10: both stay):
- R1 `mark`, `goto = "set.cores_open"`, `anchor = "row:#1"`: "Each line is a core. ROMs 0/1: one ROM file is needed and none is there. The names after
  missing are the files the core looks for; any one of them works."
- R2 `mark`, no anchor: "Copy the file into the core's roms/ folder on the card, by FTP or with a card reader. VICE's file names work for every Commodore core. No ROM comes
  with the firmware."
- R3 `mark`, `anchor = "title"`: "This page is the maintenance view: open it again from F8 > Cores and ROMs whenever a ROM changes."

Folder tour (P10), `tour = "Core folders"`, after T294's folder choice:
- F1 `mark`, `goto = "browse:/SD/cores"`, `anchor = "row:$core"`: "Each core has its .cor file here and a folder with the same name."
- F2 `mark`, `goto = "browse:$core"`, `anchor = "row:roms"`: "roms/ holds the ROM files of this core."
- F3 `mark`, `anchor = "row:saves"`: "saves/ holds its saves and snapshots."
- F4 `mark`, `anchor = "row:configs"`: "configs/ holds the configs you save in the core's menu. The core writes its settings file itself."

**The player is shared (P3, P4).**
- The flow reader, the step list, the coach state machine (what a key does, when a `do` step goes on, the Done page's rows) and the anchor grammar move from
  `host/app/lib/wizard.cc`, `host_core_wiz.cc` to a generic module under `coreapp/src/` (the host already reads `coreapp/src` files such as `hostcfg.cc`,
  `corefolder.cc`, `hostshare.h`). No LVGL, no FreeRTOS, as `host_core_wiz.h` says today. The name is not "wizard": the core app has a different
  `MenuWizard` (`coreapp/src/menuflows.h:8-12`, `menuctl.h:533-535`: a module's pad-mapping wizard that owns the keys), and two things of that name in one
  menu controller would be read as one. The proposal is `tour`/`coach` for the module's names; the user-visible word stays "Setup" in the host.
- The screens differ. The host draws with `hostui.cc`; the core app draws with its own renderer (`uicore`). Each app supplies the resolver (anchor string
  -> rectangle, or "not found") and the intent source: the host's intents (`HC_ACT_LIST`), the core app's (`MenuCtl::run_intent`, `menuctl.cc`).
- Anchors in a core's menu: `item:<node id>`, `tab:<id>`, `area:<F key>` names come from the core's TOML menu descriptor (the node ids it already carries,
  `cores/<name>/app/desc.toml`). The grammar is identical; the names are the core's data (D24: no core name in code). Where a core's tour is stored (the
  descriptor, or a file beside it) follows T239.3's TOML contracts and is not decided here.
- The core app opens a tour only where it opens its search overlay: from an idle page, not in an application's screens, not while a text field, a
  picker, a job, a `MenuWizard`, the viewer or a question holds the keys (`MenuCtl::find_can_open`, `menuctl.cc:5967`).
- In the core app a tour is one more key-table stage (as `KS_WIZARD` for the pad wizard, `menuctl.cc:4968`), so its keys and its bar come from the same
  stage table as every other context (R10).

**What a person's real actions mean.** A `do` step runs the real function: A on F5 changes `boot.cfg`; RIGHT on `Boot behaviour` changes `host.cfg`. The
Done page lists these as it lists the changes of T294 D13 (`Auto core: Commodore 128`, `Boot behaviour: Auto`). Page 1 of the flow says so (S31): T294's
page 1 promises "Nothing changes until you pick a change on a page and press RETURN" (`host/app/wizardFlow.toml:18`), which a `do` step contradicts. Whether
a do-it step may act for real is Alex's question (§6, Q2).

**Limits that bind (read).** The reader refuses more than 12 steps (`WZ_STEPS`, `wizard.h:14`; `wizard.cc:206-208`) and a flow file over 8192 bytes
(T294 design, `wz_flow_read`). The six steps of T294 use about 2.6 KB. The tours above are about 24 more steps and about 7 KB of text with their keys. Both
limits rise, or the tours are separate files (§6, Q9). `WizMem` holds `WzFlow` once per open (4.4 KB at 12 steps, T294 §5); 32 steps are about 12 KB of
the heap while the wizard is open, plus 74 bytes per step for the Done page's rows.

**Resident objects.** The coach panel adds one overlay group: four frame strips, one connector, one panel box with title, three text lines, a position
label and a hint label (about 12 objects, resident once built as every overlay panel, `pages_lint`: 9 overlay panels today, 10 with it). The wizard's own
panel and backdrop stay for the panel pages.
- **D4 (Alex, 2026-12-12): the tours replace pages 3-5 of T294.** Asked (§6 Q1): replace the explaining text of pages 3, 4 and 5 with the tours and
  keep the choices (folders, ROM list); keep pages 3-5 and end each with an optional tour; or keep the wizard and offer the tours only from F8 > Setup.
  Alex: replace pages 3-5 (the UX proposal (a)).
- **D5 (Alex, 2026-12-12): a do-it step acts for real; the Done page lists it.** Asked (§6 Q2): may a do-it step change something (A on F5 sets the
  auto core, RIGHT on Boot behaviour changes it)? Yes, and the Done page lists it; yes, with an undo row on the Done page; or no, the tour only marks.
  Alex: yes, the Done page lists it (the UX proposal (a)). Page 1's sentence "Nothing changes until you pick a change on a page and press RETURN" is to
  be rewritten for it (S31).
- **D6 (Alex, 2026-12-12): RETURN in a coach step is always next.** Asked (§6 Q3): RETURN always goes to the next step (RETURN on a marked boot-menu row
  starts no core), or the view's RETURN acts and another key (SPACE) goes on? Alex: always next (the UX proposal (a)).
- **D7 (Alex, 2026-12-12): the first-start run plays all three tours.** Asked (§6 Q4): all three in the order folders, ROMs, menu; only the menu
  tour (the other two from F8 > Setup); or none (all from F8 > Setup)? Alex: all three.
- **D8 (Alex, 2026-12-12): F8 > Setup opens a pick list.** Asked (§6 Q5): one row `Setup` that runs everything (T294 D18); a pick list with `Setup` and
  one row per tour; or one F8 row per tour? Alex: the pick list (`Setup` = the whole run, then one row each for the folder, ROM and menu tours).
- **D9 (Alex, 2026-12-13): "creating folders" means the core folders only.** Asked (§6 Q6): the core folders of T240 (explained and made by the folder
  step, as T294); also a `New folder` key in the File Browser (own spec); or both? Alex: the core folders only. No `New folder` key.

## §4 Deliberately out

(Proposals of the UX agent 2026-12-12, to decide with Alex; none is decided.)

- Copying a ROM or a core inside the wizard (the F3 copy and move flow, `browse.copy`): the ROM tour names the way (FTP, card reader, F3), it does not run it.
- A way to get ROMs (download, registry): T239.4 part 2, as T294 §4.
- A practice mode that blocks writes (a `do` step is a real action, §6 Q2).
- Tours for F7 Network and WiFi, the Picture page (V), the File Browser's other keys (format, convert, update, restore) and the web page.
- A `New folder` key in the File Browser: the browser has none (`host_core.cc:71-73` and the key table `docs/manual/05-file-browser.md:35-48` list no such intent). It is a
  product feature with its own spec, not a wizard step (§6, Q6).
- Marks on the board or on the keyboard (C= at power-on is text only), animations, sound, bitmap arrows, typing practice.
- Content of the tours of each existing core: this spec builds the mechanism and the host's three tours; a core's tour is that core's task.
- Per-tour "seen" flags and a progress record: `[Setup] Wizard` (T294 D20) stays the only mark.
- Localisation: English only, as the menu.
- A coach step over the picture question (T164 Q7), a running job or the wizard's own pages: the question comes first, as in T294.

## §5 Building

- **2026-12-13, building agent (branch `t299-wizard-part2`, not pushed).** Step 1: S1-S5 written, S23 adjusted to D11, Q11 asked (commit `8c7aec38d`).
  Step 2: the shared player and the host's flows, tours and coach page.
  - The shared module `coreapp/src/tour.h`/`tour.cc` (P3, P4, P11): the reader (moved from `host/app/lib/wizard.cc`, T294's subset of TOML), the one set of
    step types (`info`, `picture`, `folders`, `roms`, `tour`, `mark`, `do`; an app passes the set it plays: `TOUR_TYPES_HOST`, `TOUR_TYPES_CORE`), the
    occasions (top-level `occasion`, default `new` and `hand`), a tour's top-level `title`, the coach keys (`anchor`, `goto`, `wait`, `allow`, `hint`), the
    anchor grammar (`nav`, `key`, `row`, `part`, `item`, `status`, `title`, `tab`), what a key does in a coach step (`tour_coach_key`, D6) and the placement
    of mark and panel (`tour_place`, rules 1-5; the mark may lie on the rail and the key bar, the panel stays in the content area). The names are the app's
    (`TourApp`): the host's are in `wizard.cc` (`wz_host_app`: its intents without those of S17 - the spec's list and, by its rule, `browse.start`,
    `config.start`, `config.delete` and the wizard's own; its views, `set.cores_open`, the declared F8 rows, `browse:<path>`, `$core`, `$cores`).
  - The flows (P1, P2): `wizardFlow.toml` says `occasion = ["new", "hand"]`; the new `host/app/updateFlow.toml` (`update`: what is new, the ROM page,
    Done); `wz_flow_pick` takes the first file of `/Flash/trx/wizardFlow.toml`, `/Flash/trx/updateFlow.toml` whose `occasion` holds the occasion, else the
    built-in one. `[Setup] Wizard = update` is due (`hs_wizard_due`, `hs_wizard_occasion`); the direct phase reads the occasion before the mark and the menu
    opens its flow. T294's control `d20_update_shown` is gone (S2 makes `update` due). Who writes `update`: Q11.
  - The tours (P8-P10, D4, D7, D13): one file each, `host/app/tours/folders.toml` (4 steps), `roms.toml` (4), `menu.toml` (10: the boot menu, configs, F3
    and A to take a core in (D11), F5 and A for the auto core, Boot behaviour, C= at power-on, the search), compiled in by `tools/gen_wizflow.py` (one
    `.inc` of entries { kind, name, text }); `/Flash/trx/tours/<name>.toml` replaces one. A step names its tour with `tour = "<name>"`: the folder and the ROM
    step play theirs after their page under the same number, the menu tour is a step of type `tour` (the counter stays at six, D4). Page 1 says that the
    tour's keys act (S31).
  - The host's player (`host_core_wiz.cc`): a step's page, then its tour's steps (`g_sub`); LEFT goes back through them; a coach step brings its view up
    (`HcWizEnv::go` = `hc_ui_wiz_go`, `host_core_ui.cc`); F8 > Setup opens the pick list (D8: `Setup`, then one row per step with a tour); one tour by
    itself (P12, `hc_wiz_open_tour`, no Done page); the Done page lists what a do step's real key did (D5: `Auto core`, `Boot menu`, `Boot behaviour`).
  - Keys (P7): in a coach step `hc_ui_input` resolves the key in the wizard's context (RETURN, LEFT, ESC win, D6) and in the view's
    (`hc_ui_view_ctx`); a waited or allowed intent is handed to the view (`g_wiz_pass`); `HcUiResult::done` is true when it changed something and its note
    is no warning or failure (S18), and the step goes on (`hc_wiz_coach_ran`). The coach key bar names the passed keys and the waited one in the view's own
    words (`hc_seg_text`, `host_core.cc`), then `RETURN next`/`skip`, `LEFT back`, `ESC ends` (S19).
  - The coach page (`hostui.cc`, P6): `co_root`, a transparent overlay root over the screen (no dimmer), four mark strips and the connector in the colour of
    the header's `host` label, the panel with title, position, text and hint; the resolver `co_resolve` finds the element on the live screen (rail items,
    key bar segments measured as `set_foot` wraps them, rows by selection, number or name, parts of the selected row, F8 rows by declared name, the status
    line, the page's title); an anchor not on the screen centres the panel and says `(not on this page now)` (S14).
  - Shared files touched: `host_core.cc/.h` (`hc_seg_text`), `host_core_ui.cc/.h` (`hc_ui_view_ctx`, the coach routing, `hc_ui_wiz_go`, `done`, SK_SETUP),
    `host_core_rows.cc/.h` (`hc_set_id`), `hostui.cc` (env, first start, coach page), `hostsetup*`, `host_rig.h`, `hostsim.cc` (`--first-start update`),
    the base list of `host-app/target/u64ii/riscv/coreapp/Makefile` (`tour.cc`).
  - Measured (each once, by hand with the command lines of their `run.sh` blocks): `test_wizard: PASS (0 failed)` (`T299 D13 tour menu: "Boot menu", 10
    steps, 0 warnings`, `T299 S23 menu tour waits for: nav.browse browse.add nav.edit entry.default set.inc`, `T299 S1: line 1: an occasion other than new,
    update, hand`, `T299 S13 line 5: wait "entry.start" costs data or starts a machine; the step runs without it`, `T299 S23: line 2: type "menu" is not a
    step here (...)`); `test_tour: PASS (0 failed)` in both runners (`CA_UNITS="tour" tests/coreapp/run.sh`: `test tour: PASS`; the host block by hand);
    `test_hostcfg` `64 checks, 0 failed` (`T299 S2 [Setup]: Wizard=update: due (the update occasion), marked none, not due at the next start`);
    `directboot: ok` (`T299 S2: Wizard=update: marked once, First start: the setup wizard`); `pages_lint: 10 overlay panels, all page changes through
    TrxPage`; `check_d24` rc 0. Menusim builds with the change; pictures follow in the next step.
  Step 3: the menusim key walk, fixes from it, the manual.
  - The walk showed two faults, fixed: in `cores/` the folders come before the `.cor` files, so the tour's cursor stood on a folder where A does nothing
    (it stayed waiting, as S18 wants); the add step's `goto` is now `browse:$corefile` (the first `.cor` that is not in the boot menu, the cursor on its
    row). The mark of a key of the key bar stood a few pixels left: the segment is measured as the line up to its end, less its own width.
  - Console of the whole first-start walk (`--first-start`, keys RETURN, DOWN, RETURN, 4 x RETURN ... F3, DOWN, A, F5, DOWN, A, RETURN, RIGHT, RETURN,
    RETURN): `[host] setup: nav.browse ran, the step goes on`, `browse.add ran`, `nav.edit ran`, `entry.default ran`, `set.inc ran`; the Done page lists
    `Core folders nothing changed`, `Boot menu Amiga 1200 (AGA, 68020) taken in`, `Auto core Amiga 1200 (AGA, 68020)`, `Boot behaviour Last`.
  - Pictures (menusim, tree `_wiz`, not reviewed by the building agent: for the UX reviewer), in the session's scratch folder `t299/`: `t299-01` ...
    `t299-24` the first-start run step by step at 720p and 480p (welcome, folder page, folder tour 1-4, ROM page, ROM tour 1-4, menu tour 1-10 with the
    hint after a wrong key `t299-15`, the Done page), `t299-30` ... `t299-32` the update flow, `t299-40`/`41` the same coach steps at 1080p, 720p and 480p
    (S12), `t299-51-pick-d10` the pick list of F8 > Setup (D8). The command lines are in `t299/shoot.sh`.
  - Manual: 3.2.4 (`update`, the pick list), 3.2.5 (the steps with their tours, the Done rows of D5), 3.2.7 (`occasion`, `tour`), 3.2.8 (the update flow),
    3.2.9 (the tours, their keys, the tour files and their keys), 8.11.1 (the pick list).
  - Hand-over at the context limit (the next agent continues on this branch):
    - Not built yet: the core app's player (S4 `test_coretour`, S29, D12): a key stage for a tour in `MenuCtl` (as `KS_WIZARD`), the tour file of a core
      (beside its `.cor` and in it: where it lives in the `.cor` follows T239.3's TOML contracts), `item:`/`tab:` anchors resolved by the core app's renderer
      (`uicore`), the play at the first start (no settings file) and a row of the core's menu that plays it again; `tour.h` in the SDK package's headers;
      `docs/dev/sdk-guide.md` and `app/sdkpkg/api.md` (they describe that player, so they wait for it).
    - Not written: a host unit through `hc_ui_input` for S15-S19 (the state machine is in `test_tour`; the host's path is shown by the menusim walk);
      S24's text from `cm_rom_list` (the ROM tour marks `row:#1` and the first line that says `missing`, its text is the TOML's); S30's object count and
      `--stats`; the ue2emu flows (S12, S15, S20-S22); board steps B1, B2.
    - Open: Q11 (who writes `update`).

- **2026-12-13, coordinator** (recorded by the building agent of step 4, as the coordinator's brief says):
  - S17's rule, applied to the host's names: the deny list also covers `browse.start`, `config.start` and `config.delete` (each starts a machine or costs data, as the
    intents S17 lists do); `wz_host_app` refuses them as a `wait` or an `allow` (S13).
  - The mark may lie on the rail and on the key bar: P6 names rail items and key-bar keys as elements a step marks, which wins over the content-area cut of placement
    rule 1. The panel stays in the content area (`tour_place`: `markarea` is the screen under the header, `content` the panel's).
  - T294's control `d20_update_shown` is removed: S2 makes `update` due (the direct phase writes `none` and the menu plays the update flow), so a control that
    asserted that `update` shows nothing contradicts S2.
- **2026-12-13, building agent, step 4 (continues the hand-over above).**
  - S24: the ROM tour's facts come from the live ROM list. `wz_rom_text` (`host/app/lib/wizard.cc`) fills `$romcore` (the first core of `cm_rom_list` that misses a
    ROM file), `$rommissing` (what it misses, `cm_miss_text`, the words of the wizard's ROM page foot: D14) and `$romdir` (its `roms/` folder); `tours/roms.toml`
    steps 2 and 3 name them. A text with `$romcore` or `$rommissing` while no core misses a ROM is `No core misses a ROM file now.` (S25), `$romdir` alone is then
    `the core's roms/ folder`. A coach step whose text names `$rom` reads the list when it is entered and was not read yet (a tour played by itself, P12).
    Measured: `test_wizard: PASS (0 failed)`, `T299 S24 ROM tour step 2: Core misses a ROM file. Missing: C128 system ROM image: boot0.rom, c128.rom,
    c128-system.rom or c128_system.rom.`, `T299 S24 ROM tour step 3: Copy the file into /SD/cores/c128/roms/ on the card ...`.
  - Fix: the `test_wizard` block of `tests/hostapp/run.sh` lacked `-I app/video` since `wizard.cc` includes `host_core.h` (step 2); added.
  - The core app's player, logic (P3, D12, D13, S4, S29; not drawn yet):
    - Where a core's tour lives (T239.3's contracts, read): a file of its own, `tours/menu.toml` relative to the core's folder. In the .cor it is a file of record 8
      (`core.toml` `install_dir`, `tools/cor_pack.py`: the files a core installs on the card); beside the .cor it is the same path in the core's folder (where record 8
      installs it, and where a core's delivery folder puts it since T260 D6). The copy on the card is read first (a person's edit wins, as `/Flash/trx/tours/` does for
      the host), else the file in the .cor (`instfiles_find`, `core_file_from_cor`: record 8 read and its SHA-256 checked, nothing written). `coretour.{h,cc}`.
    - Tension for the coordinator: T239.3 D11 says the board parses no TOML at run time; D13 makes a core's tour a TOML file the core app reads at run time, as the
      host reads its flow since T294. Built as D13 says; whether D11 needs an exception line is Alex's (answered: D16).
    - The core app's names (`coretour_app`, P11): types `info`, `mark`, `do`; `wait`/`allow` only `area`, `area:<n>` (F<n>), `tab`, `tab:<n>`, `move`, `page`, `right`
      (RIGHT counts only on a setting or a row that opens a page, never on a file, whose first action it would run): nothing that runs an operation, starts the machine
      or writes a file but a setting's value (D5); `goto` `F<n>` or `F<n>/<tab id>` (`MenuCtl::goto_spec`); anchors `item:<id>` (the UI service's item id: uicore),
      `tab:<id>`, `nav:F<n>`, `row:sel`, `row:#<n>`, `title`, `status`.
    - `MenuCtl`: a key stage `KS_TOUR` after `KS_FIND` (`menukeytab.cc`: RETURN next, LEFT back, ESC, RUN/STOP, the left arrow and the closing keys end it, every other
      key `MI_TOUR_KEY`); `tour_key` resolves the key in the stages below (`resolve_from`), names it, asks `tour_coach_key` and hands a waited or passed intent to the
      view (`apply`); a waited one ends the step when it ran and left no new bad note (S18); any other key sets the hint (S16). The foot names exactly the step's keys
      (S19). It opens only where the search could (`find_can_open`).
    - D12: `run.cc` looks before the settings are read whether the settings file is there; with none the menu opens after the release and the tour plays on its first
      quiet pass (`pump`), and the settings file is written then (empty but for what the person set), so the next start is no first start. F8 > Support gets the row
      `Menu tour` after `Keys and help` (`EK_TOUR`, put in by `MenuCtl::build_tree` with `menu_insert_entry` when the core has a tour, so `menu_build` and the goldens of
      the cores without one are unchanged).
    - Measured: `CA_UNITS="coretour tour" tests/coreapp/run.sh`: `test_coretour: 44 checks, 0 failed`, `test tour: PASS`; `check_d24` rc 0, `check_menuctl_gate: ok`,
      `core_names: ok`.
- **2026-12-13, coordinator** (recorded by the building agent of step 5, as the coordinator's brief says):
  - S15-S19, the host's side: no new host unit through `hc_ui_input`. The proof is `test_tour` (the parser and the coach key table), `test_coretour` (keys, hint,
    foot) and a menusim key walk over the host's coach with pictures of S15 (the waited key goes on), S16 (a wrong key, the hint) and S19 (the foot); §2 says so.
  - The two choices of step 4 stand: the first-start tour writes an empty settings file; a core's tour is the one file `tours/menu.toml`.
  - Alex's answers, recorded: Q11 (D15), the exception to T239.3 D11 (D16), and T307 D4 (translated: "<- everywhere"): every foot of the core app names the
    back key `<-`, never `ESC`; the host's coach keeps its words.
- **2026-12-13, building agent, step 5 (continues step 4; branch `t299-wizard-part2`, not pushed).**
  - The core app's coach (P6, S10-S12, S14, S29): `coreapp/src/ui.cc` draws it in the frame's overlay as the host does (`co_*`: a transparent root, four mark
    strips and the connector in `t.ok`, the panel with title, position, text and hint; a new step is one `TrxPage`, a key inside a step changes it in place;
    a frame rebuild builds the objects again). The anchor is resolved at every draw of the menu (`ui_tour_sync` from `ui_menu_render`): `title`, `status`,
    `nav:F<n>` (`trx_nav_rect`, new in `app/view/trxview`), `tab:<id>` (`trx_tab_rect`), `row:sel`, `row:#<n>`, `item:<id>` (`uiapp_row_of_id`: the UI
    service's id rule, `coreapp/src/uiapp`); one that is not on the page centres the panel with `(not on this page now)`. The placement is `tour_place` over
    the frame's rectangles (content pane, key bar, status line, the labels of the pane).
  - Foot and hint of the core app's coach (T307 D4): `RETURN next    LEFT back    <- ends`, `RETURN goes on, LEFT goes back, <- ends the tour.`; the foot
    checks of `test_coretour` follow. The core app's reason for an unknown `wait` was cut in the console (`why[48]` of `tour.cc`); it is now
    `is no tour key (area, tab, move, page, right)`.
  - The menu simulator: `--tour FILE` puts a tour into the core's folder on the stick (`cores/<id>/tours/menu.toml`), `--first-start` plays it as a first
    start does, the key `IDS` prints the tabs of the area and the id of every row of the page. Demo tour `tools/menusim/tours/c128.toml` (test data, not
    shipped; no core name in `coreapp/src` or `uicore`).
  - The host's ROM tour step 2 stood unmarked (`(not on this page now)`): `row:$missing` read only the first cell of a Cores and ROMs line; it now reads the
    line's ROM cells too (`co_cmi`, `hostui.cc`).
  - D15: `cfgfile_set` (`coreapp/src/cfgfile.cc`, beside `cfgfile_section`, which moved there from `hostcfg.cc`) replaces or inserts one item of a section and
    keeps the rest of the file. The updater of the update package (`update_trx.cc`, `mark_update_occasion`) writes `[Setup] Wizard=update` with it after
    `Update OK` when the package manages the cores, into an existing `/Flash/trx/host.cfg`, reads it back and prints the result. Its build container mounts
    only `vendor/gideon`, so `cfgfile.h`/`cfgfile.cc` are byte-for-byte copies in `update_u2p/`; `tests/hostapp/run_hostcfg.sh` fails when they differ (as for
    `ourfw.h`). The host's `.txu` install calls `HcFlowEnv::updated` after a verified write: `hs_wizard_mark_update` (`hostsetup_board.cc`, the store of
    `hs_wizard_mark`). `update_trx.cc` is not compiled in this step (no RISC-V build).
  - SDK (P3): `tour.h` and `coretour.h` are roots of `tools/sdk_api.py` (base 4.1); `coretour.h` declares `struct CoreCtx` instead of including `ctx.h`;
    `coreapp/api_lock.toml` 4.1 written again (`sdk_api.py update`). Docs: `app/sdkpkg/api.md` 9.9 and the base 4.1 entry of 1.2.7; `docs/dev/sdk-guide.md`
    6.3; manual 11.1.18 (Menu tour) and the F8 row of 11.1.3, and for D15 2.5.3, 2.6.2, 3.2.4, 9.3.7.
  - Measured (each once): `CA_UNITS="coretour tour" tests/coreapp/run.sh`: `test_coretour: 44 checks, 0 failed` with `T299 S4 card tour, step 1: "Card
    tour" 1/3, keys: RETURN next    LEFT back    <- ends`, `T299 S15 core: F8 ran, area F8, step 3/3`, `T299 D12: F8 row 8 "Menu tour" after "Keys and help"`,
    `T299 S4 tour in the .cor: "Test tour", 3 steps, from the cor`, `T299 S13 core line 4: wait "return" is no tour key (area, tab, move, page, right); the
    step runs without it`; `test_tour: PASS (0 failed)` with `S16: RETURN 1, LEFT 2, ESC 3, waited 5, passed 4, other 6` and `S10/S11 480p: 7 anchors placed,
    the panel meets neither the mark, the status line, the key bar nor the chips` (720p, 1080p the same). `test_hostcfg`: `79 checks, 0 failed` with `T299 D15
    updater: host.cfg of 0.3.2: Wizard=update set, due once (the update occasion), then none`, the same for `host.cfg of 0.3.1 (no [Setup])`, and `T299 D15
    .txu install: Wizard=update written by the host, due once at the restart, then none`. `TEST_TIER=fast tests/hostapp/run_hostjobs.sh`: `test_hostjobs ok
    (0 failed)` with `T299 D15 .txu good_both: written and verified, the update occasion marked once` (`app_only_host_equal`, `new_host_key`,
    `write_fails_then_retry` the same; the refusals and cancels mark nothing). `sdk_api.py check`: ok (4.1, 32 headers); `check_api_doc`: ok, 448 symbols;
    `check_d24` rc 0.
  - The scenarios this step touched, with their evidence. Pictures (menusim) are in the session's scratch folder `t299/`, not reviewed by the building agent
    (for the UX reviewer); core app pictures `core-NN-<step>-{480p,720p,1080p}.png` from `t299/shoot_core.sh` (the C128 demo tour), host pictures `_720p`/`_480p`.

    | # | Evidence |
    |---|---|
    | S3 | D15: `test_hostcfg` (the three D15 lines), `test_hostjobs` (the four D15 lines); the update flow's pictures `t299-30` ... `t299-32` (step 3) |
    | S4 | `test_coretour` (the S4 and D12 lines); `check_d24` rc 0; board step B2 open |
    | S10 | core app: `core-01-home` (`row:sel`), `core-02-navF5` (`nav`), `core-04-tab` (`tab`), `core-05-item` (`item`), `core-07-status` (`status`); host: step 3 |
    | S11 | `test_tour` (the S10/S11 lines, three modes); the pictures of S10 |
    | S12 | core app: every step at 480p, 720p and 1080p; the anchor resolved at every draw; ue2emu open |
    | S13 | `test_coretour` (the two S13 lines); `test_wizard` (host, step 2) |
    | S14 | `core-09-noanchor` (no anchor: the panel centred); `t299-60-s25-rtour2` (host: `(not on this page now)`) |
    | S15 | `test_tour`; `test_coretour` (`T299 S15 core`); `core-04-tab` (after F5 the step went on); host `t299-16-mtour4-add` (after F3 the step went on) |
    | S16 | `test_tour` (the S16 line); `test_coretour` (hint, LEFT, RETURN skips); `core-03-hint`; host `t299-15-mtour3-hint` |
    | S17 | `test_wizard` (step 2: `wait "entry.start" costs data or starts a machine`); `test_tour`; `test_coretour` |
    | S18 | `test_tour` (`tour_waited`); host walk of step 3 (A on a folder left the step waiting) |
    | S19 | `test_coretour` (both feet word for word); `core-02-navF5` (`F5    RETURN skip    LEFT back    <- ends`); host `t299-12-mtour1-row` (mark), `t299-14-mtour3-f3` (do) |
    | S24 | `t299-09-rtour2_720p`, `_480p` after the `row:$missing` fix: the Amiga line marked (the whole line, not only its `missing` cell) |
    | S25 | `t299-60-s25-rtour1` ... `4`, `_720p` and `_480p` (default tree: `No core misses a ROM file now.`, step 2 unmarked) |
    | S29 | `test_coretour`; the core app pictures (8 steps); `core-20-sdk-novic-1080p` (the SDK guide's example over `ddt_novic`); the `tests/ui` feature with a core profile and board step B2 open |

  - Open after this step: S30 (object count, menusim `--stats`); the ue2emu flows (S12, S20-S22, S29's `tests/ui` feature); board steps B1, B2; the RISC-V
    build (the updater's `update_trx.cc` too); S24 marks the whole line, not only its `missing` part.

- **2026-12-13, coordinator, review** (recorded by the building agent of step 6, as the coordinator's brief says): the code review and the UX review (FAIL) of
  step 5, with the coordinator's decisions, and what the spec still missed.
  - Code: (1) bug: `hc_ui_wiz_go` built `browse:<folder>` with `%.*s`, which the board's `small_printf` does not have; build it by hand, and no other `%.*s` or
    `%*` in the branch's board code. (2) The core app's first start was "stat failed" for any error, and the tour's first start wrote an empty settings file
    over a real one a failed stat had not seen: one function that `run.cc` and `test_coretour` both call; only "no such file" counts; asked again right before
    the save, which is skipped when the file is there now. (3) `tour_key`: after `apply` the tour may be gone (`R_CLOSE`): return before the step is read.
    (4) Nits: a failing `tour_start` still spends the first start (the save of 2); `TourView` title and hint `TOUR_LINE + 1`; a too-long `wait`/`allow` name is
    told (S13); stale comments (`cfgfile.h`: the compare is in `run_hostcfg.sh`; `menuctl.h` `tour_rev_`; `wizard.cc`: the first broken file is named;
    `tests/updater/fatwrite.py`: `cfgfile.cc cfgfile_section`).
  - UX: (5) R2: the panel's place gets free-space candidates (the content's corners, the middle of the largest empty band), scored by the label area it
    covers; a place beside the mark only when it covers no label; the panel 8-16 px inside the content, never flush on the rail; no connector through another
    key or row, none when mark and panel touch; the unit checks panel against labels over the real layouts. (6) R10/R6: a `do` step's key bar names the waited
    key with a verb, built from the key only, never `RETURN change`: `F5 open`, `2 Video tab`, `F3 Library`. (7) R6: the step of S14 stays, the marker
    `(not on this page now)` is never shown: the panel shows the step's own text, and a flow text that can meet an empty page carries the empty case (the boot
    menu's step 2: no core has a config yet; the ROM tour's step when no core misses a ROM). (8) S24: frame only the missing part of the Cores and ROMs line
    (`part:missing`); the shared ROM text says `Missing: one Kickstart .rom file.` (the wizard's ROM page too). (9) R6: no hard newline inside a sentence in the
    flow and tour files, one idea per paragraph on the welcome page. (10) D15's result page keeps `Boot menu, cores and settings were not touched.` and adds
    `The next start shows what is new.`; the update flow's Done page with nothing changed says `Nothing changed.`, not an empty list under its heading. An undo
    of what a tour's keys did is not built: the Done page's list is the spec's answer (D5). (11) R8: the coach is not drawn again (no layout pass, no label
    walk, no resolve) while the step, its hint, the page and the selection are unchanged, in the core app and in the host. The core app's other feet still say
    ESC: T307 D4's own pass after this merge, not here.
  - Still missing: (12) S30, the object count and menusim `--stats`, with their numbers here.
- **2026-12-13, building agent, step 6** (the review above; branch `t299-wizard-part2`, not pushed).
  - (1) `hc_ui_wiz_go` copies `browse:<folder>` byte by byte; a grep of the branch's diff for `%.*s` and `%*` in `.cc`, `.h`, `.c`, `.inc` finds nothing else.
  - (2) `coretour_first_start` (`coreapp/src/coretour.cc`, declared in `coretour.h`, base 4.1 still unreleased: `sdk_api.py update`): the settings file
    (`ctx_settings_path`) is not there and a folder of its path can be listed (the rule of `folderhd_fold.cc host_absent`: CoreFs has no error codes); a medium
    that answers nothing is no first start. `run.cc` asks it before the settings are read; `MenuCtl::pump` asks it again right before the first start's save
    and writes nothing when the file is there now. (4) The save follows a failing `tour_start` too (a broken tour file is named once, not at every start).
  - (3) `tour_key` returns after `apply` when the key ended the tour (`R_CLOSE` closes the menu).
  - (4) `menuctl.h` includes `tour.h`: `TourView::title` and `hint` are `TOUR_LINE + 1`. `take_names` warns for a name longer than 47 characters and for a
    seventh name (S13). The comments named in the review are fixed; `menuctl.h` now says what `tour_rev()` is: it moves only when the panel's content moves (the
    step, the hint), and `ui.cc` uses it for (11).
  - (5) `tour_place` (`coreapp/src/tour.cc`, both apps): the panel stays `TOUR_INSET` (12 px) inside the content; beside the mark (below, right, above, left)
    only where it covers no label (labels grown by `TOUR_LABEL_PAD`, 4 px; only a label whose middle lies under the mark is the element's own and does not
    count, a neighbour row that touches the grown mark does); else the free place among the middle of the largest empty band across the content (at the mark's
    column), the middle of the largest gap between columns (at the mark's line, under it and over it) and the four corners between the bands to avoid, the
    least covered label area winning, ties the place nearest the mark (`TOUR_SIDE_FREE`, no connector); the connector is drawn only across a gap where mark
    and panel face each other and no line (or column) of text lies in it. `TourPlace::cover` holds the area. The menu simulator writes every placement with `--tour-layouts FILE` (`coreapp/src/tour_log.h`, a
    pointer that is null on the board; not an SDK header); `tests/coreapp/tour_layouts.inc` holds the 66 different coach screens of the pictures below (host
    480p, 720p, 1080p, S25's ROM tour alone included; core app 480p, 720p, 1080p), and `test_tour` places the panel again over each.
  - (6) Host: `coach_key_words` (`host_core_wiz.cc`): a view of the rail is `<key> open`, an intent whose view segment names its key alone keeps the view's
    words (`A auto`, `A add`), else `<key> change` (`set.*`); a waited key the coach takes itself (RETURN, LEFT, ESC) is left out, so `set.activate` and
    `set.dec` never show. Core app: `area:<n>` is `F<n> <area name>`, `tab:<n>` is `<n> <tab name> tab` (the core's own names from its tree).
  - (7) Neither app prints a marker. The texts: menu tour step 2 `Where no row has a C, no core has a config yet.`, step 4 `When every core is in the boot menu
    already, RETURN goes on.`, step 7 `Where no row has it, no core is the auto core yet.`; ROM tour step 2 is `No core misses a ROM file now.` when none does
    (S25), step 3 `A ROM file goes into $romdir ...`; folder tour step 1 `The setup's folder page makes the folders a core lacks.`.
  - (8) `part:missing` (`host_anchor`, `co_resolve` in `hostui.cc`): the cell of the first Cores and ROMs line that says `missing`, framed to its words;
    `tours/roms.toml` step 2 uses it. `cm_miss_text` writes a ROM set's row as `one <role> <ext> file`.
  - (9) `wizardFlow.toml` (welcome: four paragraphs; System Mode: a sentence per line), `updateFlow.toml`, `tours/menu.toml`, `tours/folders.toml` and the demo
    tour `tools/menusim/tours/c128.toml`: one sentence or more per line, never a line break inside one.
  - (10) `up_result_page_ok` (`host_core_flow.cc`) and the golden lines of `tests/hostapp/golden/hostjobs_update.txt`; `info_rows`: a last page with no row
    of what changed says `Nothing changed.`; manual 9.3.7.
  - (11) Core app: `ui_tour_sync` keeps the key (tour revision, `g_page_gen`, overlay generation, selection, first row, area, tab, canvas) and draws only when it
    moved; `g_page_gen` moves with every write of the page (a build, a row, the selection, the title, the position, the status line). Host: the wizard's
    redraw asks the root that is up (`co_root` in a coach step, `wz_root` else): before, a coach step hid `wz_root` and so drew the coach at every pass; the
    coach's foot is set before the resolve, which measures a `key:` anchor in it.
  - (12) S30, measured with `menusim --stats` (core app, the C128 demo tour, 720p; `objs_all`, new in the KEY line: every object of the screen, shown or
    hidden): a wrong key in a `do` step flushes 39697 px with 12 objects in that area (the panel and its labels); the same key again flushes 0 px (R8: nothing
    drawn); DOWN let through flushes 50568 px (two rows, the strips, the panel); the waited RIGHT 37152 px (the next step). Resident: 96 objects on Home after
    the tour against 84 without one, 12 = the overlay container (made on first use) and the coach's 11 (root, 4 strips, connector, panel, title, position,
    text, hint), built once; the host's coach is the same 11 (`hostui.cc` BSTEP). `pages_lint: 10 overlay panels, all page changes through TrxPage`.
  - Also fixed: the render bench went red with T299 (`render bench: 2720 checks, 6 failed` at `4d84a9a9b`, 0 at the base `abc534664`): the rig's
    `hs_wizard_mark_update` made the running rig's next `hostui_test_init` a first start, so the update flow took the keys of T271's config page; the rig now
    counts the mark (`tests/hostapp/host_rig.h`).
  - Docs: manual 3.2.9 (no marker, the panel's place, the keys' words, `part:missing`), 9.3.7, 11.1.18; `app/sdkpkg/api.md` 9.9.4, 9.9.7, 9.9.8, 9.9.8.1.
  - Measured (each once): `CA_UNITS="coretour tour" tests/coreapp/run.sh`: `test_coretour: 48 checks, 0 failed` with `T299 S19 core do step: UP/DOWN select
    F8 System    RETURN skip    LEFT back    <- ends` and `T299 D12: medium gone: no first start; a settings file there before the tour's save: kept`;
    `test_tour: PASS (0 failed)` in both runners with `S10/S11 real screens: 66 coach steps placed, the panel clear of the mark, the status line, the key bar
    and the chips and 12 px inside the content; 35 cover no label, the most label area covered is 37230 px (host t299-10-rtour3_480p)` (a step without an
    anchor: centred, S14) and `S13 line 4: wait: a name of 54 characters is longer than 47`; `test_wizard: PASS (0 failed)` with `T299 S24 ROM tour step 3: A
    ROM file goes into /SD/cores/c128/roms/ on the card, by FTP or with a card reader.`; `run_hostcfg: ok` (`79 checks, 0 failed`); `TEST_TIER=fast
    run_hostjobs.sh`: `test_hostjobs ok (0 failed)`; `tests/hostapp/render/run.sh`: `render bench: 2720 checks, 0 failed`; `check_d24` rc 0; `sdk_api.py check`:
    `sdk api ok: base API 4.1 (not released, its lock follows the headers), 32 public headers, hash e962f76551d8`; `check_api_doc: ok: 448 symbols documented`;
    `check_todo: ok`.
  - Pictures (menusim, `tools/menusim/t299/`, each script takes the output folder as its argument, default `$TMPDIR/t299`): `shoot_host.sh` (host `t299-01`
    ... `t299-32` at 720p and 480p; `EXTRA=1`: `t299-40`/`41` at 1080p, 720p, 480p, `t299-50`/`51`), `shoot_s25.sh` (`t299-60`, S25), `shoot_core.sh` (core
    app `core-01` ... `core-10` at 480p, 720p, 1080p), `stats.sh` (S30's KEY lines). `layouts.sh` runs the three shoot scripts with fresh layout lines and
    writes `tests/coreapp/tour_layouts.inc` with `mk_layouts.py`; `hostunit.sh wizard tour` builds and runs `test_wizard` and the host-side `test_tour` by
    hand. Not reviewed by the building agent (for the UX reviewer).

    | # | Evidence (step 6) |
    |---|---|
    | S3 | `t299-32-update3` (`Nothing changed.` under the Done heading); `test_hostjobs` with the new result line in its golden file |
    | S4 | `test_coretour` (the D12 line: a medium that does not answer, a file there before the save) |
    | S10, S11 | `test_tour` (the real screens line); pictures `t299-03` ... `t299-23`, `core-01` ... `core-09` |
    | S12 | the same steps at 480p, 720p, 1080p (`t299-40`, `t299-41`, `core-*`) |
    | S13 | `test_tour` (the too-long name) |
    | S14 | `t299-13-mtour2-config` (centred, the step's own text, no marker), `t299-60-s25-rtour2` |
    | S16, S19 | `t299-14-mtour3-f3` (`F3 open    RETURN skip ...`), `t299-21-mtour8-boot` (`RIGHT change`, no `RETURN change`), `core-02` (`F5 C128`), `core-04` (`2 Video tab`); `test_coretour` (the S19 line) |
    | S24 | `t299-09-rtour2` (only `missing Kickstart` framed; `Missing: one Kickstart .rom file.`); `test_wizard` (the S24 lines) |
    | S25 | `t299-60-s25-rtour1` ... `4` |
    | S29 | `core-01` ... `core-10` (the demo tour, one sentence per line) |
    | S30 | the figures of (12) |
    | S31 | `t299-01-welcome` (four paragraphs, no line break inside a sentence) |

  - Open after this step: the ue2emu flows (S12, S20-S22, S29's `tests/ui` feature); board steps B1, B2; the RISC-V build (the updater's `update_trx.cc` too).
- **2026-12-13, coordinator, UX re-review** (recorded by the building agent): findings 1-8 of the first review fixed; FAIL on one root cause and three low ones.
  (1) R2 HIGH, the placement metric: at 480p the panel hid row values (core app `core-04` ... `core-07`; `t299-21`, `t299-22`). Every row's value and badge
  belongs in the labels; the page's subtitle, hint and info lines weigh less, covered before any row text; the selected row and the anchor's row are hard
  avoid rectangles (`t299-16` cut the cursor row, the ROM tour covered the rows its text talks about); a step without an anchor takes the least-cost place
  when the middle covers row text; at 480p a long text may use the content's full width where that covers less; `test_tour` counts value and badge area and
  fails when a selected or anchor row is covered. (2) R2 LOW: Cores and ROMs at 480p prints `ROMs 0/1saves 0` (the column positions; not from this branch:
  `CM_COL_X` came with T292 P2, P3 on 12-10; fixed here, the tours point at the page). (3) R11 LOW: the welcome page and the Done pages (5/5, update 3/3)
  stand in a full-height frame, 70-80 % empty: the frame as high as its content. (4) R6 LOW: the ROM tour's step 2 said `The names after missing are the files
  it looks for` beside the marked `missing Kickstart` (a kind of ROM, not a file name); the boot menu tour's step 2 takes `A core with saved configs shows C;
  RIGHT opens them. No C on any row: no core has one yet.`
- **2026-12-13, building agent, step 7** (the re-review above; branch `t299-wizard-part2`, not pushed).
  - (1) The values and badges were in the labels already in both apps (the recorded layouts hold them: the core app's value column, the host's `auto`, version
    and `P` labels); the metric missed the rest. `tour_place` (`coreapp/src/tour.cc`, `tour.h`, base API 4.1 still unreleased, `sdk_api.py update`) takes
    `page_line[]` (a label in no row of the page: the title, the subtitle, a hint, an info line) and `TourSize sizes[]` (up to `TOUR_SIZES`): a side beside
    the mark wins only at no cover at all (the sizes in order); else the least row text (`TourPlace.cover`), then the least page lines (`cover_page`), then the
    earlier size, then the place nearest the mark, over positions at every label line's edges, a 16 px grid across, the column gap and the corners; a step
    without an element stays in the middle only when that covers no row text. Both apps put the selected row and the row the element is in into `avoid`, mark
    a label as a page line when its middle lies in no row (`co_rows` in the host, the window's rows in the core app), cut a one-line label to its text
    (`co_text_rect`: a cell was as wide as the rest of its line), and offer the natural size, the content's width at 480p (the host's `COMPACT`, the core
    app's content under 600 px) when that has fewer lines, and 200 px (or the title's width) when the natural one is wider than 240 px: a column between
    names and values. Not every 480p page has room: on a full F8 or Cores and ROMs page the panel still covers some row text, the least there is.
  - (2) `CM_COL_X` at 480p: the ROMs and saves columns get 88 px and 74 px from 36 % of the room (`ROMs 12/14`, `saves 123`); the larger modes keep their
    percentages.
  - (3) `wz_fill`: the frame is as high as the text, the rows and (when one is set) the foot lines, at least 160 px; a paged list keeps the full height.
  - (4) `tours/roms.toml` step 1 `... and after missing what it still looks for.`, step 2 `Where it names several files, any one of them works.`;
    `tours/menu.toml` step 2 as the review words it; `wizflow_default.inc` regenerated; manual 3.2.9 and 11.1.18, `api.md` 9.9.8.
  - Measured (each once, the fixture regenerated with `tools/menusim/t299/layouts.sh`, 66 screens): `CA_UNITS="coretour tour" tests/coreapp/run.sh`:
    `test_coretour: 48 checks, 0 failed`, `test_tour: PASS (0 failed)` with `S10/S11 real screens: 66 coach steps placed, the panel clear of the mark, the
    status line, the key bar, the chips, the selected row and the anchor's row and 12 px inside the content; 55 cover no row text (names, values, badges), 5
    of them a page line only; 23 take another size; the most row text covered is 18208 px (host t299-10-rtour3_480p)` (step 6: 30 of 66 covered no label,
    37230 px at most); host-side `test_tour` the same; `test_wizard: PASS (0 failed)`; `tests/hostapp/render/run.sh`: `render bench: 2720 checks, 0 failed`;
    `sdk_api.py check`: `hash c9d210490ce1`; `check_api_doc: ok: 448 symbols documented`.
  - Pictures (`shoot_host.sh`, `shoot_s25.sh`, `shoot_core.sh` through `layouts.sh`): every coach step again; at 480p `core-04` ... `core-07` (the panel in the
    column between names and values), `t299-16` (the cursor row clear), `t299-08` ... `t299-11` and `t299-60` (the amiga row clear, `ROMs 0/1  saves 0`),
    `t299-21`, `t299-22` (the selected row clear; a full page: values of the rows under it covered), `t299-01`, `t299-24`, `t299-32` (frames to content).
  - Open after this step: the ue2emu flows (S12, S20-S22, S29's `tests/ui` feature); board steps B1, B2; the RISC-V build (the updater's `update_trx.cc` too).
- **2026-12-13, coordinator, review of step 6/7** (a code review of `4d84a9a9b..65b804a74`: no board bug; fixed by the building agent, branch
  `t299-wizard-part2`, not pushed).
  - (1) `tour_place`: a rectangle to avoid cuts a band across the content only when it spans the whole content (it was the content less `TOUR_INSET`): at the
    host's 480p a row starts at `CX0` = 12 px = `TOUR_INSET`, so the selected row and the anchor's row were bands and kept the panel on one side of them. 17
    of the 66 recorded screens had such a band (host 480p: the ROM tour, menu tour steps 1-3 and 6-10, S25); two placements move: `t299-20-mtour7-autotag`
    480p (page lines covered 510 px -> 0, the natural size) and `t299-21-mtour8-boot` 480p (row text 11162 px -> 10706 px, the narrow size).
    `tests/coreapp/tour_layouts.inc` regenerated with `layouts.sh`: the inputs of all 66 screens are unchanged, the results of those two moved; `test_tour` now
    checks the recorded side, cover, page lines and size of every screen (it checked the cover as at most the recorded one).
  - (3) `coretour_first_start`: after a failing `list` of a folder of the settings path, `stat` of that folder; one that is there but cannot be listed is no
    answer and no first start, only an absent folder sends the walk one folder up. `test_coretour` (the D12 block): the settings file's folder is there and its
    listing fails once (`FakeFs::slow_why`): no first start; the next call: a first start.
  - (4) `tour_log.h`: the line's format as `tour_place` writes it (`nsizes {w h}*`, `side cover cover_page size`, `nlabels {x y w h page}*`).
  - (5) Both apps (`ui.cc co_draw`, `hostui.cc co_draw`): the natural size is at most 400 px and at most the content less `TOUR_INSET` on both sides (480p:
    the content less 16 px before), so `inside()` never trims a panel whose height was laid out for its width. No recorded screen's sizes changed.
  - (6) Core app, the concept's screens (`screens_render`): `co_row` keeps no rows there, so the selection was not avoided. `screens_sel_obj` (`screens.h`)
    gives the drawn object of the selection (its row or button, the library's window row), null on a viewer, a full screen, another selection or a row
    outside the window; `co_draw` puts its rectangle into `avoid` when no row of the flat list is selected (a full build clears the old focus objects
    already: `ui_menu_forget_rows` -> `screens_forget`; the extra clear of the first version was dropped, coordinator review). Known limits on those
    screens: the anchors `row:` and `item:` find nothing (`co_row`), and with no rows every label counts as a page line. No core of the tree declares a
    layout today (`git grep 'layout = "'` finds only `tests/coreapp/golden/desc_cut.toml`), so no recorded screen and no picture shows this path; trx64u's
    Library tabs do (`layout = "library"`, T192.3), so the path is live where trx64u builds this core app.
  - Review of the speed-up (coordinator, 2026-12-13): the labels of a call live on the heap only while `tour_place` runs (no static room of 6 KiB, T294
    §3); a failed allocation weighs no label. `CoverLab`/`CoverLabs` have internal linkage; the sort's visits are counted in a local.
  - Review of the last three commits and the pictures (2026-12-14, PASS, 106 menusim pictures, 20,066 placements identical to 4226a313d, ASan/UBSan clean):
    a failed allocation of the labels now reports `cover` and `cover_page` as -1 (not weighed) instead of 0; the redundant `memset(g_robj)` after
    `ui_menu_forget_rows` is gone too (`screens_forget` clears it); the ROM tour's first step names "no folder yet" (a line of its own: a tour line holds at most 120 characters, `TOUR_LINE`; the first try in one
    line of 160 made the built-in tour fail to load, `test_wizard.cc:136` red on `tools/dev.sh test`); the scratch arrays of step 2 of
    `tour_place` (`ys`, `xs`, `lo`, `hi`, 4,256 B) and the label arrays of the two callers (2,720 B each) stay static (`.bss`, no image bytes; coordinator);
    the time of a placement on the board (up to 577,208 label visits on a random page, 34,498 on the recorded ones) is measured in B1.
  - Merge of `integration` with T305 and T307 (2026-12-14), review FAIL, fixed: `EK_TOUR` stands last in `EntryKind` (between `EK_KEYS_HELP` and T305's
    power rows it moved their ids `fixed:18/19`, and `test_keywalk` of 18 cores was red); the coach finds Home's rows by T307's window (`co_row`,
    `co_first` from `g_homefirst`); the centred panel of an unmarked step reports -1 too when the labels cannot be weighed; "Menu tour" goes after
    "Bug report" where a core's own node took the place of "Keys and help"; `set.power_cycle` and `set.power_off` are on the S17 list (they stop the
    machine). Not changed: `hostui_test_set_name` names the first 10 host rows only, as on `integration`.
  - UX review in ue2emu after the merge into `integration` (2026-12-14, ux-specialist, images of run 49303568998; pictures in the session's
    scratchpad `emucheck/shots/`): FAIL on wording and structure, the player and the marks work. Findings: the update flow's Done page says "Nothing
    changed." after pages that list what the update changed (`host_core_wiz.cc:820`); the ROM tour's step 1 marks the section heading, not a core row, its
    sentence is garbled, step 2 names ROM files unclearly and cuts "+N more names" at random (`tours/roms.toml`); F8 > Setup is a box on black, not over the
    menu, its rows "the tour by itself" say nothing (`host_core_wiz.cc:833`, `:845`); a tour ends on the page it showed (S27); the core-folder step browses
    an empty `/SD/cores` while the core is on USB0, and shows two counters ("3/6", "2/4"); the update flow's page 2 hedges ("may need a ROM file"); the
    centred panel of an unmarked core-tour step covers live rows; the mark at `row:#2` clips the heading by a pixel.
  - Alex, 2026-12-14 (asked whether the package goes on the board now with T299 as it is, or T299 is fixed first): "Fix T299 first". The fixes are built on
    branch `t299-ux`; the board round of T304-T307 waits for them, one package.
  - **D17 (Alex, 2026-12-14, asked how F8 > Setup and the wizard pages appear, now a box on black): "Over the live menu".** The Setup list and the
    wizard's pages (new installation, update) are a panel over the host menu, rail and header visible behind it, as the tours' coach panels are: one look
    for the whole wizard.
  - **D18 (Alex, 2026-12-14, asked what the update flow's Done page says, now "Nothing changed."): "List the update's changes".** The Done page of the
    update flow lists what this update changed on the machine (the items its "What is new" page names), then what the person changed in this run, if anything.
  - **D19 (Alex, 2026-12-14, asked where a tour started from F8 > Setup ends): "On the page it showed".** S27 stays: the person stays on the real page
    the tour explained (the review's finding 4 is answered, not changed).
  - **D20 (Alex, 2026-12-14, asked which card the core-folder step browses, now an empty `/SD/cores` while the core is on USB0): "The medium with the
    core".** The step opens `cores/` on the first medium that holds a core (SD, then USB); with no core anywhere it shows the text only (S14). Inside the
    whole run one counter: the run's ("Setup 3/6"), not the tour's step count beside it.
  - **D21 (Alex, 2026-12-14, asked whether the page behind a wizard panel is dimmed, as the config overlay's 72 % dimmer does): "Kein Dimmer (wie
    gebaut)"** (translated: "No dimmer, as built"). The menu behind the panel stays at full brightness.
  - **D22 (Alex, 2026-12-14, asked whether the rail item of the view below loses its highlight while a wizard page is up): "So lassen"** (translated:
    "Leave it"). The rail keeps the highlight of the view below.
  - **D23 (Alex, 2026-12-15, at the board with 0.3.3, translated): "Why do we check twice in the setup flow whether all ROMs are there?" - asked
    whether the whole run drops its own ROM page and keeps only the ROMs tour over F8 > Cores and ROMs: "Yes please. But then for 0.3.4."**
    The ROMs step of `host/app/wizardFlow.toml` showed the wizard's own ROM list (type `roms`) and then, under the same number, the ROMs tour over
    the real page: the same information, each with its own scan of every core (§5, R10). For 0.3.4 the step becomes the tour alone (one scan, the
    real page). D4 kept the choice pages; the ROM page offers no choice. The update flow's own ROM page (`updateFlow.toml`) is not part of this
    decision. Alex: "The issue gets closed, a new issue please": built as T314 (#369) for 0.3.4; T299 closes with 0.3.3.
  - Board 2026-12-15 (release 0.3.3 package, `.txu` install over a host.cfg without a version; the cards of the Board Test page: the update flow
    by itself (D15.1), the update flow, none at the next start, the whole run with its UX fixes, the ROM scan's progress): Alex (translated): "The
    rest looks good from the points above", with D23 as the one finding. No result was ticked on the page; the PASS is his statement.
  - (2) `tour_place` runs at every key that moves the selection or the page in a coach step; its cost, with every placement unchanged: the labels are grown,
    left out when they are the mark's own and sorted by their top edge once per call (`CoverLabs`), and a candidate looks only at the labels whose lines can
    meet it (two binary searches: over the tops, and over the largest bottom edge so far); the candidate places are the pairs of the y and x values as
    `inside()` moves them, each once (it moves y and x each on its own and keeps their order, so each place comes at its first spot); the size loop stops
    once a size covers nothing (a later size loses the tie); with nothing covered so far a spot no nearer than the best is skipped before `cover_of`. The
    counter `tour_place_iters` (`tour_log.h`) counts every label visit: the preparation, the sort's moves, the binary search steps, the scans. `test_tour`
    fails above 40,000 visits per call on a recorded screen. `tools/menusim/t299/placecmp.sh OLD` builds `placecmp.cc` against an old `tour.cc` and the
    tree's, and compares every field of every placement over the 66 recorded screens and 20,000 random pages (20-160 labels).
  - Measured (`placecmp.sh HEAD~1`, the step's `tour.cc` before the speed-up against the speed-up): `placecmp: 20066 placements identical (mark, panel,
    connector, side, cover, page lines, size)`; label visits per call, recorded screens: before max 106030 (host `t299-18-mtour5-f5` 720p) mean 19565, after
    max 34498 (host `t299-08-rtour1` 720p) mean 5830; random pages: before max 2017122 mean 276633, after max 577208 mean 102354. The time on the board
    (NEORV32, the labels in DDR2) is not measured: board step B1.
  - Measured (each once, after the last change): `CA_UNITS="coretour tour" tests/coreapp/run.sh`: `test_coretour: 50 checks, 0 failed` with `T299 D12:
    medium gone or the settings folder there but not listable: no first start; ...`, `test_tour: PASS (0 failed)` with `S10/S11 real screens: 66 coach steps
    placed as recorded, ...; 55 cover no row text (names, values, badges), 4 of them a page line only; 23 take another size; the most row text covered is
    18208 px (host t299-10-rtour3_480p)` and `S10/S11 cost: label visits per tour_place call: max 34498 (host t299-08-rtour1_720p), mean 5830 over 66 screens
    (bound 40000)`; `hostunit.sh tour wizard`: the same two `test_tour` lines, `test_tour: PASS (0 failed)`, `test_wizard: PASS (0 failed)`; `check_d24` rc 0;
    `sdk_api.py check`: `hash c9d210490ce1` (unchanged); `check_todo: ok`. The pictures `layouts.sh` made with the band fix were not looked at (no UX
    review of them); ue2emu and the RISC-V build were not run.
  - **UX fixes (2026-12-14, branch `t299-ux`, building agent; menu simulator pictures in the session's scratchpad `t299ux-shots/`: `base/` before, `final/` and `lay/` after;
    unit run: `hostunit.sh wizard tour`: `test_wizard: PASS (0 failed)`, `test_tour: PASS (0 failed)`; `check_d24` rc 0, `check_core_names` ok, `gen_wizflow --check` ok).**
    No ue2emu, no RISC-V build, no `tools/dev.sh` (brief). Item numbers are the coordinator's brief.
  - (1) D17, `hostui.cc`: `wz_root` is transparent (as `co_root`), `wz_panel` lies in the content area (`NAV_W + .., TOP_H + 6`, 2 px frame in the mark's colour, the coach
    panel's look); rail, header and key bar show. A page without foot lines keeps no room for them (`wz_fill`: a second `hc_wiz_view` with more rows), so the core-folder page at 480p
    still shows all six layout rows. Pictures: `final/newwelcome_*`, `final/folders_480p|720p|1080p`, `final/pick_480p|720p|1080p`, `final/update2_*`, `final/update3_*`.
  - (2) D18, `host_core_wiz.cc info_rows` + `updateFlow.toml`: the Done page of the update flow carries `rows` (System, C128 and C64 with SuperCPU, F8 > Setup: the items of "What is new"),
    then `Changed in this run` and the person's changes when there are any; `Nothing changed.` only when the page has no row at all. `final/update3_*` (the new flow's Done: `lay/t299-24-done_720p`).
  - (3) D20, `host_core_wiz.cc`: `find_example_core` takes the SD card's cores first, then the others; `expand` no longer invents `/SD/cores` (empty: the step logs `no core folder to show`
    and runs over the view that is up, S14); inside a whole run `tpos` is empty (one counter, the title's `Setup 3/5`); a tour by itself keeps its own `1/4`. Not reproduced: the
    review's empty `/SD/cores` with the core on USB0 - the old code already took the first core's medium; the only path to `/SD/cores` was the made-up fallback. Pictures `lay/t299-03-ftour1_*`.
  - (4) Setup list: new step key `about` (`tour.h`, `tour.cc`, the shared reader; a flow without it shows `a tour of this part of the real menu`); the three tours say `the folders roms/, saves/,
    configs/ of a core`, `which ROM files each core is missing`, `boot menu, auto core and boot behaviour`; the whole run's row is `Whole setup` (the list's title is `Setup`; "New installation"
    would say the run only fits a new machine, and the run is also played by hand). `final/pick_*`.
  - (5) ROM tour: step 1 anchor `row:$cells` (new: the first line of Cores and ROMs that has cells, not the heading, which was `row:#1`), the sentence "Each line is a core: the ROM files it needs,
    what is missing, and the folder for them."; `$romnofolder` names `"no folder yet"` only when a line says it; step 2 `wz_rom_text`: `cm_miss_text(.., -1)` = the first name of every ROM
    and `(or another name)`, never `(+N more names)`, `$romother` says that a file also works under its other names only where a line has `(or another name)`; `wz_rom_first_missing`
    takes only cores with a folder (their line says `missing`, the others `no folder yet`); with none, `No core with a folder misses a ROM file now. Make the folder of a core marked "no folder yet" first.`
    The wizard page's foot (`cm_miss_text` with its budget) is unchanged: same data, it spells out what fits. Pictures `lay/t299-08-rtour1_*`, `lay/t299-09-rtour2_*`, `lay/t299-60-s25-rtour2_720p` (S14).
    `test_wizard`: `T299 S24 ROM tour step 2: Core misses: C128 system ROM image: boot0.rom (or another name).`, `T299 S14 ROM tour step 2, no core with a folder: No core with a folder misses ...`.
  - (6) `updateFlow.toml` page 2 starts with `$romcount` (live list: `32 ROM files are missing for 15 cores.`, one core: `3 ROM files are missing for VIC-20.`, none: `No ROM file is missing.`), no `may`;
    the titles say `Update 1/3 - ...` (`run_name`: `g_occ == TO_UPDATE`). `test_wizard`: `T299 D14 count: 1 ROM file is missing for Core.`. `final/update2_*`.
  - (7) `hc_cm_pos` (`host_core_cm.cc`, the host's own Cores and ROMs page; local): empty when all entries are in the window; `lay/t299-60-s25-rtour*` show the four-core list without `1-4 of 4`.
  - (8) Not changed, not reproduced. The recorded inputs of the A1200 Home (menu simulator, an unmarked step, `scratchpad/lay_a.txt`) count the value labels (`Empty - RETURN to mount`, flag 0 =
    row text, 193 px wide) and the placement covers none of them at 480p, 720p, 1080p (`core/before_a1200_*`, `core/before2_a1200_*`: at 720p the panel sits between the name and the value column, 10 px
    from the values); the page lines `Amiga 1200` it covers at 480p are page lines by design. A ue2emu picture of the review's screen is needed to see what differs there.
  - (9) Not changed: the frame is the grown rectangle by design (S10, `TOUR_MARK_GROW` 3 px); a heading 2 px above a row is touched by it, not clipped (zoom of `t299-08-rtour1_480p`: the frame lies
    under the heading's descender). A smaller grow would move every recorded placement.
  - `tests/coreapp/tour_layouts.inc` regenerated (`layouts.sh`): 66 screens, 48 changed: the host's coach steps (the tour's own count is gone from the panel, so the panel is narrower; the ROM tour's
    text), and `core-08-F8item`, `core-09-noanchor` at 480p and 720p (the F8 System page of the merged T305 now has two more rows: Power cycle, Power off; the fixture was recorded before that
    merge). `placecmp.sh HEAD`: `placecmp: 20066 placements identical`; `test_tour: ... 66 coach steps placed as recorded ... 55 cover no row text ... 28 take another size; the most row text covered is 18208 px
    (host t299-10-rtour3_480p)`. The manual (3.2.4, 3.2.5, 3.2.8, 3.2.9, 8.11) follows; its figure 3-2 (`img/host-setup-roms.png`) showed the old box on black until round 2 (R9).
  - **Round 2 of the UX fixes (2026-12-14, branch `t299-ux`, after two failed reviews; pictures in the session's scratchpad `t299ux-shots/round2/`; menu simulator only, no ue2emu, no `tools/dev.sh`).** Item numbers are the coordinator's brief.
  - (R1) The core-folder tour after a new installation: `find_example_core` ran once at the start of the run, so after the folder page made the folders `$core` stayed empty and the tour's steps
    marked nothing (`setup: no core folder to show` x3). It now runs again after `apply_folders` made folders and before a coach step whose `goto` names `$core` while no core folder is known.
    New menu simulator tree `_wiznew` (`mktree.py`: the `_wiz` cores, none with a folder); `MENUSIM_HOST_TREE=wiznew tools/menusim/run.sh --host --mode 480p --first-start --keys RETURN,RETURN,RETURN` (and a fourth RETURN): no
    `no core folder to show` line, the tour browses `/SD/cores/amiga` and marks `roms/`, then `saves/` (`round2/r1-new-x3|x4-*`, 480p, 720p, 1080p).
  - (R2) 480p cuts (T294 S11): `wz_fill` takes the columns from the text, not from a share of the width: the first column is as wide as its widest cell (at most 45 % of the panel), the second
    takes the rest; on a page without a window (a flow's rows, the pick list) a cell that is still too long wraps (up to three lines, the row grows, its selection mark with it); the
    ROM page keeps one line a row. `HcWizView.split` is gone. 480p (panel 482 px): the Done page of the update wraps its three changes, the ROM page shows `Amiga (OCS/ECS, 68000)`,
    `Commodore 264 (C16, Plus/4)` and `coleco.cor, no folder` whole; it shows 8 rows (the panel is 394 px high since D17, 9 before). Pictures `round2/c/upd2|upd3|pick-*`.
  - (R10, found on the board, Alex 12-14: "there used to be a display at the bottom of what it does, that must come back") Every scan the wizard runs shows its progress in the key bar: `wz_progress` (the
    cores' records and ROM folders of a page or of a coach step) and, while `hc_wiz_is_open()`, `cm_progress` (the open of Cores and ROMs by `hc_ui_wiz_go("set.cores_open")`) set the key bar
    to `Reading cores n of N (ESC stops)` (drawn at most every 150 ms, ESC still stops). Before, `cm_progress` wrote the page's note, which the panel hides or covers, and `wz_progress` wrote the panel's note, which
    lay over the last row of a page without foot lines (the pick list); the panel note is not used by a scan any more. The key line is set again by the next page or step. (b) Not done: the tour's
    open scans the cores a second time (`cm_scan` fills the Cores and ROMs report `g_rep`, `cm_rom_list` the wizard's own list `g_m->roms`: two different results, no common one to reuse; a cache between them
    is the layer the brief excludes). Proof: new `hostsim --shot-scan FILE [--scan-nth N]` (the picture of the frame that shows the Nth progress line, taken from the flush while the scan runs):
    `MENUSIM_HOST_TREE=wiz tools/menusim/run.sh --host --mode M --keys F8,DOWNx10,RETURN,DOWN,DOWN,RETURN --shot-scan f.png --scan-nth 3` (frames 1 and 2 are the page's own scan, 3 and 4 the open): `round2/scan/item10-cores-open-scan-480p|720p|1080p.png`
    show `Reading cores 1 of 20 (ESC stops)` in the key bar; `item10-after-*` the step after it with its own key line.
  - (R3) The panel's lower edge: `wz_snap_bottom` (`hostui.cc`) takes the rows of the page behind (`co_rows`, the coach's own resolver) and moves the panel's bottom edge to the lower edge of the row it would cut, so a row is covered
    whole or not at all (never past the key bar). Pictures `round2/edge/pick-480p|720p|1080p.png` (the F8 > Setup pick list: no sliver of `FTP service` / `WiFi` under the frame).
  - (R4) An unmarked coach step (its anchor is not on the page, S14) no longer treats the page's status line as a band it must not meet (`hostui.cc`, host only; the core app's placement keeps clear of its status line for every step, `coreapp/src/ui.cc:1497-1499`): at 480p the F8 list fills the
    content, the panel went over the rows' names and values (`Bug repor`, `Power cyc`); now it lies below the list, over the info text, covering no row text (`round2/f8/t299-22-mtour9-cbm_480p`, `-23-mtour10-search_480p`). A marked step
    still keeps clear of the status line (S11, S18). `tour_layouts.inc` regenerated with the later commit.
  - (R5) `wz_rom_text`: "Make the folder of a core marked \"no folder yet\" first." only when such a core misses ROM files (`needfolder`: no folder and `need > have`); `nofolder` alone still drives `$romnofolder`.
  - (R6) ROM tour step 1 (`roms.toml`, `wizflow_default.inc` regenerated, manual 3.2.6): "Each line is a core: the ROM files it needs and has, its saves, and what is missing." (a Cores and ROMs line is `ROMs n/m | saves n | missing ...`; it names no folder).
  - (R7) `coremaint.h`: `CM_MISS_ROWS` moved there and `CM_MISS_TEXT` (`CM_MISS` + 20 per row = 720) is the bound that holds `cm_miss_text(.., -1)` whole (a row adds at most the 18 characters of ` (or another name)` and its `; ` to its stored text); `wz_rom_text`'s buffer is `CM_MISS_TEXT + 1`.
  - (R8) `co_wrap` (`hostui.cc`): the coach text is broken between words only (LVGL also breaks after a `.` or `-`: `kernal.|bin`); the panel's size and its label both use it. New tree `_wizvc` (`mktree.py`, one core, VIC-20,
    three missing ROM files): `MENUSIM_HOST_TREE=wizvc tools/menusim/run.sh --host --mode 480p --keys F8,DOWNx10,RETURN,DOWN,DOWN,RETURN,RETURN --shot f.png` shows `kernal.bin (or another name)` whole (`round2/w/rom2-480p.png`).
  - (R9) Documents: §3 (panel pages are a panel in the content area, no backdrop; the tour's position only in a tour by itself), the anchor table (`row:$cells`), §2 S10, S11, S23, S27, S28 name `test_tour` (its recorded
    placements, `tour_layouts.inc`) as proof (`test_coach` does not exist); manual 3.2.7 (`about` and its fallback text); figure 3-2 `docs/manual/img/host-setup-roms.png` made again from the menu simulator
    (`MENUSIM_HOST_TREE=wiz tools/menusim/run.sh --host --mode 720p --first-start --keys RETURN,DOWN,RETURN,RETURN,RETURN,RETURN,RETURN,DOWN,DOWN,DOWN,DOWN`); a note in `done/T294` that its D17 geometry is superseded by T299 D17;
    comments of `host_core_wiz.h` (`tpos` empty in a whole run, `(+N more names)`) and `wizardFlow.toml` (the `about`/`tour` line wrapped).
  - (R-layouts) `tests/coreapp/tour_layouts.inc` regenerated (`layouts.sh`): 90 lines changed: the coach text is broken between words (R8: other panel sizes), an unmarked F8 step lies below the list (R4), the ROM tour's
    step 1 text (R6). Measured after the last change: `hostunit.sh wizard tour`: `test_wizard: PASS (0 failed)`, `test_tour: PASS (0 failed)` with `S10/S11 real screens: 66 coach steps placed as recorded ... 55 cover no row text ...
    24 take another size; the most row text covered is 15812 px (host t299-08-rtour1_480p)` and cost max 33935 (bound 40000); `CA_UNITS="coretour tour" TEST_TIER=fast tests/coreapp/run.sh`: `test_coretour: 50 checks, 0 failed`,
    `test_tour: PASS (0 failed)`; `gen_wizflow --check`, `check_d24` rc 0, `check_core_names` ok. Not run: ue2emu, RISC-V, `tools/dev.sh`, the board (time on the board of `co_wrap` and `wz_snap_bottom` not measured).
  - (R3-coach) UX review 3 in ue2emu (2026-12-14) FAIL: every coach panel showed its title and an empty body on the RISC-V image. `co_wrap`
    (`hostui.cc`) copied words with `"%.*s"`, which the board's printf does not have (`small_printf` reads the length as the string); the menu
    simulator's printf has it, so its pictures were right. The two copies are by hand now. Proof: ue2emu at 480p, the new-installation run with the
    review's stick: the core-folder and ROM tour steps show their text (`scratchpad/emucheck/shots3/fix/n3-4`, `-5`, `-10`, `-12`).
  - Code review round 2 (2026-12-14, head f152b34d7): PASS for the code; answered: (M1) the proof cells of S23, S27, S28 named `test_tour`'s
    placements, which prove placement only: now `test_wizard` (S23), the menusim pictures with no unit test (S27), `test_tour`'s anchor grammar (S28);
    (L2) `co_wrap` returns the text unchanged when it is longer than its buffer or holds a word of more than 95 characters (never cut); (L3) the
    `wz_rom_text` comment says an empty placeholder in the middle leaves a line; (L4) manual 3.2.9 on the folder tour without a core folder; (L5) the
    claim that the core app lets an unmarked step lie over its status line is gone (it keeps clear always, `coreapp/src/ui.cc:1497-1499`); (L6)
    `hostsim --scan-nth` counts frames, as its text now says; the `cm_progress` comment names the key bar. Left as they are: (L1) `wz_fill` budgets a
    row as one line when it asks for the page's rows, so a flow file with many long two-column rows could run past the panel at 480p; the built-in
    pages fit (checked at 480p); (L7) at 480p the unmarked menu-tour steps 9 and 10 lie over the status line that showed step 8's result (step 8
    shows it while the person acts); the uneven +/- paging of the wizard's ROM page (`hostui.cc` probe call `hc_wiz_view(v, HC_WIZ_ROWS, 0)`, from
    6446ccb2c) is older than this branch.
  - D15.1 built (2026-12-14, branch `t299-version-check`): `hostsetup_board.cc` registers `[Setup] Version` (string, id 0x02, `CFG_SETUP_VERSION`, line 24); its
    `init()` (lines 38-50) compares it with `APP_VERSION_STRING` (the running host application, build stamp included) when host.cfg is readable: another value
    (none counts) sets `Wizard=update` unless the file is new or `Wizard` is not `none` (a pending `new` stays: the larger flow; `update` stays), stores the
    version and saves; the same version writes nothing. The updater's mark (`update_trx.cc`, `.txu` install) is unchanged. Test: `tests/hostapp/test_hostcfg.cc`
    (`run_hostcfg.sh`, 89 checks, 0 failed; the 0.3.1 case of T294 D9 and the writes-nothing check of T297's [Start] case now expect the one Version write;
    `tests/hostapp/cfgstub/gitinfo.h` gives the test its version). Lines: `T299 D15.1 [Setup] Version: new file not an update; no Version, other version, other
    build stamp: update once; same version: nothing; update mark kept` and `T294 D9 / T299 D15.1 [Setup]: host.cfg of 0.3.1 (no [Setup]): the update flow is
    due, the version stored`. Manual 3.2.4 and 9.3.7 say it. Not run on the board; the menu simulator has no host.cfg with a version to set, so no picture.
    The branch run 49403327484 was red in the host emulator flows (T221, T198, T223, T211): `tests/hostapp/emu_host.sh` `installed_flash` wrote
    `[Setup] Wizard=none` without `Version`, so D15.1 played the update flow and it took the flows' keys. `installed_flash` now writes
    `Version=<ci/version.sh hostapp>`, the string the script stamps into `hostapp_emu.elf` (coordinator, 2026-12-15).
  - Board 2026-12-14 (integration 5676aac8 package, before this branch, Alex, Board Test page): B1 (S21: the auto core set in the whole run starts
    at power-on) and B2 (S29: the C128's demo tour at its first start and again from F8 > Menu tour) PASS; the update flow (S1-S3) walked and not shown
    again at the next start, PASS; F8 > Setup and the ROMs tour PASS (function only). Found there: (a) after RETURN on "Setup 4/6 - ROMs" the host
    showed no sign while it scanned every core (round 2 item 10); (b) the update flow did not come by itself: the `.txu` was installed by the host
    before it (D15's mark is written by the host that installs, `hostui.cc` `fe_updated`), so `[Setup] Wizard` stayed `none`; the mark was set by
    hand over FTP for the test. A person who updates 0.3.2 by a `.txu` sees no update flow; the update package's updater (`update_trx.cc`) writes it.

## §6 Open questions (Alex)

One question per line; each has its options. UX proposal marked where there is one. An answered question names its decision.

- **Q1** (answered: D4) Where do the tours sit in the six steps of T294 D4? (a) They replace the explaining text of pages 3, 4, 5 and keep the choices (folders, ROM list); (b) pages
  3-5 stay as built and each ends with "Show me on the real menu" (a tour, optional); (c) the wizard stays as built and the tours are only in F8 > Setup. UX proposal: (a).
- **Q2** (answered: D5) May a do-it step act for real (A on F5 changes the auto core; RIGHT on Boot behaviour changes it)? (a) Yes, and the Done page lists it; (b) yes, with an undo
  row on the Done page that puts the old value back; (c) no, the tour only marks and the person presses RETURN. UX proposal: (a).
- **Q3** (answered: D6) RETURN in a coach step: (a) always next, never the view's RETURN (a person who presses RETURN on a boot-menu row does not start the core); (b) the view's
  RETURN acts and another key (SPACE) goes on. UX proposal: (a), as every wizard page.
- **Q4** (answered: D7) Which tours does the first-start run play? (a) All three, in the order folders, ROMs, menu; (b) only the menu tour, the other two from F8 > Setup; (c) none, all
  from F8 > Setup.
- **Q5** (answered: D8) What does F8 > Setup become? (a) One row `Setup` that runs everything (today, T294 D18); (b) a pick list: `Setup` and one row per tour (R10: one row per
  action); (c) one row each in F8 for the tours.
- **Q6** (answered: D9) "Creating folders": (a) the core folders of T240 only (explained and made by the folder step, as T294); (b) also a `New folder` key in the File Browser (a product
  feature, own spec); (c) both.
- **Q7** (answered: D11: the tour leads the person through F3 and A; the wizard adds none) Take cores into the menu (P5): (a) one choice adds every core found, up to 32; (b) a list with a cursor, A adds the selected one (the F3 way, repeated); (c) only the
  cores the person marks. What if more than 32 cores are found?
- **Q8** (answered: D12, both) When does a core's own tour (P3) play? (a) At the core's first start (no settings file yet); (b) only from a row of the core's menu; (c) both.
- **Q9** (answered: D13, one file per tour) Limits of the flow file (12 steps, 8192 bytes today): (a) raise them in one file to about 32 steps and 16 KB; (b) one file per tour (`/Flash/trx/tours/<name>.toml`), the
  wizard's file lists them.
- **Q10** (answered: D14, both) Where does the ROM tour end up beside the wizard's ROM page (T294 D10: both stay)? (a) Keep both: the page is the state of every core, the tour the page you return to;
  (b) drop the tour and let the ROM page's text point at F8 > Cores and ROMs.
- **Q11** (answered: D15, (b)) Who writes `[Setup] Wizard = update`? (a) The host: `[Setup]`
  keeps the version of the host application that ran last (`Version`); a boot that finds another version in an existing `host.cfg` writes `update` (no
  updater change; a version that only differs in its build stamp counts too); (b) the updater: the `.txu` install and the installer write it into `host.cfg`
  (`vendor/gideon/.../update_trx.cc`, which wrote only `/Flash/boot.cfg` then); (c) both.
