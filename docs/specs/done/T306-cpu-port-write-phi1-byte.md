# T306 — A CPU write to $0000/$0001 leaves the VIC-II's phi1 byte in the RAM below, as on the real machine

**Status:** DONE (2026-12-14). D1-D6 decided. c128 built; c64scpu stays as it is (D4); S1 and S2 passed on the board (c128, C64 mode, integration 5676aac8).
**Repo:** TRX64U-MultiCore — `cores/c128` (`c64_bus_arbiter_c128.v`, `c64_top_c128.v`), `cores/c64scpu` unchanged (D4). `vendor/icepi/c64_bus_arbiter.v` stays as it is.
**Issue:** [#335](https://github.com/Jondalar/TRX64U-MultiCore/issues/335) (0.3.3)
**Number:** T306 (registry: `TODO.md`).
**Origin:** issue #335 (enver-haase, 2026-12-13): "A 6510 write to `$00`/`$01` goes into the CPU's I/O port. The 6510 doesn't drive the data bus in that
cycle, but it puts out the address and pulls R/W low, so the RAM cell underneath is written with what the bus still holds from phi1: the VIC-II's last fetch."
Alex, 2026-12-13 (sprint refinement): take the fix TRX64-Ultimate-Kawari made, 1:1.
**Depends on:** TRX64-Ultimate-Kawari commit 8012854b3 (its issue 1; the same change as TRX64-Ultimate PR #30).
**Milestone:** M3.

Open (one line, as in the TODO table): Done 12-14: S1/S2 on the board (c128, C64 mode); c64scpu stays (D4)

---

## §1 The problem

A program that writes the CPU port and then looks at the RAM below it (through the VIC-II or a DMA) sees the CPU's byte. The real machine shows the byte
of the VIC-II's last phi1 access. VICE does the same as the real machine: `zero_store()` writes `vicii_read_phi1_lowlevel()` for `$00` and `$01`
(VICE `e635822a93`: `src/c64/c64mem.c:370-390`, `src/c128/c128mem.c:763-795`). Two VICE testprogs check it: `general/ram0001/test1.prg` and
`general/fuxxortest/ef2-inst4a.prg` (Emu-Fuxx0r v2, Plush, 2001).

- **P1 c128 (C64 mode and C128 mode).** `cores/c128/c64_bus_arbiter_c128.v` (at `abc534664`) puts the CPU's byte on the bus for every CPU write
  (`:409-410` `bus = cpu_dout`) and gives it to the RAM (`:519` `ram_din = cpu_dout`), `$0000`/`$0001` included.
- **P2 c64scpu.** `cores/c64scpu/c64_bus_arbiter_c64scpu.v` has the same two lines (`:389-390`, `:467`). The 65816's write to `$0000`/`$0001` does not reach
  the arbiter as a write in the normal maps: `scpu_mem.v` keeps it in the SRAM (`d_wk = WK_MEM`, the mirror leaves out `a16[15:1] == 0`), so `fwd` is 0 and
  `cpu65816_c64scpu.v:206-208` shows the arbiter a read of `$0000`. Only in the internal-RAM maps (class RC: boot, dos and hw set, `scpu_cfgtab.txt` area 0
  rows 14-15) is the write forwarded, with the 65816's byte. VICE's SuperCPU writes the CPU's byte to the C64 RAM there (`src/scpu64/scpu64mem.c:289-298`
  `zero_store_int`, `mem_ram[addr] = value`), and nothing in the unmirrored maps (`:268-275` `zero_store`: SRAM only). See D4.
- **P3 the vendored original.** `vendor/icepi/c64_bus_arbiter.v:454` has the same line. Nothing here builds it; upstream m1nl/icepi-zero-c64#4 is open.

## §2 Scenarios

| # | Solves | Scenario | Proof | State |
|---|---|---|---|---|
| S1 | P1 (C64 mode) | VICE testprog `general/ram0001/test1.prg` passes on c128 (C64 mode) | board step: Alex runs the program | done 2026-12-14: the border stays green (colour 5; an error sets 10, `test1.s`), Alex's photo, integration 5676aac8 |
| S2 | P1 (C64 mode) | VICE testprog `general/fuxxortest/ef2-inst4a.prg` on c128 (C64 mode) shows the RAM bytes at `$00`/`$01` as `A5 42` (the phi1 byte); its port read of `$01` is `$75`, the C128's CAPS LOCK bit (D6) | board step: Alex runs the program | done 2026-12-14: result line `A5 42 2F 75`, Alex's photo, integration 5676aac8 |
| S3 | P1 | The changed arbiter and top elaborate with no implicit net and no new warning; every pin of the arbiter's instance is a port and every port is connected | yosys and verilator lint, before and after (§5 B5) | done 2026-12-13 |

The testprogs are third-party programs: they are not checked in and run by hand.

## §3 Decision

- **D1** (Alex, 2026-12-13: take Kawari's fix 1:1). The top gives the arbiter `cpu_port_wr`: a CPU write to `$0000`/`$0001`, not an external DMA cycle
  (`we_a && addr_a[15:1] == 15'd0 && !ext_dma_cyc`). The arbiter then does not drive the bus with the CPU's byte, and `ram_din = cpu_port_wr ? last_bus :
  cpu_dout`. The turbo path is not changed (Alex decided that for Kawari; it is not built here): the c128 builds with `NO_TURBO` (`core_sources.tcl:81`; the
  mono build takes those defines, `mono/build_mono.tcl:61-65`).
- **D2** Each core changes its own copy, no shared include: c128 = `c64_bus_arbiter_c128.v` with `c64_top_c128.v`; c64scpu: none (D4).
- **D3** `vendor/icepi/c64_bus_arbiter.v` stays unchanged (vendored, not built here; the upstream pull request is open).
- **D4 (Alex, 2026-12-13, translated: "We leave it as it is"):** c64scpu is not changed. The change has no effect in its normal maps (P2: the 65816's write to
  $0000/$0001 stays in the SuperCPU's SRAM, the mirror leaves the two addresses out, `scpu_mem.v:220`), and where it has one (the RC maps) it would move the
  core away from VICE's SuperCPU, which writes the CPU's byte.

- **D5 (Alex, 2026-12-13: "A", answer to Q2):** C128 mode at 2 MHz keeps the deviation of B2: a plain store to `$00`/`$01` whose previous cycle ran in
  the VIC half gets the CPU's last read, not a VIC byte. No code for it; recorded in §4. C64 mode and C128 mode at 1 MHz write the phi1 byte (D1, B2).
- **D6 (Alex, 2026-12-14, on the board result of S2: "PASS, reworded"):** `ef2-inst4a` prints the RAM bytes it wrote at `$00`/`$01` (`A5 42`,
  right) and the values it read from the CPU port (`2F 75`); it expects `2F 35` and turns the border red. Bit 6 of `$01` is the 8502's CAPS LOCK
  (ASCII/DIN) input with a pull-up: a real C128 reads 1 there while the key is up, and VICE x128 does the same in C64 mode (`c128mem.c:625`, pull-up
  `0x57`; `c64pla.c:55-58` clears it only while the key is down). The test is written for the 6510 and cannot pass on a C128; S2 counts the RAM bytes,
  the part T306 is about.

## §4 Out

- The turbo path (Alex for Kawari, translated: "leave turbo as it is").
- `vendor/icepi/c64_bus_arbiter.v` (D3).
- C128 mode at 2 MHz, a plain store after a VIC-half cycle: the RAM below gets the CPU's last read, not the phi1 byte (D5, B2).
- A bench: lint only (sprint brief, 2026-12-13). Kawari's turbo bench `port01` proves the same arbiter lines in that repository.

## §5 Decisions taken while building

- The lint helpers are kept in `cores/c128/sim/lint/` (`lint_c128.sh` yosys, `vl_arb.sh` verilator, `portcheck.py` the instance pins, `mmu8722_stub.v`).

- **B1 The Z80 (c128).** `cpu_addr` / `cpu_we` are the Z80's while `z80_act` (`c64_top_c128.v:677-679`). The Z80 has no port at `$00`/`$01`, and CP/M
  keeps its warm-boot jump at `$0000`, so `cpu_port_wr` also has `!z80_act`. `z80_act` changes at `z80_lat`, two clocks after the PHI2 fall (VIC half);
  `addr_a` follows one clock later. The CPU half sees both settled.
- **B2 `last_bus` is the VIC-II's last phi1 byte (c128), read from the code.** `last_bus <= bus` every clock (`c64_bus_arbiter_c128.v:403-404`). In the VIC
  half `bus` is the VIC branch's RAM, character ROM or ROMH byte (`:694-720`; the colour RAM nibble only with AEC high). In the CPU half of a port write the
  first branch (`cpu_we && vic_aec`) leaves `bus = last_bus`, so the byte holds until the RAM takes `ram_din` with its command (`c64_top_c128.v:1976-1981`).
  C64 mode and C128 mode at 1 MHz: the same byte. C128 mode at 2 MHz (review 2026-12-13): when the cycle before the port write ran in the VIC half
  (`fast_lcyc` 1, e.g. the operand fetch of `STA $01`), no RAM command is left in that half, `bus` is `ram_dout`'s held word (the CPU's last read), and that
  is what `last_bus` carries into the write (`c64_top_c128.v:707-713`, `c64_bus_arbiter_c128.v:525`); VICE writes the phi1 byte at both speeds
  (`c128mem.c:771`, `:793`). Read-modify-write is right (the cycle before is a port access too). Kept as a deviation (D5). Not measured; S1/S2 prove C64 mode.
- **B3 C128 mode.** The RAM written is `ram_addr = map_t_addr`, the MMU's translated page 0, as VICE's `mem_page_zero` (`c128mem.c:771`, `:793`).
- **B4 Other consumers of `bus` in that CPU half.** `cart_din` and `reu_din` are `bus`; `cart_we` is set for every CPU write while a cartridge is present.
  A cartridge now sees the phi1 byte at `$0000`/`$0001`, as on the real port. `sid_din`, `cia*_din`, `vdc_din`, `vicie_din` take `cpu_dout` and are not
  selected at `$0000`/`$0001`. The only instance of `c64_bus_arbiter_c128` is in `c64_top_c128.v`; no bench instantiates it.
- **B5 Lint (S3), 2026-12-13, origin/integration `abc534664` against the branch.**
  - yosys 0.70 (`read_verilog -sv` of `c64_top_c128.v`, `c64_bus_arbiter_c128.v`, `c128_map.v`; `hierarchy -top c64_top_c128; proc`) with the defines of the
    core build plus `Z80`, of the mono build, and without `Z80`: the same warnings before and after (4x tri-state at `c64_top_c128.v:1297-1300`; without `Z80`
    also the old implicit `rom_wait_q` and `rom_hold` (`c64_top_c128.v:737`; declared only under `ifdef Z80`, undriven without it; no shipped build lacks
    `Z80`, `mono_env` has `TRX_Z80=1`), one line lower now). No new implicit net.
  - verilator 5.052 `--lint-only -Wall` of `c64_bus_arbiter_c128` (with `c128_map.v`, `c64_pla_c128.v`, a port stub of `mmu8722`): 44 warnings before, the
    same 44 after.
  - The pins of `c64_bus_arbiter_0` in `c64_top_c128.v` against the module's ports: 164/164 before, 165/165 after; no unknown pin, no unconnected port.
