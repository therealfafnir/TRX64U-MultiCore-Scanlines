#!/usr/bin/env bash
# T239.6 D17: the behaviour A/B of the HOST app in ue2emu. The same scripted sequence runs on two host images, BEFORE (the golden: integration f705946fd)
# and AFTER (the host rebuilt from the SDK's building blocks); every step of both is recorded and the two records are compared. Any difference: exit 1, and
# the first one is named (scenario, step, the line or the frame).
#
#   tests/hostapp/ab_emu.sh --before IMAGES_DIR --after IMAGES_DIR [--out DIR] [--only SCENARIO,...] [--jobs 1|2] [--keep] [--reuse] [--verbose]
#   tests/hostapp/ab_emu.sh --compare --out DIR      compare the two runs already in DIR again (no emulator)
#   tests/hostapp/ab_emu.sh --selftest               the normalisations, the walk parser and the compare on planted differences (no emulator)
#
# IMAGES_DIR: hostapp_emu.elf (the host app linked with -DHOSTAPP_EMU_FLASH), vc20.app + vc20.elf (the VIC-20's app linked from the same SDK package,
# for the core round) and unzip.u2a (the File Browser's unzip, on the second stick's cores/apps): tests/hostapp/ab_emu_images.sh <branch> <dir>, run from
# inside the checkout of that build, makes such a directory. --out: default
# .ci/ab_emu (gitignored). --jobs 2: two emulators at a time (the Mac's limit is two heavy processes across all sessions; every emulator runs nice -n 15).
# --only: the scenarios of tests/hostapp/emu/ab_emu.walk to run (rest, wizard, wizard-pal60, walk, fileops, fileops-format, update-flow, core, many, usbkbd,
# screen720, screen480, txp, txp-nosd); default all.
#
# What runs (tests/hostapp/emu/ab_emu.walk, driven by tests/hostapp/emu/ab_emu.py): each scenario starts a fresh ue2emu (--board c64u --caps 24E40226
# --trx-io=on --icap, --speed realtime, --net user with a forward to the host's port 80, the control protocol on a TCP port) from the same fixtures for both
# builds (the flash image of an installed host or of a new installation, USB sticks as --usb-dir, an SD card image, the large VIC-20 .cor packed from the
# build's vc20.app and one fixed bitstream) and sends key presses (C64 matrix and USB keyboard), REST requests, WebSocket messages and FTP sessions (port 21
# and ftpd's first 24 passive ports are forwarded). The coverage list is
# tests/hostapp/ab_emu_coverage.md.
#
# Recorded after every step, <out>/<before|after>/<scenario>/NN_<step>.png and .txt: the frame (ue2emu png); the REST answers of the step's own
# requests (status, Content-Type, Content-Disposition, the body as one value per line) and of GET /v1/ui/state and GET /v1/status; the WebSocket replies;
# the FTP replies and listings; the host's console lines (the UART, ue2emu's stdout); ue2emu's own lines (stderr: ICAP / IPROG of a core start, the USB
# sticks); every file and folder of every emulated medium (USB sticks from the image the guest writes, the SD card image: path, size, SHA-256, attributes,
# times; an exFAT volume as its geometry, root entries and hash); the flash image (the SHA-256 of the whole image and every file of its /flash volume).
# The compare: the .txt line by line (console and ue2emu lines as one stream per scenario), then the .png pixel by pixel.
#
# Normalisations (all of them; nothing else is changed before the compare; ab_emu.py NORMS, the selftest checks that this list names every one):
#   rtc-fat: a FAT directory entry's create, write or access time that lies in the runs' wall-clock window (+-15 h for any time zone) is <rtc> in the
#            listing and zero in the flash image's hash. The emulated RTC counts the Mac's UTC seconds (ue2-core misc.rs RtcTimer) and FatFs stamps files
#            with it, so a file the host writes carries the hour of the run. Any other time (the fixtures' 2020-01-01, a time the host copies) is compared.
#            The "." and ".." entries of a folder carry the stamps of its creation: not listed, zero in the hash when they lie in the window.
#   rtc-vsn: a FAT or exFAT volume's serial number that is a time in that window, as a FAT date-time (FatFs f_mkfs takes it from GET_FATTIME) or as Unix
#            seconds (ue2-vfat image.rs gives the USB stick's volume the Mac's clock): <rtc>, zero in a hash; on exFAT also the two boot checksum
#            sectors (11 and 23) that cover it are zero in the partition's hash.
#   rtc-text: a date-time stamp YYYYMMDD-HHMMSS, YYYY-MM-DD HH:MM:SS, YYYY-MM-DD HH:MM, YYYYMMDDHHMMSS (FTP MLSx modify=) or Mmm DD HH:MM (FTP LIST,
#            this year) that names a time in that window, in a REST body or header, a WebSocket message, an FTP reply or listing, a console line, a
#            file name or the content of a text file (.txt .cfg .log .ini .md .json .toml .token): <rtc>. The bug report's name and head (bugreport.cc
#            br_stamp, br_date) and ftpd's file times come from the RTC.
#   token:   every scenario starts on a flash without /Flash/trx/ui.token and the harness logs in first (POST /v1/ui/grant). The token is 32 hex digits
#            from the timer's jitter (uic_svc.cc do_grant). It is checked to be in the flash image; then it is <token> in every line, in the content of
#            ui.token, and a fixed string in the flash image's hash.
#   c64-cursor: a frame whose differing pixels all lie in one character cell outside the host canvas (the top-left 960 x 540 of a 1920 x 1080 frame) is
#            the C64's blinking cursor behind the host UI, not the host (parity_walk.py cursor_cell_only); counted and said, not a difference.
#   emu-time: in a log line (the console, the log in the bug report, a text file the host writes such as REPORT/STARTLOG.TXT) a duration the app
#            measured in emulated time (N ms, t+N, at +N ms, and the "+N" after a t+<ms> in the menu timing, REPORT/MENUTIME.TXT) is <ms>,
#            and the lines that exist only because such a duration crossed a limit are
#            dropped: hostui.cc "[host] render N ms, N px invalid" (from 5 ms), "[host] long pass" (above 100 ms), "[host] status refresh took" and
#            "[host] build step ... took" (from 20 ms); sectors.cc "[sectors] ... took" (from 20 ms). The harness drives ue2emu in real time (its control
#            protocol does not stop the machine between commands), so where a key lands in emulated time moves by milliseconds from run to run.
#   usb-idle: the "@" usb_base.cc prints after every 5 s without a USB event is taken off the line it lands on; the line is kept.
#   console-stream: console and ue2emu lines are compared as one stream per scenario, not step by step (a line that comes a moment later lands in the
#            next step's record; its place in the stream is the same). Every other line is compared step by step.
#   heap-ptr: a memory address the host prints with %p is <ptr>: usb_scsi.cc / usb_ms_cbi.cc "Path Dev", usb_base.cc "Queue =", "This =", "this =",
#            "Parent =", "bytes loaded from", disk.cc "partition_list is", "Partition created!", config.cc "opened flash:", sd_card.cc "initialized to
#            true..", and the two of "[TRX UI] LVGL ... buffers at A, B". Where the heap puts a block follows the order of the allocations, and a rebuilt
#            binary has another layout.
#   norm-size: a text file whose content one of these normalisations changed is listed with the length of the normalised text (size=<norm N>).
#   sntp-time: the line "--> Time Received: <unix seconds> (current TZ = ...)" is dropped: the network time the host gets over the user-mode
#            network is the Mac's clock, and the line comes whenever that answer arrives.
#   slirp-port: the source port of a connection from the Mac (10.0.2.2:N, the user-mode network's side) in an FTP reply or a console line is <port>.
#   emu-run: in ue2emu's own lines, the run's directory is <run>, the output directory (where the fixtures are) <out>, the build's copy of its images
#            <out>/img-<side>, a stick's work image (named after a hash of its path) <name>-<hash>, a port picked for the run <port>; its closing
#            statistics lines (instructions, emulated seconds, MIPS, % of realtime: the Mac's speed) are dropped.
# Fixed inputs, not normalisations (both builds get the same bytes): every version field of both images is stamped 0.3.3-dev+ab0e0000 (TRXVSTAMP,
# TRXHSTAMP, TRXBSTAMP, the VIC-20 app's): a build's commit is no behaviour; every fixture file has the mtime 2020-01-01 12:00; the flash, stick and SD images
# are made once per invocation and copied for each run.
#
# Needs: a local ue2emu with a network (~/Development/u64-emulator/target/release/ue2emu or UE2EMU_BIN; the CI image runs without one), the kit
# (UE2EMU_KIT or ~/scratch/ue2emu-kit: roms/, flash.bin; tools/ue2emu_kit.sh), python3 (PIL makes the pixel compare fast; without it a slower decoder).
# Exit: 0 no difference, 1 a difference or a run that did not complete, 2 usage, 77 nothing to run with (said out loud).
set -uo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
args=("$@")
case " $* " in *" --out "*|*" --selftest "*) ;; *) args+=(--out "$ROOT/.ci/ab_emu") ;; esac
exec nice -n 15 python3 "$HERE/emu/ab_emu.py" "${args[@]}"
