# T279 — Three gateware skills: the Artix-7 and the hardware, MultiCore for us, building a core from outside

**Status:** PROPOSED (2026-12-02). Design with Alex in progress; D1-D6 decided.
**Repo:** TRX64U-MultiCore (skills 1 and 2, the wiki link); TRX64-Ultimate (skill 3).
**Number:** T279.
**Origin:** Alex, 2026-12-02, after the T259 D30 night (the host did not route; the lessons were in no skill), translated: "We need a skill for how one
does RTL/gateware in general for the Artix-7 and the hardware, and which tricks are proven. Then we need one for us, for MultiCore and its
architecture and further development, and one for 'outside', when I want to build or improve a core. That one has to understand DFX / large core."
**Depends on:** nothing.
**Milestone:** M3.

---

## §1 The problem

- **Two skills share the name `fpga-gateware`.** The one Claude Code loads in this repository is the user-level copy (`~/.claude/skills/fpga-gateware`):
  TRX64-Ultimate's version (Gitea CI, NAS paths, `designs/`, `pb_l1` 13,000 LUT of floorplan B2). The repository's copy
  (`.claude/skills/fpga-gateware/SKILL.md`, last changed 2026-11-21), which `CLAUDE.md` names, is shadowed by it.
- **The repository's copy knows the DFX core** (host frozen, host pin, the edge, the decoupler) **but not the large core**: no host copies
  `cores/<id>/mono/host/`, no `FROM`, no `build_mono.tcl`. `docs/dev/core-guide.md` explains both kinds; no skill points there.
- **The lessons of 2026-12-01 are in no skill:** a host change must not carry one core's feature (the A1200's format 2 in `host/av_rgb.v`:
  `pb_l1` 81.88 %, no route; 81.43 % routed; `pb_l1` holds 17,400 LUT); a host file has twelve large-core copies (`FROM`, the T234 byte
  identity, D9-7 bench paths); the first red job cancels the run but not the builder's Vivado job; `ci/lint.sh <group>` takes the group as
  its argument.
- Parts: P1 the general skill (the Artix-7 XC7A50T, the board, proven RTL and Vivado practice); P2 the MultiCore skill (architecture,
  floorplan, host and copies, contract, CI, further development); P3 the skill for building or improving a core from outside (DFX and large core).

## §2 Scenarios

To be written with Alex before the skills are built.

## §3 Decisions

- **D1 (Alex, 2026-12-02):** three skills: (1) RTL/gateware in general for the Artix-7 and the hardware, with the proven tricks; (2) MultiCore,
  its architecture and further development, for us; (3) "outside": building or improving a core, understanding DFX and the large core.
- **D2 (Alex, 2026-12-02, translated: "1+2 here into the repo. 3 must go to FW into the repo but be linked in the wiki here"):** skills 1 and 2
  live in this repository; skill 3 lives in the TRX64-Ultimate repository and the wiki of this repository links to it.
  Changed 2026-12-10 by T279.1 D12: skill 3 lives in the example core (`trx64-mc/core-example` since T239.4 D19), with a copy of skill 1.
- **D3 (Alex, 2026-12-02, translated: "FW / Kawari is our blueprint at the moment"):** the blueprint for skill 3 is TRX64-Ultimate and its
  Kawari core (`TRX64-Ultimate-Kawari`, `trx64uk.cor`, a core built outside this repository for MultiCore).

- **D4 (Alex, 2026-12-02, translated: "And they need 1 too"):** TRX64-Ultimate and the Kawari core need skill 1 as well. By Alex's copies
  rule (2026-11-08, "make copies!"), each of the two repositories carries its own copy of skill 1, with a header line naming this
  repository's file as the source; the source is maintained here.

- **D5 (Alex, 2026-12-02, translated: "Most of all I would like the slim example project, a test-picture core with everything needed (large
  core) and the SDK, build locally, pipeline blueprint - trx64-core-blueprint - and that set up cleanly"; confirmed "Jo"):** the way in for
  outside core builders is a repository `trx64-core-blueprint`: a test-picture core as a large core with everything it needs, the SDK, a local
  build and a pipeline blueprint. Reason (Alex, pointing at zdooder's question in discussion #195, 2026-12-01, whether partial cores can be built
  against the release without the host checkpoint): "I think others will find it hard."
  Alex named the repository `TRX64U-MC-CoreExample` on 2026-12-10 (moved to `trx64-mc/core-example` on 2026-12-14, T239.4 D19) (first `TRX64-Core-Example`); its spec is [T279.1](T279.1-core-example-repo.md).
- **D6 (Alex, 2026-12-02, translated: "yes, we put the .dcp into the release please. Gideon is no problem, and Xilinx we publish anyway and have it
  in the provenance already; if they have a problem with the open-source project they will say so"):** the host's routed checkpoint
  (`static_routed.dcp` of the host's cache entry, the host with the core partition empty) is published with the release, from 0.3.0 once the RC
  phase is done (Alex's answer in #195, 2026-12-02), so a DFX core can be built outside against it. A DFX core fits only the host it was built
  against; independence is the large core.

## §4 Out

Nothing decided yet.

## §5 Build

### D6: the host checkpoint in the release (2026-12-02)

- **Where the file is.** `static_routed.dcp` of the host's cache entry (`ci/bitstream_layers.sh`: the routed design with the reference core; every DFX core's
  `host/core.tcl` routes against it), 45,610,138 bytes for host `b7d0b2386f96d051`. The builder left every `*.dcp` out of its releases (`pull/publish.py`, "third-party
  IP", gap 7); Alex lifted that (D6).
- **Its own release, not `bit-host-<H>`.** Adding it to the existing `bit-host-<H>` releases would change their `SHA256SUMS`, which every package manifest records
  (`bitstreams.entries.<entry>.sha256sums`), and every run's `ci/fetch_bits.py` would download 45 MB more. The builder publishes `dcp-host-<H>` (`static_routed.dcp`
  and `SHA256SUMS`; its SHA-256 must be the entry manifest's `static_sha`). Every poll publishes it, independent of the runs, for the newest published host entry
  (`pins/tag.bit-host-<H>`) that lacks it, one per poll; `pins/tag.dcp-host-<H>` marks it done, `pins/dcp.refused` an entry it refuses; an API failure is tried at
  the next poll; it never holds a run (trx64mc-builder `83e3667`, `bf7944a`: `publish_dcp`, `sweep_dcp`; 8 tests). A first version published it from a run's build
  step; the deploy showed that a run whose entries are all cached never reaches that step (the poll only approves it), so the host of a release would have
  waited for a run with something to build.
- **Into the release.** `ci/prerelease.sh`, only for the bundle of a v* tag (id x.y.z): `ci/host_dcp.py` takes `dcp-host-<H>` of the package's host (H from
  `layers.host.host_key`; the host entry's `manifest.json` must be the one the package recorded, its `static_sha` names the file) as
  `trx64host_<x.y.z>_static_routed.dcp` beside the zip, with its own `SHA256SUMS` line, not in the zip; without it the tag's pre-release stops. `tools/release_mc.sh`
  takes every file of that pre-release, so the release carries it (D47 unchanged). `ci/test_host_dcp.py` (6 cases, lint).
- **Content.** No ROM: the reference core's ROM arrays are filled only under `TRX_SIM_ROMS` (`cores/c64ref/c64_mem_c64ref.v`), the other init files are tables
  of the public tree (GCR, SID waveforms, Kawari, USB). `tools/check_public_tree.py --allow-trx --files` on it: clean; the prerelease runs it again. The file
  holds the job's container paths (`/cache/pull/work/<run>-<sha8>-host-<n>/src/host/*.xdc`, `/cache/ip_gt_hdmi_<key>/`), no host name, address or user name.
- **Proof before the push.** The tag path of `ci/prerelease.sh` run on the Mac with the package of integration run 46714535870 (version set to 0.3.0) and its
  update artifact, `PRERELEASE_NO_PUBLISH=1`: against the real builds repository it stops with `host_dcp: no release dcp-host-fb788af3abc4c644 ... the builder has
  not published this entry`; against a local stand-in of the API serving that host's real checkpoint it stages 29 files, `trx64host_0.3.0_static_routed.dcp`
  (sha256 103804de...) with its line, `every check passed`.
- **After the deploy (2026-12-02).** The first poll with the sweep published `dcp-host-b7d0b2386f96d051` (08:10 UTC): `static_routed.dcp` 45,610,138 bytes,
  digest `103804de65dc8adb...`, the `static_sha` of `bit-host-b7d0b2386f96d051/manifest.json`. `ci/host_dcp.py` against the real builds repository, with a manifest
  naming that host and the recorded SHA-256 of its `manifest.json`: `host_dcp: real.dcp from dcp-host-b7d0b2386f96d051 (103804de65dc8adb), the checkpoint
  bit-host-b7d0b2386f96d051 names`, rc 0.
- **Docs.** `docs/dev/core-guide.md` "Building a DFX core outside this repository"; the builder's README.
