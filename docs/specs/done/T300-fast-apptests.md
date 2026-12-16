# T300 — The application tests of a branch finish in a few minutes and stop at the first red test

**Status:** DONE (2026-12-15): S1-S6 proven (§5.3; S1 by the host-only branch run 49403327484). Proposed 2026-12-13 (Alex). Built 2026-12-13 on branch `t300-fast-apptests` (D1-D4, §5), review findings fixed the same day (§5.1); S2-S5 measured.
D6 built 2026-12-13 on the same branch (§5.5): S6 proven by a unit test. The same day (§5.6, coordinator): D1's cache follows D6's marker, and only runs of
this repository count for D6. Review findings of D6 fixed the same day (§5.7): the marker records whether its run ran the apptests job and the benches.
Second review the same day (§5.8): the marker records the apptests tier too, and a run that kept the apptests job leaves a marker.
**Repo:** TRX64U-MultiCore. Parts: CI (`ci/apptests.sh`, `.github/workflows/apptests.yml`, `matrix.yml`), the test harness (`tests/ctlcache.sh`, a compiler wrapper)
and the dev loop (`tools/dev.sh test`).
**Issue:** [#340](https://github.com/Jondalar/TRX64U-MultiCore/issues/340) (0.3.3)
**Number:** T300 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-13, about 02:30 (translated): "Why does this happen all the time? Code can be checked deterministically ... Why does no small script
check: what did I change, did I adapt the right tests?"; "it takes quite long too, doesn't it?"; "Then rebuild it, please." Before that, the same night: "run as
few tests as needed, keep the pipeline steps lean, parallelize what can be parallelized, do not iterate over the CI."
**Depends on:** T100 D13/D14 (tests as cached units), T174 (tiers, `tools/dev.sh`), T239.5 D25 (the first red job ends the run).
**Milestone:** M3.

---

## §1 The problem

A push of branch #336 (T297, host code only) went red in the apptests job. The job then ran 8 more minutes before the run stopped. The same tests
before the push (`tools/dev.sh test`, the same tier as the CI's branch run) took 528 s. Measured 2026-12-13:

| | CI branch run (49045283685) | `tools/dev.sh test` on the builder |
|---|---|---|
| hostapp | 56 s (red), 32 units run, 0 from the cache | 166 s, 49 run, 11 from the cache |
| coreapp | 199 s, 67 run, 0 from the cache | 223 s, 55 run, 12 from the cache |
| coreapp:cross, loader | 14 s, 7 s | 25 s, 7 s |
| after the red suite | the other suites, then the render benches: 8 min to the cancel | - |

- **P1 The CI's test cache is never found on a branch.** The apptests job logs `Cache not found for input keys: ci-cache-apptests-<sha>, ci-cache-apptests-`.
  A GitHub cache can be restored only from the run's own branch or the default branch (`main`). `main` runs no tests (T239.1 D51), so no cache exists
  for a branch to restore: every branch run builds and runs every unit of every touched suite.
- **P2 A change of host code runs the core application suites in full.** `host/app` is in the shared input list of every suite (`ci/apptests.sh`
  `common`), so coreapp, coreapp:cross and loader run. With no unit cache (P1), each of their units runs again, although none of them reads the changed file.
- **P3 Every unit compiles its sources again.** A unit is one `c++ ... -o test a.cc b.cc ...` line; `host_core.cc`, `cor.cc`, `cfw.cc` and the rest are
  compiled once per unit that links them. Most of the 166 s of hostapp are the compiler.
- **P4 The suites run one after the other.** hostapp, coreapp, coreapp:cross and loader read nothing of each other; only the negative controls run in parallel.
- **P5 A red suite does not stop the job.** The other suites and the render benches still run; D25 cancels the run only when the job ends.
- **P6 A tree tested green is tested again.** A test result belongs to the run, not to the content: the integration push of #338 (merge commit `9a4a25462`, tree
  `a5d1dbc3`, the tree of the branch head its branch run had tested green) ran lint 8 min, the key tests 9 min and the apptests 11 min again (run 49111693062).

## §2 Scenarios

```gherkin
Scenario: S1 (P1, P2) a branch run finds the test cache of integration
  Given the last green integration run left its test cache
  When  a branch that changes only host code is pushed
  Then  the apptests job restores that cache, and every unit whose reads are unchanged comes from it ("from the cache N" > 0 in every suite);
        the core application suites run no unit that reads only core application files
```
Proof: one CI branch run after the merge, its apptests log (the restore line and the `units (dyn)` lines).

```gherkin
Scenario: S2 (P3) a source is compiled once per run
  Given several units link the same source with the same flags
  When  the suite runs with no cache
  Then  the source is compiled once; the other units take the object; a unit's key and verdict are the same as before
```
Proof: `tools/dev.sh test` on the builder on T297's tree, compiler cache statistics (hits) in the log; the unit lines PASS as before.

```gherkin
Scenario: S3 (P4) the suites run side by side
  Given a branch touches hostapp, coreapp, coreapp:cross and loader
  When  the tests run
  Then  the four suites run at the same time; the job takes as long as the longest suite, not the sum; each suite's output stays readable
```
Proof: `tools/dev.sh test` on T297's tree: total time against 528 s.

```gherkin
Scenario: S4 (P5) the first red suite ends the job
  Given one suite goes red
  Then  the other suites are stopped and the job ends red within seconds (D25 then cancels the run); the red suite's log is printed in full
```
Proof: a branch-local unit change that fails, run once with `tools/dev.sh test`, the job's end time.

```gherkin
Scenario: S5 the measured result
  Then  `tools/dev.sh test` on T297's tree (cold cache) takes at most 3 minutes, and a second run with nothing changed at most 1 minute
```
Proof: the two `dev.sh test` lines in §5.

```gherkin
Scenario: S6 (P6, D6) a tree tested green is not tested again
  Given a run of this repository left the artifact green-tree-<tree>: lint, the key tests and the apptests were green on that tree
  When  a run of the same tree starts (another branch, the merge into integration)
  Then  its dispatcher finds that artifact; lint, the key tests and the apptests do not run, and the summary names the run whose result is taken
  And   the apptests job still runs when this run's plan wants apptests, benches or the integration tier that the marker's run did not run (§5.7, §5.8),
      with that run's test cache
  And   with no such artifact everything runs as before
```
Proof: `ci/test_dispatch_green.py` (lint): the dispatcher's decision against a fake of GitHub's artifacts API, found and not found, (§5.7) a marker
with and without the benches on an integration plan, and (§5.8) a fast marker on a run that would run the integration tier. On the CI: the first integration push of a tree its branch run tested (the summary line "T300 D6: ...
tested green by run ...").

## §3 Decisions

Technical choices, made by the coordinator (Alex, 2026-12-13: "rebuild it"); Alex may revise any of them.
- **D1 (P1):** the test cache travels as an artifact: the apptests job of a green integration run uploads its cache folder; a branch run downloads it from the
  last green integration run before the tests and uploads its own. No repository setting (the default branch) changes.
- **D2 (P3):** a compiler wrapper splits a multi-source build into one compile per source through `ccache` (in the build image, 4.5.1), then links; the key of
  a unit (its `-MM` list) is computed as before. The compiler cache lives for the run (CI) or in `/ccache` (dev loop).
- **D3 (P4):** `ci/apptests.sh` starts the touched suites in parallel, each with its output in a file, printed whole when it ends; the control jobs are shared out.
- **D4 (P5):** the first red suite kills the others and the job ends red at once.
- **D5 (P2):** no change to the suite lists: with the cache found (D1), a core application unit that reads no changed file comes from the cache.
- **D6 (Alex, 2026-12-13, translated): content that was tested is never tested again.** "I don't know what else I have to tell you so that this endless testing stops,
  testing the tested again and again and then once more at the end." Measured: the integration push of #338 (merge commit `9a4a25462`) has the tree `a5d1dbc3` of the
  branch head that its branch run had tested green; it ran lint (tree) 8 min, the key tests 9 min and the apptests 11 min again (run 49111693062). Decided: a test result
  belongs to the tree. The dispatcher looks for a green run of the same tree (any branch; only runs of this repository count, §5.6 item 2 and §5.7 item 4); when there
  is one, lint, the key tests and the apptests are not run and the summary names the run whose result is taken (the apptests run where that run did not run what
  this run's plan wants, §5.7 item 1, §5.8 item 1). The bitstream side is T302 (a core's version is no part of its bitstream key).

## §4 Out

- The render benches and the emulator scripts keep their own rules (T174 D2.6, D2.8).
- No new test tier, no change to what a PASS means.

## §5 While building

Built 2026-12-13 on branch `t300-fast-apptests`. Nothing under `host/`, `coreapp/` or the release changed; `tests/ctlcache.sh`, `ctlcache.py` and `readlog.c` are
unchanged (CC_KEY_VERSION stays 4): no unit key and no verdict changes.

### 5.1 What was built, per decision
- **D2** `tests/ccwrap.sh` (new): copied by `ci/apptests.sh` as `c++` and `cc` into a temp directory first in PATH (`ci/apptests.sh:256-279`; Linux with ccache,
  only when a test suite builds; off PATH again after the test suites, `:344`). A line that compiles and links two or more sources is split: each source compiled through ccache with the same flags,
  `CCW_JOBS` (= JOBS) at a time (`tests/ccwrap.sh:57`), the compiler output printed in source order, then the original line links with each source replaced
  by its object (`:69`). `-c` goes through ccache (`:44`); one source, `-E`, `-M`/`-MM`, `-S`, `--version`, `-x`, `-MD`, `@file` and unknown inputs go to the
  real compiler unchanged, so `--version` (in every key) and the `-MM` lists (the unit keys) are the real compiler's. CCACHE_DIR: a temp directory of
  the run, removed when it ends, in every run that sets the wrapper up (the apptests job, the unit steps of the SDK and host lanes through `ci/lane.sh`, a
  run by hand); the CCACHE_DIR of the job or the image is not taken (the lanes restore the RISC-V build's from run to run, `matrix.yml`). The one
  exception: `tools/dev.sh` passes its persistent `/ccache` as `APPTESTS_CCACHE_DIR` (`ci/apptests.sh:267-270`, `tools/dev.sh:84`). Never in the tree.
  **The read recorder.** Under the recorder (`RL_LOG` set: a `cc_block` unit compiles inside its manifest) ccache runs in preprocessor mode (`tests/ccwrap.sh:21`):
  the real preprocessor runs on every compile, hit or miss. `tests/ccwrap_selftest.sh` (new, run by `ci/apptests.sh:275` before the suites, red = apptests red)
  builds one compile-and-link unit (three sources, an object of the scratch directory, headers from two `-I` directories, a data file read at run time) under
  `tests/readlog.c` and compares the manifests of `tests/ctlcache.py record`. Measured on the builder:
  `ccwrap selftest: real compile, wrapper miss and wrapper hit (3 ccache hits) record the same 75 items (the hit leaves out 11 *.gch probes); a direct-mode hit (3 hits) would lose 65 more, e.g. M a.h M a/b.h M a/bits/floatn-common.h M a/bits/floatn.h`.
  Found: (a) a direct-mode hit loses the paths the compiler probes and does not find (65 of 75 items: the missing-header guards of every `-I` directory),
  so direct mode is never used under the recorder; (b) a preprocessor-mode hit records every item of a real compile except gcc's precompiled-header probes
  (`M <file>.gch`: gcc looks for them when it compiles, not when it only preprocesses). Those guard against a `.gch` appearing in the tree, which no build
  here makes; the selftest is strict on every other item (`tests/ccwrap_selftest.sh:56`). Outside the recorder (`run` units of coreapp and loader: the build
  is not in the manifest, the key is the `-MM` list) ccache runs in direct mode. Its known limit (a new header that shadows an old one in an earlier `-I`
  directory is not seen) cannot occur within one run with a cache of its own (every run but the dev loop's); in the dev loop's persistent `/ccache` it
  is the same limit the RISC-V build (`ci/trxapps.sh`) already accepts.
- **D3** `ci/apptests.sh:313-342`: the test suites run side by side, each in its own process group with its output in a file, printed whole when it ends;
  the controls get JOBS / (the test suites that run; a cached one takes none) each (`:318`), the compiler wrapper JOBS per line. Also side by side: the
  suite keys of the plan (`:180`; each key normalises every
  file of its suite through `ci/code_hash.py`, about 3000 files, five times one after the other before); a scoped branch computes no key for an untouched
  suite. The headers of `tests/hostgen.sh` are written once before the suites start (`:288`), so no suite rewrites them while another reads them.
  `ci/child.sh:39`: on a runner of its own (no `/cache`: GitHub) the apptests job takes all cores, not half.
- **D4** `ci/apptests.sh:294-311`: the first red suite stops every suite still running (each suite's process group frozen, the processes under it listed,
  then TERM and CONT) and the run exits red at once; a suite whose process ended without a verdict is red (`:330-333`); INT/TERM stop the suites too
  (`:316-317`). Render and emulator suites run only after the test suites. `ci/render.sh:71`: no render or file bench after red host tests.
  `ci/test_apptests.sh` (2e) (lint): two 3 s suites end in about 3 s; a red suite stops a running one and its own output is printed; a suite killed
  without a verdict ends the run red within 3 s and stops the other.
- **D1** `.github/workflows/apptests.yml:66-98`, `ci/apptests_cache.py` (new): a green integration push (since §5.6: every green run of this repository) packs `apptests-ok`, `controls-ok` and `keytext` of its
  `ci-cache` (with their times: `tests/ctlcache.sh` drops entries by age) and uploads the artifact `apptests-cache` (14 days, continue-on-error) after a
  pack that succeeded. Every other
  pipeline run fetches it before the tests from the newest green push run on integration (`event=push`: a fork's branch named integration is never taken;
  §5.6: or from the run that tested that run's tree)
  and adds the files it does not have; actions/cache stays (the second push of a branch finds its first push's units). Never red: no token, no run, no
  artifact or an API error = one line, the run is cold. The job's `actions: write` (D25) covers the read; a fork's read-only token reads a public artifact
  or runs cold.
- `tools/dev.sh`: passes `APPTESTS_CCACHE_DIR` (`/ccache`, or `DEV_CCACHE_DIR`); `DEV_APPTESTS_OK=/tmp/ok DEV_CCACHE_DIR=/tmp/cc tools/dev.sh test` is a
  cold run (both in the container's `/tmp`, empty each time).
- `ci/fundamental.txt`: `tests/ccwrap.sh` and `tests/ccwrap_selftest.sh` are in [apptests], beside `tests/parallel.sh`.
- **Review (2026-12-13)**, each finding fixed:
  1. The wrapper moves the keys and starts the job: `tests/ccwrap.sh` and `tests/ccwrap_selftest.sh` are in `common` and in uicore's list
     (`ci/apptests.sh:47`, `:64`); `ci/plan.py:479-481` `tests` names them, `ci/apptests_cache.py` and `.github/workflows/apptests.yml` (the apptests job
     starts on `apps`, `tests` or, at full scope, `fundamental`: `ci/orchestrate.py:82`). `ci/test_plan.sh:313-317` checks the four on a feature branch.
  2. `APPTESTS_NO_CCWRAP=1` leaves the wrapper and its selftest out (`ci/apptests.sh:266`); `ci/test_apptests.sh:73` sets it, so lint tests the flow.
  3. The controls are shared over the test suites that run (`nrun`, `ci/apptests.sh:172`, `:191`, `:318`), not over every suite of `par`.
  4. Every run that sets the wrapper up compiles into a ccache of its own, removed at its end (`ci/apptests.sh:264`, `:267-270`); `tools/dev.sh:84` keeps
     its `/ccache` through `APPTESTS_CCACHE_DIR` (D2 above).
  5. A suite with no `.rc` whose process is gone is red (`ci/apptests.sh:330-333`); `ci/test_apptests.sh:113-122` kills one and sees the run end red.
  6. `ci/apptests_cache.py:44-58` packs to `<out>.part` and renames (a failure removes it and exits 1); the upload needs `steps.pack.outcome == 'success'`
     (`apptests.yml:86`, `:91`). The fetch extracts into a temp directory beside the cache and moves the files in only when all are out
     (`ci/apptests_cache.py:111-129`); `EOFError`, `http.client.HTTPException` and `zlib.error` make a cold run (`:130`; a truncated archive, tried with
     the API mocked: "Compressed file ended before the end-of-stream marker was reached: the run is cold", the cache unchanged).
  Nits: the stop freezes each group (STOP), lists the processes under it, then TERM and CONT (`ci/apptests.sh:294-303`); INT/TERM stop the suites
  (`:316-317`); the wrapper is off PATH after the test suites (`:344`); the fetch reads up to 100 runs (`ci/apptests_cache.py:79`). Left as it is: the
  test cache from integration is taken whatever build image made it (a key carries the compiler's version line, not the image id).

### 5.2 Measured (`tools/dev.sh test` on the builder, this branch, 2026-12-13; baseline 528 s on T297's tree, §1)
| run | total | plan keys | hostapp | coreapp | cross | loader | uicore | ccache |
|---|---|---|---|---|---|---|---|---|
| cold, keys one after the other | 247 s | about 95 s | 146 s, ran 60 | 122 s, ran 67 | 20 s | 6 s | 2 s | direct 2368, preprocessed 792, misses 716 |
| cold (S2, S3, S5) | **178 s** | 27 s | 147 s, ran 60 | 123 s, ran 67 | 21 s | 7 s | 3 s | direct 2370, preprocessed 790, misses 716 |
| first run with the persistent caches | 97 s | 27 s | 65 s, ran 14, cache 46 | 62 s, ran 1, cache 66 | 20 s | 2 s | cached | direct 77, preprocessed 57, misses 275 |
| second run, nothing changed (S5) | **32 s** | 27 s | cached fast PASS | cached | cached | cached | cached | - |
| S4: hostapp's first unit red on purpose, cold | 78 s | 27 s | red after 46 s | stopped | 20 s | 6 s | 2 s | - |
| after the review fixes (every suite key moved: the wrapper is in `common`), persistent caches | 91 s | 27 s | 49 s, ran 0, cache 60 | 59 s, ran 1, cache 66 | 19 s | 1 s | 1 s | direct 104, preprocessed 95, misses 87 |

Log lines: cold `=== apptests ok (tier fast) in 147s` / `=== dev.sh test: test on builder (rc=0) took 178s`; warm `=== apptests ok (tier fast) in 1s` /
`took 32s`; S4 `=== apptests hostapp: FAIL after 46s`, `=== apptests: hostapp is red after 47s; stopped: coreapp`, `took 78s` (rc=1). The suites side by side
take as long as hostapp; 46 s of its 147 s are its own setup before the first unit (fixtures, the harness selftests). coreapp with every unit cached still
takes 62 s: the walk computes one `-MM` list per unit over about 65 sources (the real preprocessor, not cached).
The cold "keys one after the other" row is the run before the keys ran side by side: 247 s total, 146 s suites; its 95 s of keys are derived (247 - 146 - the 4 s
outside apptests and the selftest, as in the next row), not printed.

### 5.3 Scenarios
| S | evidence |
|---|---|
| S1 | branch run 49403327484 (`t299-version-check`, host code and host tests only, 2026-12-14), job Apptests: `apptests cache: 3440 files from run 49351561771 (push of t299-ux, aa698067), which tested the tree of integration run 49360068036 (e304aa5b) green (T300 D6), 0 already here`; `units (dyn)` from the cache 3 (loader), 1 (coreapp:cross), 69 (coreapp, ran 1), 49 (hostapp, ran 13); `apptests ok (tier fast) in 95s` (783 s in the first reading) |
| S2 | cold run: 3876 source compiles through ccache, 716 of them compiled (misses), 3160 served (2370 direct, 790 preprocessed hits); every unit PASS as before; the selftest line above |
| S3 | cold run: the five suites side by side, 147 s = hostapp alone (sum of the suites 301 s) |
| S4 | the S4 row: apptests ended 1 s after the red suite, its log printed whole; lint (2e) in `ci/test_apptests.sh` |
| S5 | cold 178 s (at most 180 s), second run 32 s (at most 60 s) |
| S6 | `python3 -I ci/test_dispatch_green.py`: `PASS T300 S6 found: tested_by=901, lint_groups=[], apptests=false, summary links run 901 (newer markers of a pull request, another workflow, another tree and this run not taken)`, `PASS T300 S6 not found: lint legs, key tests and apptests as before`, (§5.6) `PASS T300 S6 fork: a marker of a fork's pull-request run is not taken, lint legs, key tests and apptests run`, (§5.7) the two `PASS T300 §5.7` lines there and (§5.8) the five `PASS T300 §5.8` lines (12 tests OK, with §5.6's cache test); the CI line of §5.4 item 4 is open until the first such push |

### 5.4 What the first CI runs must show
1. The push of this branch: step "The test cache of integration (T300 D1)" prints `apptests cache: none of the last N green integration runs kept apptests-cache: the run is cold`
   and is green. The branch touches `ci/apptests.sh` ([all] in `ci/fundamental.txt`), so the tier is integration: the log has `=== apptests: N suites side by side`,
   the `ccwrap selftest:` line, `=== apptests: ccache in this run: ... (<temp>/apptests-ccache.XXXXXX)` (a ccache of the run's own), `=== apptests ok (tier
   integration) in Ns`; since §5.6 the pack step prints `apptests cache: packed apptests-ok, controls-ok, keytext (N KiB)` and `apptests-cache` is in the run's
   artifact list.
2. The integration push after the merge: no fetch step; after the tests `apptests cache: packed apptests-ok, controls-ok, keytext (N KiB)` and the artifact
   `apptests-cache` in the run's artifact list.
3. The next feature-branch push: `apptests cache: N files from integration run <id> (<sha8>, <date>), M already here` and, in each touched suite,
   `units (dyn): ... from the cache N` with N > 0 (S1).
4. D6: the push of this branch ends with the job "Green tree (T300 D6)" green and the artifact `green-tree-<tree>` in its list; the job's log prints the marker
   with its lines `fundamental`, `apptests`, `benches` (§5.7; `benches true` only when the push's diff against its base touches a fundamental file, e.g.
   `ci/apptests.sh`) and `tier` (§5.8: `tier integration` on this branch, which touches `ci/apptests.sh`; the apptests job's step "The tier of the tests"
   prints `apptests tier: integration`). With `benches false` the integration push of the same tree runs the apptests job: its summary line ends `The apptests job runs (T300
   §5.7): its run ran no render and file benches, ...` and its fetch step prints `apptests cache: N files from run <id>, which tested this tree green (T300 D6,
   §5.7), M already here`, and its job "Green tree (T300 D6)" is green and leaves a marker of its own (§5.8 item 2); the rest of this item then holds for lint
   and the key tests only. With `benches true`: the integration push of the
   same tree: the dispatcher's log `dispatch: T300 D6: the tree <tree12> was tested green by run <id> (t300-fast-apptests): lint, the key tests and the apptests do
   not run`, the summary line `T300 D6: lint, the key tests and the apptests do not run: this tree (...) was tested green by run [<id>](...)`, and the jobs lint,
   key tests, apptests and green "not in this run". Item 2 then does not happen on that push; the next feature-branch push's fetch line reads
   `apptests cache: N files from run <id> (push of t300-fast-apptests, <sha8>), which tested the tree of integration run <id> (<sha8>) green (T300 D6), M already
   here` (§5.6), and item 3's `from the cache N` follows.

### 5.5 D6: a test result belongs to the tree (built 2026-12-13)
- `ci/dispatch.py:62-93` (since §5.6 with `ci/base_cor.py:50-72` `green_runs`): `tree_of` (the dispatch job's checkout: the head of a pull request, else the
  pushed commit), `green_run` asks
  `GET /repos/{repo}/actions/artifacts?name=green-tree-<tree>` (the repository's artifacts by name, any branch; only runs of this repository count, §5.6 item 2,
  §5.7 item 4; not the actions cache, which a run restores only from its own branch or main) and takes the newest artifact that has not expired whose run, read with
  `GET /repos/{repo}/actions/runs/{id}`, has this tree in GitHub's own record (`head_commit.tree_id`): a run cannot stand for a tree it did not check out.
  No token, no artifact or an API error = no green run, one log line, everything as before.
- `ci/dispatch.py:229-251`: asked only where the run would test (not documentation only, not a version-only push, not a push to main or a v* tag: CI_TESTS false).
  Found: `lint_groups` `[]`, `apptests` false, the new outputs `tested_by` (the run id) and `tree`; the lanes, their own test steps (CI_TESTS, `run_tests`) and the
  package are planned as before. `overview` (`:99-170`): the lint cells and the tree checks' test cell white, and one line naming and linking the run.
- `.github/workflows/matrix.yml`: the dispatch job's outputs `tree`, `tested_by` (`:50-51`); the key tests job also asks `tested_by == ''` (`:262-263`; lint and
  apptests follow `lint_groups` and `apptests`); the new job `green` (`:301-324`) needs dispatch, lint, keys and apptests and leaves the artifact
  `green-tree-<tree>` (90 days, a few bytes: tree, commit, run, ref, event) when lint (every leg) and the key tests were green and the apptests green or not wanted
  by the plan; the upload is `continue-on-error` (no marker = the next run of the tree tests again). The summary's table 3 lists it (`:1502`).
- `ci/test_dispatch_green.py` (new, lint `ci/lint.sh:203`): S6. `ci/test_orchestrate.py:16,35`: drops GH_TOKEN (no API call from those tests) and reads
  `tree`, `tested_by` as plain strings; `python3 -I ci/test_orchestrate.py` after the change: `test_orchestrate: ok` (49 checks).
- What a marker stands for: the green lint, key tests and apptests of the run that left it, on that run's plan. Integration's own run would not test more: its
  apptests run at the same tier rule as a branch's (`ci/apptests.sh:130-132`: the integration tier only on main/HEAD or with a fundamental file against the base;
  the same rule, but against integration's own base, so the tier can differ: §5.8 item 1),
  and with a base package it lints only the lanes it starts (`ci/dispatch.py:246-252`, T239.5 D24). The real difference was the benches:
  integration is full scope (`ci/plan.py:475` `fundamental`), so its apptests job runs the render and file benches (`ci/render.sh:74`), which a branch run
  usually does not, and a branch whose only change is a fundamental file runs no apptests job at all. That is closed by §5.7 item 1: the marker records what
  its run did, and the apptests job runs for what it did not do (D6, Alex: "content that was tested is never tested again"; what was not tested still runs once).
- Forcing the tests on a marked tree (by hand): delete the artifact `green-tree-<tree>` (the run's page, or `gh api -X DELETE
  repos/{owner}/{repo}/actions/artifacts/<id>`, the id from `gh api 'repos/{owner}/{repo}/actions/artifacts?name=green-tree-<tree>'`), then push or re-run.
  "Re-run all jobs" of the run that left the marker tests again without that: a run never takes its own marker (`GITHUB_RUN_ID`, §5.7 item 6).
- As first built, a fork's pull-request run counted too. Its workflow files are the fork's: a fork that changes `matrix.yml` can leave a marker for its own tree
  without testing it. Changed by §5.6 item 2: only a run of this repository counts.
- Found while building, decided in §5.6 item 1: the integration push of a tree its branch run tested runs no apptests job, so it packed and uploaded no
  `apptests-cache` (D1); after 14 days of such merges (with the usual flow, integration merged into the branch before its pull request, nearly every integration
  push is one) no integration run would hold one and P1 would be back.

### 5.6 D6 with D1, and whose markers count (coordinator, 2026-12-13)
1. **D6 must not break D1** (coordinator, 2026-12-13: an integration push that takes a branch run's result keeps no `apptests-cache`, and once the last one
   expires the branches start cold again). The apptests job of every green pipeline run of this repository packs and uploads `apptests-cache`, not only an
   integration push's (`.github/workflows/apptests.yml:84-86`: `github.event_name != 'pull_request'`; a fork's pull request uploads none): the run that leaves
   `green-tree-<tree>` has left its cache before when its apptests job ran (the job `green` needs `apptests`); a run whose plan wants no apptests leaves the
   marker and no cache (corrected by §5.7 item 8). `ci/apptests_cache.py:73-90` `find`: the newest green integration push run
   that has an `apptests-cache` gives it, as before; one that has none stands for the cache of the run of this repository that left the marker of its tree
   (`ci/base_cor.py` `green_runs`: the same tree, so the same units), and only when that run has none either the next older integration run is read. Runs older
   than the artifact's life (14 days, `KEEP_DAYS`, the `retention-days` of the upload) are not read: an older run kept no cache, and the run that tested its tree
   is older still; this keeps the API calls of a cold run small (a marker lookup per integration run is new). Its line names both runs. Proof:
   `python3 -I ci/test_dispatch_green.py` `PASS T300 D1+D6 cache: integration run 500 kept none (tested by run 400), the fetch took run 400's apptests-cache, not
   the fork's (apptests cache: 1 files from run 400 (push of t300-fast-apptests, 00000000), which tested the tree of integration run 500 (bbbbbbbb) green (T300 D6),
   1 already here)`: fake API answers, the files of run 400's archive in the cache, a file of the run's own restore kept, the fork's newer marker and cache and an
   older integration run's own cache not read.
2. **Only runs of this repository count** (coordinator, 2026-12-13: a fork's pull-request run runs the fork's workflow files, so its marker proves nothing).
   `green_runs` takes a marker only when its run's `head_repository.full_name` (the runs API) is `GITHUB_REPOSITORY`; `ci/dispatch.py` `green_run` passes it (none
   = no green run). A fork's pull-request run still runs everything, and the cache fetch never follows a fork's marker. Proof: `PASS T300 S6 fork: a marker of a
   fork's pull-request run is not taken, lint legs, key tests and apptests run`.
3. **A branch result is taken for the tree** (coordinator, 2026-12-13: stays as D6 says). Integration would not test more than the branch run: the same tier
   rule (`ci/apptests.sh:130-132`; against its own base, so the tier can differ: §5.8 item 1) and, with a base package, only the lint legs of the lanes it starts (`ci/dispatch.py:246-252`). The one real difference,
   the benches of integration's full scope that a branch run usually leaves out, is §5.7 item 1 (rewritten by §5.7 item 2).
- `python3 -I ci/test_dispatch_green.py`: 5 tests OK; `python3 -I ci/test_orchestrate.py`: `test_orchestrate: ok`.

### 5.7 Review findings of D6 (coordinator, 2026-12-13, review)
Line numbers in §5.5 and §5.6 are those of the commits that built them; the ones below are those of the commit that fixed them (§5.8 moved some).
1. **Bug: a marker for a tree whose benches never ran** (coordinator, 2026-12-13, review). Integration is full scope (`ci/plan.py:475` `fundamental`), so it
   always starts the apptests job (`ci/orchestrate.py:82`) with the render and file benches (`ci/render.sh:74`); a branch run usually does not, and a branch
   whose only change is a fundamental file starts no apptests job at all, but `green` marked the tree and integration then skipped the apptests job: the
   benches ran nowhere before main. Fixed: the marker records what its run did. `green` (`.github/workflows/matrix.yml:311-334`) writes `fundamental` (the
   plan's, the new dispatcher output: `matrix.yml:52`, `ci/dispatch.py:291`), `apptests` (its apptests job ran green) and `benches` (both) into `green-tree.txt`
   and prints it. On a hit `ci/dispatch.py` reads it (`marker_of`, `:83-93`, through `BC.download`) and still skips lint and the key tests; `keeps_apptests`
   (`:112-126`) keeps the apptests job where this run's plan wants apptests (`O.wants_apptests`) and the marker's run ran no apptests job, or the plan is
   fundamental and the marker's run ran no benches. A marker that cannot be read, or one without these lines (written before this change), keeps the job;
   lint and the key tests are still taken (the artifact exists only when `green` saw them green). The summary line then ends `The apptests job runs (T300
   §5.7): <why>; its suites take that run's test cache.` The apptests job gets `tested_by` (`matrix.yml:301-302`, the new input of
   `.github/workflows/apptests.yml:15-20`); its fetch step runs on an integration push too when `tested_by` is set (`apptests.yml:77`) and calls
   `ci/apptests_cache.py fetch <dir> --run <id>`: that run's `apptests-cache` first (`find`, `ci/apptests_cache.py:76-101`), so the suites come from the cache
   and the benches run; a run that kept none (it ran no apptests job) leaves the usual search. Such an integration run packs and uploads its own
   `apptests-cache` (a push); it leaves no marker of its own (`green` needs `tested_by` empty; changed by §5.8 item 2). Proof: `python3 -I ci/test_dispatch_green.py`
   `PASS T300 §5.7 branch marker: integration keeps the apptests job (no benches on run 920), lint_groups=[], and fetches run 920's cache (apptests cache: 1 files
   from run 920, which tested this tree green (T300 D6, §5.7), 0 already here)` and `PASS T300 §5.7 full marker: integration runs no apptests job (run 920 ran
   them with the benches), lint_groups=[]` (fake API answers and marker archives, an integration plan: scope full, fundamental).
2. **Spec text** (coordinator, 2026-12-13, review): §5.5 "What a marker stands for" and §5.6 item 3 said integration "would lint every core and run the
   apptests at the integration tier": wrong (`ci/apptests.sh:130-132`, `ci/dispatch.py:246-252`); rewritten, the real difference was item 1.
3. **No marker from a fork's pull request** (coordinator, 2026-12-13, review): `green` asks `github.event_name != 'pull_request'` (`matrix.yml:314`, as the
   apptests pack step); `green_runs` reads up to 100 markers of a tree (`per_page=100`, `ci/base_cor.py:68`).
4. **Only the pipeline's push and dispatch runs** (coordinator, 2026-12-13, review): `green_runs` (`ci/base_cor.py:54-77`) also asks the run's workflow file
   basename `pipeline.yml` and its event push or workflow_dispatch (`GREEN_EVENTS`), as `ci/plan.sh` `pick_base`. Proof: `PASS T300 S6 found: ... (newer
   markers of a pull request, another workflow, another tree and this run not taken)`.
5. **The dispatcher never crashes on GitHub's answer** (coordinator, 2026-12-13, review): `green_run` (`ci/dispatch.py:96-109`) and `marker_of` catch
   `Exception`: an answer that is no dict means no green run, everything is tested. Checked by hand: `green_run(lambda p: ['not', 'a', 'dict'], ...)` =
   `(None, "the artifacts of GitHub could not be read (AttributeError: 'list' object has no attribute 'get')")`.
6. **Forcing the tests** (coordinator, 2026-12-13, review): the escape by hand is in §5.5 (delete `green-tree-<tree>`); `green_runs` skips the marker of the
   run it runs in (`GITHUB_RUN_ID`), so "Re-run all jobs" of the run that left it tests again. Proof: the same `found` test, whose newest marker is this run's
   and is not even read.
7. **Stale wording** (coordinator, 2026-12-13, review): "push and pull-request runs alike" in D6, §5.5 and `ci/base_cor.py` now points to §5.6 item 2 and
   item 4 here: only runs of this repository count; a pull request from a branch of this repository never runs the matrix (`.github/workflows/pipeline.yml:57`).
8. **The marker's run and its cache** (coordinator, 2026-12-13, review): it has left `apptests-cache` only when its apptests job ran; corrected in §5.6 item 1,
   `matrix.yml` (the comment of `green`), `apptests.yml` (the pack step) and `ci/apptests_cache.py`'s usage.
- `python3 -I ci/test_dispatch_green.py`: 7 tests OK; `python3 -I ci/test_orchestrate.py`: `test_orchestrate: ok`; `python3 ci/orchestrate.py check` and
  `python3 -I tools/check_workflows.py` ok; both workflow files parse. Open: the CI lines of §5.4 item 4.

### 5.8 Second review of D6 (coordinator, 2026-12-13, second review)
Line numbers are those of this commit.
1. **The marker records the apptests tier** (coordinator, 2026-12-13, second review: should fix). `ci/render.sh:61` calls `ci/apptests.sh` with tier `auto`:
   the integration tier (the negative controls, the render benches, the emulator script) runs without a diff base, on main/HEAD, or when a path of
   `ci/fundamental.txt` `[all]`/`[apptests]` differs from the run's own base (`ci/apptests.sh:120-134`), and a branch's base is not integration's. A branch push
   could run fast (marker `apptests true`, `benches true`) where integration's own diff would choose the integration tier, which integration then skipped.
   Fixed: `ci/apptests.sh:170-172` writes the tier it runs to `$HANDOFF/apptests.tier`; `.github/workflows/apptests.yml` gives it out as the output `tier`
   (step "The tier of the tests", `:96-104`: `fast`, `integration`, `nightly`, or `unknown` when none was written; `:21-24`, `:37-38`); `green` writes
   `tier <it>` (`none` without a green apptests job) into `green-tree.txt` (`matrix.yml:328-331`). `ci/dispatch.py:121-142` `integration_tier`: the tier
   `ci/apptests.sh` would run on this run, by its rule (no base or base `none`, CI_BRANCH main or HEAD, or a path of `fundamental_specs("apptests")` that
   exists and differs between the plan's base and HEAD; the dispatch job checks out the whole history, `fetch-depth: 0`); None when the base is not in the
   checkout or git fails. `keeps_apptests` (`:148-170`) keeps the apptests job when that is True and the marker's tier is not `integration` or `nightly`
   (`INTEGRATION_TIERS`; an older marker has none), and when it is None on a fundamental plan. Proof: `python3 -I ci/test_dispatch_green.py` `PASS T300 §5.8
   tier: a fast marker keeps the apptests job where this run would run the integration tier (or cannot tell, plan fundamental); an integration or nightly
   marker does not; 8 cases` and `PASS T300 §5.8 integration_tier: no base or main = integration, a base not in the checkout = cannot tell, base = HEAD = fast`.
2. **A run that kept the apptests job leaves a marker** (coordinator, 2026-12-13, second review: nit). `green` (`matrix.yml:317`) also runs when `tested_by`
   is set, lint and the key tests were skipped and the apptests job was green: `apptests true`, `benches` from the plan's fundamental, its tier; its lint and
   key tests are those of the marker it took. A workflow condition, no unit test; the CI line is in §5.4 item 4.
3. **The first marker that stands** (coordinator, 2026-12-13, second review: nit). `green_run` (`ci/dispatch.py:97-118`) takes the newest marker for which
   `keeps_apptests` says nothing, else the newest; the older markers are not read. Proof: `PASS T300 §5.8 first marker that stands: run 930 taken over the
   newer 931 (fast, no benches), 929 not read; none stands = the newest (931), apptests run`.
4. **The cache of the run that tested the tree** (coordinator, 2026-12-13, second review: nit). `ci/apptests_cache.py:84-95` `find`: a `cache_of(get,
   first)` that raises prints one line and the search of the integration runs follows; before, the job started cold. Proof: `PASS T300 §5.8 cache: run 960's
   artifacts could not be listed, the search took integration run 600's cache (apptests cache: 1 files from integration run 600 (dddddddd, <date>), 0 already here)`.
5. **Unreadable and old markers** (coordinator, 2026-12-13, second review: nit). Proof: `PASS T300 §5.8 unreadable and old marker: integration keeps the
   apptests job (dl None: its marker could not be read; a marker without the §5.7 lines: its run ran no apptests job), lint_groups=[]`.
6. **Stale comment** (coordinator, 2026-12-13, second review: nit). The comment of `green` (`matrix.yml:305-313`) said "an integration run that takes this
   result keeps none"; it now says a run that takes the result and runs no apptests job keeps none (one that runs it uploads its own, §5.7 item 1).
- `python3 -I ci/test_dispatch_green.py`: 12 tests OK; `python3 -I ci/test_orchestrate.py`: `test_orchestrate: ok`; `python3 ci/orchestrate.py check` and
  `python3 -I tools/check_workflows.py` ok; both workflow files parse. Open: the CI lines of §5.4 item 4.
- **S1, a first CI reading (coordinator, 2026-12-14):** branch run 49351561771 (`t299-ux`, after the merge), job Apptests (783 s): `apptests cache: 3404
  files from integration run 49303568998 (5676aac8, ...), 0 already here`; `units (dyn)` lines `from the cache` 2, 0, 45, 32, 1, 0 (the two suites with 0 ran
  their single unit, which reads `coreapp/src/tour.*` that the branch changed). The restore works; S1 asks for a branch that changes only host code, which
  `t299-ux` is not (it changed the shared tour reader), so S1 stays open for the next host-only branch run.
