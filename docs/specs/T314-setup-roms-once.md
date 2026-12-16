# T314 — The whole setup run checks the ROMs once: the ROMs tour over F8 > Cores and ROMs, without the wizard's own ROM page

**Status:** PROPOSED (2026-12-15, Alex), for 0.3.4.
**Repo:** TRX64U-MultiCore — the host's setup flow (`host/app/wizardFlow.toml`, compiled by `tools/gen_wizflow.py` into
`host/app/lib/wizflow_default.inc`), its tests and the manual (3.2).
**Issue:** [#369](https://github.com/Jondalar/TRX64U-MultiCore/issues/369) (0.3.4).
**Number:** T314 (registry: `TODO.md`).
**Origin:** Alex at the board with release 0.3.3, 2026-12-15 (translated): "Why do we check twice in the setup flow whether all ROMs are
there?" Asked whether the whole run drops its own ROM page and keeps only the ROMs tour: "Yes please. But then for 0.3.4." Then: "The issue gets
closed, a new issue please" (T299 closed with 0.3.3; this is the new one).
**Depends on:** T299 (done in 0.3.3).
**Milestone:** M3.

---

## §1 The problem

- **Who:** a person who runs F8 > Setup (the whole run) or the first-start wizard.
- **What happens today (0.3.3):** the step `ROMs` of `host/app/wizardFlow.toml` (`type = "roms"`, `tour = "roms"`) shows the wizard's own ROM
  list (each core green, or red with the number of missing files) and then, under the same number, the ROMs tour over the real page
  F8 > Cores and ROMs, which shows the same. Each scans every core on its own (T299 §5, R10). T299 D4 kept the pages with a choice; the ROM page
  offers none.
- **Why it matters:** the person sees the same check twice and waits for two scans.

Parts:
- **P1** The whole run (occasions `new` and `hand`) shows the ROMs once, on the real page, with one scan.

## §2 Scenarios — what proves it is solved

| # | Solves | Scenario | Test | Where it runs |
|---|---|---|---|---|
| S1 | P1 | In the whole run the step `ROMs` opens F8 > Cores and ROMs with the tour's first mark; no wizard ROM list comes before it. The run still counts its steps in one counter. | the host's wizard unit test and a menu-simulator picture of the step | `tests/hostapp`, `tools/menusim` |
| S2 | P1 | At the board: F8 > Setup, the whole run, the step `ROMs`: one scan with its progress in the key bar, then the tour on the real page. | board step (Alex) | board |

## §3 Decision

- **D1 (Alex, 2026-12-15, translated):** "Yes please. But then for 0.3.4." The whole run drops the wizard's own ROM page and keeps the ROMs tour.

## §4 Out

- The update flow's own ROM page (`host/app/updateFlow.toml`, "Update 2/3"): not part of D1.

## §5 Decisions taken while building
