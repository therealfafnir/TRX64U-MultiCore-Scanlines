# T303 — The SDK is released by a pipeline of its own, decoupled from the release of the board package

**Status:** BUILT 2026-12-14, in `integration` and `main` with 0.3.3 (PR #365, #366): D1-D9 built; S1, S2, S3 and S5 proven by the 0.3.3 runs (§5.3); S4 open:
the run pushes the pin branch and starts its pipeline, but opened no pull request while the repository setting was off (§5.4). The setting
"Allow GitHub Actions to create and approve pull requests" is on since 2026-12-15 (default workflow permissions stay `read`); S4's proof is the
next SDK release, tracked in #370. #342 closed with 0.3.3 (Alex 2026-12-15, translated: "I want things to be finished").
**Repo:** TRX64U-MultiCore — CI (`.github/workflows/matrix.yml` jobs "SDK (A)" and "SDK release (T261)", `ci/dispatch.py`, the SDK lane), the builds repository's
SDK pre-releases; the example repository's pin (T279.1 D19).
**Issue:** [#342](https://github.com/Jondalar/TRX64U-MultiCore/issues/342) (0.3.3)
**Number:** T303 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-13, deciding GameBoy audit A42 (T279.1 D19), translated: "A, and I think we need a pipeline of its own for the SDK, so that it is decoupled
from the general release."
**Depends on:** T261 (the SDK lane publishes SDK releases), T279.1 D19.
**Milestone:** M3.

---

## §1 The problem

- **P1** The SDK is built and published inside the pipeline of the whole package: every integration push that touches its inputs builds it (job "SDK (A)", 9 minutes on
  run 49111693062) and publishes `sdk-<version>-<sha8>`; a host-only change runs it too, and every core lane waits for it.
- **P2** An SDK fix reaches outside cores only with a MultiCore package run, and their pin moves only with a release (T279.1 D19).
- To be measured and read before the design: what triggers the SDK job today (`ci/dispatch.py`, `ci/plan.py`), how many SDK pre-releases one version has (0.6.3: twelve
  between 12-11 and 12-13).

## §2 Scenarios

| # | Solves | Scenario | Proof |
|---|---|---|---|
| S1 | P1 | A push to `main` whose `app/sdkpkg/SDK_VERSION` has no release yet publishes `sdk-<version>` once (D2, D3); the next push to `main` with the same version publishes nothing | the `main` run's summary; the release list of the builds repository |
| S2 | P1 | A push to `integration` or a feature branch that changes the SDK builds and tests it in the SDK lane (D6) and publishes no SDK release | the run's summary; no new `sdk-*` release |
| S3 | P1 | Our core lanes and the host lane build against the release named in `sdk.pin` (D4, D5: fetched, its SHA-256 and VERSION checked as in the example), not against the SDK lane's build; a change that does not touch the SDK runs no SDK lane | the run of a host-only change: no SDK job; a core lane's log names the pinned release |
| S4 | P2 | The `main` run that publishes `sdk-<version>` opens a pull request into `integration` whose only change is `sdk.pin`, written by `tools/sdk_pin.py`; its run builds our cores against the new release | that pull request and its run |
| S5 | P2 | The same run opens the pull request in `trx64-mc/core-example` with its `sdk.pin` and the sync from the same commit (D7); the example's pipeline runs on it | that pull request and its run |

## §3 Decisions

- **D1 (Alex, 2026-12-13):** the SDK gets a pipeline of its own, decoupled from the general release.
- **D2 (Alex, 2026-12-13, "A"):** an SDK release is made only by a raise of the SDK version: the commit that raises it publishes `sdk-<version>` once. Every
  other change of the SDK is built and tested, not published. One release per version (0.6.3 had twelve pre-releases), independent of the package release; the
  example's sdk.pin names that release (T279.1 D19).
- **D3 (Alex, 2026-12-13, translated: "How can it, as a release artefact of its own, not be on main?", then "Yes"):** the SDK is released from `main`. A push
  to `main` whose `app/sdkpkg/SDK_VERSION` has no release yet publishes `sdk-<version>`; no `v*` tag and no package release is needed. The change reaches
  `main` as everything does, by a merge from `integration`.
- **D4 (Alex, 2026-12-14):** our own cores build against a published SDK release, as outside cores do, not against the SDK that the SDK lane builds in the
  same run (today `ci/dispatch.py:255-299`: the core and host lanes link the SDK lane's build). Asked with the cost: every SDK change reaches our cores only
  after its release on `main`. Answer: "against an SDK release". The host since T239.6 D20 (Alex, 2026-12-16): the host lane links the run's SDK.
- **D5 (Alex, 2026-12-14, "one pin, automatic"):** one `sdk.pin` in this repository for all our cores and the host, written by `tools/sdk_pin.py` as in the
  example; the run on `main` that publishes `sdk-<version>` opens the pull request into `integration` that moves the pin by itself.
- **D6 (Alex, 2026-12-14, "the SDK lane is enough"):** an SDK change on `integration` is tested by the SDK lane as today (units, build, the emulator test with
  the SDK's example core); our cores meet the new SDK first in the run of the pin's pull request, after the release. No check build of our core apps against an
  unreleased SDK.
- **D7 (Alex, 2026-12-14, "yes, there too"):** the same run on `main` also opens the pull request in `trx64-mc/core-example` that moves its `sdk.pin`
  together with the sync from the same commit (T279.1 D19's pull request, now opened by the run instead of by hand); the example's pipeline tests it, Alex merges.
- **D9 (Alex, 2026-12-14, on D7; "App auch auf core-example", translated: "the app on core-example too"):** the pull request into `trx64-mc/core-example` is opened with an
  installation token of the organization's GitHub App `trx64-mc-publisher` (its installation is extended to core-example). MultiCore holds `vars.REGISTRY_APP_ID` and
  `secrets.REGISTRY_APP_KEY` already; the token is minted as the registry's `tools/publish_entry.py` does it (JWT RS256 by `openssl dgst -sha256 -sign`, the key in a 0600 file,
  `GET repos/trx64-mc/core-example/installation`, `POST app/installations/<id>/access_tokens` for `core-example` alone, contents and pull-requests write).
- **D8 (Alex, 2026-12-14, asked whether T303 and T239.4.5 still go into 0.3.3: "Both into 0.3.3"):** 0.3.3 waits until this spec is built and proven.

## §4 Out

Nothing was left out of D1-D9. The two things the build could not decide are in §5.4.

## §5 While building

### 5.1 What was read (the state before)

- Job "SDK (A)" (`sdk`, `.github/workflows/matrix.yml`) ran on every run with a core lane, the host lane or a core-app change (`ci/dispatch.py touched()` returned sdk true for
  any started lane); its artifact `sdk` (tarball, `.u2a`, `coreapp.map`, `archives.sha256`) was downloaded by the host lane, every core lane and the package job. Job
  "SDK release (T261)" published `sdk-<version>-<sha8>` from integration, main and t239.3 whenever the package differed from the last one of its version (`ci/publish_sdk.py`).
- `app/sdkpkg/SDK_VERSION` (0.6.3) is read by `ci/publish_sdk.py` and `tools/sdk_pack.sh`. The builds repository holds one draft (`sdk-0.6.0-5206d6eb`) and 31 pre-releases
  `sdk-0.6.3-<sha8>` (12-10 to 12-14); no release `sdk-0.6.3`.
- The example's `tools/sdk_pin.py` and `sdk.pin` (copied, trial override dropped), its `docs/upstream/upkeep.md` (the sync pull request: branch, `sync_from_multicore.py <commit>
  --multicore`, then `sdk_pin.py <release>`; a pull request made with `GITHUB_TOKEN` starts no workflow).
- Credentials: `BUILDS_TOKEN` (environment `builds`, builds repository only); `REGISTRY_APP_KEY` (secret) and `REGISTRY_APP_ID` (variable): the App `trx64-mc-publisher`
  (contents and pull-requests write). The Actions policy does not allow `actions/create-github-app-token`, so the token is minted by our own code (D9). This repository's setting
  "Actions may create pull requests" is off.

### 5.2 What was built

- `ci/sdk_release.py` (new): the one decision, `due(event, ref, exists)`: a push to `refs/heads/main` and no release `sdk-<version>` (a failed lookup counts as "publish": the job asks again).
  Read by `ci/dispatch.py` and tested.
- `ci/publish_sdk.py`: publishes `sdk-<version>` once, as a release (`prerelease=False`, never latest; `ci/publish_release.py publish()` got the parameter), from main only
  (`SDK_BRANCHES`); an existing release is left alone; writes `published` and `release` to `$GITHUB_OUTPUT`. The per-commit comparison and the `sdk-<version>-<sha8>` tags are gone.
- `ci/dispatch.py`: output `sdk_release`; the SDK lane runs when the plan's `apps.sdk` is set, when a `.cor` leg needs the shared image, on a package run, and on the push to main
  that has to publish (even when the run takes a package over); host and core lanes no longer start it.
- `ci/plan.py`, `ci/targets.txt`: the target `app:sdk` (`app/`, `coreapp/`, `vendor/gideon/{software,tools,target,roms}`, `tools/sdk_pack.sh`, `tools/sdk_check.sh`, `tests/ui/ovtest`);
  a change of it starts no core lane (`lanes_of` ignores it); `sdk.pin` is `app:host app:core` (the pin's pull request builds our cores and the host app).
- `tools/sdk_pin.py`, `sdk.pin` (new): the pin tool of the example without the trial override, plus `--stage DIR` (tarball and `archives.sha256`). `sdk.pin` names
  `sdk-0.6.3-e304aa5b`, the newest release of the builds repository (12-14 18:41, commit e304aa5b = integration's merge of PR #361, an ancestor of origin/integration). No
  `sdk-0.6.3` exists yet: the first push to main publishes it and the first pin pull request moves the pin there.
- `.github/workflows/matrix.yml`: job `sdk-pin` (fetch, check, stage, artifact `sdk-pinned`; runs when the host lane or a core lane runs); host and core lanes `needs` it and
  download `sdk-pinned` as `handoff/sdk`, and accept a skipped SDK lane; a core lane also takes the artifact `sdk` as `handoff/sdk-run` when the SDK lane ran (for the link
  map of `ci/lane.sh core compare`; without it that comparison is skipped and says so). `sdk-release`: main only, only when `dispatch.outputs.sdk_release`. New job `sdk-pin-prs`.
  The package job still takes the SDK lane's `sdk` and `shared-app` (the package ships this run's SDK).
- `ci/sdk_pin_prs.py` (new): the two pull requests (the one into this repository is followed by a `workflow_dispatch` of the pipeline on its branch). Example: App token (D9), branch `sync/<release>`, one commit of `sync_from_multicore.py <sha> --multicore` and the example's
  `sdk_pin.py <release>`, pull request into its `main`. This repository: branch `sdk-pin/<release>` from integration, `tools/sdk_pin.py <release>`, refused if more than `sdk.pin` moved.
- `tools/check_workflows.py`: `sdk-release` main only (selftest updated). `ci/lint.sh`: the two test lines below. `ci/lane.sh`, `ci/lib.sh`, `ci/dispatch.py`: comments.

### 5.3 Evidence

| S | Proof | Result |
|---|---|---|
| S1 | `ci/test_sdk_pipeline.py` Publish, Lanes.test_main_publishes; `ci/test_publish_sdk.py` test_publish_once | decision and publish pass; main run 49438640502 (0.3.3, 2026-12-15): job "SDK release (T303)" success, release `sdk-0.6.3` in `Jondalar/trx64mc-builds` (01:34Z). A second push to main with the same version: unit only |
| S2 | the same tests: integration, feature branch, tag, pull request, dispatch publish nothing; `test_sdk_lane_by_inputs`: the SDK lane starts on `apps.sdk` | unit pass; integration run 49432689438 (0.3.3): the SDK lane ran, "SDK release (T303)" and "SDK pin pull requests (T303)" skipped |
| S3 | `Pin` tests (fetch with SHA-256 and VERSION check, staged `archives.sha256` in `sha256sum ./*.a` form), `test_matrix_wiring`, `test_sdk_lane_by_inputs` (host-only: no SDK lane); the real `sdk.pin` was written and `--stage` run against `sdk-0.6.3-e304aa5b` | unit pass; integration run 49432689438: job "SDK pin" (152163133115) fetched and staged `SDK 0.6.3 (sdk-0.6.3-e304aa5b, commit e304aa5b)` as the artifact `sdk-pinned`, which the core lanes download (c128 job 152175958374: `sdk-pinned`, sha256 de37bdc6...) |
| S4 | `Prs.test_self_pull_request_changes_only_the_pin` (local repositories) | the flow passes; main run 49438640502: branch `sdk-pin/sdk-0.6.3` pushed, its pipeline started by dispatch (run 49439477940), no pull request (the setting is off, the job's warning path); opened by hand as #367. **Open** until the setting is on (5.4) |
| S5 | `Prs.test_example_pull_request_syncs_and_pins`, `test_app_token_request`, `test_jwt` (signature verified by openssl) | the flow passes; main run 49438640502: `trx64-mc/core-example` PR #5 "Sync from TRX64U-MultiCore 4bcf94c0, sdk.pin sdk-0.6.3" by `app/trx64-mc-publisher`, its checks green |

Test lines of `ci/lint.sh`: `check "SDK release: once per version, from main (T303 D2, D3)" python3 -W ignore ci/test_publish_sdk.py` and
`check "SDK pipeline: publish decision, lanes, pin, pin pull requests (T303)" python3 -W ignore ci/test_sdk_pipeline.py`.

### 5.4 Open points

- The pull request into integration: it needs the repository setting "Allow GitHub Actions to create and approve pull requests". The coordinator's API call
  to turn it on was refused by the session's auto mode on 2026-12-14 and Alex was asked to tick it; it was off when this was written (`gh api
  repos/Jondalar/TRX64U-MultiCore/actions/permissions/workflow`: `can_approve_pull_request_reviews: false`). While it is off, `ci/sdk_pin_prs.py` pushes the branch
  `sdk-pin/<release>`, starts its pipeline by `workflow_dispatch` and prints a warning with the compare link; the job stays green and a person opens the pull
  request (`test_self_without_the_pr_setting_warns_and_still_runs`).
- The installation of the App `trx64-mc-publisher` on `trx64-mc/core-example` was done on 2026-12-14 (D9), so S5 needs no further step.
- A core lane compares its copy of a shared library with the shared app's link map only when the SDK lane ran in that run (see 5.2).
- `sdk-pin-prs` has no "first red job ends the run" step: a failed pull request does not cancel the package or the pre-release.
- **First push (bundle `rel-033`, 2026-12-14): `startup_failure`.** A called workflow's job gets no more than its caller grants, and `pipeline.yml`'s job `matrix`
  granted `contents: read`, `actions: write`, while `sdk-pin-prs` asks for `contents: write` and `pull-requests: write`. The caller now grants those three;
  every job of the matrix names its own permissions (`green` had none and now reads only), so no other job gets more than before.
