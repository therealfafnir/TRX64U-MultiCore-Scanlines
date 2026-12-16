# T311 — A person chooses which ROM file a core loads for a ROM role, instead of the first name found

**Status:** PROPOSED (2026-12-14, Alex). Design questions open.
**Repo:** TRX64U-MultiCore — the shared core app (`coreapp/`: the ROM table of the description record, `[[rom]]` rows; the ROM search and the
settings), generic for every core with `[[rom]]` rows (T192 D24: no per-core code), the manual.
**Issue:** [#359](https://github.com/Jondalar/TRX64U-MultiCore/issues/359) (0.3.4)
**Number:** T311 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-14, during the SuperCPU topics of 0.3.4 (translated): "Also, I think one should be allowed to choose the ROMs."
**Depends on:** T289 (VICE's ROM names), T239.3 (the description record, `[[rom]]`).
**Milestone:** M3.

---

## §1 The problem

- **P1 The first name wins.** A `[[rom]]` row lists accepted file names; the core loads the first one it finds in its `roms/` folder. The SuperCPU
  ROM row: `names = ["scpu64.rom", "scpu.rom", "supercpu.rom", "scpu64-v2.04.rom", "scpu64"]` (`cores/c64scpu/app/desc.toml:77`). To compare two
  versions (#347: Elrondo46 runs SuperCPU ROM 2.04, Alex 1.40) a person has to rename files on the card.
- **P2 Every core has it.** The same holds for every role of every core with `[[rom]]` rows (KERNAL, BASIC, character ROM, drive ROMs ...).

## §2 Scenarios

To be written with the design (one question at a time with Alex).

## §3 Decisions

## §4 Out

## §5 While building
