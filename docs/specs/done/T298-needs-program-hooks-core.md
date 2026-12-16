# T298 — A hooks core that needs a program starts once its program slot holds one

**Status:** DONE (2026-12-16, Alex, translated: "That has been ok for a long time. Set the spec to done."): merged into integration (#323, 2026-12-11), shipped in 0.3.2 and in sdk-0.6.3 (source 4bcf94c0 contains the merge cc3474748); units S1-S8; the hooks core on the board is taken as proven by Alex's statement. Before: IN PROGRESS (2026-12-11).
**Repo:** TRX64U-MultiCore — the core-app base (`coreapp/src`), shipped to external cores in the SDK package.
**Number:** T298 (registry: `TODO.md`).
**Origin:** audit finding A37 of the GameBoy session (repository Jondalar/TRX64U-MC-GameBoy, `docs/coreexample-audit.md`, A34-A40),
2026-12-11; Alex to both sessions (translated): "NES is an SDK core, something is wrong there, talk to each other". Asked whether
the fix goes into 0.3.2, Alex (translated): "Yes, do it."
**Depends on:** nothing.
**Release:** 0.3.2; external cores get it with the next SDK package.

---

## §1 The problem

A core declares in its TOML that it boots only with a program (`needs_program`, with `program_ext` and a file type). The base reads
it from the record (`descrec.cc:455` → `desc->needs_program`) and holds the core until `c->program_loaded` is true: `boot.cc:152`,
`boot.cc:229`, `menuctl.cc:343` (the menu cannot be closed), `menuctl.cc:655`, `mediamounts.cc:621`, `run.cc:251`.

Only a core's own C code sets `program_loaded`: NES does it in its library (`cores/nes/app/lib/nes.cc:112/132/174`) through
`CoreCtx`. `CoreCtx` (`ctx.h`) and `desc.h` are not public headers of the SDK (`tools/sdk_api.py headers`). A core built from the
SDK on the hooks path (`core_hooks.h`, `[core] hooks`, as the SDK example and the GameBoy cores) has no way to set it, so a hooks core
that declares `needs_program` is held for ever. The GameBoy session worked around it with a `[mount]` slot that holds and releases
the core itself and jumps to F3; that workaround makes the emulator round count two opens to one close (A40, run 48859746801 red).

Parts:
- **P1** The hold of `needs_program` follows the program slot for a hooks core: a mounted program releases it, an empty slot holds it.
- **P2** NES and every core that sets `program_loaded` itself keep their behaviour.
- **P3** The SDK example / a hooks core with `needs_program` passes the emulator round (`tests/coreapp/emu/core_round.sh`, kind
  "program") without a workaround.

## §2 Scenarios

Every row is a unit of `tests/coreapp/test_needs_program_hooks.cc` (a made-up hooks core: `hooks_lib` set, a `[[media]]` and a `[mount]` slot
"Cartridge", `needs_program`; the slot's three calls are the fixture's, as a library's are), run by `tests/coreapp/run.sh` as `needs_program_hooks`.

| # | Scenario | Proof |
|---|---|---|
| S1 | Start with an empty program slot: the start waits (`BOOT_WAITING_PROGRAM`), `program_loaded` false, the machine is not released, the menu is not closable, its status is the `needs_program` text | unit, boot_start + `MenuCtl::closable()` + status |
| S2 | A program is mounted through an operation of the library (the file action's op: slot filled, `mount_notify`): after the operation `program_loaded` is true, the machine is released exactly once, the menu is closable | unit |
| S3 | "Persist medium mounts" with a stored program: the start mounts it and releases the machine once (BOOT_RUNNING); the slot is read after the restore, before the check | unit, restart on the same files |
| S4 | A config that names a program starts the core running (one reset); a config that leaves the slot empty says "no program: the core waits for one" and does not reset | unit, config load |
| S5 | Eject while running: `program_loaded` false, the machine held again (as the NES's eject holds it), the menu is not closable; mounting a program again releases it | unit |
| S6 | NES and every core that sets `program_loaded` itself (no hooks library): the base does not touch the flag - a non-hooks descriptor with a filled slot and `program_loaded` false stays false | unit + the existing NES units (`media_mounts_engines`, `cores/nes` lane) |
| S7 | A hooks core without `needs_program`: nothing changes (no slot call from the sync) | unit |
| S8 | A hooks core with `needs_program` and several `[mount]` slots, none of them named by a `[[media]]` that takes the program type: no program slot is found, the core is held as before and the console says why | unit |
| S9 | The emulator round (`core_round.sh`, kind "program") of a hooks core with `needs_program`: the start waits and the menu opens (existing round, not changed). Loading a program in the round does not exist in the harness and is not built | existing round, see §4 |

## §3 Decision

- **D1 (Alex, 2026-12-11).** Built for 0.3.2: "Yes, do it."
- **D2 The flag follows the slot, for hooks cores only.** `CoreCtx::program_loaded` stays the one flag all six places read. For a core whose descriptor
  names a hooks library (`CoreDesc::hooks_lib`) and `needs_program`, the base sets it from the program slot: `program_loaded = slot_spec(slot) != 0`.
  A core with compiled-in code (NES, SNES, the desc path) keeps setting it itself and is never overridden. No header of the SDK and no hook changes (checked:
  `tools/sdk_api.py check`).
- **D3 The program slot** is the `[mount]` slot whose name is that of the `[[media]]` entry whose `exts` list holds `program_ext` (names compare as
  `mount_notify` does: no colon, case ignored); a core with exactly one `[mount]` slot and no such `[[media]]` takes slot 0. With more slots and no
  match there is no program slot (S8): held as before, one console line.
- **D4 When it is refreshed** (`program_sync`, `boot.cc`): in `boot_start` after `mounts_restore` and before the wait check (S3); in the config load before
  `waits` is computed (S4); after every operation (`OpRegistry::run`, under the core lock, which is where a file action's mount, an eject and the
  `writeback.poll` pass of `mount_notify` all come in; S2, S5). The `writeback.poll` pass runs only once `started` (`poll_allowed`, `service.cc:7`): a core held since the start (never started) syncs on the next operation, not on the poll. The sync does nothing on a task that does not hold the core lock (an operation a `direct` key row calls on the menu task; `slot_spec` and `init` are "Task: lock"): the next locked operation catches the change. A refresh that changes nothing costs one `slot_spec` call, only for a hooks core with
  `needs_program`.
- **D5 The transitions.** empty -> filled, outside `media_restoring`: `boot_finish` (settings, reset wait, release): the same tail `nes_run` ends with;
  where `boot_start` or the config load is itself running, they release. filled -> empty while the machine is released: the base calls `desc->init` (the hold,
  as `nes_init` in the NES's eject) and `started` stays true, as in the NES today; the menu cannot close and says the `needs_program` text until the next mount.
  The slot's own `slot_eject` may hold too: the hold is idempotent.
- **D6** Reentrancy: the settings that `boot_finish` writes run operations; the sync is guarded and does not start a second time inside itself.

## §4 Deliberately out

- A progress bar (`job`) for a file action such as loading a 16 MiB ROM (GameBoy audit A39): not in T298; decided 2026-12-14 as its own
  spec, T312 (Alex: right after 0.3.3).
- A step "load a program" in `core_round.sh`: the harness has no such step and the task forbids new CI infrastructure; S9 stays the existing wait round.
- A program slot named explicitly in the TOML (a new record key would be a contract change): D3's rule decides; the GameBoy cores have one slot.


## §5 Built, measured, found

Built (2026-12-11), Status IN PROGRESS until the SDK package and a hooks core on the board carry it:
- `coreapp/src/boot.cc` `program_sync` / `program_sync_flag` (D2-D5), declared in `boot.h`; `CoreCtx::after_op` (`ctx.h`, not a public header) is set by
  `boot_start` and called by `OpRegistry::run` after every operation (null context or null pointer: nothing; `test_ops` passes a null context);
  `config_load` calls the flag variant right after its mounts, before any operation can see the change.
- Differs from the first idea: the start (`boot_start`) and the config load use the flag-only variant, because both release the machine themselves; the
  full variant (release on empty -> filled) is the after-operation one. One more detail the code forced: the settings the config load applies run
  operations, so the flag has to be set before them or the first of those operations would start the machine ahead of the config's reset (found by S4).
- Unit `needs_program_hooks` (`tests/coreapp/test_needs_program_hooks.cc`, S1-S8 PASS). The menu's "cannot be closed" is
  `MenuCtl::closable()` = `!(needs_program && !program_loaded)`; the unit asserts a copy of that expression on the flag, it does not build a `MenuCtl` (so a change of `MenuCtl::closable` is not seen by it); the status text of S1 is `desc->needs_program`, which the unit asserts is the record's text.
- Review fixes (2026-12-11): the sync does nothing on a task without the core lock (M2, unit "M2"); the SNES control `pad_cfgkeys` is restored with the current line of `Settings::extra_key` (M3); `api.md` 9.7.14 and `core_hooks.h` say that `slot_mount` neither resets nor releases (M4); the flag is not set during `media_restoring`; a hooks core with no `[mount]` slots gets the S8 console line (unit asserts it).
- Runs (2026-12-11): `needs_program_hooks` 100 checks PASS; `CA_GROUP=snes`: "every negative control failed as it must" (`pad_cfgkeys` fails as it must). The all-cores lane loop and the whole suite are left to the pipeline (Alex).
- `app/sdkpkg/api.md` 9.7.14 documents the rule. `tools/sdk_api.py check` unchanged (no public header touched).

### 2026-12-13, first end-to-end proof (GameBoy session)
- Repository Jondalar/TRX64U-MC-GameBoy, commit `e9888f9`, pinned to `sdk-0.6.3-82e91ea1` (the tree of release 0.3.2), run 49101946464: the emulator round (their A40)
  passes for both cores, "PASS gameboy alone: GBOY identified (Game Boy), waits for a program with its menu open", the same for gba (GBAD). The apps declare
  `needs_program` and `program_ext` in desc.toml and one [mount] slot "Cartridge"; a mount into the empty slot does not start the machine by itself, a replace while
  it runs does (api.md 9.7.14). Open: the board test with a hooks core (start without a module, persist, reset), Alex.
