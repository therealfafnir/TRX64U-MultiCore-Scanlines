# T302 — A change of a core's version line builds no bitstream

**Status:** DONE (2026-12-14). Built 2026-12-13 on branch `t302-version-out-of-key` (§5), merged in #349: S1 proven by `ci/test_keys.sh` 9; S2: the alias ran on the builder (22 migrated, 0 failed) and neither the branch run nor the first integration run ordered gateware.
**Repo:** TRX64U-MultiCore — CI (`ci/lib.sh` mono_key, core_key and their specs, `ci/keys.sh`, `ci/key_alias.sh`), the key tests (`ci/test_keys.sh`).
**Issue:** [#341](https://github.com/Jondalar/TRX64U-MultiCore/issues/341) (0.3.3)
**Number:** T302 (registry: `TODO.md`).
**Origin:** Alex, 2026-12-13, after the branch run of #338 rebuilt three large cores whose gateware had not changed (translated): "Why does the builder build the
cores again? They are built, aren't they?"; "it should go out of the key for the cores"; "please then IMMEDIATELY after".
**Depends on:** T221 (the version of a core in `core.toml`), T239.5 (the key and the cache).
**Milestone:** M3.

---

## §1 The problem

- **P1 The version is part of the bitstream key.** A large core's key (`ci/lib.sh` mono_key -> tree_key) hashes the files named by `core.toml` `sources`, and
  `sources = ["cores/<id>", ...]` takes `cores/<id>/mono/core.toml` itself. Release 0.3.2 raised the versions of c64scpu (0.2.1), amiga (0.4.0) and amiga1200
  (0.5.0): three new keys, three Vivado builds of unchanged gateware on the builder (branch run 49106001648, about 30 minutes). The DFX cores read their
  `cores/<id>/core.toml` the same way.
- **P2 The fix changes every key once.** Taking the file out of the key changes the key of every core; without care every bitstream is built again once.
- Not new: 0.3.0 and 0.3.1 had the same key (`git show v0.3.0:ci/lib.sh`); it did not show because 0.3.0 raised the versions with a gateware change and 0.3.1 raised none.

## §2 Scenarios

```gherkin
Scenario: S1 (P1) a version change builds nothing
  Given a core whose bitstream is in the cache
  When  only the version line of its core.toml changes (or its name, order, experimental, roms)
  Then  its key is the same and no Vivado run starts
  And   a change of anything the build reads (sources, mono_env, place, route, the files) still gives a new key
```
Proof: `ci/test_keys.sh` (a key before and after a version change, a control that changes `mono_env`).

```gherkin
Scenario: S2 (P2) the change of the key function builds no bitstream again
  Given the cache of the last integration package
  When  the first run with the new key function runs
  Then  every core's bitstream comes from the cache (an alias of its old key), no Vivado run starts
```
Proof: the first integration run after the merge: no "Bitstream" job builds (its log), the builder runs no Vivado.

## §3 Decisions

- **D1 (Alex, 2026-12-13):** the core version goes out of the bitstream key, for every core (large and DFX).
- **D2 (Alex, 2026-12-13, translated: "As you recommend"):** a positive list. The key takes only the fields of `core.toml` the build reads: the files of `sources`,
  `mono_env`, `delivery`, and for a DFX core `place` and `route`; the file itself is no longer hashed. As TRX64U-MC-CoreExample does (`ci/keys.py`). A field
  the build starts to read goes into the list in the same change. The old keys are aliased once as T215 D3 did (`ci/key_alias.sh` on the builder, before the
  first push: every entry copied under its new key), so no bitstream is built again (S2).

## §4 Out

- The reference core (`c64ref`, `host/layers.txt` `reference:`) and the host keys (coordinator, 2026-12-13, review). The reference core's ooc key hashes its
  descriptor file as before, so a line of `cores/c64ref/core.toml` still moves it: the host key holds that key (`ci/lib.sh` host_key, `ref-core=`), and with D2
  on the reference core the host key would move while the host manifests of the cache and the packages keep the old one (`layers.host.host_key`, which
  `ci/host_dcp.py` looks up as the entry `host-<H>`).
- The 100T host key (`ci/lib.sh` gateware_key, `ci/bitstream.sh`, built by hand) stays as it is: it hashes `cores` with every descriptor file, so a core's
  version line still moves it.

## §5 While building

Built 2026-12-13 on branch `t302-version-out-of-key` (from integration `abc534664`).
- `ci/lib.sh:191-209`: `DESC_EXCLUDE` (`:(exclude,glob)cores/*/core.toml`, `cores/*/mono/core.toml`) and `desc_build` (the descriptor's `mono_env` and `delivery`
  as text). `mono_key` (`:204`) and `ooc_key` (`:309-323`) hash the files of `sources` without any descriptor file and put `desc_build` into the key's text;
  `ooc_key` of the reference core is the one before T302 (§4, review finding 1 below).
  `place` and `route` were already in the key: `core_key`'s `impl=` takes them from the descriptor (`ci/keys.sh:54-56`, `ci/bitstream_layers.sh:326-328`,
  `ci/pack_one.sh:38-40`), unchanged. No new file in the builder's key code (`pull/keycode.txt`): only `tools/core_toml.py`, already in it.
- Not in the key, read by no Vivado step (git grep of `core_toml.py get|env|sources` in ci/, host/, tools/, cores/): `version`, `name`, `short`, `order`,
  `experimental`, `roms`, `contract`, `app`, `heap`, `install_dir`, `install_old`, `pipeline`, `features`, `ooc`; `top` and `layer2_extra` are read by the
  contract check (`tools/contract_ports.py`, lint), `flash_filler` and `build_only` select checks and lists, not build inputs.
- The first build gave D2 to the reference core too: the host key holds its ooc key (`ci/lib.sh:305`, `ref-core=...`), so the host key moved, and with it every
  DFX core key (`core_key` chains the host key). Review finding 1 (coordinator, 2026-12-13, review): a release bug. The aliased host entry keeps the old
  `host_key` in its `manifest.json`; the next x.y.z tag's pre-release (`ci/prerelease.sh:61` -> `ci/host_dcp.py:41-46`) looks up `host-<old H>` and stops with
  "no routed host checkpoint", and `ci/cache_gc.py:134-144` would group the aliased core entries under the old host entry. Fixed as §4 says: the reference core
  is left out of D2 (`ooc_key` hashes its descriptor and has no build fields in its text, as before), so the host key and `core-c64ref` keep their names and no
  host entry is aliased; every other core, large and DFX, follows D2. The DFX core keys still move once (their ooc keys do), the large cores' through
  `desc_build`; `ci/key_alias.sh --old` aliases them (below).
- Review findings 2, 4, 5 (coordinator, 2026-12-13, review): `ci/test_keys.sh` 9 `s1_keys` runs left of `|| fail`, so `set -e` was off in it and an empty key
  passed: it now checks each key for 16 hex digits and exits 1 otherwise, also computes the host key, and the test asserts that the version and name change of
  the non-reference cores and the `mono_env` change leave the host key unchanged; the DFX core it takes is the first one that is not the reference core.
  `tools/core_toml.py:97-98`: the comment on `sdk.toml` said `core.toml` is in a bitstream key as a file; corrected. `ci/key_alias.sh:35-37`: each key run is
  captured with `t="$(...)"` first, so a failing key run ends the script (`set -e`); a process substitution hid its exit status.
- `ci/lane.sh:101-105`: comment of step 3 corrected (any line of a core.toml counts there, not in the key).
- S1: `ci/test_keys.sh` 9 (`:132-174`): in a checkout of HEAD, the first large and the first DFX core (not the reference core) of `ci/plan.py lanes` get a new
  version and name line (staged): their keys and the host key stay; a `mono_env` element moves the large core's key and not the DFX core's or the host's. Run
  alone on the Mac (the section with the file's preamble, code-hash libraries pinned as `ci/codehash-requirements.txt` in a scratch folder, 20 s), after the
  review fixes: `ok: T302 S1 - version and name lines of amiga and null keep their keys and the host key (00456d562161e90f 845c600aeaf70042 68fa6d00c24335d9);
  mono_env of amiga moves its key (00456d562161e90f -> 631eb9efa6020811)`. The whole `ci/test_keys.sh` runs in the keys job.
- S2: `ci/key_alias.sh --old <commit>` (new mode): the old names are those the key code of `<commit>` (git archive of its `ci/` and `tools/` into a temp folder)
  computes over this checkout with `ci/keys.sh --data`, the new ones this checkout's; an entry pairs only with the same target, nothing is copied when the two
  lists disagree. The T215 mode (no option) is unchanged. First build, on the Mac against an empty fake cache: aux `same`, the 24 other names moved (host,
  8 core-, 15 mono-). After the review fixes, on the Mac: a fake cache holding the 25 names of the key code of `abc534664` over this checkout (DONE, pins/,
  manifest.json each), then `CI_BIT_CACHE=<fake> ci/key_alias.sh --old abc534664` (5 min 41 s with the seeding run): `same host-ff29cc7413d32634`,
  `same aux-5367ee8306c43c85`, `same core-c64ref-0f0ddf5d1ef9bfa9`, `migrated` for the 7 other `core-` and the 15 `mono-` entries
  (e.g. `migrated  core-null-d3a289501794d5c1 -> core-null-42ddd03a242961cf`, `migrated  mono-amiga-53b8e60dd6ad0457 -> mono-amiga-00456d562161e90f`),
  `key_alias: 22 entries migrated, 0 failed`, exit 0; the new entries hold DONE and manifest.json, no pins/.
- The builder computes keys with integration's key code (T239.1 D14, `KEYCODE_REF`), so the new names hold only after the merge: the branch run orders no
  bitstream (only `ci/` changes), the integration push names the new keys, the builder agrees and finds them in its cache once they are aliased.
- Not in D2 (§4): `gateware_key` (`ci/lib.sh:170`, the 100T host by hand, `ci/bitstream.sh`) still hashes `cores` with every descriptor.
- **Command for the coordinator, on the builder before the first push** (root in the build image: the entries are root-owned), in a checkout of the branch
  head with `origin/integration` fetched, the cache mounted (Python 3.10, code-hash libraries in `/cache/multicore/pylibs-cp310`); `--old` is the merge-base
  with `origin/integration` (today `abc534664`, the commit the branch was made on; valid as long as integration has not got T302):
  `old="$(git merge-base HEAD origin/integration)" && docker run --rm -v <the builder's cache root>:/cache -v "$PWD":/w -w /w ghcr.io/jondalar/trx64u-build@sha256:706a976b56de400970d5af3bac9358d063c1d87defe6a3630d3ed26c5bae0c08 bash -c "git config --global --add safe.directory '*' && ci/key_alias.sh --old $old"`
  Expected: `same` for `host-`, `aux-` and `core-c64ref-`, `migrated` (or `present`) for every other `core-` and `mono-` entry the cache has, `0 failed`.
  Note (coordinator, 2026-12-13): the builder's host path `/cache` is not the cache the build jobs mount; mount the builder's cache root (its `CACHE_DIR` as the
  jobs see it) as `/cache`. A first run with the host's `/cache` found no entry and migrated nothing.
- **S2, step 1 done (coordinator, 2026-12-13):** after the merge of integration with T306 (#346), `ci/key_alias.sh --old d5a9ea953` on the builder, in a
  checkout of the branch head: `same host-ff29cc7413d32634`, `same aux-5367ee8306c43c85`, `same core-c64ref-0f0ddf5d1ef9bfa9`, 7 `core-` and 15 `mono-`
  entries migrated (e.g. `mono-c128-825b816a90fdf1ba -> mono-c128-964020fde668f939`, T306's c128), `key_alias: 22 entries migrated, 0 failed`. Step 2: the
  branch run and the first integration run order no gateware.
- Open: a branch whose gateware entries were built under the old key code (e.g. #335, c128/c64scpu) builds them once after it merges integration with T302,
  unless the same command runs in its checkout with `--old` = its commit before that merge.
- A branch that has not merged integration with T302 and orders gateware gets "key drift" from the builder until it merges (coordinator, 2026-12-13, review):
  its dispatcher names the old keys, the builder computes the new ones with integration's key code, and an ordered name it does not compute is an error that
  builds nothing (trx64mc-builder `pull/poll.py:184-189` at `5eb4a34`: status `builder/order` error, bitstreams rejected).
- Found risk, not T302, not changed (coordinator, 2026-12-13, review): the builder's `pull/build.sh:79-82` exports the lines of `ci/vivado.env`
  (`TRX_FEATURES=jtag`), `ci/bitstream_mono.sh:41` runs Vivado with that environment and 12 of the 15 `cores/*/mono/build_mono.tcl` read `TRX_FEATURES`
  (e.g. `cores/amiga/mono/build_mono.tcl:34-35`; not c128, c64scpu, ddt_mandel; no flat build reads another option of the file), while `mono_key` holds no
  build options (`ci/keys.sh:58-59` unsets them). Harmless today: the default `{jtag}` of those `build_mono.tcl` equals `ci/vivado.env`. A change of
  `TRX_FEATURES` in `ci/vivado.env` would build those large cores with it and keep their keys, so the cache would hand out stale large cores.
- **S2, step 2 done (coordinator, 2026-12-14, from the runs' job lists):** branch run 49157626110 (head of `t302-version-out-of-key`): every bitstream job
  skipped; the first integration run after the merge, 49164498183 (`25a04b6a3`, #349): `Bitstreams: the host` 31 s (cache), every `Bitstream: <core>` job
  skipped, `Whole package` built from the cache. No gateware was ordered. S1 and S2 proven: DONE.
