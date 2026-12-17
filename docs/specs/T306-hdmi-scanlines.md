# T306 — Per-core HDMI scanlines

**Status:** PROPOSED (2026-12-13), §3 replaced 2026-12-15 after the first board pass.
**Origin:** Requested for the C64 Ultimate to give MultiCore pictures CRT-like scanlines.

## §1 The problem

P1. Most cores lack a persistent scanline setting. The VIC scaler and Apple IIe already have distinct controls.

P2. An output filter must follow source rows without buffering another frame or altering sync or menu text.

P3 (board, 2026-12-15, first version: one dark output row per source row). The dark rows follow the frame buffer's rows and the
output raster, not the machine's lines:
- At a fractional scale the bright part changes height (C264, Fit, 1080 / 288 = 3.75: 4, 4, 4, 3 output rows, so 3, 3, 3, 2 bright).
- A core that writes every machine line to two buffer rows (Amiga, `amiga_fb.v`) gets a dark row every second output row.
- The dark part is always one output row: a quarter of the line at 4x, a third at 3x, half at 2x. At 4x it reads as too thin, and
  Soft and Medium differ on that one row only.

P4 (board, 2026-12-17, the row table at Fit: C264 3.75x, Atari 800 XL). At regular distances one line looks brighter than its neighbours. The
table mixed a partly covered row in the signal; a display turns the signal into light by a power law, so a dark band spread over three
rows took more light than one on two (C264, Medium, light of one row = 1: 1.56, 1.62, 1.60, 1.50 per band: every fourth band is the
weakest; 4.5x: 1.90, 1.82).

## §2 Scenarios

- S1 (P1): On a compatible core, switch between Off and the strengths and restart. The core retains its setting. On old gateware and
  Apple IIe, the shared option is absent. Check the Picture app tests and exercise the menu on the board.
- S2 (P2): With the table off the layer's picture and control timing equal the upstream layer's, nearest and smoothed
  (`host/sim/pixscale`, unchanged steps). Check 50 and 60 Hz on the board and compare implementation timing and area with the baseline.
- S3 (P3): With the table on, every output row of the layer is its nearest (or horizontally smoothed) picture times (64 - g) / 64, g the
  table's value of that row; rows outside the layer and the picture below are untouched (`host/sim/pixscale`, steps `scan`).
- S4 (P3, P4): The application's table takes the same light with every dark band (gamma 2.2) at 4x, 3.75x, 4.5x and with two buffer rows per
  line (`tests/coreapp/test_picture.cc`). On the board: C264 Fit even, Amiga low resolution with lines in the Amiga's raster, C64 with
  SuperCPU and C128 with a wider dark part.

## §3 Decision

D1 (2026-12-15, replaces the last-row marker). The application decides which output row is darkened and by how much; the gateware
only applies it. A table holds one 6-bit value g per active output row (0 = unchanged, 63 = nearly black; half a block RAM
tile, distributed RAM in a build with no tile free: SNES, Neo Geo, C128 and PET. The host's partition is at 81 % of its LUTs and has tiles
free). The application computes it from the picture's position and height, the
source rows, the buffer rows per machine line and the profile (dark part of a line, depth): each output row gets depth times the share
of its footprint that lies in the dark part of its machine line. The buffer rows per machine line are 2 for a buffer higher than 320
rows and 1 otherwise (`Video::scan_rows`): the Amiga stores every line twice (`amiga_fb.v`); for CPC, SNES, PET, ZX Spectrum Next, the
C128's 80 columns and the Amiga 1200 the 2 is derived from the buffer height, not seen on the board yet. The profile: the dark part is
the lower 37.5 %, 50 % or 62.5 % of a line (Soft, Medium, Strong) at a depth of 50 % (the user chose width over depth from previews,
2026-12-15).

D1a (2026-12-17, P4). A row that is partly in the dark part is mixed in light, not in the signal: its light is the uncovered share at 1
plus the covered share at the light of the depth, its value the nearest signal factor of n / 64 for that light (two tables of integers in
`app/video/videomode.cc`, gamma 2.2: the user chose it from previews of 1.8, 2.2 and 2.6). A row all in or all out of the dark part keeps its
value, so 4x is unchanged; half a row is 13 instead of 16. The place and the distance of the dark bands stay: two variants that put the
bands on the rows where the picture's lines change (4, 4, 4, 3 output rows) looked worse in the previews, dark lines at a fixed distance
(the user, 2026-12-17: the unchanged table was the best of the three).

D1b (2026-12-17, P4, the board with D1a on the C264: the best so far, a rhythm of four lines stays). The bands of a fractional scale lie a
part of a row further each time, so with hard edges their shapes differ (3.75x, Medium: 3 32 21, 9 32 13, 17 32 6, 26 32) although
their light is the same. The dark part gets soft edges: a raised cosine of the same area, its half width the dark part's width, its
middle the dark part's middle; a row's value is the mean light of 32 points of it (`video_scan_table`, soft). The bands look alike
(4 6 27 19, 2 10 29 13, 1 16 28 8, 3 22 24); the lines are softer at every scale (4x, Medium: 4 4 24 24 instead of 0 0 32 32). The
user chose it from previews and asked for two depths: `Scanlines` has seven values, Off, Soft, Medium, Strong (32 / 64 in the middle of
the band) and Soft dark, Medium dark, Strong dark (40 / 64). The application writes no table with hard edges any more; the function
keeps them for its tests.

D2. Registers in the overlay window (0x4F0C is the Amiga's Frame follow): 0x4F0F rewinds the write pointer to row 0, 0x4F0D writes a value and steps on, 0x4F0E b0 turns
the table on. 0x4F0E reads 0xB8 | on (the first version read 0xB0 | strength: the application offers the setting only for 0xB8).

D3. The multiplier is the one smoothing has. `pix_layer.v`: the vertical blend V = T + (B - T) w runs with B = black and w = g / 64,
so V = T (64 - g) / 64; vertical smoothing is off while the table is on, horizontal smoothing stays (the user gave smoothing up for
scanlines, 2026-12-15). SMOOTH = 0 builds have no multiplier and no scanlines. The SuperCPU's `vic_scaler.v` uses its horizontal blend
the same way (b = black, f = g[5:2]); its smoothing is off while the table is on. The first version's attenuation stages are removed:
the layer's E5 and both scalers' output are upstream's again, the host's fixed 4x `vic_scaler.v` keeps the legacy flag only.
C128 and PET build the layer with `VSMOOTH = 0`: no vertical smoothing at all, the table off or on. Both ask for more block RAM than
the device has, and a table in block RAM moved the C128's SID filter ROM into 196 LUTs (WNS -0.465 ns); moving the table to distributed
RAM and leaving vertical smoothing out of the build brought it back (WNS +0.267 ns).

## §4 Out

Composite and S-Video, phosphor masks and persistence, a polyphase filter, vendor bitstreams, replacing Apple IIe's native filter,
and telling an interlaced Amiga screen from a plain one (the application has no status for it yet: scanlines are switched off by hand
there). Open, not decided: the SuperCPU's scaler and the application's layout disagree on the picture's place in four of 21 mode and
scale pairs (576p Integer, 480p Integer, 480p Fit, 800x600 Fit; computed from `scpu_hdmi_modes.vh`, not seen on the board), so the
table is off the picture's rows there; 720p and 1080p agree. A menu note that smoothing has no effect while scanlines are on.

## §5 Validation

- First version (2026-12-13/14): test_picture 400 checks, test_baserows 1036 checks, `host/sim/scanlines/tb_scanlines.v` in Icarus 12,
  Vivado 2024.1 timing of 20 packages non-negative, board: P3.
- Row table (2026-12-15; Icarus 12, Vivado 2024.1, working tree of the fork):
  - `host/sim/pixscale`, 576p and 1080p (384x288, Fit): steps `scan` exact with nearest and within 1 with horizontal smoothing; the
    control `scanctl` fails as it must. The layer without vertical smoothing (`PIXSCALE_NOVSM`, the PET's copy) passes, its control fails.
  - `host/sim/scanlines/tb_scanlines.v`: 33300 checks, registers and table in block and in distributed RAM.
  - `cores/c64scpu/sim/hdmi/run_scaler.sh`: modes 2 and 8 with the table pass, the control `+mut=4` fails as it must.
  - `tests/coreapp`: test_picture 4784 checks, test_baserows 1036 checks.
  - Timing, WNS / WHS in ns from each build's `timing.rpt`, all routed: host 0.178 / 0.052 (host key 7E34D940); null 0.178 / 0.056,
    atari800 0.178 / 0.045, apple2 0.005 / 0.009, coleco 0.178 / 0.056, defender 0.178 / 0.037, ti99 0.178 / 0.047, ddt_novic
    0.178 / 0.056; amiga 0.107 / 0.052, amiga1200 0.150 / 0.052 (second pass, the first missed by 0.046), c128 0.267 / 0.009, c264
    0.128 / 0.056, c64scpu 0.009 / 0.035, cpc 0.282 / 0.051, diag 0.153 / 0.053, neogeo 0.089 / 0.014, nes 0.117 / 0.052, pet
    0.126 / 0.053, snes 0.193 / 0.051, vc20 0.160 / 0.051, zx 0.182 / 0.051, zxnext 0.158 / 0.051.
  - Board (C64U, 1080p 50 Hz): the C264 pilot's picture accepted by the user; the host flashed (the board reports 7E34D940), the 20
    packages on the card read back identical. Open: S1 and S4 on the board for the other cores, S2's 60 Hz step.
- After the merge of upstream's integration (a13e1cca, application 0.3.3, SDK 0.6.4; fork commit bc04b6f7, 2026-12-16/17):
  - Conflicts in `TODO.md` and `coreapp/src/base_rows.inc` only (the latter regenerated by `tools/gen_base_ui.py`, 28 rows). Upstream touched none of
    the scanline gateware files; its only gateware change is the C128's (`c64_bus_arbiter_c128.v`, `c64_top_c128.v`).
  - `tests/coreapp` on Linux: test_picture 4784 checks, test_baserows 1244 checks; `tools/test_descrec.py` 131 tests.
  - Built from bc04b6f7: the SDK package, the host app and the 20 core apps (xPack riscv-none-elf-gcc 11.3.0, every link map checked); the C128's
    bitstream (Vivado 2024.1, WNS 0.204 / WHS 0.051 ns, routed). The other 19 packages keep their bitstreams of 2026-12-15, the host its bitstream
    (host key 7E34D940).
  - Board (C64U, 2026-12-17): the host reports 0.3.3-dev+bc04b6f7, the 20 packages on the card read back identical, 25 menu entries startable.
    Seen by the user with scanlines: C128 in 80 columns, Atari 800 XL with Scale Fit, C264, Amiga in low resolution (Turrican II boot): all good
    (part of S4). Open: the other cores, the SuperCPU, S1's restart step, S2's 60 Hz step.
- D1a (2026-12-17): `tests/coreapp` test_picture, the light per band: 3.75x 1.459 to 1.470, 4.5x 1.759 and 1.759. Board: C264 and Atari 800 XL at
  Fit, the user: the best so far on the C264, not even yet (photo).
- D1b (2026-12-17): the integer table against a floating point model in 108 cases: within 1. The gateware is unchanged.
  `tests/coreapp`, group shared: 74 test programs pass (test_picture 7563 checks); `tools/test_descrec.py` 131 tests; `tools/gen_base_ui.py --check`.
  Board (C64U, 2026-12-17): C264 and Atari 800 XL at Fit with the seven values, the user: accepted ("that comes really close", translated). Open: the
  other 18 cores on a screen. The user's pick for the Atari 800 XL and the C264 at Fit: Medium; for the others a matter of taste (2026-12-17).
