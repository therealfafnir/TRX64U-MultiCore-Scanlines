# T294 — A first start of the host walks the user through picture, folders, ROMs and the menu (setup wizard, part 1)

**Status:** DONE 2026-12-13. Merged into integration 2026-12-12 (#330), the board fix (no `%.*s` on the board) merged (#334), both in release 0.3.2; board test 2026-12-13 passed (Alex). Asked by Alex 2026-12-11 for 0.3.2.
**Repo:** TRX64U-MultiCore — the host application (`host/app/lib/`), its manual chapters.
**Number:** T294 (registry: the table in `TODO.md`).
**Issue:** [#308](https://github.com/Jondalar/TRX64U-MultiCore/issues/308) (0.3.2 backlog item, Alex 2026-12-11).
**Origin:** #104 (Alex, 2026-11-19, from a question of DDT on lemon64): a wizard on the first boot after install, and from the menu - folder
structure, where the folders are, where ROMs go, which ROMs are missing, how the boot menu and configurations work. 0.3.0's known issues
promised an onboarding for a screen that stays black at 50 Hz (#248). On 2026-12-11 Alex wanted the wizard split (translated: "I would
like to 'split' the wizard").
**Depends on:** T240 (core folders), T292 P3 (#288, Cores and ROMs), T289 (ROM names); part 2 depends on the registry (T239.4).
**Milestone:** M3.

---

## §1 The problem

- **Who.** A person who has just installed the host (or updated to it) and does not know the layout: DDT's question on lemon64
  (#104), the testers of 0.3.0 with a screen that stays black when a core runs at 50 Hz (#248, T288 D4).
- **What they try to do.** Get from "installed" to "a core starts with a picture" without reading the manual first.
- **What happens today (read in the code, 2026-12-12).**
  - After an install over a foreign firmware the installer writes `/Flash/boot.cfg` with the backup `.cor` as the default and `direct=1`
    (`vendor/gideon/.../update_trx.cc` `write_boot_cfg`), so the first start goes straight into the old firmware (`directboot_decide`,
    manual 3.2.1). The host menu is seen only by holding C=.
  - The menu has no page that says where a core's folder is, what goes into `roms/`, `saves/` and `configs/`, or which ROMs a core lacks.
    F8 > Cores and ROMs (`host_core_cm.cc`, `coremaint.cc` `cm_scan`) lists `ROMs 2/3 missing <first name>` per core, among orphans and
    duplicates, and hashes every same-sized ROM file before it shows anything (about 5 s for 21 cores, T239.6 measurement).
  - A core whose `System Mode` is `PAL` (the default of the C128 and the SuperCPU core, `cores/*/app/desc.toml`) runs every HDMI row at
    50 Hz (T288 §1). A screen that does not take 50 Hz stays black; the fix (`System Mode` = `PAL-60` in the core's menu) needs a picture
    to reach. The host menu itself always has a picture: it picks its mode from the screen's EDID (`hostvideo.cc`, manual 8.4.3).
- **Parts.**
  - **P1** The wizard comes by itself once, at the first start, and from F8 at any time (D6).
  - **P2** Its steps are data: a TOML file the host reads; a file that is missing or broken does not stop the wizard (D3).
  - **P3** Picture: a screen whose EDID names no 50 Hz mode is told so, and `System Mode` = `PAL-60` is offered for every core that has
    the setting (D2).
  - **P4** Core folders: the layout of one core folder is shown and explained; a core without its folders gets them (folder step).
  - **P5** ROMs: every core with its ROM state, the missing files with every accepted name and the folder they go to (D5).
  - **P6** The boot menu and the configs are explained, and the last page says how to start the wizard again (D4, D6).
  - **P7** One overlay page per step, "Setup n/N", the same keys on every page, readable at 480p and 720p (D4).

## §2 Scenarios — what proves it is solved

Unit tests are the host units in `tests/hostapp/` (`run.sh` blocks), happy path only (coordinator brief, 2026-12-12). Pictures come from the
menu simulator (`tools/menusim/run.sh --host`) over its tree (`tests/hostapp/render/mktree.py`, the sibling tree `_wiz` for the wizard).

| # | Solves | Scenario | Proof |
|---|---|---|---|
| S1 | P1 | First start of a new installation (no `host.cfg` yet, D9): the mark is written before the decision; when it landed the direct phase does not start the auto core, the menu comes up with page 1 of the wizard | `test_directboot` (DB_SETUP case); `test_hostcfg` (the `[Setup]` store of `hostsetup_board.cc`: due on a new file, marked, not due at the next start); menusim `--first-start` picture of page 1 |
| S2 | P1 | Every later start (mark written): the boot behaviour decides as before, no wizard | `test_directboot` (the same input not due: DB_START); ue2emu: the second run of S20, and every other flow of `tests/hostapp/emu_host.sh` starts from a `host.cfg` with `Wizard=none` (`installed_flash`) and its keys reach the menu |
| S14 | P1 | D9, D20: an update of an installed host (its `host.cfg` is there, without `[Setup]`, or with `Wizard` `none` or `update`): not due, the boot behaviour decides, the file is not written by asking | `test_hostcfg` (a `host.cfg` of 0.3.1 without `[Setup]`: not due, no write; `Wizard=update`: not due, kept); controls `d20_update_due`, `d20_update_shown` (`run_hostcfg.sh`) |
| S15 | P1 | Review S1: a new installation whose `host.cfg` cannot be written: the mark does not land, the auto core starts as the boot behaviour says, at every power-on | `test_hostcfg` (the mark returns false at two starts); control `s1_write_fail_lands` |
| S3 | P1 | F8 > Setup (value `open`, D18) starts the wizard at page 1 at any time; the mark is not touched | menusim: F8, the Setup row, RETURN (picture) |
| S4 | P7 | RETURN goes on (on a page with two choices it first does what the selected one says, D11), LEFT goes back (not on page 1), ESC ends on any page; RETURN on the last page ends; the key bar names what RETURN does (`apply and next` on a change, `next` else, D12) and says `ESC ends - F8 > Setup starts it again` on page 1, `ESC ends` between, `RETURN ends - F8 > Setup starts it again` on the last page (D16) | menusim key walk (pictures) |
| S5 | P2 | The built-in flow is the six steps of D4; `/Flash/trx/wizardFlow.toml` replaces it; a file that does not parse runs the built-in flow and page 1 says so | `test_wizard` (parser: default, override, broken file with its line) |
| S6 | P3 | EDID without a 50 Hz mode: the picture page names the cores with `System Mode` and the value in force; RETURN on yes sets the host's `System` = `PAL 60 Hz` (D7) and a core without its own saved value starts in PAL-60; no changes nothing; the Done page says what was set (D13); the page is titled `System Mode` (D14) | `test_wizard` (the setting read from the C128 record, the title); `test_hostlayer` (a core without a `.cfg` takes the host's PAL-60, one with its own PAL keeps it); menusim `--edid edid60.bin` pictures of the page and of the Done page after RETURN on yes |
| S7 | P3 | EDID with a 50 Hz mode, or no EDID: no picture page, the count drops by one (folders is "Setup 2/5") | menusim picture with a 50 Hz EDID |
| S8 | P4 | The folder page shows the layout and the cores without folders, and two choices when some are missing (D11); RETURN on `Make the missing folders` makes `<name>/`, `roms/`, `saves/`, `configs/` (what exists stays), on `Leave them as they are` nothing; the Done page says how many (D13) | `test_wizard` (folders over a RAM disk, the flow's two choices); menusim pictures (each choice selected, the Done page) |
| S9 | P5 | The ROM page lists every core with a green or red pictogram and the missing count, its name and its file (the medium only when it is not SD); the selected row's missing files with every accepted name (VICE's included) and its `<core>/roms/` folder are in the foot; a list longer than the page scrolls and shows `1-11 of 20` on the intro line; the list is read at every entry, the cursor stays on its row (D15) | `test_coremaint` (`cm_rom_list` with the C128 record); menusim pictures, long list with a missing ROM, LEFT and RETURN back to the page |
| S10 | P6 | The welcome, menu-and-configs (one row per key, D17) and done pages show the TOML's text; the done page lists what the run changed, one row per step (D13), and its key bar says F8 > Setup | `test_wizard` (the flow's rows); menusim pictures |
| S12 | P3 | D8: a core with its own saved `System Mode` `PAL` and a persisted mount, started from the boot menu's fallback row: it runs with the host's `PAL-60`, `Scale` `Integer` and no medium; the start writes nothing, and with no change by the person its `.cfg` is byte for byte what it was | `test_hostlayer` (`settings_start(SS_FALLBACK)` and `picture_safe`, the functions `run.cc` calls, over a saved PAL, a `Scale` and a mount; no write); `test_romset` (Amiga: the ROM scan reads the `.cfg` no more in the fallback start) |
| S13 | P3 | D8: the next normal start of that core has its saved `PAL` and its mount again | `test_hostlayer` (`settings_start(SS_NORMAL)` after it) |
| S16 | P3 | Review B1, D8: in the fallback start the person sets `System Mode`: it is written at once; the `.cfg` holds the new value and every other saved value, pad map and mount, not the start's `Scale` `Integer`; the next normal start has the new value | `test_hostlayer` (fallback, set, a second change, normal start); control `set_fallback_wipe` |
| S11 | P7 | Every page at 480p and 720p: nothing cut at the right, the foot readable; nothing of the page under the panel shows (D17) | menusim pictures at both modes |
| S17 | P3 | D19: a fallback start over a `.cfg` whose `Seen EDID` names two other screens: the tokens are in memory; a picture question answered in that run writes all three, and the saved `System Mode` stays in the file | `test_hostlayer` (`picture_extend`, `settings_start(SS_FALLBACK)`, `picture_safe`, `picture_apply`, `picture_confirm_key`: the functions `run.cc` and the menu call) |
| S18 | P1 | D20: the boot that makes `host.cfg` writes `Wizard=new`, also a start of the recovery program (no direct phase); the next normal boot shows the wizard once, then `none` | `test_hostcfg` (a new file says `new`; a recovery boot made the file: due at the next boot, then not); control `d20_new_not_written` |
| S20 | P1 | D20 in the real host (ue2emu, the machine of the host menu lane): the first start of a new installation (the kit's flash, no `host.cfg`) shows page 1 of the wizard; ESC (RUN/STOP) ends it and the boot menu shows; `host.cfg` then says `Wizard=none`; the next start from that flash reads `[Setup]` from the file and shows no wizard | `tests/hostapp/emu_host.sh` flow `T294 first start`: `t294-first.png`, `t294-first-esc.png`, `t294-second.png`, the console lines (`host.cfg: 'Setup' is not in the file, the file is new`, `[host] setup: ended` in the first run only, `host.cfg: 'Setup' read from the file` in the second), `host.cfg` read back with `tests/updater/fatread.py` after each run |
| S19 | P3 | Second review SF1, SF2 (D8): in the fallback start a Picture the person picks and nobody confirms leaves the saved Picture in the `.cfg`, never the start's override; a saved Picture the fallback's screen does not offer survives a write of another change | `test_hostlayer` (`picture_apply`, `picture_service` over the fallback start; `System Mode` set over a one-row screen); controls `fallback_pic_override`, `fallback_pic_label` |

## §3 Decision

- **D1 (Alex, 2026-12-11): the wizard is split.** Asked: part 1 for 0.3.2 (at the first start and from F8: check the picture - a screen
  that stays black at 50 Hz is offered PAL-60 or NTSC; lay out and explain the core folders; a ROM check per core, what is missing and
  where it goes; a short explanation of the boot menu and the configs) and part 2 later with the registry (the ROM download setting
  "ask each time" / "always yes" of T239.4 D11, sources, cores from the registry). Alex (translated): "The cut fits, in my opinion."

- **D2 (Alex, 2026-12-11): the picture step reads the screen's modes and offers PAL-60 to the cores.** The wizard is a host
  overlay, so it is always visible (the host menu picks its own mode from the screen, manual 8.1); the 50 Hz problem is the cores'
  `System Mode` (default `PAL`, e.g. C128 and SuperCPU, manual 11.14.2, 11.20.2). Asked: when the screen names no 50 Hz mode, the
  wizard says so and offers to set `System Mode` to `PAL-60` in every core that has it; or no picture step. Alex (translated): "Yes."

- **D3 (Alex, 2026-12-11): the flow is data, a TOML file.** Alex (translated): "I would like it best 'scriptable' by a config item
  (wizardFlow.toml or so)." The host runs the steps a TOML file lists; the steps and their options are written there, not in code.
  Flow, step types and options are discussed after the scope round, with a picture.

- **D4 (Alex, 2026-12-12): six steps in this order.** Asked with a picture (a step strip, the picture step as an overlay page, the TOML):
  welcome, picture, core folders, ROMs, the boot menu and configs explained, done - the practical steps first, the explanation after; against
  four steps without the welcome and done pages, or the explanation first. Alex: six steps. The default `wizardFlow.toml`:
  `info` (welcome), `picture`, `folders`, `roms`, `info` (menu), `info` (done). Each step is one page of the host overlay with its number
  ("Setup 2/6"); the picture showed RETURN on, LEFT back, ESC later (the keys are settled with the page question).

- **D5 (Alex, 2026-12-12): the ROM step lists every core with its state.** Asked with three pictures: every core with a pictogram (green: all ROMs
  found, red: something is missing, with the count), the selected row's missing files (every accepted name, VICE's included, T289) and its folder
  `<core>/roms/` in the foot; or only the cores that miss something, with the file names under each; or one page per core, paged with +/-.
  Alex: every core with its state. The host reads each `.cor`'s ROM rows and looks for the files in the core's `roms/`.
- **D6 (Alex, 2026-12-12): the wizard comes by itself once.** Asked: only at the host's very first start, ESC ends it and it does not come back by
  itself (the last page and the ESC hint say "F8 > Setup starts it again"); or at every start until it was walked to "Done"; or at the first start
  and once after every host update. Alex: once. The F8 entry starts it at any time.
- **D7 (Alex, 2026-12-12, through the coordinator): the picture step sets the host's setting, the cores follow it.** Alex (translated): "The
  cores read the host setting as their default." The picture step does not write into each core's `.cfg`: it sets the host's own `System Mode`
  to `PAL-60`, and every core that has the setting and no saved value of its own takes it as its default. Known limit: a core that already has
  its own saved `System Mode` keeps it (no per-core write, D24).
  Built (the coordinator's design, 2026-12-12): the host's own `[Video] System` of `host.cfg` is the host setting. Its values are the host's
  labels in `VID_SYS_*` order, `PAL 50 Hz`, `NTSC 60 Hz` and, new, `PAL 60 Hz`, `NTSC 50 Hz` (`hostvideo_board.cc`); the host menu runs their
  rate (`hv_load_default` takes the family; a store of the family keeps a stored value of the same rate). The labels differ from the cores'
  (`PAL`, `NTSC`, `PAL-60`, `NTSC-50`), so one generic table maps them (`coreapp/src/hostshare.h`, one row: core `System Mode` <- host
  `[Video] System`; no core name). The core application's host layer (`HostCfgLayer`, `settings.h`, passed at both `Settings` of `run.cc`) reads
  `/Flash/trx/host.cfg` once: the item of the core's own section when the file has one, else the mapped host item. RETURN on yes sets the item
  through `hs_item_set` (the ConfigStore by its labels, `hostsetup_board.cc`), and the host's picture reads its default again.
  Consequence, kept on purpose (Alex, 2026-12-12, through the coordinator, on review S2: no change of the mapping): all four labels map, so an existing
  `host.cfg` with `[Video] System=NTSC 60 Hz` makes the C128 and the C64 with SuperCPU NTSC machines after the update, unless they have a `System Mode` of
  their own - in Alex's model the host's value is the cores' default.
- **D8 (Alex, 2026-12-12, through the coordinator): the fallback config of every core.** Alex (translated): "For that, the fallback config in the
  boot menu for every core. Then the core must start with host defaults and without media." The remedy for the D7 limit. The coordinator's
  reading: the existing row "Boot safe graphics mode" of the boot menu's config overlay (RIGHT; `host/app/lib/host_core_cfgov.cc:545`, T224,
  `hc_start_safe_set`, `host_core.cc:690`, the core application's safe flag) becomes this fallback config: this one start of the core uses the
  host's defaults for every setting (`System Mode` included) and mounts no medium (no persisted mounts, no config media). It stays a one-off as
  today (T290 D8); the core's saved values are not changed unless the person changes a setting in that session, and the start itself writes
  nothing. The row's label stays for now; its wording is reviewed with the pictures. This replaces T224 D3 (only the three picture values) for
  this row. It touches the generic core application (`coreapp/src`): D24 applies.
  Built (2026-12-12): with the safe flag (hand-over page or start file) `run.cc` reads no config and calls `settings_start(SS_FALLBACK)` for each
  `Settings`: the host layer and the defaults, the `.cfg` not read (no value, no pad map, no mount: `mounts_restore` finds nothing). `picture_safe`
  keeps its overrides (Scale Integer: its default is Fit on the VIC path). The core's note reads `Safe start: the host's defaults, no media, Scale
  Integer for this start. Your saved settings and media are kept; a setting you change is saved.`
  The person's changes (the coordinator, 2026-12-12, from D8's wording "unless the person changes a setting in that session"): a change the person
  makes in that session is written at once, as in a normal run (no safe mode; the safe mode of the first build wrote it only with a save, which the
  generic core menu cannot reach); the start itself writes nothing: the overrides of `picture_safe` are never written, the ROM scan does not read the
  `.cfg` again (`Settings::fallback`, `romset.cc`), and a picture question of the start that nobody answers puts nothing into the `.cfg`
  (`picture_service` writes the previous Picture only when the value in force changed). A Picture the person picks and nobody confirms puts the start's
  override back in force and the `.cfg`'s saved Picture back into the file, never the override (second review SF1: `Settings::take_prior` in
  `picture_apply`, `Settings::restore` at the timeout). Discard (`settings.discard`) brings the start's state back, not the `.cfg`'s values (nit 1). The
  start's own `Persist medium mounts` `Off` (its default) never removes the `.cfg`'s mounts; the person's `Off` in that run removes them, as a normal run
  does (nit 6, `mounts_clear(stored_too)`). The RESTORE start keeps its safe mode.
  Review B1 (2026-12-12): the `.cfg`'s text is kept aside as a shadow (`Settings::load(false)`, on the heap, the file's size) that `value()` never
  reads. Every write of the `.cfg` in that run (each change of the person, a save) is this run's changed items, pad maps and mounts and every other
  line of the shadow as it was (`Settings::build`, `Settings::on_shadow`), so the write keeps the core's other saved values and media; a `.cfg` that
  could not be read at the start is not written (`write_cfg`). A line of a known item is kept whatever its label (second review SF2): a Picture row the
  fallback's screen does not offer is the saved row of another screen, and the next normal load ignores a label its item lacks anyway. A merged text
  over the 16 KB of a settings file is not written, and the note says so (nit 5).
- **D9 (Alex, 2026-12-12, through the coordinator): the wizard comes by itself only after a new installation.** Alex (translated): "The wizard does not
  come after an update at all. Only on a new installation or when I start it explicitly from the F8 menu." This refines D6: the first start of a host
  installed over a stock firmware shows it once; an update of an installed MultiCore host never does (0.3.2 built first showed it once on an update from
  0.3.1, whose `host.cfg` has no `[Setup]`). The signal (read 2026-12-12): `host.cfg` did not exist when this boot read it - `hostcfg_is_new()`
  (`coreapp/src/hostcfg.cc`, `is_new`, set in `ensure_loaded` when the io answers -1), and the board's io answers -1 only for "no file"
  (`coreapp/src/hostcfg_io.cc:15-16`; a disk that says otherwise is -2, `hostcfg_available` false). The installer writes `/Flash/boot.cfg` (and its
  `.bak`) and nothing in `/Flash/trx` (`vendor/gideon/software/application/update_u2p/update_trx.cc:1781` `write_boot_cfg`, the only `/Flash` write
  of the setup, `:2002`), so nothing makes the file before the host's first start; every host since T163 makes `host.cfg` at its first start and an
  update keeps it. Since D20 the signal is kept in `host.cfg` itself: the boot that makes the file writes `[Setup] Wizard=new`, and `hs_wizard_due()`
  = readable and `new` (`host/app/lib/hostsetup_board.cc`); the first build asked `hostcfg_is_new()` in the deciding boot, so a recovery program's first
  start (no direct phase, it writes host.cfg through the stores' take-over) lost the wizard for good. Known limits: a host.cfg left by an earlier
  installation (the way back to a stock firmware keeps `/Flash/trx`) makes a reinstall "not new"; an update from a host before T163 (no `host.cfg`)
  shows the wizard once; the mark is written before the menu opens the wizard, so a power cut between the two loses it (a power cut before the mark
  keeps it due). The S1 fix stays: DB_SETUP only when the mark landed (`directboot_setup_due`, review nit 7).
- **D10 (Alex, 2026-12-12): the wizard's ROM step and F8 > Cores and ROMs both stay.** The wizard is the guided overview while setting up (what
  is missing, where it goes); Cores and ROMs is the maintenance page with the clean-up: the same data, another purpose.
- **D11 (the coordinator, 2026-12-12, from the UX review, finding 1): the folder step acts only on a choice.** RETURN wrote the folders under the hint
  "RETURN next", against page 1's "Nothing changes until you press RETURN on a page that asks". The step gets two choices as the picture step,
  `yes` = `Make the missing folders` (the cursor starts there) and `no` = `Leave them as they are`, from the flow file (D3: a folder step without them
  does not parse); they are shown only when a core misses its folders, and RETURN does what the selected one says.
- **D12 (the coordinator, 2026-12-12, from the UX review): the key bar names what RETURN does.** On a page with two choices: `RETURN apply and next`
  on the change, `RETURN next` on leaving it (`apply and end` / `ends` on the last page); never "next" for a write.
- **D13 (the coordinator, 2026-12-12, from the UX review, findings 2 and 12): what the run did is on the last page.** A page's note is its own (why the
  built-in flow runs, a scan stopped with ESC) and is cleared when the page is left (`go()`); `Folders made for 2 cores.` no longer shows on the ROM page.
  The last page, when it is an info page, lists one row per step that can change something, its title and what it did: `System Mode` `PAL-60 set (1 core
  takes it, 1 keeps its own)`, `Core folders` `made for 2 cores`, or `nothing changed`. A step that changed something keeps that row when it is passed
  again without a change. The Done text loses the manual's chapter numbers.
- **D14 (the coordinator, 2026-12-12, from the UX review, findings 3 and 11): the picture step is titled `System Mode`.** `Picture` in F8 is the HDMI
  resolution. The flow file's title, page 1's list of the pages and the F8 row's help say `System Mode`; the change stays the default row
  (`Set System Mode to PAL-60`); the foot sentence that repeated the text is gone (the text says how a core with its own value gets it).
- **D15 (the coordinator, 2026-12-12, from the UX review, findings 4-7): the ROM page.** The list is read at every entry to the page (as the folder step
  reads its folders), so a file copied in meanwhile (FTP) shows on LEFT and RETURN; the cursor stays on its row. The position `1-11 of 20` stands
  right-aligned on the intro line when the list is longer than the page (R5); the text gives way for it. The intro says what the red number is. The second
  column is the file (`amiga.cor`), with the medium before it only when it is not the SD card (`Usb0 amiga.cor`); the foot has the whole path.
- **D16 (the coordinator, 2026-12-12, from the UX review, finding 8): the way back in only where it helps.** `ESC ends - F8 > Setup starts it again` on
  page 1; `ESC ends` on the pages between; on the last page RETURN ends, so no ESC entry: `RETURN ends - F8 > Setup starts it again`.
- **D17 (the coordinator, 2026-12-12, from the UX review, findings 9 and 10): an opaque backdrop, page 5 in rows.** The backdrop behind the panel
  covers the page (it was 184 of 255: header and sidebar showed through). Page 5 shows one row per key (`F1 Boot menu`, `F3 File Browser`, `F5 Edit
  menu`, `F8 Settings`, `C= at power-on`, each with what it does) in the folder page's row style, from a new flow key `rows` of an info step (one
  string per row, `left | right`); the five-line paragraph with `(A)` and `C=` is gone. Of the two remedies the review offered, rows: the panel keeps
  one size on every page.
- **D18 (the coordinator, 2026-12-12, from the UX review, finding 13): the F8 row's value is `open`**, as its neighbours `WiFi` and `Cores and ROMs`.
- **D19 (the coordinator, 2026-12-12, the open point of D8's fourth build): the fallback start keeps the screens that kept a picture rate.**
  `Settings::load(false)` reads the `.cfg`'s `Seen EDID` (T288 D5) into memory (`Settings::on_seen`): state, not a setting or a medium, so the start
  still runs the host's defaults with no medium. A picture question answered in that run adds this screen's token to the others and the write keeps
  them all (D8, the shadow); a screen that kept the family is not asked again in the fallback start either (`picture_screen_confirmed`).
- **D20 (Alex, 2026-12-12, through the coordinator): the occasion is a value in `host.cfg`.** On the D9 limit of the recovery start Alex (translated):
  "Can't we set a flag in the config file? And yes, it is an edge case, but a very unlikely one." Refined (translated): "Better would be: Wizard = new /
  update / none." Built: `[Setup] Wizard` is an enum of three labels, `none`, `new`, `update` (`hostsetup_board.cc`). `none` is the default, also for an
  existing `host.cfg` without the section (an update from 0.3.1): nothing is due. `new` is written by the boot that makes `host.cfg`, whatever kind of
  boot (also the recovery program's start, which takes no direct phase): the store's take-over saves its defaults into the new file, so `new` is the
  item's default in that boot only (`hostcfg_available() && hostcfg_is_new()`). `direct_phase` writes `none` before the decision and shows the wizard only
  when that landed (S1). `update` is the occasion of an update: nothing in 0.3.2 sets it and no flow plays it, so the host treats it as `none` and leaves
  it as it is; who sets it and the update flow are T299 (§4). F8 > Setup neither reads nor writes it.
- **Folder step (decided while designing, no question: it changes nothing a person keeps).** The installer makes every core's folder with
  `roms/`, `saves/` and `configs/` since T240 P3; the step shows that layout for one core, says what goes where, and makes the folders of a
  core that has none yet (added by hand after the install), as `make_core_folder()` does: what exists stays.

### Design (under D1-D6, 2026-12-12)

- **The flow file.** The built-in flow is `host/app/wizardFlow.toml`, compiled into the host application as text
  (`host/app/lib/wizflow_default.inc`, made by `tools/gen_wizflow.py`; `test_wizard` fails when the two differ). A file
  `/Flash/trx/wizardFlow.toml` replaces it; it lives where the host keeps its own files (`host.cfg`, `boot.state`, `txp.cfg`, `ui.token`
  are all in `/Flash/trx`) and is read at every open, so an edit takes effect at the next F8 > Setup (`wz_flow_read`: at most 8192 bytes, read with one
  byte more so that a longer file is refused, not cut). No file: the built-in flow. A file that does not parse (a line the reader does not take, a
  `type` it does not know, a second `type` in a step, no step, more than 12 steps, a text longer than the page holds - 12 lines of 120 characters after
  its escapes, a `\n` starts a line - or a line break in a one-line key):
  the built-in flow runs, the console prints `[host] wizardFlow.toml line N: <why>; the built-in steps run`, and page 1's note says so.
  The reader takes a subset of TOML: `[[step]]` tables, `key = "string"`, `key = ["line", ...]` (one line per string, over several lines),
  comments; keys it does not know are skipped, a UTF-8 byte order mark too. Step keys: `type` (`info`, `picture`, `folders`, `roms`), `title`, `text`; an info step
  also `rows` (D17, the same limits as `text`); the picture step also `setting`, `value`, `yes`, `no` - the setting's name and value come from the file, not from
  the code (D3); the folder step also `yes`, `no` (D11).
- **The mark.** `host.cfg`, its own section `[Setup]` with the item `Wizard` = `none` / `new` / `update` (D20): a ConfigStore of the host
  (`hostsetup_board.cc`, store id 0x48535402, as `[Video]` in `hostvideo_board.cc`). hostcfg.cc writes the section like every other store.
  Due while it says `new`, which the boot that made `host.cfg` wrote (D9, D20; an update keeps the file, and a file without the section reads `none`). The
  mark (`none`) is written in the direct phase before the decision (`hostui.cc` `direct_phase`: `directboot_setup_due(hs_wizard_due, hs_wizard_mark)`; `hs_wizard_mark` and `hostcfg_save` say whether the
  write landed, review S1), so ESC, the last page and a power cycle all end it for good; a mark that did not land takes no first start, else a
  `host.cfg` that cannot be written would bring the wizard instead of the auto core at every power-on. F8 > Setup does not read or write it.
- **The first start.** (The coordinator, 2026-12-12: DB_SETUP follows from D6 - the first start shows the menu with the wizard instead of the auto
  core, once; a held key or a core's return marker still win.) `directboot_decide` gets `setup_due` (due under D9 and the mark landed) and a new reason DB_SETUP after `boot=menu` and before the entry rules:
  the menu comes up instead of the auto core (after an install: the backup of the old firmware). A held key or a core's return marker still
  win (they bring the menu anyway). The next start decides as before. The wizard opens over the menu's first frame (the main loop, once) whenever
  the mark was due and landed in the direct phase, whatever brought the menu up (boot behaviour `Menu` too), not after the recovery program's start. A
  `host.cfg` that cannot be read (`hostcfg_available`) is never "due": its mark could not be written, the wizard would come at every start.
- **F8 > Setup.** A row `Setup` (value `open`, D18) between `Cores and ROMs` and `Bug report`, declared as `settings.setup` / `set.setup_open`
  like the Cores and ROMs row, so the service reaches it too. RETURN or RIGHT opens page 1.
- **Pages and keys.** One overlay panel (an opaque backdrop over the page, D17, a panel in it; the key bar under it shows the wizard's keys), drawn through
  `TrxPage` when the wizard's state changes. Context `HCX_WIZARD` owns every key while the wizard is open (no F keys, no V); the picture
  question of T164 Q7 still comes first. RETURN does what the selected choice says and goes on (on the last page it ends), LEFT goes back (not on
  page 1), ESC ends; UP/DOWN move the cursor of the page's list, + / - (PGDN / PGUP) page the ROM list. Title `Setup n/N - <title>`; N counts the steps
  this machine shows (the picture step is not counted when it is skipped). The key bar: the keys, RETURN named by what it does (D12), the way back in on
  page 1 and the last page (D16). Each page has a note line of its own (D13); what the steps did is listed on the last page.
- **Picture step.** Shown when the EDID was read and names no 50 Hz row (`hv_state()`: `have_edid` and none of rows 0-2 of `mask`).
  Otherwise it is skipped: a screen that names a 50 Hz mode needs nothing, and without an EDID the host cannot tell (T288 §1). The page lists
  every `.cor` whose description record (record 6, data sections) has a choice setting `setting` with the value `value` (both from the flow
  file), by the core's name, with the value in force for it; a list longer than the page ends with `and N more cores with <setting>`. Two choices,
  UP/DOWN: `yes` (the cursor starts there) and `no`. Under D7, RETURN on yes sets the host's `setting` = `value`; no changes nothing. Titled
  `System Mode` (D14).
- **What the code did before D7 (read 2026-12-12).** `run.cc` created the settings with no host layer (`FlashLayer *flash = 0`), so no core read a
  host value; "Reset to host defaults" (`Settings::reset_to_host`) removed the `.cfg` and left the record's default in force. The one host value a
  core read was the picture (`picture.cc` `read_host_choice`, `[Video] Mode`). D7 above adds the layer; "Reset to host defaults" now ends at the
  host's value.
- **Folder step.** The layout of one core folder, with the first core found as the example (`<core>` when there is none): `<name>.cor`,
  `<name>/` with `<name>.cfg`, `roms/`, `saves/`, `configs/`, and the TOML's text says what goes where. The page names the cores whose folder
  or one of its three sub-folders is missing, as many as one row holds, then `and N more`, directly above the two choices (D11, UX second review). RETURN on the
  change makes them with the paths of `corefolder_dir` / `corefolder_sub` (`coreapp/src/corefolder.cc`, the layout the core application uses) through
  the host's file layer (`FoFs::make_dir`: what exists stays) and goes on; a folder that cannot be made is named on the last page (D13).
- **ROM step.** `cm_rom_list` (coremaint.cc): the cores of `cm_scan` without its orphans and its hashing - every `.cor` in `cores/` of every
  medium but the flash, its ROM rows from record 6 (`CmFs::core_roms`) or else the compiled table, the files in `<name>/roms/`, and per core
  need/have and the missing rows with all their names. One row per core: a pictogram (green: nothing missing, red: the count of missing
  files; the boot menu's pictogram colours), the core's name and its `.cor` file, the medium before it only when it is not SD (D15); `, no folder` and the
  name muted when it has none. `1-11 of 20` on the intro line when the list is longer than the page; read at every entry (D15). The foot: `Missing: <role>: <first name>` for every missing row of the selected core, then (review S4) a row with all its names (`a, b or c`)
  and `(+N more names)` after a row that shows one, while the text stays in the two lines of the foot (`cm_miss_text`, a budget the screen measures,
  `wz_foot_chars`; the label is cut at two lines), and `Folder: /SD/cores/<name>/roms/`. The scan shows its progress through the hook of the Cores and
  ROMs page (ESC stops it; the note then says `Stopped with ESC: n of m cores are listed.`).
- **The fallback start (D8), as the code was before it (read 2026-12-12).** The host hands the safe flag over (`host_core.cc:690`, the start file /
  hand-over page); the core application sees it at `run.cc:709` (and again after the merge, `run.cc:818`) and calls `picture_safe`
  (`picture.cc`, after `read_host_choice`): `Settings::override_value` for Picture (0, "Default from Host"), Scale (Integer) and Smoothing
  (Off) - overrides that `Settings::build` never writes (T224 D2). The persisted mounts come back in `mounts_restore` (`mediamounts.cc:280`,
  `persist_on`). D8 then means, in the core application: with the flag, every item of the core layer is left out for this start (the host layer
  of D7, else the record's default; nothing removed from the `.cfg`), `mounts_restore` mounts nothing, and the `.cfg` is not written by the start
  itself. Of T224's three values, Picture ("Default from Host") and Smoothing (Off) are the defaults already (`coreapp/base_ui.toml`); Scale's
  default is Fit on the VIC path (`picture_extend`), so the Integer override of `picture_safe` stays. Built as D8 above records.
- **Generic.** No core name in code; the setting and its value are the flow file's, the ROM rows and the setting each `.cor`'s record (D24).
- **RAM.** Nothing big is static: the wizard's state (`WizMem`: the flow, the cores, the picture step's and the ROM step's lists) is one block
  of the heap from `hc_wiz_open` to `hc_wiz_close`; the flow file's text (8 KB), the listing of `wz_cores` (19 KB, review S3), the `.cfg` read
  buffer (16 KB) and the page's view are allocated only while they are used. The figures are in §5.

## §4 Deliberately out

- Part 2 (ROM download setting, registry sources and installs): with T239.4.2 / T239.4.3.
- Flows per occasion (an update flow) and the player as an SDK function: T299 (Alex, 2026-12-12), for 0.3.3. That includes who writes `[Setup] Wizard`
  = `update` (a version comparison, the updater) and the flow it plays (D20); 0.3.2 treats `update` as `none`.
- Steps that act on the boot menu (show it, set the auto core, take the cores into the menu): T299 P5, D3 (Alex, 2026-12-12, board test:
  "0.3.3 with T299"). Page 5 explains the boot menu only.

## §5 Building

- **2026-12-12, second review fixes (sixth agent, branch `t294-wizard`, not pushed).** The delta review of b0cab090e..ef9617a4b, D20 and the UX second
  review's two cosmetics.
  - SF1, a Picture nobody confirmed in the fallback start wrote the override `Default from Host` over the saved row (D8 above): `Settings::take_prior` /
    `restore`, `picture_apply` takes what the item held, the timeout restores it. `test_hostlayer`: `fallback, a Picture nobody confirmed (2 writes):` /
    `[C128]` / `System Mode=NTSC` / `Picture=576p / 480p` (the saved row 2); control `fallback_pic_override`: `fails as it must (3 check(s) red)`.
  - SF2, a saved Picture the fallback's screen does not offer was dropped by a write: `on_shadow` keeps a known item's line whatever its label.
    `test_hostlayer` (mask 0x0040): `System Mode=PAL-60` / `Picture=1280 x 720`; control `fallback_pic_label`: `fails as it must (1 check(s) red)`.
  - Nit 1, Discard in the fallback start: `load(!fallback())`, then `picture_safe`. `fallback, Discard: System Mode PAL-60, Scale Integer (The changes
    are gone: the safe start's defaults are back)`.
  - Nit 2, became D20 (Alex): `[Setup] Wizard` = `none` / `new` / `update`. `test_hostcfg`: `T294 D20 [Setup]: a new file says new, marked none, not due
    at the next start`, `... a recovery boot made the file: the next normal boot is due once, then not`, `T294 D9 [Setup]: an update (host.cfg of 0.3.1,
    no [Setup]): not due`, `T294 D20 [Setup]: Wizard=update: not due, kept`, `T294 S1 [Setup]: a new host.cfg that cannot be written: the mark reports it
    did not land, at every start`, `57 checks, 0 failed`; `run_hostcfg: ok` with the controls `d20_update_due` (1 red), `d20_new_not_written` (5 red),
    `d20_update_shown` (1 red) in place of `d9_update_due`, and the nine before it red as they must.
  - Nit 3, the comments of `wiz_first`, `DirectIn::setup_due`, `DB_SETUP` and the start's recovery branch (two comments that stood on one line) say what
    the code does now.
  - Nit 4, the picture step with three rows or fewer: the `and N more` row only when it has a row, the blank row only when the choices still fit.
  - Nit 5, a merged text over 16 KB: `The settings would be longer than the 16 KB of a settings file, so it is not written. The settings hold until the next
    start.`
  - Nit 6, the person's `Persist medium mounts` `Off` in the fallback start: `fallback, the person's Persist Off: 2 writes, no Mount line left`; the start's
    own `Off` (`mounts_clear(false)`, a reset) writes nothing.
  - Nit 7, `directboot_setup_due(due, mark)` (`directboot.cc`), called by `direct_phase` and `hostui_test_init`: `T294: setup due: due+landed set,
    due+failed not set, not due not set (no mark written)`, `directboot: ok`.
  - Nit 8, a flow file that is there but cannot be read: the board's loader answers -2 (`hostfs_exists`), `wz_flow_read` says `cannot be read` and page 1
    notes it. `test_wizard`: `flow file there but unreadable: cannot be read`.
  - The ROM page's cost (D15): `cm_rom_list(..., again)` keeps the names of the list before, so a read at every entry opens each `.cor` once (its ROM rows).
    `test_wizard`: `ROM list read twice: 3 name reads for 3 cores`, `test_wizard: PASS (0 failed)`.
  - UX second review: the folder page's line of the cores without folders stands directly above the two choices (a row, half of what the two foot lines
    held); the two path rows of the folder page are in the secondary colour and page 5's key names white (violet is only the focus). Pictures (menusim,
    `--edid edid60.bin --first-start`, `r4_*` in the session's scratch folder), each opened: the folder page with `coleco.cor, ti99.cor` and with 18 cores
    without folders (`amiga1200.cor, apple2.cor, atari800.cor and 15 more`), page 5 and the System Mode page, at 480p and 720p; nothing cut, nothing
    overlapping.
  - Also run once: `CA_UNITS="hostlayer set_fallback_wipe fallback_pic_override fallback_pic_label picture amiga_romset" tests/coreapp/run.sh`:
    `test_hostlayer: 99 checks, 0 failed`, `test_picture: 391 checks, 0 failed`, `test_romset: 92 checks, 0 failed`, control `set_fallback_wipe`:
    `fails as it must (15 check(s) red)`; `pages_lint: 9 overlay panels, all page changes through TrxPage`; `test_hostcore: 1505 passed, 0 failed`; the
    render bench `render bench: 2700 checks, 0 failed`, its flash controls red as they must (rc 0); `check_d24` rc 0; `check_todo: ok`.
  - Not run: the RISC-V build, `tools/dev.sh`, ue2emu, the board, the whole suites.
- **2026-12-12, first agent (hand-over at the context limit; branch `t294-wizard`, not pushed).** Built:
  - The flow: `host/app/wizardFlow.toml` (D4's six steps and their texts), `tools/gen_wizflow.py` -> `host/app/lib/wizflow_default.inc`,
    the reader `wz_flow_parse` / `wz_flow_default` (`host/app/lib/wizard.cc`).
  - `wz_cfg_set` / `wz_cfg_get` (one item in a section of a `.cfg` text; kept for D7's host half), `wz_cfg_read`, the folders
    (`wz_folder_missing`, `wz_folder_make` on `corefolder_dir` / `corefolder_sub`), `wz_cores`.
  - `coremaint.cc`: `cm_rom_list` (the ROM step's scan: every accepted name of a missing row, `CM_MISS` 240 bytes per core),
    `cm_setting_from_record`, `CmFs::core_setting` (board: `HostCm` in `hostfs.cc` reads record 6 for it and for `core_roms`).
  - The model `host/app/lib/host_core_wiz.cc` (pages, keys, the view struct the screen draws), context `HCX_WIZARD` with `wizard.next` /
    `wizard.back` in the key map, routing in `host_core_ui.cc`, the F8 row `Setup` (`SK_SETUP`, `settings.setup` / `set.setup_open`),
    the golden row in `tests/hostapp/render/golden/hostrows.txt`, the sources in `host/app/sdk.toml` and `tests/hostapp/srclist.sh`.
  - The picture step's RETURN on yes writes nothing (D7's two halves are open, §3).
  - Measured: `test_wizard` (tests/hostapp/run.sh block, run once by hand with the same command line):
    `c128 missing: C128 system ROM image: boot0.rom, c128.rom, c128-system.rom or c128_system.rom` / `test_wizard: PASS (0 failed)`.
    The menu simulator builds and links with the change (`tools/menusim/run.sh --host --mode 720p --keys F8,...`).
- **2026-12-12, second agent.** Built: the panel (`hostui.cc` `wz_root`, a dimmer and a panel built before the picture question's card, drawn
  through `TrxPage` on a new title, the labels in place for a cursor or a note; the keys in the key bar; the scan's progress in the panel's note),
  the environment (`hc_wiz_env`: `hostfs_cm`, `hostfs_fo`, the flow file through `hostfs_load`, the host items), the first start (`hostsetup.h`,
  `hostsetup_board.cc` `[Setup]` store 0x48535402, `hostcfg_available`; `directboot` DB_SETUP; the open over the menu's first frame and in
  `hostui_test_init`), D7 and D8 (§3), `BenchCm::core_roms` / `core_setting` / the `core_name` fallback through `cor_probe` (`host_rig.h`), hostsim
  `--edid FILE` and `--first-start`, the tree `_wiz` (`mktree.py`: every core's real record, two cores without folders, the C128's own
  `System Mode`, `edid60.bin` and `edid50.bin`), the manual (2.6.2, 3.2.1, 3.2.4-3.2.7 with figure 3-2, 4.7.1 rule 6, 4.11.5, 8.1, 8.4.1, 8.11).
  The render bench counts the new F8 row (11 rows; the bug report is one DOWN further).
  - Measured (each run once, the command lines of their `run.sh` blocks): `test_hostlayer: 17 checks, 0 failed` / `test hostlayer: PASS`
    (`no .cfg: System Mode PAL-60 (host layer)`, `fallback start: System Mode NTSC, mount ""` - the change of the run, not written -,
    `next start: System Mode PAL, mount "/SD/games/disk.d64"`); `directboot: ok` (`T294: first start First start: the setup wizard; with the
    mark: start`); `test_hostcfg` `43 checks, 0 failed` (`T294 [Setup]: due on a new file, marked, not due at the next start`);
    `test_wizard: PASS (0 failed)`; `pages_lint: 9 overlay panels, all page changes through TrxPage`; `test_hostcore: 1505 passed, 0 failed`;
    render bench `2700 checks, 0 failed`.
  - Pictures (menusim, tree `_wiz`): every page at 480p and 720p with `edid60.bin` (6 steps), with `edid50.bin` (`Setup 2/5 - Core folders`),
    without an EDID (5 steps), the ROM list paged with +, the C128's missing image with VICE's names in the foot, LEFT back, ESC from F8 > Setup,
    the F8 page at 480p with the row (it fits).
  - RAM (estimates per object, 32-bit; the map figure is the coordinator's): heap while the wizard is open, `WizMem` about 36.6 KB (the flow
    4.4 KB, the cores 4.4 KB, the picture list 4.7 KB, the ROM list 23.0 KB); transient: the flow file's text 8 KB at the open, the `.cfg`
    buffer 16 KB per read, the page's view 2.5 KB per draw. Static: `host_core_wiz.cc` about 0.3 KB, the parser's line buffer 1.4 KB
    (`wizard.cc`), the panel's object pointers 0.4 KB; the panel's LVGL objects (12 rows of 8 objects and 7 more) are resident once built, as
    every overlay panel. The core application: `HostCfgLayer` 1.5 KB static, `host.cfg` read once into 8 KB of heap and freed.
  - Not run: the RISC-V build, `tools/dev.sh`, ue2emu, the board; `run_hostcfg.sh`'s controls and `run_hostvideo.sh` (the bench of the host
    picture: `hv_load_default` now takes the family of a stored PAL 60 Hz / NTSC 50 Hz). Figure 8-1 of the manual shows the F8 page without the
    row `Setup` (an emulator picture is due).
- **2026-12-12, review fixes (third agent, branch `t294-wizard`, not pushed).** The coordinator's `tools/dev.sh riscv` of the second agent's head
  passed (rc 0); the reviewer ran `run_hostcfg.sh` with its controls on it: pass.
  - B1, a save in the fallback start rewrote the `.cfg` from this run's changes only (D8 above): the shadow. `test_hostlayer` (fallback, `System Mode`
    = PAL-60, save, a pad map set after it, then a normal start): `test_hostlayer: 39 checks, 0 failed`, the file printed as `System Mode=PAL-60` /
    `Pad 2 map=xyz` / `Persist medium mounts=Off` / `Pad 1 map=abc` / `Mount Drive A=/SD/games/disk.d64`; a mount set and removed in the run is gone,
    one it never touched stays. Control `set_fallback_wipe` (the shadow pass of `build` off): `fails as it must (7 check(s) red)`. Manual 3.2.5 and
    4.11.5 say that the change needs a save and where the save is.
  - S1, a mark that could not be written left the first start due at every power-on: `hostcfg_save` and `hs_wizard_mark` return whether the write
    landed; `direct_phase` writes the mark before the decision and takes DB_SETUP only when it landed (§3 The mark). D9 (§3): due only when `host.cfg`
    did not exist at this boot. `run_hostcfg.sh`: `51 checks, 0 failed` (`T294 D9 [Setup]: an update (host.cfg of 0.3.1, no [Setup]): not due`,
    `T294 S1 [Setup]: a new host.cfg that cannot be written: the mark reports it did not land, at every start`), every control red as it must, the two
    new ones `s1_write_fail_lands` (2 checks red) and `d9_update_due` (1 check red); `directboot: ok`.
  - S2, Alex's answer: no change of the mapping; recorded in D7 as a consequence, manual 8.4.1.
  - S3, `wz_cores` held its listing (8 + 256 `CmEntry` of 72 bytes, about 19 KB) as statics: on the heap for the call now.
  - S4, the ROM foot was cut and wrapped over the folder line: `CmRomCore::missing` holds the missing rows structured (role, count, names; every
    role and first name first), `cm_miss_text` makes the foot within the characters two lines hold (`wz_foot_chars`), the label is cut at two lines;
    the folder foot lists while it fits, then `and N more`. `test_wizard` (the PET's record): `pet missing (158 characters): BASIC:
    basic-4.901465-23-20-21.bin; Editor: edit-4-40-n-60Hz.901499-01.bin; KERNAL: kernal-4.901465-22.bin; Characters: characters.901640-01.bin`,
    at 186 characters with `(+6 more names)` and `(+8 more names)`; `test_wizard: PASS (0 failed)`. Menusim pictures (tree `_wiz`): the ROM page with
    the PET at 480p and 720p (two lines, the folder line free), the folder step with 17 cores without folders at both (`... neogeo.cor and 6 more`
    at 720p, `... cpc.cor and 10 more` at 480p), the picture page at both, figure 3-2 made again.
  - S5, the flow reader let text through that does not fit a page: the joined text after its escapes is held to 12 lines of 120 characters, a
    one-line key takes no `\n`. `test_wizard` cases: 13 lines by escapes refused at line 4, 121 characters refused, exactly 12 lines taken, a title
    and a `yes` with `\n` refused.
  - S6, the documents: manual 11.14.2 and 11.20.2 (`System Mode` default: the host's `System`, else PAL), 8-1's alt text (11 rows; the picture still
    shows ten: an emulator picture is due), 2.6.2, 3.2.1, 3.2.4, 4.7.1 rule 6 (D9); TODO's T294 cell.
  - Nits: the per-core `.cfg` writer `wz_cfg_set` and its test removed, the comments of `wizard.h` say what the file does; `hc_wiz_page`,
    `wz_flow_default_text` and `HostCfgLayer::forget` removed; the list rows show the core's name, then its path with a leading slash (picture and
    ROM page); a ROM scan stopped with ESC says `Stopped with ESC: n of m cores are listed.` (`cm_rom_list` counts the cores before it reads); the
    picture list ends with `and N more cores with <setting>` when it is longer than the page; the flow file is read through `wz_flow_read`, so 8192
    bytes are taken and 8193 refused (`test_wizard`); a UTF-8 byte order mark is skipped; a second `type` in a step is an error; the ROM page's `OK`
    badge is the boot menu's pictogram green `PIC_GREEN` (0x35C25F, `hostui.cc`), a missing count its `PIC_RED`.
  - RAM, corrected: heap while the wizard is open, `WizMem` about 39.7 KB (the picture list 7.6 KB with the core's name, 48 bytes a core);
    transient: `wz_cores`' listing about 19 KB at the open (S3: it was static and not counted), the flow file's text 8 KB at the open. The core
    application: a fallback start holds the `.cfg`'s text on the heap (its size, at most 16 KB) for the run; `Settings` grows by about 24 bytes.
  - Also run once: `test_hostcore: 1505 passed, 0 failed`; `pages_lint: 9 overlay panels, all page changes through TrxPage`; `check_d24`,
    `check_controls`, `check_todo`: ok; the render bench `render bench: 2700 checks, 0 failed`, its flash controls red as they must (rc 0).
  - Not run: the RISC-V build of these fixes, `tools/dev.sh`, ue2emu, the board, the whole suites.
- **2026-12-12, fallback start writes the person's changes (fourth agent, branch `t294-wizard`, not pushed).** D8 above, "The person's changes".
  `settings_start(SS_FALLBACK)` is `load(false)` only (no `set_safe`); `Settings::fallback()` says the last load was the fallback's. Read for writes
  the start makes by itself: the ROM scan (`romset_scan`) read the `.cfg` again with `load()` when its labels changed, guarded only by safe mode: now
  not in the fallback start either; `picture_service` wrote the previous Picture when a question nobody answered timed out, also a question of the
  start (T288 D5) whose value never changed: it writes now only when the value in force differs; `mounts_restore` finds no mount and the Persist
  item's operation stores nothing before it; `hk_apply` sets a task's item only when its key clashes, which the defaults never do (`task_default`);
  the overrides of `picture_safe` are never written (`build`). The RESTORE start is as it was. Manual 3.2.5 and 4.11.5, the core's note.
  - Measured (one run, `CA_UNITS="hostlayer set_fallback_wipe picture amiga_romset" tests/coreapp/run.sh`): `fallback start: System Mode PAL-60,
    Scale Integer, mount "", 0 writes` / `next start: System Mode PAL, Scale Fill, mount "/SD/games/disk.d64"`; the person's `System Mode` in the
    fallback start written at once (`fs.writes` 1, a pad map after it 2), the file `System Mode=PAL-60` / `Pad 2 map=xyz` / `Persist medium mounts=Off`
    / `Scale=Fill` / `Pad 1 map=abc` / `Mount Drive A=/SD/games/disk.d64`, `next start: System Mode PAL-60, Scale Fill, mount "/SD/games/disk.d64"`;
    a `.cfg` that could not be read is not written; `restore start: System Mode NTSC, 0 writes`; `test_hostlayer: 56 checks, 0 failed`; control
    `set_fallback_wipe`: `fails as it must (8 check(s) red)`; `test_picture: 391 checks, 0 failed`; `test_romset: 92 checks, 0 failed` (the Amiga:
    in the fallback start the scan leaves both items at their defaults, Auto takes 1.3, no write).
  - Known limit (read, not changed): the fallback start does not read `Seen EDID` (T288 D5) either, so a picture question answered in that session
    stores only this screen's token and the `.cfg`'s other tokens are lost; a later start may ask again on those screens. Fixed by D19 (below).
  - Not run: the RISC-V build, `tools/dev.sh`, ue2emu, the board, `test_hostcore`, the whole suites.
- **2026-12-12, UX review fixes (fifth agent, branch `t294-wizard`, not pushed).**
  - D19, the fallback start and `Seen EDID`: `load(false)` parses the `.cfg` once more for that key only. Measured (one run, `CA_UNITS="hostlayer
    set_fallback_wipe" tests/coreapp/run.sh`): `fallback, a picture question answered:` / `Seen EDID=11111111/50 22222222/60 33333333/50` /
    `System Mode=NTSC`; `test_hostlayer: 66 checks, 0 failed`; control `set_fallback_wipe`: `fails as it must (9 check(s) red)`.
  - D10-D18, the review's findings 1-13 (`host_core_wiz.cc` pages, keys, results; `hostui.cc` the panel; `wizard.cc` the keys `rows` and the folder
    step's `yes` / `no`; `wizardFlow.toml` the texts; `host_core_rows.cc` the F8 row). Measured: `test_wizard: PASS (0 failed)` (the built-in flow's
    title `System Mode`, the folder step's choices, page 5's rows; an info step's `rows` kept line by line; a folder step without `no` refused:
    `the folders step needs yes and no`); `gen_wizflow: wizflow_default.inc is host/app/wizardFlow.toml`; `pages_lint: 9 overlay panels, all page
    changes through TrxPage`; `check_d24` rc 0; `test_hostcore: 1505 passed, 0 failed`; render bench `render bench: 2700 checks, 0 failed` (the golden
    row and the F8 dumps with `Setup=open`), its flash controls red as they must (rc 0).
  - Pictures (menusim, tree `_wiz`, `--edid edid60.bin --first-start`, 480p and 720p, `r3_*` in the session's scratch folder): page 1; System Mode; the
    folder page with both choices (each selected); the ROM page at the top (`1-11 of 20` at 720p, `1-10 of 20` at 480p) and with the C128 selected; LEFT
    and RETURN back to it (the cursor stays on the C128); page 5 in rows; the Done page after PAL-60 and the folders (`PAL-60 set (1 core takes it, 1
    keeps its own)`, `made for 2 cores`) and after leaving both (`nothing changed` twice); F8 with the row `Setup` `open` and RETURN on it; the 50 Hz
    EDID (`Setup 2/5 - Core folders`). Figure 3-2 made again from the 720p ROM picture. A file copied in meanwhile is not shown in a picture: the
    simulator's tree cannot change during a run (the re-read is `enter()`, `read_roms` at every entry).
  - RAM: `WizMem` grows by the results (12 x 74 bytes) and `WzStep` by one pointer; the page's view by about 0.2 KB per draw (the second column
    72 bytes, its tone, the position); the panel has one label more (12 rows of 8 objects and 8 more).
  - Not run: the RISC-V build, `tools/dev.sh`, ue2emu, the board, the whole suites.
- **2026-12-12, run 48961240051 red in `1 Lint (sdk)`:** `tests/coreapp/test_hostlayer.cc` named a core in its path (T239 D17, `tools/check_core_names.py`): the path is now `/SD/cores/mach/mach.cfg`. The two new persistence controls `fallback_pic_override` and `fallback_pic_label` are listed in `ci/controls.allow.d/coreapp.allow`. Local: `ci/lint.sh tree` rc 0, `check_core_names` ok, `check_controls` rc 0, `test_hostlayer` 99 checks, 0 failed.
- **2026-12-12, emulator flows as an installed host (run 48964146034 red in `12 Emulator tests: the host menu (with the .cor of vc20)`).** The run's lines:
  `FAIL host->vc20->menu->host: no IPROG into the large core VIC-20`, `FAIL host picture flow: host-f8-list(same as host-home) host-picture-page(same as
  host-f8-list)`, `FAIL T198 config overlay flow: the core did not start with the config Charlie`, `FAIL T223 32 entries: boot.cfg holds 0`, `FAIL T211 page keys:
  Page Down did not page`, `FAIL T211 core page keys: F3 did not change the core menu`.
  - Cause (read in the code and the run's log): every flow copied the kit's `flash.bin`, which holds no `/Flash/trx/host.cfg` (`ci/emu_kit.sh`: an erased flash,
    `/flash` formatted and the C64 ROMs written by `ue2emu run --c64-roms`, the firmware stopped after 0.004 s; the log: `13 changed 4 KiB sector(s) written`). So
    every run was a new installation: the io answers -1 (`hostcfg.cc:38`, `is_new`), `HostSetupConfig::init` takes `new` as the default (`hostsetup_board.cc:30`),
    `direct_phase` writes the mark (`hostui.cc:4768`), the main loop opens the wizard over the menu (`hostui.cc:5361`), and `HCX_WIZARD` takes every key the flow
    sends (`host_core_ui.cc:827`). The host does what D20 says; the flows did not start as an installed host.
  - Change (no product code): `tests/updater/fatwrite.py`, the writing half of `fatread.py`: it formats an erased `/flash` region as the firmware does at boot (the
    port of ue2emu `c64roms.rs` `mkfs`), puts a file with its folders (8.3 names as FatFs stores them), and writes a section of a `.cfg` as `hostcfg_save` does;
    each file is read back with `fatread.Fat` before the image is written. `fatread.mounted_volume`: the region the firmware mounts (ue2emu `locate_flash_disk`).
    `emu_host.sh` `installed_flash`, called by every flow but S20: the kit's flash with `/Flash/trx/host.cfg` = `[Setup]` / `Wizard=none` (21 bytes, the section
    the host writes). The take-over (`CFG_LOAD_TAKEOVER`, `config.cc:476`): with the file there, every other store of the host reads its defaults. The take-over
    from the CI kit's erased config pages gave the defaults too; the flash of `tools/ue2emu_kit.sh` (the emulator's `run/flash.bin`, which `tools/dev.sh emu` finds)
    holds config pages of a stock firmware (network, WiFi, U64, C64 and more), and no flow checks a value of one: the flows check the core's start, the lines of
    `boot.cfg`, a console line and whether two pictures differ. The new flow `T294 first start` (S20) runs the kit's flash as it is, twice (§2).
  - Local evidence: the `mkfs` port gives the head of ue2emu's test `c64_roms_mkfs_writes_the_firmware_fat12_layout` for 2664 and 3048 sectors (3041 clusters, as
    the run's log); `fatwrite.py section ... trx/host.cfg Setup Wizard=none` on a copy of the `tools/ue2emu_kit.sh` flash (0x400000 erased: formatted, 9 sectors
    changed, the volume at 0x580000 and the config pages unchanged), on a flash like the CI kit's (the three ROM files read back unchanged) and over a `host.cfg` of
    four sections (only `[Setup]` replaced): `trx/host.cfg` read back as `[Setup]\nWizard=none\n\n`; `fsck_msdos -n` on the three volumes: no error; a replaced
    file (4 bytes, then 10000) frees and takes its clusters (3036 free, as `fsck_msdos` counts); a mixed-case name and a region that is neither erased nor a volume
    are refused. `bash -n`, `shellcheck -S error` on `emu_host.sh`, ruff (E9, F63, F7, F82) on the two Python files: clean.
  - Not run: the emulator (the coordinator runs `tools/dev.sh emu`).

- **2026-12-12, board test (package `7c8be8be`) and the fix.**
  - **Found on the board (Alex, photo):** page "Boot menu and configs" showed the same garbage in every row, in both columns; the panel was drawn again and
    again. Alex (translated): "That is weird. And it keeps redrawing the overlay."
  - **Cause (read from the code, reproduced in ue2emu):** the rows are cut with `snprintf(r.a, ..., "%.*s", la, p)` (`host_core_wiz.cc` `info_rows`). The board's
    printf is `vendor/gideon/software/system/small_printf.cc`, built with `FP_SUPPORT`: it takes `.` and `*` for a floating-point precision, then prints `%s` from
    the address given by the length (a small number), so every row shows the bytes near address 0 (`coreapp/src/textcopy.cc` names the same trap, Atari name
    prompt 2026-10-24). The menu simulator is native (the host libc's printf), so its pictures were right. A row that reads changing memory never equals its
    label's text, so `set_txt` set it again at every pass: the redraw. The same format cut the ROM names of the ROM page and of F8 > Cores and ROMs
    (`coremaint.cc` `cm_miss_text`): ue2emu showed "Missing: : ,  or ; : , ,  or ; :". `host_core_flow_zip.cc` had three more (the unzip result line was cut at
    20 characters: `%.120s` reads as width 20).
  - **Fix:** no precision in a format of these files: `put_n` (`coremaint.cc`) and `copy_n` (`host_core_wiz.cc`, `host_core_flow_zip.cc`) copy at most n
    characters. `grep -rnE '%[-0-9]*\.(\*|[0-9]+)s' host/app/lib coreapp/src uicore` finds only comments now.
  - **Proof:** ue2emu flow `T294 walk` (new in `tests/hostapp/emu_host.sh`: a new installation with 24 cores on the stick, every page pictured,
    `t294-walk-1..7.png`): before the fix page 4/5 had no rows and the ROM page's names were empty (the RISC-V image of `7c8be8be`'s tree); after it (RISC-V image of
    this branch, `tools/dev.sh riscv`, the flows run by hand on the builder with the CI run's `vc20.cor`/`vc20.elf`): page 4/5 shows its five rows in two
    columns, the ROM page "Missing: BASIC: basic.bin, basic or basic-901486-01.bin; KERNAL: kernal.bin, kernal, ...", the Done page its row; every host flow
    PASS (host->vc20->menu->host, picture, T221, T198, T223, T211 x2, T294 first start, T294 walk).
    Units: `test_coremaint: 0 failed`, `test_wizard: PASS (0 failed)` (the PET's names in full), `test_hostzip: 48 checks, 0 failed`.
- **2026-12-13, board test of release 0.3.2 (package `v0.3.2-7b0f76d3`), Alex (translated): "I have, all is ok"** - the first start after a new installation, the
  ROM page's read time and F8 > Setup, page 5 ("Boot menu and configs") clean. Every scenario of §2 has its proof; DONE.

Note (2026-12-14): the panel geometry of D17 (a full-width panel over an opaque backdrop) is superseded by T299 D17 (a panel in the content area, rail, header and key bar visible, no backdrop). S11 itself (nothing cut at the right at 480p and 720p, the foot readable) still holds.
