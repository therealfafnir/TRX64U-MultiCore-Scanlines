# T308 — The C128 and the SuperCPU core set their reDIP:SID and CIA models from F5, at once, with the rows of trx64u

**Status:** PROPOSED (2026-12-13, Alex). Design decided (D1-D6); nothing built.
**Repo:** TRX64U-MultiCore — the gateware of `cores/c128/` and `cores/c64scpu/` (a register in place of the constant `C64_FLAGS` bits, the 6581
filter values of the reDIP block), their core apps (`app/desc.toml` rows, the register writes in `app/gateware.toml`).
**Issue:** [#351](https://github.com/Jondalar/TRX64U-MultiCore/issues/351) (Backlog, no release yet)
**Number:** T308 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-13, after #347 (a tester hears scratchy SID sound in SuperCPU demos), translated: "the SID sound itself is scratchy in that
demo ... we have no config for it in the menu at all. That is bad." Then: "make a spec for the C128 and the C64SCPU so that we have the SID settings
etc. there too, please."
**Depends on:** T182 (the SuperCPU core), T227 D2 (the SuperCPU core has one SID; lifted by D6), the reDIP block (`vendor/icepi/c64_redip_sid/`), trx64u's audio
menu in TRX64-Ultimate (`software/trx64u/base/menu.toml`, `resid8_filter.h`) as the reference for names and values.
**Milestone:** M3.

---

## §1 The problem

**Who.** A person who plays demos and games on the C128 core or the SuperCPU core and wants them to sound as on the machine they were made for.

**What happens today.** Both cores take the SID and CIA models from a constant fixed when the bitstream is built:

- `cores/c64scpu/c64_core_c64scpu.v:25/27` and `cores/c128/c64_core_c128.v:25/27`: `C64_FLAGS` = `...0011_1011` (one SID) or `...0011_1111` (`SID2`).
- Bit 1 goes to the reDIP block as `sid_model`; `vendor/icepi/c64_redip_sid/sid_api.sv:66` makes it `sid::MOS8580`. Every SID is an 8580.
- The 6581 filter curve is fixed too: `sid_api.sv:69-70` and `:75-76` (base 245, offset -780; the second SID 240, -785).
- Bit 0 is the CIA model of both CIAs (`c64_top_c128.v:936/993`, `c64_top_c64scpu.v:881`): 8521.
- The C128 builds two SIDs (`SID2`): bits 2-4 turn the second one on, split it left and right, and play the first one on it until a program
  writes to $D420/$D500 (auto mono, `cores/c64u/c64_redip_sid_pot.v:247`).
- The SuperCPU core builds both SID engines too (`sid_api.sv:61`, `NS = 2`), but without `SID2` (T227 D2) bit 2 is 0: the block runs mono,
  SID 1 answers at $D400 and SID 2 at $D400, $D420 and $D500 at once (`sid_api.sv:74`). A demo for two SIDs feeds both register sets into SID 2
  (Popel Premiere, Cyberpunx 1999, says on its disk: "add second SID at $d500").

No register carries these bits, so no menu row can change them. A demo written for the 6581 plays with the 8580's filter and waveforms.

**Parts.**
- **P1 SID model.** 6581 or 8580.
- **P2 6581 filter curve.** Real 6581 chips differ in their filter; the curve is a fixed pair of numbers per SID today.
- **P3 Second SID.** On or off, stereo or mono, in both cores (the SuperCPU core since D6).
- **P4 CIA model.** 6526 or 8521.
- **P5 Menu.** The rows are in F5, the change is heard or felt at once, and the value is there again at the next start.
- **P6 Cost.** Both cores still route and meet timing; no other core and not the host changes.

## §2 Scenarios

| # | Solves | Scenario | Proof |
|---|---|---|---|
| S1 | P1 | F5 of both cores shows `reDIP:SID model` (6581, 8580), 6581 when nothing is saved; a change sets the model bit of the reDIP block | core app unit (the row, the register write); board: Alex hears a 6581 tune change without a reset |
| S2 | P2 | `reDIP:SID 1 filter curve` (and `reDIP:SID 2 filter curve`) with trx64u's values; each choice writes trx64u's base and offset pair into the reDIP block; `6581 Custom` writes the values of the rows `reDIP:SID n 6581 base` and `6581 offset` | core app unit (one write per choice, the pairs equal to `resid8_filter.h`); board: Galway and Extreme sound different on a 6581 tune |
| S3 | P3 | Both cores: `reDIP:SID 2` (Off, Stereo, Stereo (mono until used), Stereo (hard); D7), default Stereo (mono until used); each value sets the three bits of D5 | core app unit; board: a stereo tune plays left and right, a mono tune on both channels |
| S4 | P4 | F5 of both cores shows `CIA model` (6526, 8521), 8521 when nothing is saved; a change sets the model of both CIAs | core app unit; board: a CIA test program (committed with the change) reads the 6526 and the 8521 difference |
| S5 | P5 | A change acts at once, with no reset; at the next start of the core the saved values are written before the machine runs | core app unit (the settings file, the writes at start); board: change, power cycle by Alex, the value is still set and heard |
| S6 | P6 | Both cores route with timing met; the LUT and FF difference against the last build is written here from the Vivado report; the keys of the host and of `c64ref` do not change | CI bitstream jobs (report lines); `ci/test_keys.sh` |

## §3 Decisions

- **D1 (Alex, 2026-12-13): scope.** The SID model, the 6581 filter curve, the second SID and the CIA model, in both cores (the second SID of the
  SuperCPU core since D6).
- **D2 (Alex, 2026-12-13, translated: "Immediately. As with Gideon and TRX64U"):** every row acts at once (`WHEN_LIVE`), no reset, no ring mark.
- **D3 (Alex, 2026-12-13): defaults.** SID 6581, CIA 8521. The second SID of the C128 keeps today's behaviour (D5); the SuperCPU core takes the same default (D6).
- **D4 (Alex, 2026-12-13, translated: "it is all in TRX64U, take it from there!", then: keep reDIP):** the rows, their names and the preset values
  come from trx64u's audio menu (`menu.toml`: the `reDIP:SID` labels, the list `filters`; `resid8_filter.h`: the base and offset of each curve), as
  far as Dag Lem's reDIP block can do them. The cores keep `SID_REDIP` (the reSID8 path stays off: its mixer alone costs about 1,200 LUT, T79.1).
  The filter list is trx64u's without `8580`, which needs reSID8's filter source select: `Chip model` (245/-780, today's curve), `6581 Follin`,
  `6581 Galway`, `6581 Average`, `6581 Strong`, `6581 Extreme`, `6581 Custom`. The curve acts on a 6581 only (the reDIP block's own rule). This
  replaces the step row of the first answer.
- **D5 (coordinator, from D4: trx64u has no row for the reDIP block's three switches):** the C128's `reDIP:SID 2` row maps to the bits of
  `C64_FLAGS` 2-4 (dual, pan, auto mono): Off = 0/-/-, Stereo = 1/1/0, Stereo (mono until used) = 1/1/1, Both centre = 1/0/0 (named `Stereo (hard)` by D7).
- **D6 (Alex, 2026-12-14, translated: "Good, then do it"):** asked after the finding that the reDIP block builds both SID engines in the
  SuperCPU core as well and T227 D2 only switched the second one off: the SuperCPU core gets `reDIP:SID 2` and `reDIP:SID 2 filter curve` as
  the C128, with D5's mapping. T227 D2 is lifted. The default is the C128's, Stereo (mono until used) (coordinator: one row, one default in
  both cores). The core's top already carries left and right audio (`c64_top_c64scpu.v:46-47`).
- **D7 (coordinator, 2026-12-15; corrects D5's name):** the value `Both centre` (dual 1, pan 0) is named `Stereo (hard)`. Read in the
  wrapper (`cores/c64u/c64_redip_sid_pot.v:80-99`): pan 1 mixes L = 0.75 SID 1 + 0.25 SID 2 and the mirror for R; pan 0 with dual gives
  L = SID 1, R = SID 2; no bit combination plays both SIDs centred. SID 2's `Chip model` curve is trx64u's 245/-780 as SID 1's (D4), not the
  wrapper's former fixed 240/-785.
- **Shared files:** `cores/c64u/c64_redip_sid_pot.v` and `sid_api.sv` are read by `c64u` and by the reference core `c64ref` too. C128 and SuperCPU take
  their own copies with the new inputs, so the host's key does not change (S6).

## §4 Out

Decided with D4 (Alex chose "keep reDIP", which names what is left out):
- trx64u's rows that need reSID8: filter resonance, digis level, combined waveforms apart from the model, the `8580` filter on a 6581, the filter
  off switch, the eight SID addresses and the range split.
- trx64u's volumes, pan steps, speaker and SID socket rows.

## §5 While building
