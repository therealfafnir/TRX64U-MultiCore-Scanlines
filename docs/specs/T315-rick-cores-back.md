# T315 — TI-99/4A, ColecoVision and Defender go back to Rick: each is a large core in his fork of the example, published through the registry, and leaves MultiCore's tree and package

**Status:** PROPOSED (2026-12-15, Alex).
**Repo:** TRX64U-MultiCore (the removal: `cores/ti99/`, `cores/coleco/`, `cores/defender/`, the package, the manual, `PROVENANCE.md`);
`trx64-mc/core-example` (the guide, an upstream path under `docs/upstream/`); Rick's (OldMan2525) repositories (the cores, built by him).
**Issue:** [#372](https://github.com/Jondalar/TRX64U-MultiCore/issues/372) (0.3.5); it takes over #320, #321, #322.
**Number:** T315 (registry: `TODO.md`).
**Origin:** #207 (0.3.0, Alex): Rick's partial cores came into MultiCore "to reduce dependencies": ColecoVision (#209), Defender (#210),
TI-99/4A (#102). Alex, 2026-12-15 (translated): "We had taken over Rick's partial cores, he wants them 'back' ... so out of MC into a fork
repo." Asked whether this becomes a spec of its own with the guide as an acceptance criterion and #320-#322 in it: "Yes please".
**Depends on:** T279.1 (the example), T239.4.5 (publishing through the registry), T284 / ADR-0065 (from 0.4.x every core is a large core;
announcement #233).
**Milestone:** M3.

---

## §1 The problem

- **Who:** Rick (OldMan2525), the author of the three cores; MultiCore, which builds and ships them today; the testers who load them.
- **What he wants:** the three cores back in repositories of his own, built the way the example builds a core, so that he releases them
  himself and MultiCore no longer carries them.
- **What happens today** (2026-12-15):
  - The three are DFX cores in this tree: `cores/<id>/` with `layer2_<id>.v`, `core_sources.tcl`, `app/`, `experimental = true`
    (`ti99` 0.0.1, `coleco` 0.1.0, `defender` 0.1.0). The package ships `ti99.cor`, `coleco.cor`, `defender.cor`. The manual has
    11.21 (ColecoVision) and sections for the other two; `PROVENANCE.md` names their sources.
  - #320, #321, #322 (0.3.5) plan to make them large cores here (T284 P2, T297 D2).
  - Rick builds TI-99 as a large core in his fork of MultiCore (`OldMan2525/TRX64U-MultiCore`, branch `ti99-peripherals`, test builds on 0.3.2,
    #280), not in a fork of the example. He built the Intellivision core on the example (`OldMan2525/intv-trx64u`; his notes:
    trx64-mc/core-example#1, all fixed but one).
  - No guide of the example says how a core of MultiCore moves into a fork: which files of `cores/<id>/` go along, what replaces
    `layer2_<id>.v` and `core_sources.tcl`, what happens to the app, how the core then reaches the testers.
- **Why it matters:** from 0.4.x MultiCore ships no partial core (ADR-0065); without the move the three either need work here that their
  author wants to do himself, or they drop out.

Parts:
- **P1** A guide of the example: a core leaves MultiCore into a fork.
- **P2** Each of the three is a large core in Rick's repository, released there, with its entry in the registry.
- **P3** MultiCore drops the three from its tree, its package and its documents.
- **P4** The testers find each core at its new place.

## §2 Scenarios — what proves it is solved

| # | Solves | Scenario | Test | Where it runs |
|---|---|---|---|---|
| S1 | P1 | `docs/upstream/` of the example has a guide that names the files of a MultiCore `cores/<id>/` that move, what replaces `layer2_<id>.v` and `core_sources.tcl`, what the app needs, and the way to the registry. Rick follows it for the first of the three. | the guide; the first run of Rick's fork green | the example; Rick's CI |
| S2 | P2 | For each core: a release `v<x.y.z>` in Rick's repository, and its entry `cores/<id>.toml` merged in `trx64-mc/registry`, naming that release's asset. | the registry pull request, merged | the registry |
| S3 | P3 | MultiCore's next package after a core's S2 holds no `.cor` of it; the tree has no `cores/<id>/`; the manual and `PROVENANCE.md` no longer describe it as ours; the pipeline is green. | the package listing of that run; `git ls-files cores/<id>` empty | CI |
| S4 | P4 | #66 and the wiki page Cores link each of the three to Rick's release. | the two pages | GitHub |

## §3 Decision

- **D1 (Alex, 2026-12-15, translated):** "he wants them 'back' ... so out of MC into a fork repo". The three cores move to Rick.
- **D2 (Alex, 2026-12-15):** "Yes please" to: a spec of its own; the guide in the example is an acceptance criterion (S1); #320, #321
  and #322 (the move to large cores inside MultiCore) are part of this spec and are no longer done here.
- **D3 (Alex, 2026-12-15, on PR #375, the Microbee core):** "I am in the middle to ramp up a core registry, in order to not build every core
  in my CI/CD here, as this already take 4-8 hours to build MultiCore completely and every new core extends the timeline". Asked whether the
  documentation suggests that new cores are taken in here (translated): "Does our documentation suggest that we 'happily' take new cores and
  build them here?" - it did (the core guide's checklist leads into this tree and its CI) - "do it urgently". `CONTRIBUTING.md` gets the section
  New cores (a new core lives in a fork of the example, is released there and goes through the registry); the core guide points there.

## §4 Out

- Changes to the cores' gateware or applications: Rick's.
- The host menu's registry client (T239.4.2).

## §5 Decisions taken while building
