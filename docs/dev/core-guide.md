# Building your own core

**Every core is a large core from 0.4.x** ([ADR-0065](../adr/0065-large-cores-only-from-0-4.md), discussion #233, T284). Of the 0.3.x partial cores,
`atari800`, `apple2` and `ddt_novic` move to large cores (T284, #317-#319); `coleco`, `defender` and `ti99` go back to their author (T315, #372).

**New cores do not go into this repository** ([CONTRIBUTING.md, New cores](../../CONTRIBUTING.md#new-cores)). A new core lives in a fork of
[trx64-mc/core-example](https://github.com/trx64-mc/core-example). It is built and released there. It reaches the boards through the
[registry](https://github.com/trx64-mc/registry).

**Start a new large core from the example.** Fork it as [docs/upstream/fork.md](https://github.com/trx64-mc/core-example/blob/main/docs/upstream/fork.md)
says. `python3 tools/new_core.py <id> --name "<name>"` copies `cores/example` to `cores/<id>` and writes `trx64.toml`. Register the core as
[docs/upstream/registry.md](https://github.com/trx64-mc/core-example/blob/main/docs/upstream/registry.md) says. The example carries its own copy of this
guide (`docs/upstream/multicore/core-guide.md`).

This guide describes the large cores of this tree: what a large core is, its files, the contract, what the host files bring, the build, what can be
taken over, the way back to the host, CI and release. It is read off the code of `integration` (2026-12-15). Where a comment and the code disagree,
the code is followed and the difference is named in section 11.

The core application (menu, settings, ROM search, pads) is described in [Writing a core application](core-app-guide.md) and in
[The TRX64 SDK, step by step](sdk-guide.md). A core is two halves: the gateware in `cores/<id>/` and the core application in `cores/<id>/app/`.
`coreapp/cores/` holds libraries that several cores share; it holds no core.

## 1. What a large core is

A large core is one full bitstream of the XC7A50T. It holds the host's top and the machine, built flat in one design. The host files come from the
core's own copy (`cores/<id>/mono/host/`, section 5). The machine is the module `layer2` with the contract's ports (section 3). The host application
starts the bitstream by IPROG (section 5). The core application returns to the host by IPROG (section 7).

```mermaid
flowchart LR
  S["cores/id/: layer2_id.v, rtl/<br/>mono/host/ (the host copy)"] --> B["mono/build.sh<br/>mono/build_mono.tcl"]
  B --> T["host/build_mono_id/id_mono.bit"]
  T --> P["tools/pack_large_cor.sh"]
  A["core application<br/>cores/id/app/"] --> P
  P --> C["id.cor (kind large)"]
  C --> M["host menu: start by IPROG"]
  M --> R["core application:<br/>return by IPROG to flash 0"]
```

`tools/core_toml.py list cfw` prints the large cores. On 2026-12-15 they are `amiga`, `amiga1200`, `c128`, `c264`, `c64scpu`, `cpc`, `ddt_mandel`,
`diag`, `neogeo`, `nes`, `pet`, `snes`, `vc20`, `zx` and `zxnext`.

## 2. The tree

```
cores/<id>/
  layer2_<id>.v          the machine's module with the contract's ports (section 3)
  rtl/  trx/  sim/  gen/ the machine, our glue (register block, frame writer), the benches, generated trees
  rtl/NOTICE             where vendored code came from (section 6)
  logo/icon.rgb565       32 x 32 RGB565 icon of the boot menu
  app/                   the core application: sdk.toml, desc.toml, gateware.toml, lib/, tests/
  mono/core.toml         the descriptor (the core's only one)
  mono/build.sh          the build script (section 5)
  mono/build_mono.tcl    the flat Vivado build (section 5)
  mono/host/             the core's copy of the host files, with FROM (section 5)
  mono/top.v             only a core with a top of its own (c128, c64scpu, diag, ddt_mandel)
```

### core.toml

`cores/<id>/mono/core.toml` is one flat table. `tools/core_toml.py` is the whole parser: strings, integers, flags and arrays of strings, no tables.
`tools/core_toml.py --check` validates every descriptor.

| Field | Required | Meaning |
|---|---|---|
| `id` | yes | the core's id; equal to the folder name |
| `name` | yes | the name in the `.cor` manifest, at most 30 characters. `[core] name` in `app/desc.toml` must be the same; `tools/cor_pack.py` refuses a difference |
| `version` | yes | `x.y.z` |
| `contract` | yes | equal to `contract/VERSION` (2) |
| `app` | yes | `"blueprint"` (the core application) or `"none"` (section 8) |
| `order` | yes | required by the schema. No large-core stage reads it, and it is not checked for uniqueness. The stages take the large cores sorted by folder name |
| `experimental` | yes | see below |
| `sources` | yes | git pathspecs of the core's files: under `cores/<id>/`, another core's folder or `vendor/`. The cache key hashes them (section 5). A file not listed cannot trigger a rebuild |
| `delivery` | yes | `"cfw"`. The word means "a flat build"; the package ships a large `.cor` (section 9). It needs `mono/build_mono.tcl` |
| `short` | no | 1 to 4 characters of `A-Z`, `a-z`, `0-9`, `+`, `/`, `.` (the manifest's `short`) |
| `mono_env` | no | the environment of the flat build, entries `NAME=value` (`TRX_FEATURES=jtag`, `TRX_DEFS=NO_NET ...`) |
| `layer2_extra` | no | ports beyond the contract (section 3) |
| `roms` | no | ROM names only, never files |
| `install_dir`, `install_old` | no | files the core installs on the SD card (record 8, section 9) |
| `heap` | no | the application's heap; 0 = the region behind the image (`ci/lane.sh` packs `--heap ${h:-0}`) |
| `pipeline` | no | `false`: the code stays; no stage builds, packs or benches the gateware (T92 D-17e) |

The schema's other fields (`ooc`, `features`, `top`, `place`, `route`, `flash_filler`, `build_only`) belong to the partition build. No large-core stage
reads them. `top` is read only from `cores/<id>/core.toml` (`tools/contract_ports.py`), never from `mono/core.toml`.

**`experimental = true`** keeps the core out of the claim "works". The core is built, benched and reported like any other. A failed flat build of an
experimental core turns the run red (T100 D9.6). A failed bench owned by an experimental core is reported and is not fatal (`ci/sims.sh`).

### The same files in the example

[trx64-mc/core-example](https://github.com/trx64-mc/core-example) is the reference implementation of a large core outside this tree. Its core is
`cores/example/`. Its files map to this tree's files:

| This tree | The example |
|---|---|
| `cores/<id>/mono/core.toml` | `cores/example/core.toml` (`id`, `name`, `short`, `version`, `experimental`, `blocks`, `features`, `defs`, `rtl`, `icon`, `layer2_extra`) |
| `cores/<id>/layer2_<id>.v` | `cores/example/layer2_example.v` |
| `cores/<id>/rtl/`, `trx/` | `cores/example/rtl/`: `example_regs.v`, `example_pixw.v`, `example_dots.v`, `example_video.v`, `example_clk_load.v`, `FROM` |
| `cores/<id>/app/` | `cores/example/app/`: `sdk.toml`, `gateware.toml`, `desc.toml`, `lib/example.cc`, `lib/bmp.cc`, `ue2emu.toml` |
| `cores/<id>/logo/icon.rgb565` | `cores/example/logo/icon.rgb565`, made by `make_icon.py` |
| `cores/<id>/sim/` | `cores/example/sim/l2/`: `l2.sh`, `tb_l2.cpp`, `unisim.v` |
| `cores/<id>/mono/host/` with `FROM` | `blocks/host/` with `FROM` |
| `cores/common/`, `contract/`, `vendor/gideon/`, `vendor/icepi/`, `tools/` | `blocks/common/`, `blocks/contract/`, `blocks/gideon/`, `blocks/icepi/`, `blocks/tools/`, each with `FROM` (written by `tools/sync_from_multicore.py`) |
| an edit in the host copy, named in its `FROM` | `cores/<id>/override/<block>/<path>` |
| `cores/<id>/mono/build.sh`, `build_mono.tcl` | `tools/build_core.sh`, `tools/build_core.tcl` (section 5) |
| `tools/pack_large_cor.sh` | `tools/pack_core.sh` (section 5) |

The example's own guides are in `docs/upstream/`: `layout.md`, `build-local.md`, `example-core.md`, `pipeline.md`, `releases.md`, `updates.md` and
`core-guide.md`.

## 3. The layer2 module and its ports

The machine is the module in `cores/<id>/layer2_<id>.v`. Its port list is the **contract**: `contract/layer2_ports.txt` (247 ports). Its version is in
`contract/VERSION` (2). `build_mono.tcl` renames the module to `layer2` (section 5), so the host's `top.v` instantiates it unchanged. The lint stage
runs `tools/contract_ports.py --check` on every `cores/<id>/layer2_<id>.v`, the large cores included (output, for example, `cpc matches (247 ports, 1
extra)`). A core that drifts fails. `amiga1200`, `diag` and `ddt_mandel` have no `cores/<id>/layer2_<id>.v`; the check does not see them. A core that
does not use a port leaves it unused and ties its outputs to the idle value.

**Extra ports.** A port beyond the contract is named in `layer2_extra` of `mono/core.toml`. `tools/contract_ports.py` accepts exactly these extras. An
extra port needs a top that connects it. The CPC edits the `top.v` of its copy (`av_v60`, named in `cores/cpc/mono/host/FROM`, T259 D30). The C128
has a top of its own (`IEC_SRQ_I`, `IEC_SRQ_O`).

The port groups that matter to a new core:

| Group | Ports (some) | What it is for |
|---|---|---|
| clocks, reset | `sys_clk`, `cpu_clk`, `mclk`, `ui_clk`, `c64_gclk`, `sid2x_clk`; `sys_rst`, `cpu_rst`, `mclk_rst`, `ui_rst` | the clocks and resets of the host's `top.v` |
| register window | `cw_addr[16:0]`, `cw_wdata/rdata`, `cw_we/re/ack`, `cw_irq` | the application's view of the core: ID at 0..3 ([Writing a core application](core-app-guide.md), section 8) |
| debug, DMA window | `dbg_*`, `dma_*`, `port_*`, `win_*`, `ram_rdata`, `cram_*`, `trx_j_*`, `tx_view` | the host's JTAG and the application's RAM window into the machine |
| picture | `pix_color[3:0]`, `pix_x`, `pix_y`, `px_we/re/rdata`, `px_ev_*`, and the DDR2 port `e_*` | section 4 |
| audio | `audio_l`, `audio_r` (signed 24 bit), `audio_sample_en`, `adc_*` | section 4 |
| input | `c64_keys[63:0]`, `c64_joy1/2[4:0]`, `c64_restore`, `paddle_*` | the key matrix and joysticks the host scans |
| machine control | `app_stop`, `app_pause`, `c64_halt_req`, `mc_halt_s`, `machine_ctl`, `core_reset_req`, `c64_halted` | Freeze and reset ([Writing a core application](core-app-guide.md), section 7) |
| DDR2 clients | `c_*`, `e_*` (128-bit, 27-bit address), `drv_*`, `reu_*`, `smp_*`, `snp_*` | the core's access to the host's memory |
| cartridge port, IEC, tape | `SLOT_*`, `slot_*`, `IEC_*`, `c2n_*` | raw pins with `i`, `o`, `oe`; the host owns the buffers |
| drive windows | `drv_io_*`, `gcr_io_*` | the built-in 1541 (section 6) |
| packet port | `pp_*` | a core's UDP/Ethernet frames; the host keeps the MAC (section 4) |
| LEDs, caps | `c64_leds`, `drive_leds_n[2:0]`, `host_caps` | `drive_leds_n`: bit 0 floppy, bit 1 hard disk (contract README) |

`tools/check_layer2_pins.py` checks the pins of a non-C64 core: every `SLOT_*`, `slot_*` and `IEC_*` output tied to a constant, none of the slot or IEC
inputs used, no C64 part instantiated. A large core runs it against its copy (`cores/cpc/sim/run_pins.sh` with `HOSTDIR=cores/cpc/mono/host`).

## 4. What the host files bring

A core does not see the board. It sees the contract. The host files of the core's copy (`cores/<id>/mono/host/`) do the rest:

- **HDMI.** Nine modes (`hdmi_modes.vh`, generated by `tools/hdmi_modes.py`): 576p/480p, 720p and 1080p at 50 and 60 Hz, and 800x600, 1024x768 and
  1280x1024 at 60 Hz. The core never makes a sync or a TMDS word.
- **Two ways to deliver a picture** (ADR-0059). (a) A **frame buffer**: the core writes RGB565 lines into buffers in the DDR2 through the `e_*` port. It
  reports them in `FB_LATEST` (0x0C0) and `FRAME_SEQ` (0x0C1) of its register block. The host's pixel layer (`pix_layer.v`, up to 960 x 1080 source
  pixels) reads them. The application sets size and position (`VideoDesc`). The frame writer is the core's (section 6). The HDMI output runs at the
  Picture setting's rate and shows the newest complete frame, whatever rate the machine runs at; nothing on HDMI locks to a core on this path. The core
  also drives a fixed raster on `pix_color`/`pix_x`/`pix_y` (host wiring, not the machine's raster): the A/V port on Auto counts its lines per frame
  (288 or more = 50 Hz, fewer = 60 Hz, `av_rgb.v`) and the pixel layer's still reads it; 312 lines for a 50 Hz machine, 263 for a 60 Hz one. (b) The **VIC path**: a 4-bit colour index with raster x/y goes into `vic_scaler.v`,
  frame-locked to the core (the C64 family). Page 6 of the register window (0x6000-0x6FFF) is forwarded to the pixel layer's registers
  (`cores/ddt_mandel/trx/ddt_regs.v`).
- **Overlay and menu.** The application draws the menu into the pixel layer and the text overlay (`overlay.v`), over the core's picture. Freeze stops the
  machine while the menu is open.
- **Audio.** The core delivers signed 24-bit samples on `audio_l`/`audio_r` with `audio_sample_en`. The host applies the tone control (`trx_tone`) and the
  master volume (`trx_gain.v`: 128 = unity, 255 = +6 dB, saturating). It feeds HDMI audio and the I2S codec. A core with a mixer of its own sets
  `own_volume` (`coreapp/src/desc.h`).
- **Input.** The host scans the keyboard and joysticks and offers `c64_keys[63:0]`, `c64_joy1/2` and `c64_restore`. The application handles USB keyboards
  and gamepads. They reach the core as registers: the pad words ([Writing a core application](core-app-guide.md), section 7) and raw key events
  (`rawkeys`).
- **Storage.** The contract has no SD or USB port. The application reads the files (FatFS on SD and USB) and gives the core the data: ROMs through the
  32 KB aperture, RAM through the RAM window, images through the DDR2 window (`window_media`: floppies in the window with a dirty-track log;
  `sector_media`: a hard disk served sector by sector through a mailbox, `sectors.h`), the 1541 through its windows. A core never opens a file.
- **DDR2.** `c_*` and `e_*` are general 128-bit client ports of the host's arbiter (`mig_arb` in `ddr2_port.v`). `drv_*` is the drive's port; `reu_*` and
  `smp_*` are the REU's and the sampler's. The application refuses a `video.fb_base` below 0x01000000 (`coreapp/src/desc_check.cc`).
- **Network.** The host keeps the MAC. A core's frames go through the packet port `pp_*` (a crossing FIFO, `pktport_host.v`). The build switch `NO_NET`
  (`top.v`) removes the network.
- **LEDs.** The case LEDs follow a source selector (`case_leds.v`: on, off, drive activity, USB activity, IRQ ...). The application writes it (the *LED
  Load Indicator* setting). `drive_leds_n` feeds LED 1 and the keyboard's lamp (`bling_io`).
- **Flash protection.** A write gate in front of the configuration flash (`flash_gate.vhd`, T44) passes only checked commands. The host application sets
  the status-register lock over 0x000000-0x3FFFFF before it starts a large core, but only when the F8 setting *Protect Flash from updates* is on (default
  off, T152 D9; `host/app/lib/flashlock.h`). A lock that does not read back refuses the start.

## 5. The flat build, the host copy, pack, start

### The flat build

`cores/<id>/mono/build.sh` runs inside the `vivado-env:2024.1` image, from the repository root:

- It refuses a descriptor whose `delivery` is not `"cfw"`.
- It needs `vendor/gideon/fpga` (`tools/vendor_gideon.sh`).
- It takes `mono_env` from `tools/core_toml.py env`.
- Vivado runs in `host/`. The output is in `host/build_mono_<id>/`: `<id>_mono.bit`, `timing.rpt`, `utilization*.rpt`, `route_status.rpt`, `vivado.log`.
- It exits 1 when there is no `.bit` or when the setup slack (WNS) is negative.
- Options: `--build-dir`, `--stop synth|place|route`, `--pack-cor --bit <bit> --app-bin <bin> [--out <cor>]` (calls `tools/pack_large_cor.sh`), `--pack`
  (the old `.cfw` through `tools/pack_cfw_mc.sh`). The C128's script also takes `--jtag`.

`cores/cpc/mono/build_mono.tcl` is the pattern of `build_mono.tcl`:

- Part `xc7a50tfgg484-1`. `set hd ../cores/cpc/mono/host`.
- Environment: `TRX_BUILD`, `TRX_STOP`, `TRX_FEATURES` (`uci`, `jtag`, `streams`; they decide `NO_UCI`, `NO_JTAG_DBG`, `NO_STREAMS`), `TRX_DEFS`. It sets
  `::env(TRX_MONO)` to 1.
- It reads `gideon_vhdl.tcl` from `$hd`, the host's Verilog from `$hd` and the `cores/common` files.
- It reads `layer2_cpc.v`, replaces `module layer2_cpc ` by `module layer2 ` (an error unless it occurs exactly once) and writes the result to
  `$bdir/layer2_mono.v`. It reads `cores/common/av_port.v`.
- Constraints: `ddr2_pins`, `pins`, `gtp_pins` and `usb_pins` from `$hd`, and `cores/cpc/mono/avid_pins.xdc`.
- `synth_design -top top`. The implementation pass uses `ExtraTimingOpt` and retries with `AltSpreadLogic_high` when WNS < 0. `trx_mtim_static`
  (`tools/vivado_lib.tcl`) runs the timing check. `write_bitstream $bdir/cpc_mono.bit` writes the result.

Four cores have a top of their own (`cores/<id>/mono/top.v`): `c128`, `c64scpu`, `diag` and `ddt_mandel`. `diag` also has `mono/layer2_diag.v`;
`ddt_mandel` has no layer-2 module. The C128's build (`cores/c128/mono/build_mono.tcl`) has its own top with `top.v.diff`, its source list in
`cores/c128/core_sources.tcl`, its own `cache_cfg_pkg.vhd`, `uart_dma` pinned to block RAM, host modules replaced by stubs (`TRX_STUB`, `mono/stubs`),
the switches `TRX_Z80`, `TRX_VDC`, `TRX_REU`, `TRX_TOP_OFF`, the files `c128_avout.v`, `av_port.v`, `av_guard.v`, and the extra constraints `avid_pins`
and `iec_srq_pins`. The VIC-20 is the newest conversion (T284 G7). Its host copy is `host/` as is, with the file set of the C264's copy.

The example builds the same way outside this tree: `tools/build_core.sh` and `tools/build_core.tcl` stage the files in MultiCore's shape in
`build/<id>/stage`, run Vivado in `stage/host` and write `build/<id>/out/<id>.bit`
([core-example](https://github.com/trx64-mc/core-example), `docs/upstream/build-local.md`).

### The host copy

A large core builds from its own copy of the host files, `cores/<id>/mono/host/` (T164 3a Q1: "Copies instead."). A change in `host/` moves neither the
core's cache key nor its build. A host fix reaches the core only when it is copied in. `mono/host/FROM` names the source commit, lists the files of the
folder and states the edits.

`tools/check_large_copies.py` (lint, "large-core host copies (T164)") checks:

- `FROM` exists and names `commit <7 or more hex digits>`;
- its `Files:` list equals the tracked files of the folder, `FROM` excepted;
- `build_mono.tcl` has the line `set hd ../cores/<id>/mono/host`;
- no code token names a live `host/` file by its bare name.

It does not compare the copy with `host/`. It does not check the descriptor's `sources`.

The cache key (`ci/lib.sh`: `mono_specs`, `mono_key`) hashes the shared files that are not under `host/` (`tools/vivado_lib.tcl`,
`tools/vendor_gideon.sh`, `tools/patches/gideon`, `vendor/icepi/hdmi`, `cores/common`) and the core's `sources`, without `cores/<id>/sim` and
`mono/reports`. The key text also holds `mono_env` and `delivery`. The `core.toml` files are not hashed (T302 D2). A change in `host/` moves no large
key.

### Pack

`tools/pack_large_cor.sh` makes the large `.cor` with `tools/cor_pack.py pack-large` (records: section 9). The limits are in `tools/cor_pack.py`
(`LARGE_*`): the `.bit` at most 8 MiB, the application at most 4 MiB, loaded at 0x30000. The manifest names the FPGA by IDCODE; it must be the XC7A50T.
The example packs with `tools/pack_core.sh`: the application from the pinned SDK, then `cor_pack.py pack-large`.

### Start

The host application (`host/app/lib/legacy.h`, `host/app/lib/host_core.cc`) stages a large core on the flash drive: the bitstream as
`/Flash/legacy/fullcore.bit`, the application as `fullcore.app`, the stamp `fullcore.stm`. A core whose stamp names it is used as it is; nothing is read
from the SD card (T297 D14). The setting `[Start] Core program` decides the rest:

- `SD card` (the default, `hostsetup_board.cc`): only the bitstream goes to the flash. The application is staged from the SD card. The ICAP starts the
  bitstream by IPROG with `WBSTAR` = the file's flash address.
- `Flash`: the bitstream and the application go to the flash. The host arms a one-shot fast-start record, and the ESP32 cycles the power (T290, T297 D8).
  When the record cannot be armed or the power cycle does not go out, the start goes on by IPROG.

## 6. What can be taken over

| Building block | Where | Use |
|---|---|---|
| IEC bus and the 1541 | `cores/common/` (`iec_bus.v`, `drive_l2.vhd`, `drive_unit.vhd`, `drive_mem.vhd`, `drive_l2_empty.v`) | read in place by several cores (C64 family, VIC-20, C264, C128). A change moves the key of every large core (section 5). The application half is the built-in drive library `cbm1541` (capability `drive_a`) |
| TRX modules | `cores/common/` (`trx_io`, `trx_sys`, `dma_win`, `trx_engine`, `drv_dbg`) | read in place by the host and the large cores |
| Register block | `cores/ddt_mandel/trx/ddt_regs.v`; the example's `rtl/example_regs.v` | ID, caps, contract, build stamp, frame-buffer registers, page-6 forward. A core's `sources` may name another core's file |
| Frame writers | `cpc_pixw.v`, `c264_pixw.v`, `c128_pixw.v`, `ddt_pixw.v`; the example's `rtl/example_pixw.v` | one per core family; copy and adapt, do not edit another core's |
| Raster signal | `ddt_dots.v`; the example's in `layer2_example.v` (`rtl/example_dots.v` is its machine's raster) | fixed 312 / 263 lines on `pix_x`/`pix_y`: the A/V port's 50 / 60 Hz on Auto and the still read it; HDMI does not lock to it |
| The host | `cores/<id>/mono/host/` | a copy (section 5) |
| The core application | the TRX64 SDK | [The TRX64 SDK, step by step](sdk-guide.md) |

**Vendored third-party machines.** The MiSTer-derived and other third-party machines are copied unchanged by a script in `tools/`
(`vendor_amstrad_mister.sh`, `vendor_atari800.sh`, `vendor_c16nano.sh`, `vendor_neogeo.sh`, `vendor_nes_mister.sh`, `vendor_snes.sh`,
`vendor_zx_mister.sh`, `vendor_zxnext.sh`; `vendor_gideon.sh` for Gideon's tree) into `cores/<id>/rtl/`, with a `SHA256SUMS` (for example
`cores/nes/rtl/SHA256SUMS`). `cores/<id>/rtl/NOTICE` describes the copy: upstream, commit, header terms, what was left out, what was changed. Anything the
build needs in another form is **generated** from the pristine copy (`tools/nes_gen.py` makes `cores/nes/gen/`). Lint checks that `gen/` is what the
generator makes. The licence stays the upstream's: the NES, SNES and several others are GPL; our own code is GPL-3.0-or-later. Every origin and licence
is a row of `PROVENANCE.md` and of the core's `NOTICE`. A core that adds a vendored part adds the row in the same commit. The licences meet per
bitstream, so check what your core combines. No ROM, Kickstart or disk image goes into a core, a `.cor` or a release; `roms` in `core.toml` lists names
only.

## 7. Return to the host

```mermaid
flowchart LR
  A["core application: System > Return to host menu<br/>(ICAP loader present, ID 0x7A)"] --> B["hw_return_to_host"]
  B --> C["write the hand-over 'menu requested' marker"]
  C --> D["interrupts off<br/>ICAP: WBSTAR := 0, IPROG"]
  D --> E["FPGA reconfigures from flash 0:<br/>the host's bitstream"]
  E --> F["host application reads and clears the marker,<br/>shows its menu instead of the default entry"]
```

The core application reconfigures the whole FPGA from flash address 0. The host's bitstream lives there. The host starts, finds the marker in the
hand-over page and shows its menu. `hw_return_to_host` is in `coreapp/src/hw.cc`. The menu entry exists only when the ICAP loader is present (ID 0x7A,
`coreapp/src/board.h`) and the hand-over page is valid (`can_return_host`, `coreapp/src/board.cc`). A large core built from the host's top has the
loader. A full firmware without the loader returns by a power cycle. A core therefore leaves the flash and the ICAP registers to the host. It must
survive being stopped at any moment by an IPROG.

## 8. CI registration and benches

- **Targets** (`ci/targets.txt`): `large:<id>` is derived from the `sources` of `mono/core.toml`. The time limit is `limit large 120` (minutes).
  `large:*` expands to `package:cfw:*`. A new core needs no line.
- **Layer check**: the core's folder goes into the `ignore:` section of `host/layers.txt`. `ci/layers_check.sh` requires every tracked file under
  `host/` and `cores/` in exactly one section. The other sections list only the partition descriptors.
- **Lanes**: `tools/core_toml.py lanes` prints `<id> large` for a core whose `cores/<id>/app/sdk.toml` `[app]` names `desc`. `ci/dispatch.py` builds
  the matrix. `ci/lane.sh core:<id>` runs the steps `unit`, `changed`, `compare`, `needs`, `build`, `fits`, `service`, `ui`, `api`, `package`,
  `deliver`. `bits:<id>` runs `key`, `fetch`, `report`: the builder builds a missing key, and `ci/fetch_bits.sh` restores the bitstream. The stage
  script of the flat build is `ci/bitstream_mono.sh`; its result is cached by the key.
- **Pack and deliver**: step `package` runs `tools/pack_large_cor.sh` with `--sizes` (from the TOML B), `--heap` and the version of
  `ci/version.sh with`. Step `deliver` copies `cores/<id>/rtl/NOTICE` as `docs/NOTICE-<id>` and the SD folder that `[app] sd` names.
- **A core without an application of its own** (`ddt_mandel`): `ci/package.sh` packs it, with the shared image or, for `app = "none"`, a 128-byte
  placeholder application record. On a feature branch a `cor` leg runs `ci/cor.sh large:<id>`.
- **Lint** (`ci/lint.sh`): `tools/core_toml.py --check`, `tools/contract_ports.py --check`, `tools/check_large_copies.py` (and its self test),
  `ci/layers_check.sh`, `tools/check_core_id.py` (its `PAIRS` list pairs the register file with `app/lib/<id>.cc`; a new core adds a pair),
  `tools/toml_a_gen.py check --all`, `tools/check_d24.py`, `ci/orchestrate.py check`, `ci/test_large_flow.sh`.

### Benches

Three files hold one line per bench. `ci/sims.txt` is `tier|name|timeout|command`. `ci/sims.deps` lists the files the bench reads. `ci/sims.lane`
names the one owner (`<bench>: large:<id>`). `ci/orchestrate.py check` requires one owner per bench and a `sims.deps` line that reads the owner core's
folder. The benches are not in the push pipeline. They run nightly (`.github/workflows/nightly.yml`) and on demand (`tools/benches.sh <core-id>`).
Patterns: `vc20_pixw`, `pet_boot`. Negative controls (mutants) belong only to flash and persistence tests (T174 D5.4).

## 9. Release

- **`.cor`** (`tools/cor_pack.py pack-large`, magic `TRXCOR01`):
  - record 1, the manifest: format 2, `kind` `"large"`, `id`, `name`, `version`, `fpga`, `idcode`, `map` (identity when the bitstream has an AXSS word,
    else `gideon_bl4`), size and SHA-256 of the bitstream, size, load address, entry (0x30000) and SHA-256 of the application, `short`, `icon_*`,
    `bit_commit`, `app_commit`;
  - record 3, the application: the raw image; `cor_pack.py` refuses an `.app` header;
  - record 4, the icon: 32 x 32 RGB565, 2048 bytes;
  - record 5, the `.bit` as it is;
  - optional records: 6 the menu description, 7 libraries, 8 files the core installs on the SD card, 9 `pre`, 10 `post`. For record 8, `install_dir` in
    `core.toml` names a folder below `cores/<id>/`. Its files are written into the core's folder at the same relative path when they are missing, never
    over a file. `install_old` names earlier shipped texts (`<name>.v<N>.<ext>`); an unedited copy of one is replaced. The layout is in the docstring of
    `tools/cor_pack.py`; the reader is `coreapp/src/instfiles.cc`.

  A large `.cor` carries no contract and no host key; `parse_large` refuses them.
- **Packing in the CI**: the lane's step `package` (section 8), or `ci/package.sh` for a core without an application lane. The package carries `.cor`
  files only, never a core folder (the folder is the user's).
- **Release**: made by hand on GitHub, never by the CI (`tools/release_mc.sh`, `tools/make_release_mc.sh`). The host installer is built from the tested
  `.txu` flash image (`tools/check_release_flash.py`). `tools/check_package_layout.py` checks the package. Release text per core:
  `tools/release_notes_mc.py`.

## 10. Checklist for a large core in this tree

A new core does not go into this tree (see the top of this guide); it starts from the example. This list is for the cores here and for the partial
cores that move (T284).

1. `cores/<id>/mono/core.toml` with `delivery = "cfw"`, `app`, `sources` and `mono_env`.
2. `cores/<id>/mono/host/` with `FROM`, copied from `host/`; `build_mono.tcl` with `set hd ../cores/<id>/mono/host`; `build.sh`. The VIC-20's files
   are the newest pattern.
3. `layer2_<id>.v` with the contract's ports (and `layer2_extra`); a register block whose ID is four ASCII bytes; Freeze (`app_stop`, `c64_halt_req`,
   `mc_halt_s`) and a status bit.
4. Unused outputs tied to idle (`tools/check_layer2_pins.py` for a non-C64 core).
5. The core's folder in the `ignore:` section of `host/layers.txt`.
6. `tools/core_toml.py --check`, `tools/contract_ports.py --check`, `tools/check_large_copies.py`.
7. The core application in `cores/<id>/app/` ([The TRX64 SDK, step by step](sdk-guide.md), [Writing a core application](core-app-guide.md));
   `[core] name` in `app/desc.toml` equal to `name`; a `PAIRS` entry in `tools/check_core_id.py`.
8. Benches: their lines in `ci/sims.txt`, `ci/sims.deps`, `ci/sims.lane`; `ci/orchestrate.py check`.
9. A logo (`cores/<id>/logo/`, `tools/core_logos/build.py`), `rtl/NOTICE` and a `PROVENANCE.md` row for anything vendored.
10. `experimental = true` until the core has run on the board.

## 11. Where a comment and the code disagree

- `tools/core_toml.py` (`SCHEMA`, `delivery`) says a `"cfw"` core starts as a `.cfw` (`tools/pack_cfw_mc.sh`) and has no `.cor`. The pipeline packs a
  large `.cor` (`ci/package.sh`; `ci/lane.sh` step `package`, `tools/pack_large_cor.sh`) and ships no `.cfw`.
- `cores/c128/mono/core.toml` (header and `delivery`) says the host starts the core as a `.cfw` and that it has no `.cor`. The pipeline packs a large
  `.cor` for it, as for every large core.
- `ci/lint.sh`, before "large-core host copies (T164)", says the descriptor's `sources` cover the copy. `tools/check_large_copies.py` does not check
  that.
- `tools/contract_ports.py` (`core_files()`) and `tools/core_toml.py` (`SCHEMA`, `top`) say `amiga1200` names its top so the contract check sees it.
  `amiga1200` has only `mono/core.toml`. `top` is read only from `cores/<id>/core.toml`. The check skips `amiga1200`.
