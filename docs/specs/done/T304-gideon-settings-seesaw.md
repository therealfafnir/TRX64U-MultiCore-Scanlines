# T304 — Each Gideon firmware keeps its own settings, although they all share the one flash store

**Status:** DONE (2026-12-15, released in 0.3.3): S1-S6 proven (5.3), the UX re-review PASS with its wording (5.5 item 8). History: BUILT on `t304-gideon-settings` (2026-12-13): S1-S6 host units, the S4 menu simulator pictures and the UX review (PASS); review fixes and D4
(2026-12-13, 5.4); second review fixes (2026-12-13, 5.5); S1, S2 and S4 passed on the board 2026-12-14; the UX re-review of the `.ue2` overlay picture and the wait line 2026-12-14 (5.5 item 8).
Proposed 2026-12-13 (Alex, sprint refinement 0.3.3), design decided (D1-D4).
**Repo:** TRX64U-MultiCore — the host application (`host/app/lib/`: the legacy start of a stock `.cor`, `legacy.cc`; the flash access), the host menu (the
boot menu's config overlay).
**Issue:** [#150](https://github.com/Jondalar/TRX64U-MultiCore/issues/150) (0.3.3)
**Number:** T304 (registry: `TODO.md`).
**Origin:** issue #150 (Alex, 2026-11-26). Refined 2026-12-13 (translated): "Our cores write their config into a file. All of them. But when I want to use 3.15
and 1.1.0 and then 3.16 or 4.0 from Gideon with 1.2.1 in turn, they write into the same flash store. Basically we need a -1 settings seesaw."
**Depends on:** T112/T115 (the legacy start of a stock `.cor`), T290 (the stock fast start), T152 (the flash lock leaves the config sectors alone), T240 (core folders).
**Milestone:** M3.

---

## §1 The problem

**Who.** A user who keeps several of Gideon's firmwares as stock `.cor` files and starts them in turn from the host menu: U64 3.15, C64U 1.1.0 and 1.2.1,
later 3.16 or 4.0.

**What happens today.** Every Gideon firmware keeps its settings in the config sectors of the SPI flash, 0xFE8000-0xFFFFFF (24 sectors of 4 KiB;
`host/app/lib/faststart_rec.h` `FSR_FLASH_END`, `docs/c64u-flash-layout.md`). There is one such store for all of them. Version B reads the pages version A wrote;
a page layout B does not know gives wrong or "corrupted" settings. Our own cores are not affected: each writes its settings into a file of its own.

**Parts.**
- **P1 Save.** The store a Gideon firmware left behind is kept as that core's settings, out of the flash.
- **P2 Restore.** A Gideon firmware that has saved settings finds exactly those in the store when it starts.
- **P3 First start.** A Gideon firmware without saved settings.
- **P4 Reset.** The user can start a Gideon core with its firmware's defaults, and those become its settings.
- **P5 Cost.** The start of a core that is no Gideon firmware, after one that is not either, costs nothing.

## §2 Scenarios

| # | Solves | Scenario | Proof |
|---|---|---|---|
| S1 | P1 | 1.2.1 ran (a setting changed in its menu); the next start of any core writes the 24 config sectors as 1.2.1's settings file before that core starts | host unit (flash model): the file equals the sectors; board: the file exists after the next start, its size 98,304 bytes |
| S2 | P2 | 3.15 starts after 1.2.1, with a settings file of its own: the host first saves 1.2.1's store (S1), then writes 3.15's file into the sectors; 3.15 shows its own settings, then 1.2.1 again shows the setting changed in S1 | host unit; board: Alex switches 1.2.1 -> 3.15 -> 1.2.1 and sees each one's setting |
| S3 | P3 | 4.0 starts for the first time (no file): the host writes nothing into the sectors; 4.0 reads what is there; the next start saves 4.0's store as its file | host unit |
| S4 | P4 | RIGHT on a Gideon core's entry, "Start with default settings": the host saves the last core's store (D1), erases the 24 sectors instead of restoring this core's file, and starts it; the firmware shows its defaults; the next switch saves them as the core's file | host unit; menu simulator picture of the overlay row; board: the firmware shows its defaults, then keeps them after a switch |
| S5 | P5 | A start where neither the last core nor the new one is a Gideon firmware reads and writes no config sector | host unit (flash model: no access) |
| S6 | P1, P2 | Power is cut while the host writes the sectors or the file: the next start finds the old file whole (written to a temporary name, then renamed) and the store is written again from it | host unit (an interrupted write in the model) |

## §3 Decisions

- **D1 (Alex, 2026-12-13): a settings seesaw, one start behind.** When a core starts, the host looks at the core started last. If that was a Gideon firmware, it
  saves the config sectors as that core's settings file (the firmware may have changed them while it ran; the host can only act at the next start). Then, if
  the new core is a Gideon firmware with a settings file, the host writes the file into the sectors before it starts it. A core is a Gideon firmware when the host
  starts it by the legacy start of a stock `.cor` (T112/T115); no core name is in code (T192 D24). D4 adds the `.cfw`/`.ue2` starts.
- **D2 (Alex, 2026-12-13, translated: "At the first start what is in there is read"):** a Gideon firmware without a settings file gets nothing written: it reads
  the store as it is (the settings of the Gideon firmware that ran last, or what was there at installation). From its next switch on it has a file of its own.
- **D3 (Alex, 2026-12-13, translated: "An option on the core to reset the settings would be good too"; then: "We could do that with RIGHT -> Start default
  settings. And then it simply saves them away and that is that"):** the boot menu's config overlay of a Gideon core's entry (RIGHT) gets "Start with default
  settings", beside "Boot safe graphics mode" (T224); the row is shown only for a Gideon core. It starts the core with the config sectors erased (after D1's save
  of the core that ran last, without the restore of this core's file), so the firmware starts with its own defaults. The seesaw saves that store as the core's
  file at the next switch (D1): that is the reset. No file is deleted.
- **D4 (Alex, 2026-12-13, translated: "Do we remember the ue2/cfw cores as last core too? Then we treat them the same."):** a `.cfw`/`.ue2` start of a stock
  firmware takes part in the seesaw exactly like a stock `.cor` (D1-D3): its store is saved at the next start as its own settings file, its file is written back
  before its start, and RIGHT > "Start with default settings" applies where the boot menu shows such an entry. Every start that writes the store takes part
  (`cfw_vendor`: a stock `.cor` and every `.cfw`/`.ue2`). The seesaw's own record (`/Flash/trx/seesaw.state`) notes every start, not only menu entries.
  File name corrected by the coordinator, 2026-12-13: `<name>.<ext>.settings.bin`, so a `.cfw` and a `.ue2` of the same name keep two files (5.5 point 4).
- Where the file lives: in the core's folder (T240), `settings/flash_config.bin`; a `.cfw`/`.ue2` has no core folder, so its file lies beside it (D4):
  `<dir>/<name>.<ext>` -> `<dir>/<name>.<ext>.settings.bin` (e.g. `c64u-1.2.1.ue2.settings.bin`). Written to a temporary name and renamed (S6).

## §4 Out

- Our own cores, trx64u and trx64uk: they keep their settings in files already (trx64u `/flash/trx64u/c64.cfg`).
- The flash drive `/Flash` (0x400000-0xFE7FFF): files a firmware writes there are not saved per version.

## §5 While building

### 5.1 What is built (2026-12-13)
- **The record of the core started last.** boot.state's `last=` names menu entries only (`bootcfg_set_last` refuses any other path): a stock `.cor` started from the
  File Browser would leave it on the core before, and the next start would save the store as the wrong core's file. The seesaw keeps its own record,
  `/Flash/trx/seesaw.state` (`last=<path of the .cor>\n`), moved at every start (menu, File Browser, direct boot, network request: all go through
  `hc_start_sequence`). A record a cut left short, or one that names no `.cor`/`.cfw`/`.ue2`, is none.
- **What is a stock firmware (D1, D4).** `cfw_vendor(plan.info)` after `legacy_stage`: a large `.cor` whose manifest says origin foreign or backup, and every
  `.cfw`/`.ue2` (D4; built first without them, by D1's words "a stock `.cor`"); our large cores (origin trx) are none. A `.txp` start of a stock `.cor` is that
  `.cor` (same folder, same file).
- **Code.** `host/app/lib/cfgseesaw.{h,cc}` (pure, over the `Flash` class and a `FoFs`), `cfgseesaw_board.cc` (`get_flash()`, `hostfs_fo()`, the medium wait, the console and
  start log line with the time), `flashfw.cc` `fw_read_config` / `fw_write_config` (sector by sector: a sector that holds the bytes already is not touched, a blank one is not erased, blank pages
  are not programmed, every page read back). `host_core.cc`: `HcPlatform::seesaw`, called after the last point to stop (the abort key) and before the start file, the
  boot.state record, the one-shot record and the power cycle (a large core) or before the boot.state record and the jump (a DFX core); a refusal starts nothing and
  says why. `hostui.cc`: the board's platform gets `cs_board_switch` (the render bench and the menu simulator none). The overlay (`host_core_cfgov.cc`): the row
  "Start with default settings" is the last row of a stock firmware: after "Boot safe graphics mode" for a stock `.cor` (its manifest is read when the overlay
  opens), after the patches for a `.cfw`/`.ue2` (it has no safe row, T271; D4); RETURN on it is a plain start with `hc_start_defaults_set` (one-shot, like the safe
  row; Last records the entry's auto config, as for the safe row).
- **Order of one start (S6).** 1) the record is read; neither a record nor a stock firmware now: nothing else (S5). 2) The recorded firmware file is looked at;
  gone (deleted, moved, its medium missing): nothing is saved and no folder is made. Else the store is read; when the last core's file holds it already nothing is
  written, else its file is written to `settings/flash_config.tmp` (`<name>.<ext>.settings.tmp` beside a `.cfw`/`.ue2`), read back, the old file removed, the new one renamed (a cut
  leaves the old file whole or the new one; `cs_load` gives a whole temporary file beside a missing file its name). 3) Not a stock firmware now: the record is removed
  once the store is saved or the recorded file is gone (unsaved, it stays and the next start tries again; nothing but a stock firmware writes the store, D4). 4) A
  stock firmware: a record that names another core is removed first, also when no sector is written (left standing it would save this core's session as that core's
  file); a record that cannot be removed refuses the start. 5) The store must become erased (D3), its file (it has one and is not the core that ran last), or stay
  (D2; or the same core again). Only when that changes a byte: the record of the same core (D3) is removed first, then the sectors are written. 6) The record names
  the new core (there is none at this point: only a write).
- **Failures.** The last core's store cannot be saved (the card is read-only, a write fails): its file stays as it was, the start goes on (a stock firmware now
  then replaces that session's changes). Its firmware file is not there after the medium wait (5.4 point 4), or a key ended the wait (5.5 point 1): nothing is saved, its record goes, the console and the
  start log say "its last session was not saved". A record of another core cannot be removed at the start of a stock firmware, the record cannot be removed before the
  sectors are written, or the sectors cannot be written: the start is refused ("the firmware's settings could not be put in place (...); nothing was started"),
  because a record left standing would save this store as the wrong core's file, or a mix as a core's file. The record cannot be written at the end: the start goes
  on with no record (the next start saves nothing; no file is harmed). A path of 200 characters or more is not recorded (`CS_PATH_MAX`).
- **T152.** The lock protects 0x000000-0x3FFFFF only (`flashlock.h`, BP 101 TB 1); the config sectors are above it, so they stay writable after a lock from an
  earlier start (it holds until the power is removed). The host's flash gate passes them (`ultimate_sys.vhd` `g_low_limit => 0`).
- **Manual.** 4.11.6 (new): the copy per stock firmware (in the core folder of a `.cor`, beside a `.cfw`/`.ue2`), the start panel's line and the row; 4.11.5 now
  says a firmware file (`.cfw`, `.ue2`) has no safe row (the code shows it for every `.cor`, `host_core_cfgov.cc` `o.fw = cfw_is_name(...)`) and no longer calls the
  safe row the last one; 8.7.4: a firmware file owns its settings file beside it (Cores and ROMs never lists it as belonging to no core, `coremaint.cc`).
- **The host never writes the config sectors itself.** Its settings stores have a backend (T163, `components/config.h`): the flash pages are only read once, to take a
  store over into host.cfg.

### 5.2 Time and place in the start
- Where: after the last point to stop, before the power cycle (`legacy_fast_oneshot`). T290's deadline is counted from the power-on that cycle makes (stock
  configured 1.154 s after it, T290 5.11); the seesaw runs before the cycle is asked for, so it does not move that deadline. It lengthens the time the start panel
  shows its last step; when a record or a stock firmware is involved, the panel's line says "Saving the firmware settings..." (5.4 point 7: no new step, no bar of its
  own; the start panel's steps and the call sequences in `test_hostcore` stay as they are); while it waits for the medium of the recorded firmware file, "Waiting
  for <medium> to save the firmware settings..." (5.5 point 1).
- How long, estimated (board measurement open): the flash drive took 20,938 ms and 16,289 ms for the 2.19 MB bitstream file (T297 5, starts #616 and #621): 30-39 ms per
  4 KiB sector with erase and program. A switch that writes all 24 sectors: about 0.7-0.95 s; a firmware's store fills 16 of 24 (`docs/c64u-flash-layout.md`), and
  blank sectors and pages and equal sectors are skipped. Around it: the store read (96 KiB), the file read or write on the card with its read-back, and two small writes
  of the record in the flash drive (about 0.1 s each). Estimate per start: a stock firmware after another one about 1-1.5 s; a DFX core after a stock firmware about
  0.2-0.4 s; the same stock firmware again with nothing changed about 0.1-0.2 s (store and file read, compared); no stock firmware before or now: one read of a small file.
  Every start that touches the store writes the line `settings seesaw: N erases, N pages, N ms, medium wait N ms; store: ...; last: ...; ...` to the console and to
  the start log (`startlog.txt`, written before the power cycle of a large core): the board step reads the real time there (the figures first, 5.5 point 3).

### 5.3 Proofs
| # | Proof | Result |
|---|---|---|
| S1 | `test_cfgseesaw` (run_cfgseesaw.sh, flash and RAM disk models) | PASS: the file equals the 24 sectors (98,304 bytes), the sectors only read, the record gone; a `.cfw`'s file beside it (D4). Board: open |
| S2 | `test_cfgseesaw` | PASS: 1.2.1 -> 3.15 -> 1.2.1 and 1.2.1 -> `.cfw` -> 1.2.1, each switch saves the last store first and writes the new file; the same core again writes no sector; the flash below 0xFE8000 (a canary) unchanged; a `.ue2` and a `.cfw` of the same name keep two files (5.5 point 4). Board: open (Alex) |
| S3 | `test_cfgseesaw` | PASS: a `.cor` and a `.ue2` without a file: no erase, no program; the next start saves its store |
| S4 | `test_cfgseesaw` (a `.cor` and a `.cfw`, the canary unchanged), `test_cfgov` (the row: shown for origin backup and foreign and for a `.cfw`/`.ue2`, not for an own large core or a DFX core; no config; run bare it fails and says why), `test_txp_host` (a `.ue2` with patches: the row after them), `test_hostcore` (the flag reaches the seesaw once, before the one-shot record; a `.cfw`/`.ue2` start is a stock firmware); menu simulator pictures (tree `_t304` of `mktree.py`) at 480p, 720p, 1080p; UX review | PASS (units); UX review PASS (2026-12-13, ux-specialist; its finding, the silent panel during the seesaw, fixed in 5.4 point 7); 480p pictures of a stock `.cor` with 7 configs and the defaults row selected (the window scrolls to it, R1) and of a `.ue2` (its first row selected, 5.5 point 6). The `.ue2` overlay picture and the `CS_SAY` line came after the UX review, so did the wait line and the wording of 5.5 point 6: no re-review yet. Board: open (Alex) |
| S5 | `test_cfgseesaw` | PASS: 0 flash reads, 0 erases, 0 programs, 0 file writes |
| S6 | `test_cfgseesaw`: the power cut at every operation of a switch `.cor` -> `.cor` (306 cuts), `.cor` -> `.cfw` (306) and back (304), of a restore alone (275), of the same firmware with default settings (50); a record of another core that cannot be removed refuses the start (no file, or a file that holds the store); the canary unchanged after every cut; controls `cs_record_kept`, `cs_record_stays`, `cs_old_file_first` go red | PASS (7,560 checks with 5.5; 7.9 s with the controls) |

### 5.4 Review fixes (2026-12-13)
1. `test_legacystamp` (T297 D8: no vendor gate in the start sequence) failed on the seesaw's `cfw_vendor(plan.info)`: it now checks the way to the one-shot record and the
   power cycle (`if (!plan.app_sd)` to its `else`) and allows the one vendor test, the seesaw call, before it (coordinator, 2026-12-13, review).
2. S6 hole: a stock firmware after another where no sector is written (no file, D2; or its file holds the store) changed the record only at the end; a removal that
   failed left it naming the other core, so this core's session was later saved as the other's file. A record of another core is now removed before the write
   decision, and a removal that fails refuses the start; the last record save only writes (coordinator, 2026-12-13, review).
3. A start that writes the store without taking part (`.cfw`/`.ue2`): the coordinator asked for a rule that drops the record at such a start; Alex decided D4 instead
   (the `.cfw`/`.ue2` starts take part like a stock `.cor`), so every start that writes the store takes part (`cfw_vendor`) and the `!gideon` branch now holds only
   starts that do not write it; its comment says so (coordinator, 2026-12-13, review; D4).
4. A failed save at power-on: the record's firmware file may be on a medium that is not mounted yet. `cfgseesaw_board.cc` waits for it with `directboot_look` (its limit
   `DB_MEDIUM_WAIT_MS` = hostui.cc's BOOT_WAIT_MS, its grace `DB_GRACE_MS`), the limit counted from the power-on, so a start from the menu later does not wait for a
   medium that was taken out; still missing: the start goes on and the start log says "its last session was not saved" (coordinator, 2026-12-13, review).
5. Manual 4.11.5 no longer calls `Boot safe graphics mode` the last row (coordinator, 2026-12-13, review).
6. `test_cfgseesaw` fills the flash below `FW_CONFIG_ADDR` with a canary and compares it after S2, S4 and every S6 cut (coordinator, 2026-12-13, review).
7. UX review finding: the start panel said nothing while the seesaw ran. `cs_board_switch` sends one line through the start's `progress` ("Saving the firmware
   settings...", `CS_SAY`; one text for save, restore and the default start) once a record or a stock firmware is involved, so a start with neither shows nothing new;
   `hostui.cc` `progress()` draws a new line after the hand-over step at once (the draw gate held it back for 500 ms, and nothing follows it). No new step, no bar.
   480p picture of a stock `.cor` with 7 configs, the defaults row selected (coordinator, 2026-12-13, review).
8. Nits (coordinator, 2026-12-13, review): (a) the seesaw line goes into the start log too (`startrec_event`); (b) `cs_rec_save` refuses a path of `CS_PATH_MAX`
   characters or more, after the old record is removed; (c) `guard_wait_idle()` only when a record or a stock firmware is involved; (d) a lock that refuses the first
   erase of the config sectors says "switch the power off and on, then start the core again" (`fw_write_config`), not the update's words; (e) the save looks at the
   recorded firmware file first: gone, no folder is made and the record goes; (f) `test_cfgov` run without the scratch folder fails with a message instead of skipping
   the S4 rows.
9. D4 (Alex, 2026-12-13): the `.cfw`/`.ue2` starts take part (`cfw_vendor(plan.info)`, `host_core.cc`); their file is `<dir>/<name>.settings.bin` (`cs_file_path`), the
   record takes `.cfw`/`.ue2`; RIGHT opens the overlay on every firmware file (it opened only when a patch fit, `host_core_ui.cc`), its last row is "Start with default
   settings" (after its patches; no safe row); the Cores and ROMs page counts `<name>.settings.bin` / `.settings.tmp` beside a firmware file as its own
   (`coremaint.cc`, `test_coremaint`), so "delete files that belong to no core" never takes it. `test_cfgseesaw` -O1 (100 s to 1.4 s per run).

### 5.5 Second review (coordinator, 2026-12-13, second review)
1. The power-on medium wait can be stopped and says what it waits for. `cfgseesaw_board.cc` gives `DbEnv.ctx` a `CsWait` (`rec`, `say`, `ctx`): `env_key` returns
   `say(STEP_JUMP, 0, <line>, ctx) != 0` (RUN/STOP or ESC on the start panel, C= or fire in a direct start); `env_waiting(on)` sends "Waiting for <medium> to save
   the firmware settings..." (the path's first part, as `directboot` names the medium), `off` sends `CS_SAY` again. The key poll sends the line that stands, not
   always `CS_SAY`: that would take the wait's line down one poll (50 ms) after it went up. A wait a key ended leaves the file missing, so `cs_switch` finds it gone:
   the record goes, the console and start log say the last session was not saved ("ended by a key"; "ended by RUN/STOP or ESC" since 5.5 item 8). A direct start shows no line (its progress ignores the text).
   No unit: no host build compiles `cfgseesaw_board.cc` (no test seam); it was checked with `-fsyntax-only` over the render stubs, the loop itself is
   `test_directboot`'s (coordinator, 2026-12-13, second review).
2. `hostui.cc` `progress()`: the comment says "while the settings seesaw runs" (coordinator, 2026-12-13, second review).
3. The seesaw's line puts the figures and the outcome before the paths (`settings seesaw: N erases, N pages, N ms, medium wait N ms; store: ...; last: ...;
   <kind> <path>`; the "gone" line too), its buffer is 480: `startrec_event` keeps the first 199 characters of a line, so the board step always finds the numbers in
   `startlog.txt` (coordinator, 2026-12-13, second review).
4. D4's file name: `<dir>/<name>.<ext>.settings.bin` (e.g. `c64u-1.2.1.ue2.settings.bin`), so `x.cfw` and `x.ue2` in one folder keep two files (`cfgseesaw.cc`
   `place`; `coremaint.cc` counts `<file>.settings.bin` / `.settings.tmp` beside its firmware file as its own; `test_cfgseesaw`, `test_coremaint`; manual 4.11.6,
   8.7.4) (coordinator, 2026-12-13, second review).
5. Comments: `cfw.h` (`cfw_vendor`: every `.cfw` and every `.ue2`, `!from_cor`; `cfw_is_name` takes `.ue2` too), `directboot.h` `key_held`, `cfgseesaw.h`
   `cs_board_switch`; the direct start's missing panel is said where the wait is (coordinator, 2026-12-13, second review).
6. A firmware file in the boot menu's config overlay (coordinator decision, R6): the sub line "Firmware file: no configs" (was "No configs yet"; "Firmware file" since item 8), the first row
   "Start with its settings" (was "No config"; DEL on it says "\"Start with its settings\" is not a config."), with a note; the overlay opens on that row, so the note
   shows at once (`row_note()` in `hc_cfgov_open`). The note decided, "The firmware starts with the settings it had when it last ran (the first time: those in the
   flash).", has 99 characters; the note line holds about 80 (the menu simulator cut it with "..." at 480p and at 1080p), so the row's note reads "The settings it
   had when it last ran (the first time: those in the flash)." (74 characters; the row itself says "Start with") - open: the coordinator's OK for this text.
   `test_cfgov`, `test_txp_host`; manual 4.11.2; the 480p picture of the `.ue2` (coordinator, 2026-12-13, second review).
7. 5.3 says that the `.ue2` overlay picture and the `CS_SAY` line came after the UX review (no re-review yet) (coordinator, 2026-12-13, second review).
8. **UX re-review of item 7 (ux-specialist, 2026-12-14): PASS for the `.ue2` overlay (the four 480p pictures of 5.3, R1, R2, R5, R10, R11), PASS with
   wording for the wait line. Claude decision, Alex reviews (Alex's night go of 2026-12-14 for 0.3.3, small UX questions by the reviewer's proposal):**
   - The wait line names the key: "Waiting for <medium> to save the firmware settings - RUN/STOP skips" (`cfgseesaw_board.cc`, `cfgseesaw.h`); a medium name of
     more than 12 characters keeps the short line, because the start panel's line holds 71. It names RUN/STOP only (the C64 key; ESC works too, as manual 4.11.6
     says). Reviewer's open question for Alex: "RUN/STOP" alone or "RUN/STOP or ESC".
   - The console and start log say " (ended by RUN/STOP or ESC)" instead of " (ended by a key)".
   - The firmware file's sub line in the config overlay is "Firmware file" (was "Firmware file: no configs": it named a lack; item 6). `test_cfgov` (93 checks,
     0 failed), manual 4.11.2 and 4.11.6.
   - Not seen in a picture: the wait line on the start panel (no emulator path waits for a medium); not checked: 1080p and the longest file name of the overlay.
- **Branch run 49158827739 red (coordinator, 2026-12-13):** `tests/hostapp/test_hostui_start.cc:71` (T297 S6) read from `hostui.cc` that `progress()` asks for no
  forced draw; T304's one forced draw (a new line after the hand-over step, §5.4 item 3) broke that source check. The check now names exactly that one forced draw and
  still refuses a forced draw per step change. `tests/hostapp/run.sh` (fast tier) passes as a whole on the Mac.
- **Board 2026-12-14 (integration 5676aac8 package, Alex, Board Test page):** S1, S2 and S4 PASS. S1's file: `/SD/cores/update_1.2.1/settings/flash_config.bin`,
  98,304 bytes (the boot menu's "Commodore 1.2.1" is `update_1.2.1.cor`); 3.15's `/SD/cores/gideon-3.15-20261124/settings/flash_config.bin`, 98,304 bytes
  (read over FTP). S2: Alex switched 1.2.1 -> 3.15 -> 1.2.1 -> 3.15, each showed its own setting (Alex: "the thing with the settings for the original
  firmware is a blast", translated). S4: "Start with default settings" on 1.2.1 showed the defaults and kept them after a switch.

