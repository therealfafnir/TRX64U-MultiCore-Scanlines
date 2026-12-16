#!/usr/bin/env bash
# T174 D2.8: the host application's real flow in ue2emu (S44, docs/specs/S44-multicore-cores.md of the emulator): the host app starts, F3 > USB0 > cores >
# <core>.cor > S starts the core (a DFX core's partial is found by its SHA-256 in the emulator's --cor-dir, a large core by IPROG), the core application
# identifies it and takes the machine, its menu hotkey (or the menu button) opens the menu, F8 > "Return to host menu" brings the host application back.
#
#   tests/hostapp/emu_host.sh <images dir> <out dir>
#
# T239.5 (step 12 of the host menu lane, S6, D18: EMU_OWN_APP=vc20): EMU_OWN_APP=<core> runs the kit's .cor with the app it was packed with (a core lane packed it
# from the core's own app, linked from the SDK); its symbols are <images dir>/<core>.elf and nothing is swapped in. Unset: the shared app (coreapp.app) is swapped
# into the kit's vc20.cor (the old pipeline). A core lane's own step 12 runs the core's app alone, without the host (tests/coreapp/emu/core_round.sh).
# The round host -> core -> menu -> host is the same for every core of the kit (ci/emu_kit.sh --core <core>); what differs is the core's own data, read by
# tools/ue2emu_core.py: a DFX core's partial or a large core's IPROG and boot magic, the ID word and name the core app identifies, the modifier of its menu hotkey
# (with RESTORE; the menu button when the core has no hotkey) and the stand-ins of the ROM files it needs. The host menu's own flows walk vc20.cor and run only
# when the round's core is the VIC-20.
# <images dir>: hostapp_emu.elf (ci/trxapps.sh: the host app built with HOSTAPP_EMU_FLASH) and coreapp.elf. <out dir>: the run's log, flash image and PNGs
# (host-start.png, core-menu.png, host-back.png; the T187 picture flow: host-home, host-f8-list, host-picture-page, host-picture-applied; the T294 first start:
# t294-first, t294-first-esc, t294-second; the T294 walk: t294-walk-1 .. t294-walk-7). The kit (ROMs, flash.bin, the cores' .cor files) is found as ci/lib.sh ue2emu_kit says (ci/emu_kit.sh, tools/ue2emu_kit.sh);
# every flow but the T294 first start and the T294 walk runs its flash.bin as an installed host (installed_flash); the profiles come from this tree;
# the emulator is ci/ue2emu.sh (local binary or the UE2EMU_IMAGE container). Prints PASS/FAIL lines; 
# Exit 0 = PASS, 1 = FAIL, 77 = nothing to run with (no images, kit or emulator: said out loud).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
source "$ROOT/ci/lib.sh"
img="${1:?usage: emu_host.sh <images dir> <out dir>}"; out="${2:?usage: emu_host.sh <images dir> <out dir>}"
UE2EMU="${UE2EMU:-$ROOT/ci/ue2emu.sh}"
skip() { echo "hostapp_emu SKIPPED out loud: $*" >&2; exit 77; }
own="${EMU_OWN_APP:-}"
core="${own:-vc20}"   # the core of the round
if [ -n "$own" ]; then
    [ -f "$img/hostapp_emu.elf" ] && [ -f "$img/$own.elf" ] || skip "no hostapp_emu.elf / $own.elf in $img (the host menu lane and the $own lane build them)"
else
    [ -f "$img/hostapp_emu.elf" ] && [ -f "$img/coreapp.elf" ] && [ -f "$img/coreapp.app" ] || skip "no hostapp_emu.elf / coreapp.elf / coreapp.app in $img (ci/trxapps.sh builds them)"
fi
kit="$(ue2emu_kit)" || skip "no emulator kit (UE2EMU_KIT, tools/ue2emu_kit.sh)"
[ -f "$kit/cors/$core.cor" ] || skip "kit $kit has no cors/$core.cor"
# the profiles come from this tree (cores/<core>/app/ue2emu.toml through tools/ue2emu_core.py), never from the kit: a kit made earlier may hold an older one
kprof="$(mktemp -d)"; trap 'rm -rf "$kprof"' EXIT
for c in "$core" vc20; do
    [ -f "$kit/cors/$c.cor" ] || continue
    python3 -I "$ROOT/tools/ue2emu_core.py" profile "$c" "$kit/cors/$c.cor" "$kprof" > /dev/null || { echo "FAIL host->$core->menu->host: no profile of $c"; exit 1; }
done
# kind, cname, prof, ident, hold, magic, start_ms (tools/ue2emu_core.py facts)
facts="$(python3 -I "$ROOT/tools/ue2emu_core.py" facts "$core" "$kit/cors/$core.cor" "$kprof")" || { echo "FAIL host->$core->menu->host: no facts of the round"; exit 1; }
eval "$facts"
"$UE2EMU" run --help >/dev/null 2>&1 || skip "no emulator ($UE2EMU)"
mkdir -p "$out"; out="$(cd "$out" && pwd -P)"; img="$(cd "$img" && pwd -P)"
# T221: the images of a dev build carry no version (no git in the build container); the package stamps them (ci/package.sh), so the flows run on stamped copies, the pictures show real strings
mkdir -p "$out/img"; cp "$img/hostapp_emu.elf" "$out/img/"
if [ -n "$own" ]; then cp "$img/$own.elf" "$out/img/"; [ ! -f "$img/$own.app" ] || cp "$img/$own.app" "$out/img/"; else cp "$img/coreapp.elf" "$img/coreapp.app" "$out/img/"; fi
for fld in "TRXVSTAMP hostapp" "TRXHSTAMP host" "TRXBSTAMP bundle"; do
    python3 -I "$ROOT/tools/stamp_version.py" stamp "$out/img/hostapp_emu.elf" --marker "${fld% *}" --version "$("$ROOT/ci/version.sh" "${fld#* }")" >/dev/null || skip "cannot stamp ${fld% *} into hostapp_emu.elf"
done
[ -n "$own" ] || python3 -I "$ROOT/tools/stamp_version.py" stamp "$out/img/coreapp.elf" "$out/img/coreapp.app" --version "$("$ROOT/ci/version.sh" coreapp)" >/dev/null || skip "cannot stamp coreapp"
img="$out/img"
# the core file under test and the ELF the emulator reads its symbols from (EMU_OWN_APP above)
cor_under_test() {   # cor_under_test OUT.cor
    if [ -n "$own" ] && [ -f "$img/$own.app" ]; then python3 "$ROOT/tools/cor_pack.py" replace-app "$kit/cors/$core.cor" --app "$img/$own.app" -o "$1" > /dev/null   # the core's app of this tree in the kit's .cor (tools/dev.sh emu: a cached kit .cor holds an older base)
    elif [ -n "$own" ]; then cp "$kit/cors/$core.cor" "$1"; else python3 "$ROOT/tools/cor_pack.py" replace-app "$kit/cors/vc20.cor" --app "$img/coreapp.app" -o "$1" > /dev/null; fi
}
elf_under_test() {   # elf_under_test PROFILE_DIR: the app's ELF under the name the profile reads
    if [ -n "$own" ]; then cp "$img/$own.elf" "$1/coreapp.elf"; else cp "$img/coreapp.elf" "$1/"; fi
}
# T294 D20: the flows run an installed host. The kit's flash is a new installation (no /Flash/trx/host.cfg): its first start writes [Setup] Wizard=new and opens
# the setup wizard over the menu, and the wizard takes every key a flow sends. installed_flash copies the kit's flash and puts into it the host.cfg an installed host
# keeps after its first start: the section [Setup] with Wizard=none, as hostcfg_save writes it (tests/updater/fatwrite.py, into the volume the firmware mounts on
# this machine; an erased one is formatted first, as the firmware does at boot). With the file there, the other stores read their defaults instead of the take-over
# from the flash page; no flow checks one of their values (the take-over from the erased flash of ci/emu_kit.sh gave the defaults too). Only the flows "T294 first
# start" and "T294 walk" run the kit's flash as it is. T299 D15.1: [Setup] also holds Version, the version of the host application that ran last; the
# host plays the update flow once when it differs from its own (none counts), so the file names the version stamped into hostapp_emu.elf above.
installed_flash() {   # installed_flash OUT.bin
    cp "$kit/flash.bin" "$1" && python3 -I "$ROOT/tests/updater/fatwrite.py" section "$1" trx/host.cfg Setup Wizard=none "Version=$("$ROOT/ci/version.sh" hostapp)" > /dev/null
}
FAIL=0

# nav: the start picture, F3, USB0, into cores (the list is .., <core>/, <core>.cor), the .cor, S = start; back: the hotkey's modifier with RESTORE (or the menu button), F8 System (first focus Restart core), one down to Return to host menu (T187 D8)
nav() { printf 'wait 15000\npng %s/host-start.png\nkey space\nwait 800\nkey f3\nwait 1500\nkey down\nwait 500\nkey down\nwait 500\nkey return\nwait 2000\n' "$out"
        printf 'key down\nwait 500\nkey return\nwait 2000\nkey down\nwait 500\nkey down\nwait 500\nkey s\nwait %s\n' "$start_ms"; }
back() { if [ -n "$hold" ]; then printf 'hold %s\nwait 300\nrestore\nwait 300\nrelease %s\n' "$hold" "$hold"; else printf 'rocker up\n'; fi   # rocker: the menu button (run.cc)
         printf 'wait 2000\npng %s/core-menu.png\nkey f8\nwait 1500\n' "$out"
         for ((i = 0; i < 1; i++)); do printf 'key down\nwait 300\n'; done
         printf 'key return\nwait 30000\npng %s/host-back.png\nquit\n' "$out"; }

run_flow() {   # run_flow NAME WITH_COR(1|0): the whole flow; the log is $out/NAME.log
    local name=$1 with=$2 w="$out/work-$1"
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores/$core/roms"
    # the kit's .cor carries the core application it was packed with; the flow must run the image under test, whose ELF gives the symbols
    # (C64U_emu, 2026-11-08: the kit's app ran with this build's ELF, so the fault hook fired on a wrong address - a false vAssertCalled halt)
    if [ "$with" = 1 ]; then
        cor_under_test "$w/cors/$core.cor" || return 1
        cp "$w/cors/$core.cor" "$w/stick/cores/"
    fi
    cp "$kprof/$prof" "$w/profiles/"; elf_under_test "$w/profiles"
    # zero-filled stand-ins (no ROM goes into a kit): the core application finds its ROM files, releases the machine and its hotkey opens the menu
    python3 -I "$ROOT/tools/ue2emu_core.py" roms "$core" "$w/stick/cores/$core/roms" > /dev/null || return 1
    { nav; back; } > "$w/flow.ctl"
    installed_flash "$out/$name-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 420 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/$name-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max --script "$w/flow.ctl" \
        --max-seconds 380 > "$out/$name.log" 2>&1 )
    local rc=$?
    rm -rf "$w" "$out/$name-flash.bin"
    return $rc
}
check_flow() {   # check_flow NAME: 0 when the flow ran through; prints the first missing step. The icap lines are not anchored: the firmware's UART text is written in pieces and can sit in front of an emulator line on the same log line
    local l="$out/$1.log"
    if [ "$kind" = dfx ]; then
        grep -aqF "icap: the partial of \"$cname\"" "$l" || { echo "the partial of $cname was not found"; return 1; }
    else   # a large core: IPROG to its bitstream in the flash, its application started by the boot magic at the image's entry
        grep -a 'icap: IPROG WBSTAR 0x' "$l" | grep -aF "the large core \"$cname\"" | grep -aqF "boot magic: $magic" \
            || { echo "no IPROG into the large core $cname"; return 1; }
    fi
    grep -aqF "phase core identified: [core] $ident, cor /USB0/cores/$core.cor" "$l" || { echo "the core application did not identify ${ident%% *}"; return 1; }
    grep -aq 'icap: IPROG WBSTAR 0: the host bitstream, .* the menu marker set' "$l" || { echo "no IPROG back to the host bitstream"; return 1; }
    grep -aq 'direct boot: decision .*marker 1' "$l" || { echo "the host application did not take the menu marker"; return 1; }
    return 0
}

run_flow flow 1; rc=$?
if [ "$kind" = dfx ]; then how="partial found"; else how="IPROG into the large core"; fi
if [ $rc -ne 0 ]; then echo "FAIL host->$core->menu->host: the emulator exited $rc (see $out/flow.log)"; FAIL=1
elif why="$(check_flow flow)"; then echo "PASS host->$core->menu->host: $how, ${ident%% *} identified, back on the host with the menu marker (PNGs in $out)"
else echo "FAIL host->$core->menu->host: $why (see $out/flow.log)"; FAIL=1; fi
# the CI container and its /tmp go away with the job: a failed flow shows the end of its log here (runs 2119/2150 failed without it)
[ "${FAIL:-0}" = 1 ] && [ -f "$out/flow.log" ] && { echo "--- last 60 lines of $out/flow.log"; tail -n 60 "$out/flow.log" | cut -c1-200; echo "---"; }
if [ "$core" != vc20 ]; then
    echo "SKIPPED out loud: the host menu's flows (T187 picture, T221 versions, T198 configs, T223 32 entries, T211 page keys, T294 first start, T294 walk) walk vc20.cor or need no core; the host menu lane runs them"
    [ $FAIL = 0 ] && echo "tests/hostapp/emu_host: the round of $core passed" || { echo "tests/hostapp/emu_host: FAILED"; exit 1; }
    exit 0
fi

# T187: the Picture flow of the host (own run, no core): boot menu (two-line rows of 36 px, one entry added from the stick with A), F8 settings list with the Picture row, the V key opens the Picture page,
# RETURN on a mode applies it. The emulator has no mode request register (hv_gateware() is false: "the old firmware path"), so the 8 s question and the
# revert do not exist here: the render bench (tests/hostapp/render, picnote_*.png) is their proof.
pic_flow() { printf 'wait 15000\nkey space\nwait 800\nkey f3\nwait 1500\nkey down\nwait 500\nkey down\nwait 500\nkey return\nwait 2000\n'
             printf 'key down\nwait 500\nkey return\nwait 2000\nkey down\nwait 500\nkey down\nwait 6000\nkey a\nwait 8000\nkey f1\nwait 2000\npng %s/host-home.png\nkey f8\nwait 1500\npng %s/host-f8-list.png\nkey v\nwait 1500\npng %s/host-picture-page.png\n' "$out" "$out" "$out"
             printf 'key down\nwait 300\nkey return\nwait 4000\npng %s/host-picture-applied.png\nquit\n' "$out"; }
run_pic() {
    local w="$out/work-pic"
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores"
    cp "$kit/cors/vc20.cor" "$w/stick/cores/"   # the entry the home screen shows: A on the .cor in the browser adds it to the boot menu
    pic_flow > "$w/flow.ctl"
    installed_flash "$out/pic-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 300 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/pic-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max ${EMU_SCREEN:+--screen $EMU_SCREEN} --script "$w/flow.ctl" \
        --max-seconds 280 > "$out/pic.log" 2>&1 )
    local rc=$?
    rm -rf "$w" "$out/pic-flash.bin"
    return $rc
}
run_pic; rc=$?
shots="host-home host-f8-list host-picture-page host-picture-applied"
if [ $rc -ne 0 ]; then echo "FAIL host picture flow: the emulator exited $rc (see $out/pic.log)"; FAIL=1
else
    bad=""
    for n in $shots; do [ -s "$out/$n.png" ] && [ "$(wc -c < "$out/$n.png")" -gt 5000 ] || bad="$bad $n(missing)"; done
    # each step must change the screen: the list is not the home, the page is not the list, the applied picture is not the page
    prev=""; for n in $shots; do [ -z "$prev" ] || ! cmp -s "$out/$prev.png" "$out/$n.png" || bad="$bad $n(same as $prev)"; prev=$n; done
    if [ -z "$bad" ]; then echo "PASS host picture flow: home, F8 list, Picture page, applied mode - four different screens (PNGs in $out)"
    else echo "FAIL host picture flow:$bad (see $out/pic.log)"; FAIL=1; fi
fi

# ---- T198 S2/S3/S4/S6/D15: the config overlay through the real host application ------------------------------------------------------------------
# The stick has two copies of the VIC-20 bundle: vc20.cor with 3 configs (Alpha, Bravo, Charlie) in cores/vc20/configs/ and vc20x.cor with 10 (Config 01..10).
# The walk: F3 on vc20.cor RIGHT (overlay, PNG), A adds both cores to the boot menu, F1 (the "N configs" badges, PNG), RIGHT (3 configs, PNG), D on Bravo
# (default), F5 (the badges and the Default config row, PNG), the 10-config overlay scrolled to its last row (PNG), then RETURN on Charlie in the vc20
# overlay starts the core with that config: the core application's console line "[core] config Charlie: <path>" is the proof the hand-over page carried the name.
cfg_nav() {
    local P="$out/cfg"
    printf 'wait 15000\nkey space\nwait 800\nkey f3\nwait 1500\nkey down\nwait 500\nkey down\nwait 500\nkey return\nwait 2000\n'
    printf 'key down\nwait 500\nkey return\nwait 2000\nkey down\nwait 400\nkey down\nwait 400\nkey down\nwait 400\n'
    printf 'key right\nwait 1500\npng %s-browse-overlay.png\nkey left\nwait 800\n' "$P"
    printf 'key a\nwait 12000\nkey down\nwait 800\nkey a\nwait 12000\n'                 # the bundle check (SHA-256) takes its time, as on the board
    printf 'key f1\nwait 2000\npng %s-menu-badges.png\nkey right\nwait 1500\npng %s-overlay-3.png\n' "$P" "$P"
    printf 'key down\nwait 400\nkey down\nwait 400\nkey a\nwait 1000\npng %s-overlay-3-default.png\nkey left\nwait 800\n' "$P"
    printf 'key f5\nwait 1500\npng %s-edit-badges.png\nkey f1\nwait 1500\n' "$P"
    printf 'key down\nwait 800\nkey right\nwait 1500\npng %s-overlay-10-first.png\n' "$P"
    for ((i = 0; i < 11; i++)); do printf 'key down\nwait 300\n'; done
    printf 'png %s-overlay-10-last.png\nkey left\nwait 800\nkey up\nwait 800\n' "$P"
    printf 'key right\nwait 1500\nkey down\nwait 400\nkey return\nwait %s\nquit\n' "$start_ms"    # Bravo is the default and the cursor's start; DOWN = Charlie; a large core starts by IPROG (start_ms, ue2emu_core.py facts)
}
run_cfg_flow() {
    local w="$out/work-cfg"
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores"
    cor_under_test "$w/cors/vc20.cor" || return 1
    cp "$w/cors/vc20.cor" "$w/stick/cores/"; cp "$w/cors/vc20.cor" "$w/stick/cores/vc20x.cor"
    cp "$kprof/vc20.toml" "$w/profiles/"; elf_under_test "$w/profiles"
    local d n
    for d in vc20 vc20x; do
        mkdir -p "$w/stick/cores/$d/roms" "$w/stick/cores/$d/configs"
        head -c 8192 /dev/zero > "$w/stick/cores/$d/roms/basic.bin"; head -c 8192 /dev/zero > "$w/stick/cores/$d/roms/kernal.bin"; head -c 4096 /dev/zero > "$w/stick/cores/$d/roms/char.bin"
    done
    for n in Alpha Bravo Charlie; do printf '# T198 emulator flow\n' > "$w/stick/cores/vc20/configs/$n.cfg"; done
    for n in 01 02 03 04 05 06 07 08 09 10; do printf '# T198 emulator flow\n' > "$w/stick/cores/vc20x/configs/Config $n.cfg"; done
    cfg_nav > "$w/flow.ctl"
    installed_flash "$out/cfg-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 420 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/cfg-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max --script "$w/flow.ctl" \
        --max-seconds 380 > "$out/cfg.log" 2>&1 )
    local rc=$?
    rm -rf "$w" "$out/cfg-flash.bin"
    return $rc
}
# T221: where a version is shown on the host: the boot menu list (a small and a large core, both with their SemVer), the chips (host, app), and the update ask of a
# .txu (its bundle version, and the warning when it is older than the running bundle). The stick carries vc20.cor, a large amiga1200.cor and an app-only .txu of
# an older bundle (0.1.0); A on each .cor adds it, F1 shows the list, the .txu opens the ask (nothing is written: the flow quits at the question).
semver_flow() { printf 'wait 2000\npng %s/semver-splash1.png\nwait 3000\npng %s/semver-splash2.png\nwait 10000\n' "$out" "$out"; printf 'key space\nwait 800\nkey f3\nwait 1500\nkey down\nwait 500\nkey down\nwait 500\nkey return\nwait 2000\n'
                printf 'key down\nwait 500\nkey return\nwait 2000\nkey down\nwait 500\nkey a\nwait 12000\nkey down\nwait 500\nkey down\nwait 500\nkey a\nwait 3000\npng %s/semver-dbg.png\nwait 12000\n' "$out"   # the bundle check (SHA-256) takes its time
                printf 'key f1\nwait 2000\npng %s/semver-list.png\n' "$out"
                printf 'key f3\nwait 2000\nkey up\nwait 800\npng %s/semver-update-sel.png\nkey u\nwait 8000\npng %s/semver-update.png\nquit\n' "$out" "$out"; }
run_semver() {
    local w="$out/work-semver"
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores"
    cp "$kit/cors/vc20.cor" "$w/stick/cores/"
    python3 -I - "$ROOT/tools" "$w/stick/cores" <<'PY' || return 1
import struct, sys
sys.path.insert(0, sys.argv[1])
import cor_pack as C, test_cor_pack as TC, txu_pack as X
d = sys.argv[2]
open(d + "/amiga1200.cor", "wb").write(C.pack_large("amiga1200", "Amiga 1200 (AGA)", "0.3.0-dev+85acf2b0", TC.full_bit(frames=2000), b"\x13" * 4096))
app = b"\x5a" * 4096
open(d + "/update_old.txu", "wb").write(X.pack(app=struct.pack("<III", 0x30000, len(app), 0x30000) + app, version="0.1.0-dev+0123abcd", commit="0123abcd0123abc"))
PY
    semver_flow > "$w/flow.ctl"
    installed_flash "$out/semver-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 300 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/semver-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max ${EMU_SCREEN:+--screen $EMU_SCREEN} --script "$w/flow.ctl" \
        --max-seconds 280 > "$out/semver.log" 2>&1 )
    local rc=$?
    rm -rf "$w" "$out/semver-flash.bin"
    return $rc
}
run_semver; rc=$?
if [ $rc -ne 0 ]; then echo "FAIL T221 version flow: the emulator exited $rc (see $out/semver.log)"; FAIL=1
elif [ ! -s "$out/semver-list.png" ] || [ ! -s "$out/semver-update.png" ] || cmp -s "$out/semver-list.png" "$out/semver-update.png"; then
    echo "FAIL T221 version flow: the list and the update ask are not two different pictures"; FAIL=1
else echo "PASS T221 version flow: list with small and large core versions, update ask (PNGs $out/semver-*.png)"; fi

run_cfg_flow; rc=$?
if [ $rc -ne 0 ]; then echo "FAIL T198 config overlay flow: the emulator exited $rc (see $out/cfg.log)"; FAIL=1
elif ! grep -aq '^\[core\] config Charlie: /USB0/cores/vc20/configs/Charlie.cfg' "$out/cfg.log"; then
    echo "FAIL T198 config overlay flow: the core did not start with the config Charlie (no '[core] config Charlie:' line, see $out/cfg.log)"; FAIL=1
else echo "PASS T198 config overlay flow: overlay, badges, default, 10-config scroll, start with Charlie (PNGs $out/cfg-*.png)"; fi

# ---- T223: 32 boot entries, the visible rows read, the full menu's message -----------------------------------------------------------------------
# The stick has 33 copies of the VIC-20 bundle (cores/c01.cor .. c33.cor). The walk adds them one by one with A (the browser's own add, no seeded boot.cfg): the 33rd is
# refused with the message "Menu full (32/32): remove one in F5 first." (PNG), then the boot menu at its top, scrolled, on its last page, and the editor on the last page.
m32_nav() {
    local P="$out/t223" i
    printf 'wait 15000\nkey space\nwait 800\nkey f3\nwait 1500\nkey down\nwait 500\nkey down\nwait 500\nkey return\nwait 2000\n'
    printf 'key down\nwait 500\nkey return\nwait 2000\nkey down\nwait 500\n'
    for ((i = 1; i <= 33; i++)); do printf 'key a\nwait 14000\n'; [ $i = 32 ] && printf 'png %s-added-32.png\n' "$P"; printf 'key down\nwait 300\n'; done
    printf 'wait 4000\npng %s-full-message.png\nkey f1\nwait 4000\npng %s-menu-top.png\n' "$P" "$P"
    for ((i = 0; i < 14; i++)); do printf 'key down\nwait 300\n'; done
    printf 'wait 3000\npng %s-menu-scrolled.png\n' "$P"
    for ((i = 0; i < 17; i++)); do printf 'key down\nwait 300\n'; done
    printf 'wait 6000\npng %s-menu-last.png\nkey f5\nwait 2500\npng %s-editor-last.png\nquit\n' "$P" "$P"
}
run_m32_flow() {
    local w="$out/work-m32" i
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores"
    for ((i = 1; i <= 33; i++)); do cp "$kit/cors/vc20.cor" "$w/stick/cores/$(printf 'c%02d' $i).cor"; done
    m32_nav > "$w/flow.ctl"
    installed_flash "$out/m32-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 1700 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/m32-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max --script "$w/flow.ctl" \
        --max-seconds 1600 > "$out/m32.log" 2>&1 )
    local rc=$?
    python3 -I - "$out/m32-flash.bin" "$ROOT/tests/updater" > "$out/m32-boot.cfg" <<'PY'
import sys
sys.path.insert(0, sys.argv[2])
from fatread import Fat
from fatread import flash_volume
_, f = flash_volume(open(sys.argv[1], "rb").read())
e = f.find("boot.cfg")
sys.stdout.write(f.read(e).decode() if e else "NO BOOT.CFG\n")
PY
    rm -rf "$w" "$out/m32-flash.bin"
    return $rc
}
run_m32_flow; rc=$?
n32=$(grep -c '^core=' "$out/m32-boot.cfg" 2>/dev/null || echo 0)
if [ $rc -ne 0 ]; then echo "FAIL T223 32 entries: the emulator exited $rc (see $out/m32.log)"; FAIL=1
elif [ "$n32" != 32 ]; then echo "FAIL T223 32 entries: boot.cfg holds $n32 core= lines, not 32 (the 33rd must be refused, see $out/m32.log)"; FAIL=1
else echo "PASS T223 32 entries: 32 added, the 33rd refused (boot.cfg 32 lines; PNGs $out/t223-*.png)"; fi

# ---- T211 D2 (Alex 11-15, S3 = a): the real Page Up / Page Down page a host list like + / -. The stick has a folder of 80 files: the browser shows its top, Page Down (T223 D7 paging keeps the selection on its window row, so Page Up lands on the top window with the selection two rows down; two UP bring it to the first row, then the panel equals the top)
# moves a page (a different panel), Page Up brings the top back (same panel; only the host panel is compared, the emulated machine behind it blinks).
page_nav() { printf 'wait 15000\nkey space\nwait 800\nkey f3\nwait 1500\nkey down\nwait 500\nkey down\nwait 500\nkey return\nwait 2000\nkey down\nwait 500\nkey return\nwait 3000\n'
             printf 'png %s/browse-top.png\nusbkey pagedown\nwait 1500\npng %s/browse-pagedown.png\nusbkey pageup\nwait 1500\nusbkey up\nwait 400\nusbkey up\nwait 800\npng %s/browse-pageup.png\n' "$out" "$out" "$out"
             printf 'usbkey pagedown\nwait 800\nusbkey pagedown\nwait 1500\npng %s/browse-pagedown2.png\nusbkey f1\nwait 1500\npng %s/browse-f1.png\nquit\n' "$out" "$out"; }
run_page() {
    local w="$out/work-page" n
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/many"
    for n in $(seq -w 1 80); do printf 'x\n' > "$w/stick/many/file$n.txt"; done
    page_nav > "$w/flow.ctl"
    installed_flash "$out/page-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 300 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/page-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --usb-keyboard --headless --speed max --script "$w/flow.ctl" \
        --max-seconds 280 > "$out/page.log" 2>&1 )
    local rc=$?
    rm -rf "$w" "$out/page-flash.bin"
    return $rc
}
same() { python3 "$HERE/png_panel_same.py" "$out/$1.png" "$out/$2.png"; }
run_page; rc=$?
if [ $rc -ne 0 ]; then echo "FAIL T211 page keys: the emulator exited $rc (see $out/page.log)"; FAIL=1
else
    bad=""
    for n in browse-top browse-pagedown browse-pageup browse-pagedown2 browse-f1; do [ -s "$out/$n.png" ] || bad="$bad $n(missing)"; done
    [ -z "$bad" ] && same browse-top browse-pagedown && bad="$bad Page Down did not page"
    [ -z "$bad" ] && ! same browse-top browse-pageup && bad="$bad Page Up did not bring the top back"
    [ -z "$bad" ] && same browse-pagedown browse-pagedown2 && bad="$bad the second Page Down did not move"
    [ -z "$bad" ] && same browse-pagedown2 browse-f1 && bad="$bad F1 (control) did not change the screen"
    if [ -z "$bad" ]; then echo "PASS T211 page keys: Page Down pages the browser list, Page Up goes back, F1 still navigates (PNGs in $out)"
    else echo "FAIL T211 page keys:$bad (see $out/page.log)"; FAIL=1; fi
fi

# ---- T211 D3 (core app follows D1/D2): inside the started core, F keys navigate the core menu and the real Page Up / Page Down page its F3 browser list like +/-.
# The core menu opens with CTRL+RESTORE; the stick has a folder of 80 files. Panels are compared in the core menu's own area (the left 960 x 540 stays the menu).
core_page_nav() { nav
    printf 'hold ctrl\nwait 300\nrestore\nwait 300\nrelease ctrl\nwait 2500\nkey f1\nwait 1500\npng %s/core-f1.png\nkey f3\nwait 1500\npng %s/core-f3.png\n' "$out" "$out"
    printf 'key down\nwait 600\nkey down\nwait 600\nkey return\nwait 2500\nkey down\nwait 600\nkey down\nwait 600\nkey return\nwait 3000\npng %s/core-browse-top.png\n' "$out"
    printf 'usbkey pagedown\nwait 1500\npng %s/core-browse-pagedown.png\nusbkey pageup\nwait 1500\nusbkey up\nwait 400\nusbkey up\nwait 800\npng %s/core-browse-pageup.png\n' "$out" "$out"
    printf 'usbkey pagedown\nwait 800\nusbkey pagedown\nwait 1500\npng %s/core-browse-pagedown2.png\nusbkey f1\nwait 1500\npng %s/core-browse-f1.png\nquit\n' "$out" "$out"; }
run_core_page() {
    local w="$out/work-cpage" n
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores/vc20/roms" "$w/stick/many"
    cor_under_test "$w/cors/vc20.cor" || return 1
    cp "$w/cors/vc20.cor" "$w/stick/cores/"; cp "$kprof/vc20.toml" "$w/profiles/"; elf_under_test "$w/profiles"
    head -c 8192 /dev/zero > "$w/stick/cores/vc20/roms/basic.bin"; head -c 8192 /dev/zero > "$w/stick/cores/vc20/roms/kernal.bin"; head -c 4096 /dev/zero > "$w/stick/cores/vc20/roms/char.bin"
    for n in $(seq -w 1 80); do printf 'x\n' > "$w/stick/many/file$n.txt"; done
    core_page_nav > "$w/flow.ctl"
    installed_flash "$out/cpage-flash.bin" || return 1
    ( cd "$w" && nice -n 15 timeout 420 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/cpage-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --usb-keyboard --headless --speed max --script "$w/flow.ctl" \
        --max-seconds 380 > "$out/cpage.log" 2>&1 )
    local rc=$?
    rm -rf "$w" "$out/cpage-flash.bin"
    return $rc
}
run_core_page; rc=$?
if [ $rc -ne 0 ]; then echo "FAIL T211 core page keys: the emulator exited $rc (see $out/cpage.log)"; FAIL=1
else
    bad=""
    for n in core-f1 core-f3 core-browse-top core-browse-pagedown core-browse-pageup core-browse-pagedown2 core-browse-f1; do [ -s "$out/$n.png" ] || bad="$bad $n(missing)"; done
    [ -z "$bad" ] && same core-f1 core-f3 && bad="$bad F3 did not change the core menu"
    [ -z "$bad" ] && same core-browse-top core-browse-pagedown && bad="$bad Page Down did not page"
    [ -z "$bad" ] && ! same core-browse-top core-browse-pageup && bad="$bad Page Up did not bring the top back"
    [ -z "$bad" ] && same core-browse-pagedown core-browse-pagedown2 && bad="$bad the second Page Down did not move"
    [ -z "$bad" ] && same core-browse-pagedown2 core-browse-f1 && bad="$bad F1 (control) did not change the screen"
    if [ -z "$bad" ]; then echo "PASS T211 core page keys: F3 navigates, Page Down pages the core browser list, Page Up goes back, F1 navigates (PNGs in $out)"
    else echo "FAIL T211 core page keys:$bad (see $out/cpage.log)"; FAIL=1; fi
fi

# ---- T294 D20 (S20): the first start of a new installation --------------------------------------------------------------------------------------------
# The first run starts from the kit's flash as it is (no /Flash/trx/host.cfg: a new installation): page 1 of the setup wizard is over the boot menu (PNG), RUN/STOP
# (the wizard's ESC) ends it ("[host] setup: ended" is the wizard's console line) and the boot menu shows (PNG). The flash after it holds host.cfg with [Setup]
# Wizard=none (read back with tests/updater/fatread.py from the volume the firmware mounts). The second run starts from that flash: the host reads [Setup] from the
# file, no wizard (PNG; its RUN/STOP finds no wizard to end), and host.cfg still says Wizard=none.
t294_first_nav() { printf 'wait 15000\npng %s/t294-first.png\nkey runstop\nwait 1500\npng %s/t294-first-esc.png\nquit\n' "$out" "$out"; }
t294_second_nav() { printf 'wait 15000\npng %s/t294-second.png\nkey runstop\nwait 1500\nquit\n' "$out"; }
run_t294() {   # run_t294 NAME NAV: one run of the host on $out/t294-flash.bin (the next run starts from what it wrote); the log is $out/NAME.log
    local w="$out/work-$1"
    rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick"
    "$2" > "$w/flow.ctl"
    ( cd "$w" && nice -n 15 timeout 300 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
        --roms "$kit/roms" --flash "$out/t294-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max ${EMU_SCREEN:+--screen $EMU_SCREEN} --script "$w/flow.ctl" \
        --max-seconds 280 > "$out/$1.log" 2>&1 )
    local rc=$?
    rm -rf "$w"
    return $rc
}
t294_mark() {   # t294_mark: [Setup] Wizard of the host.cfg in $out/t294-flash.bin, or "no /flash volume" / "no host.cfg" / "no Wizard item"
    python3 -I - "$out/t294-flash.bin" "$ROOT/tests/updater" <<'PY'
import sys
sys.path.insert(0, sys.argv[2])
from fatread import mounted_volume
try:
    _, f = mounted_volume(open(sys.argv[1], "rb").read())
except ValueError:
    print("no /flash volume")
    sys.exit(0)
e = f.find("trx/host.cfg")
sec, val = None, "no Wizard item" if e else "no host.cfg"
for line in (f.read(e).decode("latin1").splitlines() if e else []):
    if line.startswith("["):
        sec = line.rstrip("\r ")[1:-1].lower()
    elif sec == "setup" and line.split("=", 1)[0].lower() == "wizard":
        val = line.split("=", 1)[1]
print(val)
PY
}
cp "$kit/flash.bin" "$out/t294-flash.bin"
run_t294 t294-first t294_first_nav; rc=$?
bad=""
if [ $rc -ne 0 ]; then bad=" the first run: the emulator exited $rc (see $out/t294-first.log)"
else
    grep -aqF "host.cfg: 'Setup' is not in the file, the file is new" "$out/t294-first.log" || bad="$bad the kit's flash is no new installation (host.cfg there)"
    grep -aqF '[host] setup: ended' "$out/t294-first.log" || bad="$bad RUN/STOP ended no wizard at the first start"
    for n in t294-first t294-first-esc; do [ -s "$out/$n.png" ] || bad="$bad $n(missing)"; done
    [ -z "$bad" ] && same t294-first t294-first-esc && bad="$bad RUN/STOP did not change the screen"
    m="$(t294_mark)"; [ "$m" = none ] || bad="$bad host.cfg after the first start: Wizard '$m', not none"
fi
if [ -z "$bad" ]; then
    run_t294 t294-second t294_second_nav; rc=$?
    if [ $rc -ne 0 ]; then bad=" the second run: the emulator exited $rc (see $out/t294-second.log)"
    else
        grep -aqF "host.cfg: 'Setup' read from the file" "$out/t294-second.log" || bad="$bad the second start did not read [Setup] from host.cfg"
        ! grep -aqF '[host] setup: ended' "$out/t294-second.log" || bad="$bad the wizard was open at the second start"
        [ -s "$out/t294-second.png" ] || bad="$bad t294-second(missing)"
        [ -z "$bad" ] && same t294-first t294-second && bad="$bad the second start shows page 1 of the wizard"
        m="$(t294_mark)"; [ "$m" = none ] || bad="$bad host.cfg after the second start: Wizard '$m', not none"
    fi
fi
rm -f "$out/t294-flash.bin"
if [ -z "$bad" ]; then echo "PASS T294 first start: the wizard's page 1 at the first start of a new installation, RUN/STOP ends it, host.cfg says Wizard=none, no wizard at the second start (PNGs $out/t294-first*.png, $out/t294-second.png)"
else echo "FAIL T294 first start:$bad"; FAIL=1; fi

# ---- T294 board test 2026-12-12: every page of the wizard on the real image ----------------------------------------------------------------------------------
# The board showed the rows of page 5 (Boot menu and configs) as garbage, the same bytes in every row, and the panel redrawn without end; the menu simulator
# (native) never did. A new installation (the kit's flash) with 24 cores on the stick (copies of the kit's .cor, as a card full of cores): page 1, then RETURN
# page by page to the Done page, a picture of each (t294-walk-1 .. t294-walk-7). The rows are text a person reads: the pictures are the evidence.
t294_walk_nav() { printf 'wait 15000\npng %s/t294-walk-1.png\n' "$out"; for i in 2 3 4 5 6 7; do printf 'key return\nwait 4000\npng %s/t294-walk-%s.png\n' "$out" "$i"; done; printf 'quit\n'; }
w="$out/work-t294-walk"; rm -rf "$w"; mkdir -p "$w/cors" "$w/profiles" "$w/stick/cores"
for i in $(seq -w 1 24); do cp "$kit/cors/$core.cor" "$w/stick/cores/${core}_$i.cor"; done   # copies, not links: the kit is cached and the walk makes folders
cp "$kit/flash.bin" "$out/t294-flash.bin"
t294_walk_nav > "$w/flow.ctl"
( cd "$w" && nice -n 15 timeout 300 "$UE2EMU" run --board c64u --caps 24E40226 --trx-io=on --icap --cor-dir "$w/cors" --core-dir "$w/profiles" --firmware "$img/hostapp_emu.elf" \
    --roms "$kit/roms" --flash "$out/t294-flash.bin" --usb-dir "$w/stick" --usb-dir-work "$w/usbwork" --headless --speed max ${EMU_SCREEN:+--screen $EMU_SCREEN} --script "$w/flow.ctl" \
    --max-seconds 280 > "$out/t294-walk.log" 2>&1 ); rc=$?
rm -rf "$w" "$out/t294-flash.bin"
bad=""
[ $rc -eq 0 ] || bad=" the emulator exited $rc (see $out/t294-walk.log)"
for i in 1 2 3 4 5 6 7; do [ -s "$out/t294-walk-$i.png" ] || bad="$bad t294-walk-$i(missing)"; done
[ -z "$bad" ] && same t294-walk-1 t294-walk-2 && bad="$bad RETURN on page 1 did not change the page"
if [ -z "$bad" ]; then echo "PASS T294 walk: every page of the wizard pictured (PNGs $out/t294-walk-*.png; the rows are read off the pictures)"
else echo "FAIL T294 walk:$bad"; FAIL=1; fi

[ $FAIL = 0 ] && echo "tests/hostapp/emu_host: all scenarios passed" || { echo "tests/hostapp/emu_host: FAILED"; exit 1; }
