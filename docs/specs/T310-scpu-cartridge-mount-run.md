# T310 — The SuperCPU core runs cartridges (.crt) behind the 65816 and starts programs with Mount & Run; the REU leaves the core

**Status:** PROPOSED (2026-12-14, Alex). Scope decided (T182 D18); design decided by the coordinator (D2-D6, 2026-12-15).
**Repo:** TRX64U-MultiCore — `cores/c64scpu/` (gateware: the REU out, the 65816's hold for the app's DMA), its core app (`cores/c64scpu/app/`:
`sdk.toml` takes the cartridge block, `gateware.toml` describes the cartridge page), the shared cartridge library (`coreapp/cores/c64_cart.cc`),
benches under `cores/c64scpu/sim/`. Program and cartridge data of third parties never go into a repository.
**Issue:** [#331](https://github.com/Jondalar/TRX64U-MultiCore/issues/331) (0.3.4)
**Number:** T310 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-14, with `Space_Harrier_scpu.crt` (translated): "for 0.3.4 SuperCPU things pile up as one topic ... can you look at
them again, also whether we could get basic cartridge support in? I learn that you can actually plug a cartridge into the back of the SuperCPU."
Then, asked about T182 D15: "did the SuperCPU have an REU? ... the thing has the 16 MB RAM anyway" and "Yes, REU out exactly" (T182 D18).
Then: "that is so isolated, you can start it on a branch already, as one SuperCPU branch" (with T308, T309 and T311).
**Depends on:** T182 (the core; its 5.9 found the gaps), T33/T154 (the cartridge descriptors and the flash responder of `c64_cart_desc.h`).
**Milestone:** M3.

---

## §1 The problem

**Who.** A person who runs SuperCPU software on the c64scpu core, and the testers of #331 (Elrondo46: Space Harrier SCPU exists only as a `.crt`,
https://csdb.dk/release/?id=266559).

**What happens today.**
- **P1 No cartridge.** The core app cannot start a `.crt`: the core's `sdk.toml` takes no cartridge block and its `gateware.toml` does not describe the
  cartridge page ("Not described: ... the cartridge page 4"). The gateware has the slot already: `cart_slot_c64u` with the descriptor model (926 LUT),
  `cart_fill_c64u` (206 LUT) and the real port `slot_port_c64u` (139 LUT) are in the routed build of integration run 49303568998
  (`c64scpu_mono.utilization_hier.rpt`), and the 65816's map takes `{~game, ~exrom}` (`scpu_mem.v:116`). Not proven: a cartridge behind the 65816
  (T182 S12 was never run).
- **P2 Mount & Run (corrected 2026-12-15, read from the code).** Programs from the Library already start: T217 (done, 0.3.0-rc3) writes the
  program into the 65816's memory through the SRAM window and types RUN or SYS (`cores/c64scpu/app/lib/c64scpu.cc:367-377`, `c64scpu_prg.h:25`).
  The app's DMA path still starts only while the CPU is held on a read (`c64_top_c64scpu.v:1995`, T182 5.9 gaps (b) and (f)); nothing in the
  c64scpu app uses it.
- **P3 The REU is dead weight.** `c64_reu` (783 LUT, routed) is in the build, the app never switches it on, and it shares the DDR2 block
  `0x01000000-0x01FFFFFF` with the cartridge image. A SuperCPU has no REU (T182 D18).

Measured file of the origin: `Space_Harrier_scpu.crt`, 1,050,688 bytes, CRT hardware type 19 (Magic Desk), EXROM 0, GAME 1, 128 CHIP packets of
8 KiB at `$8000`, banks 0-127 (1 MiB, ROML only).

## §2 Scenarios

| # | Solves | Scenario | Test | Where it runs |
|---|---|---|---|---|
| S1 | P3 | The routed build has no `c64_reu`; LUT and slices below 24,165 / 7,978 (integration's routed figures); WNS >= 0; 0 routing errors | the c64scpu bitstream job's reports (`utilization_hier.rpt`, `timing.rpt`, `route_status.rpt`) | CI |
| S2 | P1 | The Library offers Run on a `.crt`; F5/F8 shows the slot "Cartridge" with Remove; Save cartridge writes a `.crt` | the core's desc / uicover units; menu simulator picture | `cores/c64scpu/app/tests`; Mac |
| S3 | P1 | Our own generated Normal 16K `.crt` (code in ROML, data in ROMH, CBM80) starts at 20 MHz and at 1 MHz | machine bench `run_crt.sh` (T182 S12, D6); board by hand | `cores/c64scpu/sim`; board |
| S4 | P1 | Magic Desk, 128 banks: a `$DE00` write switches the bank the next ROML read shows; Space Harrier SCPU runs | the bench with a generated Magic Desk image; `Space_Harrier_scpu.crt` on the board by hand | sim; board |
| S5 | P1 | An Ultimax / EasyFlash `.crt` behaves as on the original (the SCPU ROM's boot map hides the cartridge's reset vector until `$D0B6`) | generated EasyFlash image; board by hand | board |
| S6 | P1 | EasyFlash write-back: a program/erase from the 65816 reaches the `.crt` on the stick; negative control: the same file without write-back stays unchanged | board by hand (flash = persistence: the negative control is required) | board |
| S7 | P1 | Remove: the port empties and the machine cold-starts to READY without the cartridge | board by hand | board |
| S8 | P2 | Regression: Load and run of a `.prg` (T217) still works with the cartridge library linked | board by hand | board |
| S9 | P1 | A physical cartridge in the C64U's port works behind the 65816 as in the C64 core (pass-through, T182 D6) | board by hand with a cartridge Alex has | board |

## §3 Decisions

- **D1 (Alex, 2026-12-14, T182 D18):** the REU leaves the c64scpu core; step 7 of T182 is the cartridge behind the 65816 and the app's Mount & Run.
- Carried over from T182 until Alex changes them: D6 (the pass-through port as in the C64 core), D13 (every cartridge type of `c64_cart_desc.h`,
  EasyFlash 3 and the flash write-back included), D14 (the cartridge blocks already in the build stay; no new VICE-modelled RTL).
- **D2-D6 (coordinator, 2026-12-15; Alex may overturn; from the read-only design pass, file:line in the session's draft):**
  - **D2:** no 65816 hold for the app's DMA: Mount & Run of programs is T217's (P2 corrected); D1's "Mount & Run" is met by it; S8 guards it.
  - **D3:** the REU leaves by dropping `TRX_REU=1` from the core's build (the `NO_REU` branch exists); S1 proves it.
  - **D4:** the physical port stays pass-through as in the C64 core (T182 D6 carried over); S9 proves it on the board.
  - **D5:** the cartridge code is the core's own app using the unchanged `c64cart` library of the pinned SDK (no SDK release, nothing for the
    D24 ledger); what the library calls and this core lacks (the op `c64.fx_io`) is the core lib's.
  - **D6:** a machine bench `run_crt.sh` (T182 S12) with our own generated images proves S3 and S4 before the board.

## §4 Out

- The REU (D1).

## §5 While building
