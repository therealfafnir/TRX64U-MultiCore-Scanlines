# T313 — Epic: GameBoy, trx64u and Kawari are forks of the example core and use its structure and CI/CD; gateware and app stay unchanged

**Status:** PROPOSED (2026-12-15, Alex). Epic: one child spec per repository follows (D3). Design open.
**Repo:** upstream `trx64-mc/core-example` (T279.1). The forks: `Jondalar/TRX64U-MC-GameBoy` (cores `gameboy`, `gba`),
`Jondalar/TRX64-Ultimate` (`trx64u`), `Jondalar/TRX64-Ultimate-Kawari` (`trx64uk`). In TRX64U-MultiCore: only the pins
(`release/imports/*.pin`) and this epic.
**Number:** T313 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-15, after release 0.3.3 (quotes in §3).
**Depends on:** release 0.3.3 (published 2026-12-15); T279.1 (the example, D5: a fork takes upstream by merging upstream's release
tags); T239.4.5 (the registry workflow `publish-entry.yml`).
**Milestone:** M3.

---

## §1 The problem

- **Who:** Alex, the maintainer of the example and of three core repositories of his own; the outside developers who fork the example.
- **What he wants:** the three core repositories work the same way as the example that outside developers fork: each is a fork of it,
  takes upstream's updates by a merge, and runs upstream's structure and CI/CD (D1). The example is then the blueprint in daily use.
- **What happens today** (read 2026-12-15 with `gh api`):

| Repository | GitHub fork | History shared with the example | Top level |
|---|---|---|---|
| `Jondalar/TRX64U-MC-GameBoy` | no | yes: holds the example's commit `ba7af86`, 52 commits ahead of it; the example has 26 commits since | the example's, plus `TODO.md`, `chisel/` |
| `Jondalar/TRX64-Ultimate` | no | no (`ba7af86` not found) | `designs/`, `software/`, `vendor/`, `roms/`, `constraints/`, `cores/`, `ci/`, `.gitea/` |
| `Jondalar/TRX64-Ultimate-Kawari` | no | no (`ba7af86` not found) | as TRX64-Ultimate, without `.gitea/` |

- Shared by all four today: the registry workflow (`uses: trx64-mc/registry/.github/workflows/publish-entry.yml@<sha>`) and the SDK by
  its pin. Each repository has its own copy of the rest of the CI/CD. The example's CI took Kawari's matrix as its model (T279.1 D4).
- GitHub (docs.github.com, working with forks, read 2026-12-15): the docs name no way to make an existing repository a fork, and do not
  say how many forks of one repository an owner may hold. A user report says GitHub refused a second fork of a repository into the same
  account. GitHub's changelog of 2022-06-27 allows a fork into the organization that owns the parent.
- Consumers of the three repositories: the registry entries name release asset URLs in them (for example `cores/gameboy.toml`:
  `.../Jondalar/TRX64U-MC-GameBoy/releases/download/gameboy-v0.2.0/gameboy.cor`). MultiCore's pins `trx64u.pin` and `trx64uk.pin`
  name pre-releases in the builds repository (`MC_BUILDS_REPO`, `ci/pkg.env`). Releases are immutable.
- **Why it matters:** a fix in the example's CI/CD reaches the three repositories only by hand, and the example's upstream path
  (T279.1 P5) is used by no repository of ours.

Parts:
- **P1** GameBoy is a fork of the example and takes upstream by a merge.
- **P2** TRX64-Ultimate (`trx64u`) is a fork of the example, with the example's structure and CI/CD.
- **P3** Kawari (`trx64uk`) is a fork of the example, with the example's structure and CI/CD.
- **P4** The switch happens in place (D6): each repository keeps its name, releases, issues and settings.
- **P5** Gateware and app stay unchanged (D2), and this is proven.
- **P6** The consumers keep working: MultiCore's pins, the registry entries, the old release URLs.

## §2 Scenarios — what proves it is solved

The child specs refine these per repository.

| # | Solves | Scenario | Test | Where it runs |
|---|---|---|---|---|
| S1 | P1 | The GameBoy repository merges the example's latest release tag: no conflict in the repository's own paths (T279.1 S7), and the next run is green (D5: GitHub's fork relation is not required). | `git merge-base --is-ancestor <upstream tag> main` after the merge; the merge's run | CI of the repository |
| S2 | P2 | As S1, for the `trx64u` repository. | as S1 | as S1 |
| S3 | P3 | As S1, for the `trx64uk` repository. | as S1 | as S1 |
| S4 | P4 | After the merge to `main`, the repository's releases, issues and settings are the ones it had before the switch. | `gh` lists before and after, compared | GitHub |
| S5 | P5 | Between the last release from the old structure and the first release from the fork, no gateware or app source file changed: a script compares them by content, the path move aside, and lists none. `tools/cor_pack.py check` of the new `.cor` exits 0. | the comparison script's output; the check's output | CI of the fork |
| S6 | P6 | Every URL that a registry entry or a MultiCore pin names still downloads the bytes of its sha256. MultiCore's next pin of each core takes the fork's release in the same pin form, and its run is green. | a script over the registry's `cores/*.toml` and `release/imports/*.pin`; the pin PR's run | CI |

## §3 Decision

- **D1 (Alex, 2026-12-15, translated):** "The point is to make everything 'the same' and 'eat your own dog food'. GameBoy -> move to a
  fork. trx64u and trx64-kawari -> move to a fork."
- **D2 (Alex, 2026-12-15, translated):** "That is awkward for the last two, because they are structured quite differently, I know. But
  we would change NOTHING in gateware and app, only the structure + CI/CD."
- **D3 (Alex, 2026-12-15, translated):** "This needs an EPIC and then specs." One child spec per repository: T313.1 GameBoy,
  T313.2 TRX64-Ultimate, T313.3 Kawari.
- **D4 (Alex, 2026-12-15, translated):** after the release of 0.3.3. 0.3.3 was published on 2026-12-15.
- **D5 (Alex, 2026-12-15, translated):** "That does not matter, it is about the workflow as a dev ... getting the updates as simply as
  possible." Asked: GitHub probably lets one account hold only one fork of a repository, so at most one of the three repositories under
  `Jondalar` could show "forked from". The goal is the developer's update path (T279.1 D5: merge upstream's release tags), not GitHub's fork
  relation; a repository with the example as its remote `upstream` meets it.
- **D6 (Alex, 2026-12-15, translated):** "Then it works with our repos: do that on a branch, then move everything into the right folders
  etc. ... then the sync from upstream, fix the build, when it builds -> merge to main." Each repository stays (no new repository, no
  deletion). On a branch: add the example as `upstream` and merge its release tag (TRX64-Ultimate and Kawari share no commit with it, so
  their first merge needs `--allow-unrelated-histories`), move the files into the example's structure, merge upstream's latest tag, fix
  the build, and merge to `main` when it builds.
- **D7 (Alex, 2026-12-15, translated):** "Sure, in each folder the 'blocks' basically become independent. That is accepted on purpose."
  Asked: the example's `blocks/` differ from what the three repositories build today (for example `blocks/gideon` carries patches
  0001-0006, TRX64-Ultimate's `vendor/gideon` 0001-0003). To keep gateware and app unchanged (D2), each repository keeps its own
  versions as overrides (`cores/<id>/override/<path under blocks/>`, T279.1 D6), and lint names every override (T279.1 S8).

## §4 Out

- Any change of gateware or app sources (D2).

## §5 Decisions taken while building
