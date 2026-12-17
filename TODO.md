# TODO — TRX64U MultiCore

The one list of the multi-core line: one host (layer 1), n swappable cores (layer 2) on the C64U / U64 Elite II.
IDs never change; Alex sets the order and drops items, Claude changes the status.

**How this file is kept:** a row is ID, milestone, status, short title, one line "Open" (what is still missing, at most
120 characters, equal to the "Open (one line ...)" line of its detail file; `tools/check_todo.py` checks both) and a
link. No histories, CI numbers or decision texts in a row: results go to the detail file (spec or `docs/todo/<ID>.md`,
dated entries, newest first), decisions to [docs/adr/](docs/adr/README.md).

Status: 🔨 in progress · ⏭ next · ⏸ later · 📅 planned · ✅ done · ✖ dropped or merged · ❌ won't do

**Milestones** ([ADR-0003](docs/adr/0003-milestones-m1-m2-m3.md)): the multi-core work is M3 (Alex, 2026-10-13). Rows
marked 1 or 2 came over from TRX64-Ultimate with the decoupling (own UI, own API; Alex, 2026-10-16) and keep their
number. The drop-in line stays in `TREX/TRX64-Ultimate`.

**Board:** no open board list (closed 2026-11-18: a board list carries only what is new since the last board session, Alex); the old lists are in docs/archive/board-tests/. Older overview paragraphs:
[docs/todo/overview-history.md](docs/todo/overview-history.md).

## In progress

| ID | M | Status | Task | Open | Details |
|---|---|---|---|---|---|
| T281 | 3 | ✅ | ColecoVision core (#207, #209 from OldMan2525) lives here with its own SDK app: gateware, app, lane, pictures | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T281](docs/specs/done/T281-colecovision-core.md) |
| T256 | 2 | ✅ | Overlay service of the base in the SDK: a library puts pixels over the machine's picture, also while it runs (T239.3 D23) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T256](docs/specs/done/T256-overlay-service.md) |
| T92 | 3 | ✅ | Amstrad/Schneider CPC core from Amstrad_MiSTer in the host/core split (after T91, which builds the shared modules) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T92](docs/todo/T92.md) |
| T97 | 3 | ✅ | Amiga 1200 runs AmigaVision from HDF: 68020, fast RAM, images above 4 GiB | Done (Alex 11-08); RAM line in Home > Status dropped | [T97](docs/todo/T97.md) |
| T104.2 | 2 | ✅ | The generic app boots on the TRX64 Ultimate monolith, then a C64 descriptor and cbm1541 (D10) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T104.2](docs/specs/done/T104.2-generic-app-on-trx64-ultimate.md) |
| T116 | 3 | ✅ | ZX Spectrum Next core: the original FPGA source, RAM on DDR2, SD card served from an image | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T116](docs/todo/T116.md) |
| T119 | 3 | ✅ | VC-20 and ZX draw into a DDR2 frame buffer of the pixel layer, not via the vic_scaler | Done 11-18 (Alex: shipped = done) | [T119](docs/todo/T119.md) |
| T258 | 3 | ✅ | C128: the ROM import takes VICE's ROM set and composes the system image from its parts (#105) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T258](docs/specs/done/T258-c128-rom-vice-parts.md) |
| T259 | 3 | ✅ | Diag core measures the A/V port: channel map, bit order, RGB, SYNCn and FB; tester values as presets (#73) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T259](docs/specs/done/T259-diag-av-port-measured.md) |
| T260 | 3 | ✅ | Diag core reaches every connector pin; a new test is a TOML on the SD, no build; own app, matrix lane (T239.5 D15) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T260](docs/specs/done/T260-diag-all-pins-tests-loaded.md) |
| T261 | 2 | ✅ | Builder serves TRX64-Ultimate too; SDK lane publishes SDK releases; trx64u.cor from their GitHub pre-release | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T261](docs/specs/done/T261-builder-sdk-for-trx64-ultimate.md) |
| T262 | 2 | ✅ | SDK: runtime list rows, choice list, tab visibility, job caption, search providers for libraries; 3 menu defects | Done 11-25 (D5): SDK 0.5.1 published (sdk-0.5.1-40f47ac8); later FW findings = SDK patch release | [T262](docs/specs/done/T262-sdk-library-ui-requests.md) |
| T267 | 2 | ✅ | SDK guide: a developer outside the repository gets from zero to a .cor of their own core, step by step | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T267](docs/specs/done/T267-sdk-guide.md) |
| T268 | 2 | ✅ | C64RE drives trx64u through the base's REST as trx64g: Ultimate routes, uploads, keys, token for libraries (TRX64-Ultimate U24) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T268](docs/specs/done/T268-ultimate-rest-in-the-base.md) |

## Board test required

Built and benched; what is left is a step on the board (Alex, 2026-10-28, translated: "Let's make a section 'Board test required' in the TODO list and collect them there. We can then also hand that to the testers via GitHub."). Open = the board step, nothing else.

| ID | M | Status | Task | Open | Details |
|---|---|---|---|---|---|
| T89 | 3 | ✅ | Apple IIe core from NanoApple2 as a core in the host/core split | Done (Alex 10-30); rest open to contributors | [T89](docs/todo/T89.md) |
| T108 | 3 | ✅ | The Atari 800 XL starts what you give it: a disk, an executable or a cartridge | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T108](docs/specs/done/T108-atari800-media.md) |
| T95 | 3 | ✅ | NES core: NES_MiSTer (GPL v3), cycle accurate, 10 mapper modules | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T95](docs/todo/T95.md) |
| T107 | 1 | ✅ | Every application chooses its own video mode, the host re-asserts its own when a core returns | Done 11-15 (Alex: in builds for weeks) | [T107](docs/todo/T107.md) |
| T104.1 | 2 | ✅ | Contribution model: libraries and apps register ops, state, menus; one service layer | Done 11-18 (Alex: shipped = done) | [T104.1](docs/specs/done/T104.1-contribution-model.md) |
| T104.3 | 2 | ✅ | Applications: ABI 3 svc table, the app runner, declarative UI rendered by the app (Alex 10-26) | Done 11-15 (Alex: in builds for weeks) | [T104.3](docs/specs/done/T104.3-applications.md) |
| T122 | 3 | ✅ | Every core with a drive creates a new, formatted disk image from its menu (D81, Apple II, ADF, ATR, CPC) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T122](docs/specs/done/T122-create-blank-media.md) |
| T128 | 3 | ✅ | A folder on the stick/SD as an Amiga hard disk, instead of an .hdf image | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T128](docs/todo/T128.md) |

## Planned

| ID | M | Status | Task | Open | Details |
|---|---|---|---|---|---|
| T99 | 2 | 📅 | Two SIDs, each with its own of Dag's filter settings (reDIP wrapper with NS=2) | Spec PROPOSED; the engine index is hardwired to 4 SIDs, so two SIDs share one engine | [T99](docs/todo/T99.md) |
| T110 | 3 | 📅 | What we ship is still the T79 debug build: reSID8, UCI, streams, REU, sampler and turbo are all off | bitstream.yml:92-95 decide it for host and cores (jtag_dbg out, was T46); the rebuild moves host_pin | [T110](docs/todo/T110.md) |
| T111 | 3 | ✅ | A host application formats a stick or SD card as exFAT, for images above 4 GiB | Done 11-15 (Alex: in builds for weeks) | [T111](docs/todo/T111.md) |
| T112 | 3 | ✅ | One folder per core (.cor, .cfg, roms/); ROM search starts beside the core | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T112](docs/todo/T112.md) |
| T125 | 3 | 📅 | BBC Micro core | Spec PROPOSED 2026-11-05: BeebFpga/MiSTer core, non-commercial licence; 10 questions open | [T125](docs/todo/T125.md) |
| T165 | 3 | 📅 | Acorn Archimedes core | On the core list (Alex, 2026-10-31); source and licence not chosen, spec not written | [T165](docs/todo/T165.md) |
| T173 | 3 | 📅 | Game Boy / Game Boy Color core | Not in MultiCore (Alex 12-13: never in the core list); lives in Jondalar/TRX64U-MC-GameBoy | [T173](docs/todo/T173.md) |
| T183 | 3 | 📅 | Game Boy Advance core (large core, if it fits the XC7A50T) | Not in MultiCore (Alex 12-13: never in the core list); lives in Jondalar/TRX64U-MC-GameBoy | [T183](docs/todo/T183.md) |
| T184 | 3 | ✅ | WiFi in the host menu and the core apps: FTP over WiFi as over Ethernet (#45) | Done 11-15 (Alex: in builds for weeks) | [T184](docs/todo/T184.md) |
| T185 | 3 | ✅ | C128: start with the standard ROMs or JiffyDOS, chosen in the settings (#46) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T185](docs/specs/done/T185-c128-jiffydos.md) |
| T257 | 3 | ✅ | C128 VDC: the whole frame without interlace (not cut at 200 lines) and a register read-back for the application (#122) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T257](docs/specs/done/T257-c128-vdc-frame-readback.md) |
| T186 | 3 | ✅ | Core app FTP client: passive address of the control peer, no QUIT on a dead link, late 226 read | Done 11-18 (Alex: shipped = done) | [T186](docs/specs/done/T186-ftp-client-fixes.md) |
| T187 | 3 | ✅ | Core app menus: same layout in every core, selection visible, no overlap (board 11-06, UX review) | Done 11-15 (Alex: in builds for weeks) | [T187](docs/specs/done/T187-core-app-ux-rework.md) |
| T188 | 3 | ✅ | Amiga cores: output frame follows the core (#48) | Done (Alex 11-15); merged 11-13 (run 1796 green) | [T188](docs/specs/done/T188-amiga-frame-lock.md) |
| T189 | 3 | ✅ | Host audio: tone preset Flat/Bass/Treble beside the master volume (#49) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T189](docs/specs/done/T189-host-tone-preset.md) |
| T190 | 3 | ✅ | Amiga cores: USB mouse sensitivity and acceleration settings (#51) | Done 11-18 (Alex: shipped = done) | [T190](docs/specs/done/T190-amiga-mouse-settings.md) |
| T191 | 3 | ✅ | Amiga cores: optional battery-backed clock at $DC0000, time from the board (#52) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T191](docs/specs/done/T191-amiga-rtc.md) |
| T192 | 3 | ✅ | Epic: one C++ functional core, many UIs (host + core app): contract, bundles, search, TUI, remote | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T192](docs/specs/done/T192-ui-architecture-epic.md) |
| T192.1 | 3 | ✅ | Shared UI core framework (both apps): state, intents + ids, events, jobs, token, WebSocket | Done 11-15 (Alex: in builds for weeks) | [T192.1](docs/specs/done/T192.1-ui-core-framework.md) |
| T192.2 | 3 | ✅ | Host app on the framework: host_core domain + declarative host menu, 1:1 parity in ue2emu | Done 11-15 (Alex: in builds for weeks) | [T192.2](docs/specs/done/T192.2-host-app-on-core.md) |
| T192.3 | 3 | ✅ | Core app on the framework: MenuCtl leaks out, intents and stable ids | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T192.3](docs/specs/done/T192.3-core-app-on-core.md) |
| T192.4 | 3 | 📝 | Search overlay (C= SPACE) for host and core app: settings, pages, actions | Merged 12-12 (#324), in 0.3.2; board: the chord on both keyboards, no flash on keys | [T192.4](docs/specs/T192.4-search-overlay.md) |
| T192.5 | 3 | 📅 | Text UI for both apps: local on HDMI and remote over ws:// | Spec PROPOSED 11-07 (open questions in §6); after the MVP (D20) | [T192.5](docs/specs/T192.5-text-ui.md) |
| T192.6 | 3 | 📅 | Key/interface bundles (TOML) and safe mode C=+S | Spec PROPOSED 11-07 (open questions in §6); after the MVP (D20) | [T192.6](docs/specs/T192.6-bundles-safe-mode.md) |
| T193 | 3 | 📅 | Further CI simplification: generated run.yml per push, Gitea shows the children as a graph | Spec PROPOSED 11-08 (idea only) | [T193](docs/specs/T193-further-ci-simplification.md) |
| T194 | 2 | ✅ | C128 40 columns through the pixel layer: Integer/Fit/Fill as every core (#63) | In main since 11-09 (4d7c8b30f), #63 done; D12 Auto switch missed PETSCII Robots title (open) | [T194](docs/specs/done/T194-c128-40col-scaling.md) |
| T195 | 2 | ✅ | Board buttons UI_BUTTON[2:0] (header reset as on the U64 Elite) in host and every core | Done 11-15 (Alex: in builds for weeks) | [T195](docs/specs/done/T195-board-buttons.md) |
| T196 | 2 | ✅ | XInput (Xbox) pads on a USB cable, console cores only (#55) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T196](docs/specs/done/T196-xinput-pads.md) |
| T197 | 2 | ✅ | Zip library (miniz) for any app; unzip in host F3 and cores with room | Done 11-15 (Alex: in builds for weeks) | [T197](docs/specs/done/T197-zip-everywhere.md) |
| T198 | 2 | ✅ | Per-core configs: boot menu overlay starts a core with a saved config (#58) | Done 11-15 (Alex: in builds for weeks) | [T198](docs/specs/done/T198-per-core-configs.md) |
| T199 | 2 | ✅ | VC-20: JiffyDOS setting switches KERNAL and 1541 ROM together (#59) | Merged main; S1-S5 tests, S6 board PASS 11-11 | [T199](docs/specs/done/T199-vc20-jiffydos.md) |
| T200 | 2 | 📅 | Network security: token on every changing route, grant, all cores, monitor, update (review) | Spec 11-10 (Alex), step by step | [T200](docs/specs/T200-network-security.md) |
| T201 | 2 | ✅ | Diag core A/V test: test picture, live encoder knobs on HDMI, question sequence finds NTSC/colour settings (#59) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T201](docs/specs/done/T201-diag-av-out.md) |
| T202 | 2 | 📅 | Zip as a folder: browse a .zip in F3, use one entry without unpacking all (#72) | Spec 11-11 (Alex), questions open | [T202](docs/specs/T202-zip-as-folder.md) |
| T203 | 2 | ✅ | Start log file: each host start writes what it saw (keys, cfg, decision) to SD, last 10 (#69) | Merged main; S1-S6 tests, S7 board PASS 11-11 | [T203](docs/specs/done/T203-start-log-file.md) |
| T204 | 3 | 📅 | Core app: Home directory picked with a folder browser (starts at the saved folder, else /) | Spec 11-11 (Alex D1); after the test release (D2) | [T204](docs/specs/T204-home-dir-picker.md) |
| T205 | 2 | ✅ | Core app: settings in one place (F5: core, Video, Audio, Input); F6 goes | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T205](docs/specs/done/T205-core-settings-one-place.md) |
| T206 | 2 | ✅ | Core app: "Run Disk" beside every "Mount Disk" (SCPU, C128, Amiga, PET built; S3 board) | Done 11-18 (Alex: shipped = done) | [T206](docs/specs/done/T206-run-disk-everywhere.md) |
| T207 | 2 | ✅ | Core app: hotkeys learned by pressing the key, not stepped through with LEFT/RIGHT | Done 11-18 (Alex: shipped = done) | [T207](docs/specs/done/T207-hotkey-learn.md) |
| T208 | 2 | ✅ | SCPU: Metal Dust picture faults while scrolling, menu speed (mirror queue / IRQ timing) | Done (Alex 11-15); BA write hold, run 1925 green, board S4 PASS 11-15 | [T208](docs/specs/done/T208-scpu-metal-dust.md) |
| T209 | 2 | ✅ | Host + core app: one line per row (no sublines), closer rows, scroll before the edge, paging keys in the foot | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T209](docs/specs/done/T209-one-line-rows.md) |
| T210 | 2 | ✅ | Core app: splash placed for 480p/720p from the first frame; F8 WiFi real state in every core | Done 11-18 (Alex: shipped = done) | [T210](docs/specs/done/T210-coreapp-modes-wifi.md) |
| T211 | 2 | ✅ | Host UI: own key names, F keys as navigation (no PAGEUP=F1 aliasing) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T211](docs/specs/done/T211-own-key-names.md) |
| T212 | 2 | ✅ | Core app areas: F1 quick actions, F5 machine, F7 app settings (host value as default), status to F8 | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T212](docs/specs/done/T212-core-menu-areas.md) |
| T213 | 2 | 📅 | Epic: bitstream API (a) - API TOML per core, C modules in the service, child spec per core; D24 lint gate built 11-16 | Alex 11-12 | [T213](docs/specs/T213-bitstream-api.md) |
| T214 | 2 | 🔨 | Real datasette in C128, VC-20, C16/Plus4 as on the PET (SCPU out 11-21: T249) | C16 12-05: sim SAVE fine; WRITE was masked (0x11), now driven (D2a); open: #86 tester SAVE on real tape | [T214](docs/specs/T214-real-datasette-commodore-cores.md) |
| T215 | 2 | ✅ | CI keys and the plan hash code only: a comment moves no key and starts no build | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T215](docs/specs/done/T215-ci-hash-code-only.md) |
| T216 | 3 | ✅ | PET: D10-D15 in main; 11-16: 4 KiB char window (Vivado); D16 Reset reloads ROMs: board PASS 11-16; S13 stuck cursor glyph (0,0) fixed | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T216](docs/specs/done/T216-pet-finish.md) |
| T217 | 2 | ✅ | Start a .prg on SCPU and C128: stick + in disk image; SCPU via SRAM window; C128 $0801 = GO64, board step | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T217](docs/specs/done/T217-scpu-mount-run-prg.md) |
| T218 | 3 | ✅ | SNES: DSP-n cartridges (DSP-1/1B, 2, 3, 4) run; firmware from the SD (appended to the .sfc first, else dsp*.bin) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T218](docs/specs/done/T218-snes-dsp-n.md) |
| T219 | 2 | ✅ | RIGHT enters a folder in every file browser, LEFT goes up (#90) | Done 11-15 (Alex: in builds for weeks) | [T219](docs/specs/done/T219-right-enters.md) |
| T220 | 3 | 📅 | Host network chip stale: "no network" while LAN works (#84 comment) | Backlog; read 11-15: 3 s poll, cause open | [T220](docs/specs/T220-net-chip-stale.md) |
| T221 | 2 | ✅ | SemVer for host, host menu, core app, every core; displays: branch SemVer+commit, release SemVer | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T221](docs/specs/done/T221-semver-everywhere.md) |
| T222 | 2 | ✅ | SCPU core: every HDMI row of U16 (576p/720p/1080p 50, 480p/720p/1080p/800x600 60) at Integer/Fit/Fill | Board PASS 11-15 (Alex: everything works); merged to main | [T222](docs/specs/done/T222-scpu-hdmi-modes.md) |
| T223 | 2 | ✅ | Boot menu: 32 entries, only visible rows read, clear full-menu message; large cores take configs (D4) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T223](docs/specs/done/T223-boot-menu-32.md) |
| T225 | 2 | ✅ | Amiga: USB pad on game port 2 (1-/2-button, CD32), mapping dialog, saved per pad ID | Done 11-15, board amiga1200 (Alex) | [T225](docs/specs/done/T225-amiga-usb-pad-port2.md) |
| T226 | 2 | ✅ | Core app: "Loading cartridge" note; pad mapping on the Input tab, not Actions F7 | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T226](docs/specs/done/T226-coreapp-board-ux-1115.md) |
| T228 | 2 | ✅ | trx64u on the generic core menu; t228-int: R20-R26 merged (TRX64-Ultimate scope; out: Telnet, tape, UCI HTTP, .g71/.d71, WiFi edits), own app image (R25), R27; merged to main 11-18 (reviews, tests green); release 0.2.0, board ok 11-18 (Alex); after 0.2.0: menu speed | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T228](docs/specs/done/T228-trx64u-generic-menu.md) |
| T229 | 2 | ✅ | Boot menu: row data cached like the picture, stat-only check in the background, keys win | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T229](docs/specs/done/T229-boot-menu-data-cache.md) |
| T230 | 2 | ✅ | TRX64 FW version in the menu; trx64u starts with config, media, autostart (FW contract) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T230](docs/specs/done/T230-trx64-fw-version-and-start.md) |
| T231 | 3 | 📝 | Diag core: a cursor move redraws only what changed, not the whole screen | PROPOSED 11-16 (Alex, board test); with or after the app rework (T213) | [T231](docs/specs/T231-diag-redraw.md) |
| T232 | 1 | ✅ | Pad/joystick keys: A-Z plus learn by key press (GitHub #80) | Done 11-20: closed by Alex (#80); in main since 11-18, ships with the next release; USB keyboard learn: T237 | [T232](docs/specs/done/T232-padkeys-letters-learn.md) |
| T233 | 3 | ✅ | CPC floppy controller repair: RQM never waits for a scan, bounded waits, one owner of drive state | Board PASS 11-18 (Alex); merged into main (e6f960c1f) | [T233](docs/specs/done/T233-cpc-fdc-repair.md) |
| T234 | 2 | ✅ | Amiga frame follow (T188) as a setting, default Off = standard HDMI rows (Worms DC, 1080p50 reports) | Board PASS 11-18 (Alex: S4, S5, A500); merged into main (1b8f69485) | [T234](docs/specs/done/T234-amiga-frame-follow-switch.md) |
| T235 | 2 | ✅ | Picture list always offers 50 Hz and 60 Hz per resolution; EDID modes marked (T187 D5 changed) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T235](docs/specs/done/T235-picture-always-50-60.md) |
| T236 | 2 | ✅ | Native menu simulator (Mac): real coreapp UI with board stubs, live keys, menu TOML reloaded at run time | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T236](docs/specs/done/T236-menu-simulator.md) |
| T237 | 2 | 📝 | Core app: a key pressed on a USB keyboard is learned (hotkeys T207, pad keys T232) | PROPOSED 11-18 (T232 review; Alex: "B") | [T237](docs/specs/T237-usb-key-learn.md) |
| T238 | 2 | ✅ | GitHub: experimental cores get their own issue form; issue forms fit the released packages | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T238](docs/specs/done/T238-experimental-core-issues.md) |
| T239 | 2 | 📝 | Epic: this repo delivers host + app + SDK; cores built outside; a registry for host and cores | A done 11-22; B done 12-10 (.3 .5 .6); D (.2) parked; C (.4) designed 12-10, children .4.1-.4.5 proposed | [T239](docs/specs/T239-host-app-sdk-cores-outside.md) |
| T239.1 | 2 | ✅ | GitHub is the development home (A): PRs and CI there, private material in a Gitea side repo | Done 11-22 (D50): release 0.2.1 from GitHub; S2 S3 S7 S11 S16, scratch layout wait for external code | [T239.1](docs/specs/done/T239.1-github-home.md) |
| T239.2 | 2 | ⏸ | Platform checkpoint (D): each host gateware release publishes static checkpoint + core template | Parked 11-27 (Alex): no DFX core is built outside yet; decided 11-19 (D1-D5), not built | [T239.2](docs/specs/T239.2-platform-checkpoint.md) |
| T53 | 2 | 📅 | 100T (XC7A100T machines at users): universal packages 50T+100T | Lifted 11-20 (Alex); emu builds 100T (S46/S47); structures once a 100T bitstream can be tested | [T53](docs/specs/T53-ue2-build.md) |
| T239.3 | 2 | ✅ | App core with an API for sub-apps and libraries (B); trx64u as library; the app SDK | Done 12-10: shipped in 0.3.0, in use; S9 -> T291; S15, S19 dropped (Alex) | [T239.3](docs/specs/done/T239.3-app-core-sdk.md) |
| T239.4 | 2 | 📝 | Registry (C): the host menu installs cores and host updates over HTTPS; TRNG in the host gateware | Design decided (D1-D20); org trx64-mc 12-14, registry + example moved; publisher app; host client not built | [T239.4](docs/specs/T239.4-registry-tls.md) |
| T239.4.1 | 2 | 📝 | Registry repo trx64-mc/registry: TOML entries, index per FPGA part by CI, PR checks, two ways to publish | Repo on GitHub 12-12; CI S3 S8 S9 S12 proven; open: org move (T239.4 D19), D5, copies from T239.4.4 | [T239.4.1](docs/specs/T239.4.1-registry-repo.md) |
| T239.4.2 | 2 | 📝 | Host menu registry client: TLS, NTP once, TRNG, sources, list per part, D / R / I, update, remove, host updates | PROPOSED 12-10 (Alex): D1-D8 D16 D18 apply; TRNG in the host gateware (T284); questions open; not built | [T239.4.2](docs/specs/T239.4.2-host-client.md) |
| T239.4.3 | 2 | 📝 | Install hooks: pre/post TOML in the .cor, fixed command list inside the core folder, ROM step (search first) | PROPOSED 12-10 (Alex): D10-D12 D15 D18 apply; record and trigger proposed; questions open; not built | [T239.4.3](docs/specs/T239.4.3-install-hooks.md) |
| T239.4.4 | 2 | 📝 | .cor reader skips unknown records (hooks); host takes its FPGA part from caps bits 29:28; 100T .cor | P1-P3 built, tests green; board steps S4, S8 pending; P4 waits for a 100T board | [T239.4.4](docs/specs/T239.4.4-cor-reader-and-part.md) |
| T239.4.5 | 2 | 🔨 | A core repo's release workflow writes the registry entry, signs it (SSH) and opens the PR (#345) | In 0.3.3: S1-S7, S9 proven (registry #12-#14 merged); S8 waits for an outside maintainer (#371) | [T239.4.5](docs/specs/T239.4.5-publish-from-core-repo.md) |
| T239.5 | 2 | ✅ | The matrix pipeline per core (the only one since D22): SDK part + lanes of the moved cores, tests from TOML A/B | Done 11-28 (D27): main-3624ec20 green, all 17 cores own app and lane; leftovers to T239.3 | [T239.5](docs/specs/done/T239.5-core-pipeline.md) |
| T239.6 | 2 | 🔨 | Host app built from the SDK like every core app; its own code = libraries of the host core (T239.3 D6) | 25 screens on SDK blocks, A/B = golden f705946fd; D20: host links the run's SDK; overlay title fixed; open: board test | [T239.6](docs/specs/T239.6-host-on-sdk.md) |
| T213.3 | 2 | ✅ | Amiga 1200 runs its own app from the SDK and goes through the matrix, lint to delivery (T239.3 D3) | Done 11-27: S1-S8 (board 11-25); A500 moved, #125 fix runs (Alex: "A500 läuft") | [T213.3](docs/specs/done/T213.3-a1200-own-app.md) |
| T240 | 1 | ✅ | Installer: every core found into the boot menu (up to 32, #107) and each core's folder with roms/ | Done 11-20: S1-S4 in ue2emu (S4 without board, Alex); ships in 0.2.1 | [T240](docs/specs/done/T240-installer-all-cores-and-folders.md) |
| T241 | 2 | ✅ | SCPU: SuperCPU releases show wrong graphics (Boom intro, #108): find where SRAM and C64 RAM part | Done 12-12: D6 fixes merged (#329), sim proof; board Metal Dust, Boom OK; suite lost, no board scpu5/scpu6 | [T241](docs/specs/done/T241-scpu-repack-graphics.md) |
| T242 | 1 | ✅ | P7 keyboard dead in host and core apps (#111): no app hands the I2C bus back to the scanner | Done 11-20: board S1-S5 PASS (package A, C64 keyboard on P7) |
| T243 | 1 | ✅ | ROM wait screen: RUN/STOP and ESC take the way back to the host (#106) | Done 11-20: units S1-S4, ue2emu S5-S6 (S6 without board, Alex) | [T243](docs/specs/done/T243-rom-wait-run-stop.md) |
| T244 | 1 | ✅ | A long status line or message stays on the screen (#109) | Done 11-20: menusim S1-S4, render tests (CI 748d1d75), ue2emu 480p/720p/1080p; UX PASS, 2 low findings (§5) | [T244](docs/specs/done/T244-message-pane-fits.md) |
| T245 | 1 | 📝 | Both update paths as BDD features in ue2emu: updater from stock firmware, host .txu, T152 lock | PROPOSED 11-20 (Alex); questions Q1-Q5 open | [T245](docs/specs/T245-update-paths-bdd.md) |
| T246 | 1 | 📝 | The lint checks what a push changed: structure on a branch, fit on integration, all before main | PROPOSED 11-20 (Alex); questions Q1-Q3 open | [T246](docs/specs/T246-lint-by-change.md) |
| T247 | 2 | 📝 | Every ue2emu test is a Gherkin scenario, readable for contributors, run and required on every PR | PROPOSED 11-20 (Alex), after T239; questions Q1-Q4 open | [T247](docs/specs/T247-emu-tests-as-scenarios.md) |
| T248 | 2 | ⏸ | c64scpu: class table in LUTs, decimal adder with a carry select, so the path into the 65C816 is shorter | Parked since 11-21: S4 timing FAIL (+0.648 ns of +3); the next step needs Alex | [T248](docs/specs/T248-scpu-path-depth.md) |
| T249 | 2 | ✅ | c64scpu: no datasette (no TAPE define, no Datasette port setting) | Done 11-22: S1, S2 PASS, S3 by reading; on integration with #129 (d68f4b3a), ships in 0.2.1 | [T249](docs/specs/done/T249-scpu-no-datasette.md) |
| T250 | 2 | ✅ | c64scpu: Ethernet and memory access over REST (tests run without a person at the screen) | Done 11-22: S1-S4 PASS; on integration with #129 (d68f4b3a), ships in 0.2.1 | [T250](docs/specs/done/T250-scpu-net-mem.md) |
| T251 | 1 | ✅ | Core app texts show their numbers on the board: no printf length modifier (#121 "%llu" file size) | Done 11-22: S1, S2 PASS; on integration with #129 (d68f4b3a), ships in 0.2.1 | [T251](docs/specs/done/T251-printf-no-length-modifiers.md) |
| T253 | 2 | ✅ | P7 keyboard scan on the keyboard's I2C bus only (no scan on HDMI: the picture dropouts); apps start it as PR #112 | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T253](docs/specs/done/T253-scanner-keyboard-bus.md) |
| T254 | 1 | ✅ | Foreign firmware shows its own name and version ("Gideon 3.15", "Commodore 1.2.1"), not its bitstream's date | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T254](docs/specs/done/T254-fw-self-name.md) |
| T263 | 3 | 📝 | C64-vicx: the trx64 C64 without ring and monitor, plus the VIC-X graphics and memory extension, own app | PROPOSED 11-26, spec only (D7); D1-D8 decided (trx64 w/o ring, 50T+100T, large, VRAM DDR2); Q12 name open | [T263](docs/specs/T263-c64-vicx-core.md) |
| T264 | 2 | ✅ | Each core lane checks in seconds that TOML A names the registers the RTL decodes; own cores generate addresses | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T264](docs/specs/done/T264-toml-a-list-check.md) |
| T265 | 2 | ✅ | Host boots only its own app (boot ROM guard + recovery), RGB out, built in the matrix host lane | Done 12-04: S1, S7-S11 proven (S7 = T259 board 11-29); S2-S6 board steps dropped (Alex) | [T265](docs/specs/done/T265-host-update-app-guard.md) |
| T266 | 3 | ✅ | Every core's Home directory is chosen with a folder picker, as a medium is mounted (QoL) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T266](docs/specs/done/T266-home-directory-picker.md) |
| T269 | 3 | ✅ | POT X/Y in the C= cores: a 1351 and paddles on the real port, a USB mouse as a 1351 (#146) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T269](docs/specs/done/T269-pot-paddles-1351.md) |
| T270 | 3 | ✅ | Amiga cores: an interlaced screen (Workbench 640 x 512) stands still on HDMI, the two fields woven (#172) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T270](docs/specs/done/T270-amiga-interlace-hdmi.md) |
| T271 | 3 | ✅ | A .txp app patch (vendor app, no bitstream) starts as an option of the core whose bitstream it names (PRKL) | Done 12-07: board S3, S4, S6 pass; build choices confirmed (D22); wiki page for authors | [T271](docs/specs/done/T271-txp-app-patch.md) |
| T272 | 3 | ✅ | VIC-20 at Scale Integer: every pixel the same whole number of output pixels, 5 x 3 at 1080p (#127) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T272](docs/specs/done/T272-vc20-integer-scale.md) |
| T273 | 3 | ✅ | Every core's F5 Input tab has the same blocks and names, declared in the core's TOML (plan D3) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T273](docs/specs/done/T273-input-tab-alike.md) |
| T274 | 3 | 📝 | Every core has an owner: SDK as the central piece, community cores outside, the wiki Cores page in four groups | PROPOSED 11-30: D1-D3 (groups, diag out, DDT showcases, CORES.md a link); page built; open: P1, P2, P4 | [T274](docs/specs/T274-core-ownership-sdk-community.md) |
| T275 | 3 | ✅ | Diag core: HDMI audio diag - EDID audio part, live N/CTS/VIC, test noise, switchable audio variants (#189) | Done 12-04: #189 cause proven (Sony), board 8/8 on two screens (50 Hz); host+14 copies: own spec | [T275](docs/specs/done/T275-diag-hdmi-audio.md) |
| T276 | 3 | ✅ | CI: integration builds once; main takes the package over, a tag only stamps the version; keys once per run | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T276](docs/specs/done/T276-ci-tag-stamps-keys-once.md) |
| T277 | 3 | ✅ | Diag core: POT measurement - which PADDLE_CMP line is which port pin, with the SID's discharge rhythm (#146) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T277](docs/specs/done/T277-diag-pot-measure.md) |
| T278 | 3 | 📝 | CI: Vivado builds on ephemeral Hetzner runners instead of the builder (spec by the TRX64U-FW session) | DECIDED 12-01 (Alex: Q1-Q9, D2-D9 taken over): large cores only, 1-4 CCX33, own project; not built | [T278](docs/specs/T278-ci-ephemeral-hetzner-runners.md) |
| T279 | 3 | 📝 | Three gateware skills: Artix-7 + hardware, MultiCore for us (both here), building a core from outside (FW repo, wiki link) | PROPOSED 12-02, D1-D6; D6 built (dcp-host-<H>, tag pre-release); skills: design; blueprint: T279.1 | [T279](docs/specs/T279-gateware-skills.md) |
| T279.1 | 3 | 📝 | trx64-mc/core-example: forkable blueprint repo (test-picture large core, SDK, CI, runners, docs, .cor, registry stub) | DECIDED 12-10 (Alex, #217): D1-D19; D17 not pushed; D18 planned; D19 (A42) proven 12-15 (example PR #5) | [T279.1](docs/specs/T279.1-core-example-repo.md) |
| T282 | 3 | ✅ | Defender arcade core (PR #210, Rick): imported, own SDK app and lane, ROM from the stick | Done (Alex 12-03): board pass, "first-rate"; derived decoder PROMs work; order 24 kept | [T282](docs/specs/done/T282-defender-core.md) |
| T283 | 3 | ✅ | Every HDMI encoder sends 192-frame IEC 60958 blocks (#189 fix in the host and every core) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T283](docs/specs/done/T283-hdmi-iec-block-all-cores.md) |
| T284 | 3 | 📝 | From 0.4.x every core is a large core: no partition in the host, partial .cor refused (#233) | PROPOSED 12-04: D1 Alex (#233), ADR-0065; touch list §5 (G/H/A/T/C/D/R); Q1-Q4 open | [T284](docs/specs/T284-large-cores-only.md) |
| T285 | 3 | ✅ | The package carries TRX64 Kawari (trx64uk.cor) and no longer trx64g.cor | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T285](docs/specs/done/T285-kawari-in-trx64g-out.md) |
| T286 | 3 | 📝 | A1200 Picasso96 graphics card (RTG): Workbench in a progressive mode on HDMI, no interlace | PROPOSED 12-06 (Alex: after 0.3.0); scenarios open | [T286](docs/specs/T286-a1200-rtg-p96.md) |
| T287 | 2 | 📝 | Menus are keyboard menus: joystick navigation only when the host F8 setting allows it (default Off) | PROPOSED 12-06 (Alex); scenarios S1-S7 written, not built | [T287](docs/specs/T287-menu-joystick-switch.md) |
| T288 | 2 | 🔨 | Picture page shows the rate the gateware runs (50 Hz in PAL); picture question hints when the EDID lacks it (#248) | BUILT 12-07; board 12-07 S1, S4, S6, S8, S9 pass; open: S7 (trx64uk with the SDK release) | [T288](docs/specs/T288-picture-rate-edid-hint.md) |
| T289 | 3 | ✅ | Every Commodore core finds its ROMs under VICE's file names (Alex 12-08: "always"; #251 1571 ROM) | Done 12-09: S1 board pass (C128 1571 from VICE name) | [T289](docs/specs/done/T289-vice-rom-names.md) |
| T290 | 2 | ✅ | A stock firmware started from the host sees the keyboard board: boot-ROM fast start, patched x2 flash copy (#285) | Done 12-11: board pass (Auto/Last/Menu, Last after trx64u and on a stock core, D10 line) | [T290](docs/specs/done/T290-stock-fast-start.md) |
| T291 | 2 | 📝 | D24 ledger: remove the trx64u leftovers (T239.3 S9): c64_cart.cc/.h exceptions (T228-R20), newdisk.cc's name | Split off T239.3 12-10 (Alex); not started | [T291](docs/specs/T291-d24-trx64u-leftovers.md) |
| T292 | 2 | ✅ | 0.3.1 issues: drive name follows the bus ID (#272), P packages a .txp (#292), cores check reads all (#288), CAR 75 (#259) | Done 12-11: board pass (S1 drive name, S4 .txp from Mech's patch, S5 cores check, S6) | [T292](docs/specs/done/T292-031-issue-fixes.md) |
| T293 | 3 | ✅ | A commit that changes only version files runs no tests (dispatch rule) | Done 12-11: S2/S3 proven by run 48794600056 (version bump alone: no tests, build + lint ran); merged #313 | [T293](docs/specs/done/T293-version-only-commit-no-tests.md) |
| T294 | 3 | ✅ | Setup wizard part 1 (#104): first start and F8 - System Mode check, core folders, ROM check, menu and configs explained | Done 12-13: merged #330, board fix #334, both in 0.3.2; board passed 12-13 (first start, ROM page, F8 > Setup) | [T294](docs/specs/done/T294-setup-wizard-part1.md) |
| T295 | 3 | 📝 | Amiga cores: a third hard disk HD2 from an image or a folder (#289); glue has 2 of Gayle's 4 IDE places | Merged 12-12 (#325), run 48900458955 green; board S8-S11 open | [T295](docs/specs/T295-amiga-third-hdf.md) |
| T296 | 3 | 📝 | + and - page every list by default (SDK); a view may give them another meaning (boot menu editor) | Merged 12-11 (#316); board steps open (USB and C64 keyboard, F5 editor, Cores, ROMs) | [T296](docs/specs/T296-list-paging-default.md) |
| T297 | 2 | 📝 | A large core starts from the flash after a power cycle; a core already in the flash is not read again (#315) | D13-D16 merged (#336, #338), board passed 12-13 (D16: Core program, SD card default); in 0.3.2 | [T297](docs/specs/T297-start-from-flash-power-cycle.md) |
| T298 | 2 | ✅ | A hooks core that needs a program starts once its program slot holds one (GameBoy audit A37) | Done 12-16 (Alex: long ok): #323, in 0.3.2 and sdk-0.6.3, units S1-S8 | [T298](docs/specs/done/T298-needs-program-hooks-core.md) |
| T299 | 3 | ✅ | Wizard flows per occasion (new install, update, a core), one player as an SDK function (#344) | Done 12-15, in 0.3.3: board round PASS (update flow by itself); D23 -> T314 (#369) | [T299](docs/specs/done/T299-wizard-flows-sdk.md) |
| T300 | 3 | ✅ | The app tests of a branch finish in minutes and stop at the first red test (#340) | Done 12-15: S1-S6 proven (S1: host-only branch run 49403327484, 95 s, every suite from the cache) | [T300](docs/specs/done/T300-fast-apptests.md) |
| T301 | 3 | ✅ | The notes of CoreExample issue 1 are fixed (build scripts, l2 bench, compiler note, cartridge example) | Done 12-13: CoreExample main 2096ec4 green, issue closed; item 3 declined (D2) | [T301](docs/specs/done/T301-coreexample-issue1.md) |
| T302 | 3 | ✅ | A change of a core's version line builds no bitstream (version out of the key) (#341) | Done 12-14: S1 (test_keys) and S2 (no gateware in the branch and first integration run) proven | [T302](docs/specs/done/T302-core-version-out-of-bitstream-key.md) |
| T303 | 3 | 🔨 | The SDK is released by a pipeline of its own, decoupled from the package release (#342) | In 0.3.3: S1-S3, S5 proven; S4: setting on 12-15, proof at the next SDK release (#370) | [T303](docs/specs/T303-sdk-own-pipeline.md) |
| T304 | 3 | ✅ | Each Gideon firmware keeps its own settings although all share one flash store (settings seesaw) (#150) | Done 12-15, in 0.3.3: units S1-S6, board S1/S2/S4 12-14, UX re-review PASS | [T304](docs/specs/done/T304-gideon-settings-seesaw.md) |
| T305 | 3 | ✅ | Every core app and the host power-cycle and power off from F8 System and a hotkey (#327) | Done 12-14: S4 on the board (core app and host); host without hotkeys (D5) | [T305](docs/specs/done/T305-power-cycle-power-off-menu.md) |
| T306 | 3 | ✅ | A CPU write to $0000/$0001 leaves the VIC-II's phi1 byte in the RAM below, as on the real machine (#335) | Done 12-14: S1/S2 on the board (c128, C64 mode); c64scpu stays (D4) | [T306](docs/specs/done/T306-cpu-port-write-phi1-byte.md) |
| T307 | 3 | ✅ | A pick screen opened from Home (Load config...) keeps the selected row on the screen (#307) | Done 12-15, in 0.3.3: S1-S7 proven (S5 board 12-14); D4 merged (#365) | [T307](docs/specs/done/T307-pick-lists-scroll.md) |
| T308 | 3 | 📝 | C128 and SuperCPU: reDIP:SID model, 6581 filter curve, second SID and CIA model in F5, at once (#351) | Proposed 12-13 (Alex): D1-D6 decided (D6 12-14: SID 2 in SuperCPU too); not built | [T308](docs/specs/T308-sid-cia-settings-c128-c64scpu.md) |
| T309 | 3 | 📝 | SuperCPU: FLI picture of Popel Premiere with late raster lines at the left edge; demo code first (#353) | Proposed 12-14 (Alex): D1-D4 decided; not built | [T309](docs/specs/T309-scpu-fli-late-lines.md) |
| T310 | 3 | 📝 | SuperCPU: cartridges (.crt) behind the 65816 and Mount & Run; the REU leaves the core (#331) | Proposed 12-14 (Alex): D1 REU out; D2-D6 coordinator 12-15; c64scpu package | [T310](docs/specs/T310-scpu-cartridge-mount-run.md) |
| T311 | 3 | 📝 | A person chooses the ROM file a core loads per ROM role, not the first name found (#359) | Proposed 12-14 (Alex); design open | [T311](docs/specs/T311-rom-choice.md) |
| T312 | 3 | 🔨 | SDK: progress while a core loads a large file (file action, media mount, restore at start; GameBoy A39, #360) | In integration (#382), SDK 0.6.4; open: board run; gaps (§5): job_step race, task job cancel, op gate; GB libs §4 | [T312](docs/specs/T312-load-progress-sdk.md) |
| T313 | 3 | 📝 | Epic: GameBoy, trx64u and Kawari become forks of the example; only structure and CI/CD change | Proposed 12-15 (Alex): D1-D7; switch in place on a branch; own blocks as overrides; child specs next | [T313](docs/specs/T313-cores-as-example-forks.md) |
| T314 | 3 | 📝 | Setup: the whole run checks the ROMs once, by the ROMs tour over F8 > Cores and ROMs (#369) | Proposed 12-15 (Alex), for 0.3.4; not built | [T314](docs/specs/T314-setup-roms-once.md) |
| T315 | 3 | 📝 | TI-99, ColecoVision, Defender go back to Rick: large cores in his forks of the example, via the registry (#372) | Proposed 12-15 (Alex): D1-D2; guide in the example (S1); takes over #320-#322 | [T315](docs/specs/T315-rick-cores-back.md) |
| T316 | 3 | 📝 | System Mode PAL/NTSC (50/60 Hz) in 7 cores (PET, Next have it), EDID-independent; Amiga: all resolutions, 1280x1024@50 | Proposed 12-15 (Alex): D1-D9; NTSC KERNAL per standard (D8); one part per core package (T317 D2) | [T316](docs/specs/T316-system-mode-50-60.md) |
| T317 | 3 | 📝 | 0.3.4 core bugs: A1200 HDF hang (#232), ZX Willy jumps (#291), SCPU sound pops (#347), diag edid.toml (#373) | Proposed 12-15 (Alex): D1-D4; #232 back to 0.3.4 (D4, cause from the traces); one part per core package | [T317](docs/specs/T317-034-core-fixes.md) |
| T306 | 3 | 📝 | Fork only: per-core HDMI scanlines from a row table the app writes (number also used upstream) | Proposed 12-13; row table 12-15; board 12-17: C128, Atari 800, C264, Amiga good, rest open | [T306](docs/specs/T306-hdmi-scanlines.md) |
| T224 | 2 | ✅ | "Boot safe graphics mode" in the config overlay (RIGHT): one start with Picture Auto, Scale Integer, Smoothing Off | Done 11-18 (Alex: shipped = done) | [T224](docs/specs/done/T224-picture-reset.md) |
| T175 | 3 | ✅ | Diag core: a timed probe engine plus TOML tests measure the joystick/paddle ports, results to SD | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T175](docs/todo/T175.md) |
| T176 | 3 | 📅 | Core menus on the screen at once from a saved picture (split out of T146 P5, issue #4) | Deferred (Alex 11-02): split out of T146 P5; not started | [T176](docs/todo/T176.md) |
| T177 | 3 | 📅 | Recovery boot: a key held at power-on starts a recovery image, even with a black host menu | DECIDED (Alex 11-02): app, RESTORE+F1, recovery.cor/backup, no flash, LED; build open | [T177](docs/todo/T177.md) |
| T178 | 3 | 📅 | JTAG tools (trxdbg, load, jtag_stat, partial load) through an FT232H as well as the USB-Blaster | Decided (Alex 11-03): pin Chris's repo + PRs; tools + JTAG recovery kit; --cable or TOML; build open | [T178](docs/todo/T178.md) |
| T179 | 3 | 📅 | A USB trace shows why a core on a USB stick is slow or missing at power-on | Spec decided (Alex 11-04, Q1-Q4); nothing built | [T179](docs/todo/T179.md) |
| T180 | 3 | ✅ | Media housekeeping: a mount replaces what is mounted, mounts persist (F8), Recent/Favorites, file ops | Done 11-15 (Alex: in builds for weeks) | [T180](docs/todo/T180.md) |
| T182 | 3 | 🔨 | C64 with SuperCPU (65816, SuperRAM) as its own core C64SCPU | CMD 1.4, JiffyDOS, S4 board 11-18 (shipped = done); in 0.2.0; step 7: REU out (D18), cart + Mount&Run -> T310 | [T182](docs/todo/T182.md) |
| T181 | 3 | ✅ | Hotkeys while a core runs (menu, volume, ...) without opening the menu | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T181](docs/todo/T181.md) |
| T166 | 3 | 📅 | Tester checklists: a GitHub wiki page or discussion with tickable test lists per core | Reminder (Alex 10-31): with the next test release; nothing posted yet | [T166](docs/todo/T166.md) |
| T167 | 3 | ✅ | UI: a changing progress bar or percentage in an overlay shows what lies behind it while redrawing | Done 11-15 (Alex: in builds for weeks) | [T167](docs/todo/T167.md) |
| T170 | 3 | 🔨 | C128 core with real drives on the IEC port: 1541, and 1571 with fast serial (SRQ) | D8-D11 merged; F2-F4 board pass 12-07; F1 (#278, D13) merged 12-10 (#298), board S10 pass | [T170](docs/specs/T170-c128-real-drives.md) |
| T171 | 3 | ✅ | MultiCore publishes into its own generic package trx64u-multicore, not into trx64-ultimate | Done: first CI publish run 279 -> main-a938c680 (2026-10-31); contract §1 written | [T171](docs/todo/T171.md) |
| T129 | 3 | 📅 | SNES core as a full (large) core | Planned as a full flat core (like the C128); source not chosen, spec not written | [T129](docs/todo/T129.md) |
| T130 | 3 | 📅 | Atari ST core | Planned; candidate MiSTeryNano has no licence file (authors to be asked); spec not written | [T130](docs/todo/T130.md) |
| T131 | 3 | 📅 | App API description and SDK for outside developers | Planned (Alex 10-26): foreign apps load (T104.3 Q3); API doc and SDK not written | [T131](docs/todo/T131.md) |
| T132 | 3 | ✅ | Updater bugs from the 1.1.0 install: title off-centre, SD not taken for the flash backup | Done 11-15 (Alex: in builds for weeks) | [T132](docs/todo/T132.md) |
| T134 | 3 | ✅ | Commodore PET core | Board start 11-11, demos run; as is (Alex 11-11); reopened 11-12 for T216 | [T134](docs/todo/T134.md) |
| T135 | 3 | ✅ | Direct boot of the default core, menu on a held key | Done 11-15 (Alex: in builds for weeks) | [T135](docs/todo/T135.md) |
| T136 | 3 | ✅ | A1200 in full AGA colour (24 bit to HDMI) | Done: S1-S5 passed (board: frame buffer holds 8-bit colour, WNS +0.380); merged to main with t148-core-folder | [T136](docs/todo/T136.md) |
| T137 | 3 | ✅ | Host app: convert .cfw/.ue2 to .cor (built), restore original firmware (R, built), update | Done 11-15 (Alex: in builds for weeks) | [T137](docs/todo/T137.md) |
| T140 | 3 | 🔨 | Analogue picture on the A/V port: S-Video and composite, PAL and NTSC | S3 AV + 5.17 done 11-18 (Alex: shipped = done); open: CP/M hang after reset (5.19), load stop, T170 SRQ | [T140](docs/todo/T140.md) |
| T141 | 3 | ✅ | USB keyboard types into every core (C128 extra keys, Amiga raw keys), not only the menus | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T141](docs/todo/T141.md) |
| T142 | 3 | ✅ | SNES as a large core from MiSTer SNES (snestang Verilog) | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T142](docs/todo/T142.md) |
| T143 | 3 | 🔨 | Neo Geo as a large core from MiSTer NeoGeo | 11-28 board FAIL (no start, slow silent folder load): D10-D12 built (job with progress, menu closes); board step open | [T143](docs/todo/T143.md) |
| T146 | 3 | ✅ | The host menu is on the screen at once: a saved picture of the last menu, LVGL builds behind it | Done 11-15 (Alex: in builds for weeks) | [T146](docs/todo/T146.md) |
| T147 | 3 | 📅 | A logo on the host app's start screen | Planned (Alex 10-28); no spec | [T147](docs/todo/T147.md) |
| T152 | 3 | ✅ | Our update as .txu (host, app), split from foreign firmware; flash locked under large cores (F8) | Done 11-15 (Alex: in builds for weeks) | [T152](docs/todo/T152.md) |
| T154 | 3 | 🔨 | Cartridge and battery-RAM saves go back to the user's file (Off/Ask/Auto), shared app base, all cores | Merged 10-29: service, C64 flash/EEPROM, EF3; board S1/S2/S4 11-18; D6 async write 11-27 (board S9 open); P3/P4 open | [T154](docs/todo/T154.md) |
| T155 | 3 | 📅 | C128: run a cartridge from the generic app, then its write-back on the T154 service | Planned (Alex 10-29); spec to write later | [T155](docs/todo/T155.md) |
| T156 | 3 | ✅ | USB gamepads drive the cores' own controllers, generic HID parsing in the app base; NES, SNES, Neo Geo | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T156](docs/todo/T156.md) |
| T157 | 3 | ✅ | Every core can swap the two joystick ports from its menu (generic app), issue #9 | Done 12-07: shipped in 0.3.0-rc3 and in use (spec sweep) | [T157](docs/todo/T157.md) |
| T159 | 3 | ✅ | Case LED 1 = floppy LED (drive motor + hard disk), menu On/Off, A1200 first | Done 11-18 (Alex: shipped = done) | [T159](docs/todo/T159.md) |
| T160 | 3 | ✅ | Every core has a master volume (SHIFT+/SHIFT- in the menu), gain in the host | Done 11-15 (Alex: in builds for weeks) | [T160](docs/todo/T160.md) |
| T161 | 3 | ✅ | A GitHub bug report needs version, core, steps, photos and the T162 report (issue forms) | Done 11-15 (Alex: in builds for weeks) | [T161](docs/todo/T161.md) |
| T162 | 3 | ✅ | The host app writes a bug report file (F8 menu, /SD/report/, GET /v1/report) | Done 11-15 (Alex: in builds for weeks) | [T162](docs/todo/T162.md) |
| T163 | 2 | ✅ | Host and core settings in our own store, apart from Gideon's (FTP off after 1.1.0) | Done 11-15 (Alex: in builds for weeks) | [T163](docs/todo/T163.md) |
| T164 | 2 | ✅ | Next host package: HDMI modes + scaler in the host, flash lock, volume, lamp, port clock, NTP | Done 11-15 (Alex: in builds for weeks) | [T164](docs/todo/T164.md) |
| T138 | 3 | ✅ | A1200 with 32 MB Zorro III fast RAM | Done 11-18 (Alex: shipped = done) | [T138](docs/todo/T138.md) |

## Done

| ID | M | Status | Task | Open | Details |
| T280 | 3 | ✅ | TI-99/4A core: PR #102 (Rick) imported with his authorship, migrated to its own 0.3 SDK app and lane (#207) | Done (Alex 12-03): title screen on the board; BASIC, keyboard, joystick, sound not checked (testers) | [T280](docs/specs/done/T280-ti99-core.md) |
| T255 | 2 | ✅ | DDT's Mandelbrot as a large core: 20 engines, frame buffer, HDMI only, no menu (#123, replaces the partial core) | Done (Alex 11-23): both DDT cores run on the board; S7 not checked; WNS 0.038 ns, 120 DSP | [T255](docs/specs/done/T255-ddt-mandel-large.md) |
| T169 | 3 | ✅ | User manual rebuilt for the host app: one chapter per menu, engineering-manual style, emulator screenshots | Done (Alex 11-14, closed after the §5 check); left: colour page app fix + picture, Run Update for TRXBK on a backup-started firmware | [T169](docs/todo/T169.md) |
| T227 | 3 | ✅ | SCPU: smoothing of the VIC picture (horizontal blend), Smoothing row | Done: D3 sharp smoothing, board PASS 11-16 (Fill + Smooth) | [T227](docs/specs/done/T227-scpu-vic-smoothing.md) |
|---|---|---|---|---|---|
| T115 | 3 | ✅ | The host starts a full firmware from a .cfw (flash file + IPROG): Gideon's original and the large TRX64 | Done (Alex 11-14); proven in daily board use (.cfw start) | [T115](docs/todo/T115.md) |
| T109 | 3 | ✅ | A core that makes sound is heard, and silence cannot come back unseen | Done (Alex 11-14); sound proven in daily use, silence-watch board proof waived | [T109](docs/specs/done/T109-core-sound-reaches-the-speaker.md) |
| T174 | 3 | ✅ | CI efficiency: bitstream-input keys, one test cache for agents and CI, early red, NAS runner takes cheap jobs | Done (Alex 11-14); CI is much better since T174 | [T174](docs/todo/T174.md) |
| T168 | 3 | ✅ | Showcase: DDT's C64U demos (mandelbrUlt, look_ma_no_vic) as partial cores, picture over the host's HDMI | Done (Alex 11-14); both run on the board incl. the 6-engine ddt_mandel | [T168](docs/todo/T168.md) |
| T172 | 2 | ✅ | Bundle step: board installer on any branch on demand ([bundle] / dispatch), branch+commit or SemVer | Done (Alex 11-14); branch installers install on the board | [T172](docs/specs/done/T172-bundle-step.md) |
| T148 | 3 | ✅ | Every core has one folder beside its .cor: cfg, roms, saves; no shared files; F8 maintenance | Done (Alex 11-14); proven in daily board use (core folders) | [T148](docs/todo/T148.md) |
| T149 | 3 | ✅ | SD card at 25 MHz without errors: IOB capture and timing constraints for the SD pins | Done (Alex 11-14); proven in daily board use (SD at 25 MHz) | [T149](docs/todo/T149.md) |
| T153 | 3 | ✅ | The UI is an SDK (widgets, layouts, TOML content) with a written contract and a BDD suite run in ue2emu | Done (Alex 11-14); host-app migration is T192 D12, contract lint D7.1 moves to T192 | [T153](docs/todo/T153.md) |
| T158 | 3 | ✅ | The generic core app browses remote FTP servers (URL, login) like a medium, as the Ultimate app does | Done (Alex 11-14): Q1 ported, Q2 plain in settings, Q3 upload on unmount; URL entry not built | [T158](docs/todo/T158.md) |
| T139 | 3 | ✅ | Host app: file delete/copy/move, rename entries, settings page (F8) | Done (Alex 11-14); proven in daily board use (file management, rename, settings page) | [T139](docs/todo/T139.md) |
| T113 | 3 | ✅ | Commodore 128 core: analysis (source, cost, contract fit), then a spec | Done (Alex 11-14); VDC hang in Busted Boulders: won't do until asked (Alex 11-15) | [T113](docs/todo/T113.md) |
| T79 | 3 | ✅ | Partial reconfiguration trial: small static layer, C64 side swappable | Done: cores swap through ICAP, return to the host by IPROG works (Atari, NES) | [T79](docs/todo/T79.md) |
| T81 | 3 | ✅ | Core selector: small LVGL host app picks a core from USB/SD and starts the swap by softboot | Done: the host app menu (T84, T101); null core not built | [T81](docs/todo/T81.md) |
| T83 | 3 | ✅ | VIC-20 (VC-20) core from VIC20Nano as the second core in the T79 host/core split | Done (Alex, 2026-10-23): picture, sound, .d64 on the 1541 with autostart; the start click stays | [T83-vc20-core](docs/specs/done/T83-vc20-core.md) |
| T84 | 3 | ✅ | Boot chain: host + null core at 0x0, boot app finds `.cor` bundles on USB/SD, cores loaded through ICAP (no ESP32) | Menu starts cores by ICAP; host key in the .cor, checked (D5b); done (Alex), not built: update from the host app, null core | [T84-boot-chain](docs/specs/done/T84-boot-chain.md) |
| T87 | 3 | ✅ | CI per layer: host cache, per-core caches, pipeline without interleaving | Done; Q4 settled by D16; the finer split per core is T100 | [T87](docs/todo/T87.md) |
| T93 | 3 | ✅ | One core-application blueprint on the lean base (LVGL, descriptors, whitelist menus) | Done, reduced scope: superseded by T104; REST, net and the board check moved to T104 | [T93](docs/todo/T93.md) |
| T106 | 1 | ✅ | The host app answers a browser and answers us in JSON: see the menu, start a core, set the picture | Done (Alex, 2026-10-23): page and JSON work; its picture setting waits on T105 | [T106](docs/todo/T106.md) |
| T114 | 3 | ✅ | Every shipped core has a recognisable logo in the TRX64 LVGL theme and a pack-ready 32x32 icon | Done: nine logo sets, packed into every .cor, drawn by the boot menu (bench) | [T114](docs/todo/T114.md) |
| T118 | 3 | 🔨 | The HDMI picture is the same for every core, or we know which signal differs | Bench: encoder input identical for VC-20 and A1200 (hypothesis refuted); board difference open | [T118](docs/todo/T118.md) |
| T123 | 3 | ✅ | The flash holds only the host: the core partition carries a null core, not the TRX64 core | Done: board flash holds host + null core (null_full.bit at 0x0, run 1022 package, 2026-10-28) | [T123](docs/todo/T123.md) |
| T133 | 3 | ✅ | Host I+D cache for the RISC-V (branch t133-dcache): faster menu | Merged to main 2026-10-28 with the host pin (Alex: "Ja, darfst Du."); board-tested in run 1016/1022 | [T133](docs/todo/T133.md) |
| T85 | 3 | ✅ | Amiga (Minimig) core from NanoMig as the third core in the T79 host/core split | Done: A500 runs (generic app, disk change from the menu boots); board confirmed by Alex 2026-10-28 | [T85](docs/todo/T85.md) |
| T88 | 3 | ✅ | Atari 800 XL core from Mark Watson's MiSTer Atari800 core as a core in the host/core split | Done: the core runs; media (disk, .xex) continue in T108 (closed 2026-10-28, Alex) | [T88-atari800-core](docs/specs/done/T88-atari800-core.md) |
| T90 | 3 | ✅ | Commodore 264 core (C16, Plus/4) from C16Nano as a core in the host/core split | Done: Lykia, sound, 64K default, 1541 ROM, F7 reset; board confirmed by Alex 2026-10-28 | [T90](docs/todo/T90.md) |
| T94 | 3 | ✅ | TRX64HOST repository: host as base artefact, core pipeline, release sets and GitOps per board | Done: the repository works as designed (host + n cores, CI by change, packages); no deploy/retention script | [T94](docs/todo/T94.md) |
| T100 | 3 | ✅ | Host and each core get their own pipeline (the design for T94 P2/P3) | Done: lanes per core, build by change; D8: no CI release, releases by hand on GitHub (Alex 10-28); D7: benches nightly + tools/benches.sh, not in push; D14: app tests + render benches cached per test; D15: no Gideon app build (Alex 11-01) | [T100](docs/todo/T100.md) |
| T101 | 3 | ✅ | Core-neutral host app UI: scrolls, icons, confirms removal, lists only what is added by hand (extends T84) | Done: scrolls, icons, lazy start check, splash; the row/boot.cfg mismatch is fixed with T139 | [T101](docs/todo/T101.md) |
| T104 | 2 | ✅ | One generic application for every core, the C64 too (D9), described by each core's own bundle | Done: generic app on every DFX core; Reload core and fast seek seen on the board (Alex) | [T104](docs/todo/T104.md) |
| T121 | 3 | ✅ | README and user manual in engineering-manual style; architecture site without diary | Done: README, manual, site; each spec that changes operation updates its manual chapter in the same commit | [T121](docs/specs/done/T121-user-manual.md) |

## Dropped or merged

| ID | M | Status | Task | Open | Details |
|---|---|---|---|---|---|
| T150 | 3 | ❌ | Host/core edge registered and budgeted; CI margin check; a host change keeps core timing | Won't do (Alex 11-14); nothing built | [T150](docs/todo/T150.md) |
| T151 | 3 | ❌ | Every core keeps its inserted media across reset/restart (setting); "Reset and eject all" | Won't do (Alex 11-14); T180 D2 keeps the mounts | [T151](docs/todo/T151.md) |
| T24 | 2 | ✖ | Own LVGL UI and boot (from TRX64-Ultimate M2, 2026-10-16) | Covered by T101 (host UI) and T104 (core apps) | [T24](docs/todo/T24.md) |
| T32 | 2 | ✖ | Own TRX64U settings menu (from TRX64-Ultimate M2, 2026-10-16) | Covered by T104 (settings per core) and T101 (the host's) | [T32](docs/todo/T32.md) |
| T36 | 2 | ✖ | Decoupling stage 2: own UI and own API for everything (from TRX64-Ultimate M2, 2026-10-16) | Covered by T101, T104 and T106 | [T36](docs/todo/T36.md) |
| T46 | 3 | ✖ | Release build switch: leave out jtag_dbg (frees about 480 host LUT) | Merged into T110: leaving jtag_dbg out is one of the release build's switches | [T46](docs/todo/T46.md) |
| T48 | 2 | ✖ | App CPU headroom for the own UI (LVGL) (from TRX64-Ultimate M2, 2026-10-16) | Merged into T101: the host app's frame times are unmeasured | [T48](docs/todo/T48.md) |
| T52 | 2 | ✖ | Web interface out of the firmware into a loadable app (from TRX64-Ultimate M2, 2026-10-16) | Covered by T106 (page and JSON routes in the host app) | [T52](docs/todo/T52.md) |
| T98 | 3 | ✖ | The Amiga core can say why its sound crackles: the FIFO's counters out to the app | Merged into T85: the crackle and its measurement are T85's open item | [T98](docs/todo/T98.md) |
| T102 | 3 | ✖ | The Amiga 1200 core has an application (AGA, 2 MB chip RAM kept after the commit) | Merged into T97: one row for the Amiga 1200, gateware and application | [T102](docs/todo/T102.md) |
| T91 | 3 | ✖ | ZX Spectrum core from ZX-Spectrum_MiSTer in the host/core split (core order position 8; the CPC is T92) | Merged into T119 (the picture path through the DDR2 frame buffer); its open board finding lives there | [T91](docs/todo/T91.md) |
| T23 | 3 | ✖ | Other cores (candidates and licences: docs/other-cores.md) | Split into one row per core; candidates stay in docs/other-cores.md (closed 2026-10-28, Alex) | [other-cores](docs/other-cores.md) |
| T103 | 3 | ✖ | A second C64 core, Gideon's set as far as the untouched host allows, without ring/TRX64/trxdebug | Dropped: large cores start from the menu; a vanilla C64 on the MultiCore host is not needed (use the original) | [T103](docs/todo/T103.md) |
| T105 | 1 | ✖ | The picture a board comes up in: asked of the screen, kept in boot.cfg, one blind key out | Overtaken by T107 (the host stays at 1080p, each core picks its mode); mode choice moves to F8 (T139) | [T105](docs/todo/T105.md) |
| T126 | 3 | ✖ | Commodore PET core | Merged into T134 (same core; Alex, 2026-11-05) | [T126](docs/todo/T126.md) |
