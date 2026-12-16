# T284 — From 0.4.x every core is a large core: the host has no partition, and it refuses a partial .cor

**Status:** PROPOSED (2026-12-04, Alex): D1 is Alex's decision, announced in discussion #233; §5 is the list of every place
that changes. Q1-Q4 open, asked one at a time.
**Repo:** TRX64U-MultiCore — the host's gateware (floorplan, partition, decoupler), the host application, the core application
and SDK, the cores that are DFX today, tools, CI, documentation. TRX64-Ultimate (`trx64u.cor`) is large already and not
touched from here.
**Number:** T284 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-04, discussion #233 "Removing Partial Cores as of 0.4.x" (quoted in D1), after a day lost to a host
that did not route (T283 D4). Then, translated: "read #233, into the documentation, the architecture, everywhere we do the
partial and large thing ... open a spec for it here, and keep a list there of everywhere we have to touch".
**Depends on:** nothing. 0.3.x (RC3, T283) still ships with DFX cores.
**Milestone:** M3.

---

## §1 The problem

The multi-core line started as one host (layer 1) with a DFX partition (layer 2): a core is a partial bitstream for
`pb_l2`, loaded through the ICAP under the running host, connected through the 247-port contract (`contract/`). Large cores
(`cores/<id>/mono/`, a full bitstream started by IPROG, ADR-0058) came later for what does not fit.

What it costs today, measured:
- The host is routed with the reference core `c64ref` in `pb_l2`. A host change rebuilds every DFX core (`ci/plan.py`:
  host change = all DFX lanes). The host of 2026-12-04 did not route at 81.5 % of `pb_l1` (T283 D4, run 47308793658) and took
  a day of Vivado runs; the same design routed on 2026-12-01 by luck.
- The floorplan splits the device: `pb_l1` 19,400 LUT, `pb_l2` 12,000 (T283 D4). A core that does not fit `pb_l2` becomes
  large anyway (ADR-0063).
- The contract fixes what a core can reach of the host; changing a machine core needs a contract change and a host rebuild.

Alex (#233): the partition "causes constraints and it blocks me from updating machine-cores".

Parts:
- **P1 Host gateware.** No partition: no `pb_l1`/`pb_l2`, no decoupler, no partition contract, no reference core, no null core
  in the host's flash image. The host becomes a full bitstream with the menu.
- **P2 The DFX cores.** vc20, atari800, apple2, coleco, defender, ti99, ddt_novic are DFX today; each becomes a large core or
  leaves the release set.
- **P3 Host application.** A core starts by IPROG only. A partial `.cor` (a manifest without `kind = "large"`) is refused with
  a message that says why.
- **P4 Core application and SDK.** No ICAP and decoupler path ("Reload core", `coreapp/src/partial.cc`); the SDK builds large
  cores only.
- **P5 Tools and packaging.** `cor_pack.py pack` (DFX), host key, contract checks, ICAP loaders, the host pin.
- **P6 CI.** No DFX lanes, no reference-core routing, no rebuild of cores on a host change.
- **P7 Documentation.** Every document that describes partial cores as current.
- **P8 Release and users.** 0.3.x is the last line with partial cores; old `.cor` files on users' cards are refused in 0.4.x.
- **P9 Cuts across.** Start time and flash writes per core start (every start goes through the flash scratch file
  `/Flash/legacy/fullcore.bit`, `docs/c64u-flash-layout.md`), and build time (a whole-device Vivado run per core).

## §2 Scenarios — what proves it is solved

| # | Solves | Scenario | Test | Where it runs |
|---|---|---|---|---|
| S1 | P1 | the host builds as one full bitstream: no pblock, no partial, no `l2` instance in the netlist | Vivado log of the host job (no `=== T79` pblock lines, no `write_bitstream -cell l2`) | CI bitstream |
| S2 | P2 | every core of the 0.4.x release set starts from the host menu and shows its machine | board, Alex, one photo per core | board session |
| S3 | P3 | a 0.3.x partial `.cor` on the card is not started; the host says it is a partial core from 0.3.x and that 0.4.x needs a large one | host app test unit with a DFX manifest + emulator picture (ux-review) | apptests, ue2emu |
| S4 | P4 | the core app has no ICAP or decoupler call; F8 offers no "Reload core" | grep check in lint (S6) + emulator picture | lint, ue2emu |
| S5 | P6 | a host change plans no core job | `ci/test_plan.sh` case: change in `host/` -> host only | CI lint (plan tests) |
| S6 | P1, P3-P6 | nothing reintroduces the partition: no `pb_l2`, `core_decouple`, ICAP load or DFX pack in code | a lint check (like `tools/check_no_old_core.py`) | CI lint |
| S7 | P7 | no document describes partial cores as current; history stays marked as history | the §5 list ticked, grep of the doc set | review |
| S8 | P9 | start time of a large core and the flash bytes written per start are measured and recorded | board, timed start; host log of the scratch-file write | board session |

## §3 Decision

- **D1 (Alex, 2026-12-04, #233).** "As of 0.4.x the system will no longer support ICAP (DFX Partial loading) .cor and reject
  old .cor files that of that kind." "So anyone out there building cores, you HAVE to move to large cores! The samples are
  trx64-ultimate and the community ones already made by others." Recorded as
  [ADR-0065](../adr/0065-large-cores-only-from-0-4.md).
- **D2 (coordinator).** 0.3.x (RC3 with T283) still ships with the partition; T283 D4's host work goes on for it. T284 is built
  on its own branch line after 0.3.x is out.

- **D3 (Alex, 2026-12-04, G7).** "If it does not build, convert it into a large core please and hang it at the end of the pipeline" (translated). The VIC-20 `vc20` did not route in the 45-minute limit after T283 D4's smaller `pb_l2` (CI run 47354091983); it is converted first, flat like the PET (`cores/vc20/mono/`).

Open, one at a time:
- **Q1** Which of the seven DFX cores move to large for 0.4.x, which leave the set (ddt_novic never routed, atari800 never on a
  board)?
  Answered (Alex, 2026-12-11, translated): "They stay ICAP but have to move; open issues for 0.3.5, one per core": all six
  remaining DFX cores move, planned for 0.3.5 - #317 atari800, #318 apple2, #319 ddt_novic, #320 coleco, #321 ti99, #322 defender
  (T297 D2). Q2 (who ports the community cores) stays open.
- **Q2** Community cores (coleco, defender and ti99, all by Rick, GitHub OldMan2525): do we port them, or does he?
- **Q3** What the host keeps of the hardware it serves today through the contract (IEC bus, 1541 drive, DMA window, cw window,
  snoop): only what the menu needs, or more?
- **Q4** Flash writes per core start (P9): accepted as they are, or a cache that skips an unchanged scratch file?

## §4 Out

- TRX64-Ultimate (`trx64u.cor`) and `trx64g.cor`: imported by pin (`release/imports/`), large already.
- Rewriting the history in done specs and archived notes: they stay as they were written.

## §5 Where we have to touch (the list)

State 2026-12-04 (grep of `integration` b59de5df5 for DFX, partial, ICAP, `pb_l2`, reconfiguration; counts are matching files).
Each row is ticked with the commit that does it.

### Gateware (P1, P2)

| # | Place | What changes | Done |
|---|---|---|---|
| G1 | `host/build.tcl` | floorplans A/B, pblocks, `SNAPPING_MODE`, `RESET_AFTER_RECONFIG`, T79 trial switches, `read_checkpoint -cell l2`, the grey-box partial (`write_bitstream -cell l2`, line 490) go; one full build | |
| G2 | `host/top.v`, `host/dfx_decouple.v` | the `l2` instance, the decoupler, the edge registers (T283 D4 a) go; what Q3 keeps moves into the host | |
| G3 | `host/core.tcl`, `host/layers.txt` | the reference core and the `core:`/`shared:` sections | |
| G4 | `host/ultimate_sys.vhd` | the buses to layer 2 (drv_io, gcr_io, cw, dma, snoop) per Q3 | |
| G5 | `contract/` (`layer2_ports.txt`, version, `host_pin.txt`) | the partition contract goes; the host pin (T94 D13) stays or goes with it | |
| G6 | `cores/c64ref/`, `cores/null/` | reference core and null core go (`null` builds the host update file today) | |
| G7 | `cores/{vc20,atari800,apple2,coleco,defender,ti99,ddt_novic}/` | each gets a `mono/` tree or leaves (Q1, Q2); `layer2_<id>.v` and `core_sources.tcl` go | vc20 done 2026-12-04 (D3): `cores/vc20/mono/` (core.toml, build_mono.tcl, build.sh, host/ copy of host/ with T283), `core.toml` and `core_sources.tcl` gone (the checker's list is `app/rtl_check_sources.tcl`), `layer2_vc20.v` stays (it is the core); open: the host menu lane's emulator test still uses vc20 (`HOST_EMU_CORE`), now a large lane |
| G8 | `cores/common/`, `cores/c64u/`, `cores/c1541/` | check who still reads them once no DFX core does | |
| G9 | `host/icap_test/`, host sims of the DFX edge (`host/sim/dma_bus` ...) | go | |

### Host application (P3)

| # | Place | What changes | Done |
|---|---|---|---|
| H1 | `host/app/lib/coreboot.cc/.h` | ICAP load, decouple, contract and host-key checks go; start = IPROG (`cfw.cc`, `legacy.cc`) | |
| H2 | `host/app/lib/hostui.cc:448` (the large/full test), `coremaint.cc`, `cfw.cc` | a manifest without `kind = "large"` is refused with the S3 message | |
| H3 | `host/app/lib/hostui.cc`, `startcheck.cc`, `legacy.cc` | DFX-only rows, checks and wording | |
| H4 | `host-app/software/io/icap/` | Gideon's ICAP driver: still needed? | |
| H5 | `tests/hostapp/` (`test_corlarge.cc`, `test_cor.cc`, `test_correc.cc`, `emu_host.sh`, render) | DFX cases go, S3 case added | |

### Core application and SDK (P4)

| # | Place | What changes | Done |
|---|---|---|---|
| A1 | `coreapp/src/partial.cc/.h` | "Reload core" goes | |
| A2 | `coreapp/src/hw.cc/.h`, `boot.cc`, `cor.cc`, `board.cc`, `ctx.h`, `start.h`, `menutree.h` | ICAP/decoupler access and the partial branch | |
| A3 | `coreapp/gateware/host.toml`, `shared.toml` | host-side registers of the partition | |
| A4 | `tests/coreapp/` (`test_hostkey.cc`, `cor_build.h`, render) | DFX cases | |
| A5 | `docs/dev/sdk-guide.md`, SDK templates | large cores only | |

### Tools and packaging (P5)

| # | Place | What changes | Done |
|---|---|---|---|
| T1 | `tools/cor_pack.py` (+ `test_cor_pack.py`, `test_descrec.py`) | `pack` (DFX), `contract`, `host_key`, partial record go; `pack-large` stays | |
| T2 | `tools/t79/` (`icap_load.py`, `partial_load.py`), `tools/legacy_boot/` | go or move to history | |
| T3 | `tools/host_pin.sh`, `tools/check_no_old_core.py`, `tools/rtl_check.py` | per G5; S6 check added | |
| T4 | `tools/core_toml.py`, `tools/core_move.py`, `tools/pack_cores_mc.sh`, `tools/sdk_check.sh`, `tools/ue2emu_core.py`, `tools/test_app_build.py`, `tools/test_make_release_mc.py` | DFX branches | |
| T5 | `docs/board-tooling.md` | swap and partial-load steps | |

### CI (P6)

| # | Place | What changes | Done |
|---|---|---|---|
| C1 | `ci/plan.py`, `ci/test_plan.sh`, `ci/dispatch.py`, `ci/orchestrate.py` (+ tests) | DFX lanes, "host change = every DFX core", reference core | |
| C2 | `ci/bitstream_layers.sh`, `ci/test_layers_flow.sh`, `ci/bitstream.sh`, `ci/lib.sh` (host key, `T79_*`) | layer flow goes | |
| C3 | `ci/package.sh`, `ci/pack_one.sh`, `ci/base_cor.py`, `ci/targets.txt`, `ci/lane.sh` | DFX packing | |
| C4 | `.github/workflows/matrix.yml`, `ci/fetch_bits` tests | DFX jobs | |
| C5 | T278 (Hetzner runners: "large cores only") | now the whole build | |

### Documentation and architecture (P7)

| # | Place | What changes | Done |
|---|---|---|---|
| D1 | `docs/adr/0065-large-cores-only-from-0-4.md` + `README.md` | the decision | 2026-12-04 |
| D2 | ADR-0055 (ICAP load), ADR-0063 (pb_l1 grows) | marked superseded for 0.4.x | 2026-12-04 |
| D3 | ADR-0058, ADR-0059, ADR-0061 | IPROG for every core; picture path and video out without the partition | |
| D4 | `docs/dev/core-guide.md` | the DFX/large choice becomes "large"; note of #233 at the top | 2026-12-04 (note); 2026-12-15 (guide: large cores only, DFX sections removed, core-example as the start) |
| D5 | `docs/dev/core-app-guide.md`, `docs/dev/boundary-trx64u.md` | partial paths | |
| D6 | `docs/layering-map.md` | layer 2 as a partition goes | |
| D7 | `docs/manual/` 03, 04, 05, 08, 09, 11, 13, 16 | partial cores, "Reload core", swap; with the 0.4.x release | |
| D8 | `docs/boot-chain-concept.md`, `docs/c64u-flash-layout.md`, `docs/generic-app-requirements.md`, `docs/other-cores.md`, `docs/ultimate-app-hw-spec.md` | partition, null core in flash | |
| D9 | `docs/contracts/trx64u-firmware-handover.md` | both sides (TRX64U-FW session) | |
| D10 | `docs/ui/` (row audit, checklist) | DFX rows | |
| D11 | `CLAUDE.md`, `.claude/skills/fpga-gateware/SKILL.md`, the user's copy of that skill | tree, floorplan, DFX sections | 2026-12-04 (CLAUDE.md note) |
| D12 | private overlay: `.claude/context.md`, the site (arc42, floorplan), the T239.3 page | architecture pictures | |
| D13 | `PROVENANCE.md:28` | "the partial bitstream of one core" | |

### Release (P8)

| # | Place | What changes | Done |
|---|---|---|---|
| R1 | discussion #233 | announced (Alex) | 2026-12-04 |
| R2 | `release/boards/u64e2.toml`, `release/imports/release.txt` | DFX entries | |
| R3 | the 0.4.0 release notes | partial `.cor` files are refused; which cores moved | |
