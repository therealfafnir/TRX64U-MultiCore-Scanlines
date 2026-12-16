# Host app A/B in ue2emu: what the walk reaches (T239.6 D17)

`tests/hostapp/ab_emu.sh --before IMAGES_DIR --after IMAGES_DIR` runs `tests/hostapp/emu/ab_emu.walk` on both builds and compares every step
(frame, REST and WebSocket answers, FTP replies, console lines, ue2emu lines, every file of every medium, the flash image). This list maps each
host endpoint, key action and flow to the step that reaches it, as `scenario/step` of the walk. A step's record is
`<out>/<before|after>/<scenario>/NN_<step>.txt` and `.png`.

Counted from the golden tree (integration f705946fd): the routes of `host/app/lib/webnet.cc`, `host/app/lib/webui.cc` and
`uicore/uic_net.cc`; the intent verbs of `host/app/lib/hostdomain.cc`; the 74 key actions of `host/app/lib/host_core.h` (`HCA_*` without
`NONE`); the flows of `host/app/lib/host_core_flow*.cc`, `wizard.cc`, `host_core_cm.cc`, `host_core_cfgov.cc` and `hostreport.cc`.

Summary: endpoints 19 of 19 (HTTP routes, the two WebSockets, FTP) and the 11 intent verbs; key actions 74 of 74; flows 26 of 32. What is not
reached, and why: the last section.

## 1. REST, WebSocket and FTP endpoints

| Endpoint | What is sent | Step |
|---|---|---|
| GET `/v1/ui/hello` (public) | no token | rest/public-routes |
| POST `/v1/ui/hello` | refused | rest/public-routes |
| GET `/` (the T106 page, public) | no token | rest/public-routes, form-answer-wrong, back-on-host-status |
| GET any other path (the page) | `/some/page.html` | rest/public-routes |
| GET `/v1/status` | JSON; with a long query | rest/public-routes, http-limits, form-video-kept, form-video-timeout, back-on-host-status |
| GET `/v1/report` | text, Content-Disposition | rest/report |
| GET `/v1/<other>` (405) | `/v1/nothing` | rest/unknown-routes |
| POST / PUT / DELETE on other paths | `/v1/nothing`, `/v1/status`, `/` | rest/unknown-routes |
| HTTP limits | path of 250, query of 300, header of 1700, body of 1100 characters; chunked bodies | rest/http-limits |
| Token gate | none, wrong, `?t=`, `Authorization: Bearer`, `X-Trx-Token` | rest/token-gate |
| POST `/v1/ui/grant` | first login (at every boot, see the header), then again (refused) | every scenario's first step, rest/token-gate |
| GET `/v1/ui/state` | with and without token; after every step | rest/token-gate, every step |
| GET `/v1/ui/grant`, `/v1/ui/intent`, `/v1/ui/nothing`; POST `/v1/ui/state` | wrong method / route | rest/token-gate |
| POST `/v1/ui/intent` malformed | not JSON, no `do`, `set` / `op` without item | rest/token-gate |
| intent `open` | settings, edit, browse:/, a screen that does not exist | rest/intent-open-pages, intent-set-settings, intent-op-rename |
| intent `select`, `activate` | `fs:usb0`, `fs:cores`, `fs:vc20.cor`, `#1`, an id that does not exist | rest/intent-browse-usb0, intent-browse-select, intent-browse-cores |
| intent `op` | browse.add (target `fs:vc20.cor`, no target), an unknown action, entry.rename, entry.remove (asks), entry.default (under the question, then after) | rest/intent-op-add, intent-op-unknown, intent-op-rename, intent-op-remove-asked, intent-op-busy-under-question, intent-op-default |
| intent `key` | f1, down, an unknown name, a raw code `#136`, `local`, a letter, `text` with a value, return | rest/intent-keys, intent-text-field |
| intent `text` | no field open; a field open | rest/intent-back-history-cancel, intent-text-field |
| intent `history` | no entries; a field open | rest/intent-back-history-cancel, intent-text-field |
| intent `back`, `cancel`, `answer` | back; a job that does not run; no question, a wrong question id, the open question answered no | rest/intent-back-history-cancel, intent-answer-wrong-q, intent-answer-no |
| intent `set` | settings.boot last / bogus / auto, settings.ftp off / on | rest/intent-set-settings, ftp-off, ftp-on-again |
| POST `/v1/video` | 99, no value (refused); 1 kept by a key; 2 left to its 8 s; -1 | rest/form-video-refused, form-video-kept, form-video-timeout, form-video-back |
| POST `/v1/boot` | index out of range, a bad config name, a config that is not there; index 0 with config Bravo (the core starts) | rest/form-boot-refused, form-boot-start |
| POST `/v1/menu/remove` | index out of range, none, index 0 (asks), index 0 answered yes | rest/form-remove-question, form-remove-yes |
| POST `/v1/answer` | a question that is not open, a bad choice; yes to the open question | rest/form-answer-wrong, form-remove-yes |
| POST `/v1/default` | index out of range, index 0 | rest/form-default |
| POST `/v1/powercycle` | the ESP32's power cycle (ue2emu records it) | rest/powercycle |
| WS `/v1/ws` (JSON-RPC) | hello, an unknown method, a notification, not JSON | rest/ws-rpc |
| WS `/v1/ui/ws` | without token; hello, snapshot, an intent, sub note, get, a message without `t`, sub snap; the note pushed by an answer | rest/ws-ui-no-token, ws-ui, intent-answer-no |
| FTP (port 21, passive data) | USER, SYST, PWD, TYPE, NOOP, LIST, NLST, MLSD, MLST, SIZE, RETR, CWD, CDUP, STOR, RNFR/RNTO, MKD, RMD, DELE, errors (no file, no folder, unknown command), /SD, /Flash; the service off, then on | rest/ftp-on, ftp-off, ftp-on-again |

## 2. Key actions (`HCA_*`)

| Action | Keys | Step |
|---|---|---|
| NAV_MENU, NAV_BROWSE, NAV_EDIT, NAV_NET, NAV_SETTINGS | F1 F3 F5 F7 F8 | walk/menu-with-entry, f3-media, edit-menu, net-page, settings-page; usbkbd/f1, f8, f7 |
| PICTURE_STEP | V | walk/picture-page; screen720/picture; screen480/picture |
| PICTURE_KEEP, PICTURE_REVERT | any key; LEFT, ESC after a picture change | walk/picture-apply-kept, picture-apply-reverted, settings-picture-next-reverted, settings-picture-prev-reverted; rest/form-video-kept |
| PM_APPLY | RETURN on the Picture page | walk/picture-apply-reverted, picture-apply-kept, picture-apply-timeout, picture-back-kept |
| CURSOR_UP, CURSOR_DOWN | UP DOWN in every list | walk (throughout), wizard/welcome-down, welcome-up |
| LIST_PAGE_DOWN, LIST_PAGE_UP | + - ; PAGE DOWN, PAGE UP (USB keyboard) | walk/many-plus, many-plus-2, many-minus; many/menu-plus, menu-minus; usbkbd/pagedown, pageup; wizard/roms-page |
| BACK | ESC / RUN STOP / LEFT on overlays and pages | walk/wifi-closed, cores-roms-closed, menu-overlay-closed; usbkbd/escape-up |
| ENTRY_START | RETURN on a boot menu row | core/start; fileops/vendor-entry-start-asked |
| ENTRY_RECHECK | R | walk/menu-recheck |
| ENTRY_MOVE_UP, ENTRY_MOVE_DOWN | + = - in the Edit menu | walk/edit-move-up, edit-move-down; many/editor-move-up |
| ENTRY_DEFAULT | A in the Edit menu | walk/edit-default; wizard/menu-tour-auto |
| ENTRY_REMOVE | DEL, DEL | walk/edit-del-armed, edit-del-cancelled; many/editor-remove-armed, editor-removed |
| ENTRY_RENAME | C | walk/edit-rename-open, edit-rename-typed, edit-rename-done, edit-rename-cancelled |
| ENTRY_DEFCFG_PREV, ENTRY_DEFCFG_NEXT | LEFT RIGHT in the Edit menu | walk/edit-config-next, edit-config-next-2, edit-config-prev |
| BROWSE_OPEN, BROWSE_ENTER, BROWSE_UP | RETURN, RIGHT, LEFT | walk/sd-open, usb0-root, cores-open, sd-up; fileops/copy-pick-into-docs |
| BROWSE_ADD | A | walk/cor-add, cor-add-twice; many/add-1-to-8 ... add-33-refused; fileops/vendor-cfw-add; txp/add-fw121 |
| BROWSE_START | S | core/browse-start-s |
| BROWSE_COPY, BROWSE_MOVE | C, M, then the pick | fileops/copy-pick ... copy-third-replace-yes, game2-move-pick, game2-moved; walk/docs-copy-pick, docs-move-pick |
| BROWSE_DELETE | DEL, DEL | fileops/game3-del-1, game3-del-2; walk/docs-del-armed, docs-del-cancelled |
| BROWSE_CONVERT | P on a vendor .cfw; P on a .txp | fileops/convert-asked, convert-yes; txp/txp-c-registered ... txp-h-long-name; txp-nosd/txp-no-sd |
| BROWSE_RESTORE | R | fileops/restore-asked, restore-no, restore-again, restore-again-no, mc-update-restore-asked; fileops-format/restore-final-asked, restore-final-yes, restore-write |
| BROWSE_UPDATE | U | walk/docs-both-update-asked, docs-crc-update; fileops/update-asked, update-yes, update-write |
| BROWSE_FORMAT | F on a medium | fileops-format/format-asked ... format-done |
| BROWSE_UNZIP | Z | fileops/zip-pack-asked, zip-pack-into-folder, zip-single-asked, zip-single-here, zip-usb0-not-installed |
| BROWSE_PICK_CANCEL | ESC in a pick | walk/docs-copy-cancelled, docs-move-cancelled; walk/esp-pick-cancel |
| BROWSE_REPLACE, BROWSE_REPLACE_CANCEL | RETURN / Y, other key | fileops/copy-third-replace-yes, copy-again-replace-no; txp/txp-c-replaced |
| SET_DEC, SET_INC, SET_ACTIVATE | LEFT, RIGHT / SPACE, RETURN on Settings rows | walk/settings-boot-*, settings-coreapp*, settings-av*, settings-avcol*, settings-protect-*, settings-ftp* |
| SET_POWER_YES, SET_POWER_NO | RETURN, ESC / other key | walk/settings-power-cycle-yes, settings-power-off-no, settings-power-cycle-other-key |
| WIFI_DEC, WIFI_INC, WIFI_ACTIVATE | on the WiFi page | walk/wifi-radio-toggle, wifi-radio-back, wifi-dhcp-toggle, wifi-static-*, wifi-dhcp-back |
| WIFI_SCAN, WIFI_MANUAL, WIFI_LAST, WIFI_DISCONNECT, WIFI_FORGET | S M L D F | walk/wifi-scan, wifi-manual*, wifi-last, wifi-disconnect, wifi-forget-* |
| CORES_DELETE, CORES_YES, CORES_NO | DEL, Y, RETURN | walk/cores-roms-delete-asked, cores-roms-delete-no, cores-roms-delete-yes-1, cores-roms-delete-yes-2 |
| NET_COLORS | C on the Network page | walk/net-colours |
| COLORS_PATTERN, COLORS_SINGLE, COLORS_MULTI, COLORS_REPORT, COLORS_CLOSE | r g b k h, x, X, p, ESC | walk/net-colours-r ... net-colours-closed |
| CONFIG_LIST | RIGHT on a menu row or a .cor | walk/menu-configs-overlay, cores-cor-configs-overlay; core/config-overlay; txp/config-overlay |
| CONFIG_START | RETURN in the overlay | core/start-with-charlie; txp/start-asked |
| CONFIG_RENAME | R in the overlay | walk/menu-overlay-rename, menu-overlay-rename-typed, menu-overlay-rename-cancel |
| CONFIG_DELETE | DEL, DEL | walk/menu-overlay-del-armed, menu-overlay-del-cancel, menu-overlay-del-bravo-armed, menu-overlay-del-bravo-done |
| CONFIG_DEFAULT | A in the overlay | walk/menu-overlay-default; txp/config-auto |
| WEB_START, WEB_DEFAULT, WEB_VIDEO | the T106 forms | rest/form-boot-start, form-default, form-video-kept |
| FIND_OPEN, FIND_KEY | C= SPACE, typing, RETURN | walk/many-find-*, menu-find-*, net-find, net-find-nomatch, net-find-typed, net-find-go |
| WIZ_NEXT, WIZ_BACK | RETURN, LEFT in the setup | wizard/folders, folders-back, folders-again ... done-ended; wizard-pal60/system-mode-applied |

## 3. Flows

| Flow | Step |
|---|---|
| First start of a new installation: the setup wizard (Welcome, Core folders + tour, ROMs + tour, Boot menu tour with its do-steps, Done) and the second start | wizard/welcome ... done, done-ended, second-start, second-start-esc |
| System Mode page (a screen without 50 Hz): set PAL-60; F8 > Setup by hand: leave it | wizard-pal60/* |
| F8 > Setup by hand, ESC ends | wizard/wizard-from-settings* |
| The first start after an update: the update flow (What is new, ROMs, Done) | update-flow/update-flow-1 ... update-flow-closed (a flash with host.cfg [Setup] Wizard=update, as the updater leaves it) |
| Rename an entry (HUF_RENAME) | walk/edit-rename-*; rest/intent-op-rename, intent-text-field |
| Rename a config (HUF_CFGRENAME) | walk/menu-overlay-rename* |
| Convert a vendor .cfw into a .cor (HUF_CONVERT) | fileops/convert-asked, convert-yes, convert-after |
| Restore a backup .cor (HUF_RESTORE): refused (mc_update), cancelled, written | fileops/restore-*, mc-update-restore-*; fileops-format/restore-final-*, restore-write, after-restore* |
| Install a .txu (HUF_UPDATE): CRC refused, cancelled, written | walk/docs-crc-update, docs-both-update-*; fileops/update-asked, update-yes, update-write, after-update* |
| Format a medium (HUF_FORMAT): wrong name, the 10 s arm running out, confirmed | fileops-format/format-* |
| Inspect a .cfw/.ue2 for the ESP32 (HUF_INSPECT): v1.1.1, damaged, not a .cfw, cancelled | walk/settings-esp-pick, esp-pick-* |
| Unzip (HUF_UNZIP): to a folder, here; unzip.u2a not installed | fileops/zip-* |
| Patches (.txp, T271): registered, replace asked and done, no fit, damaged, needs ESP32 1.30, name too long, no SD card; the Config menu's patch rows, auto patch, a start that needs the ESP32 at another version (no, then yes: the ESP32 update over the ROM loader) | txp/*, txp-nosd/* |
| Copy, move, delete with the replace question | fileops/copy-*, game2-*, game3-* |
| Add a core (.cor and a vendor .cfw), twice, the 33rd refused | walk/cor-add*, fileops/vendor-cfw-add, many/add-* |
| Start a core from the menu, from the overlay with a config, from F3 (S) and by REST; the core's menu (CTRL+RESTORE); back to the host | core/*; rest/form-boot-start, core-menu, back-on-host |
| Start a vendor firmware entry: the question, no | fileops/vendor-entry-start-asked, vendor-entry-start-no |
| Cores and ROMs (host_core_cm.cc): read, compare, delete asked / no / yes | walk/settings-cores-roms, cores-roms-* |
| Bug report: F8 row, the colour test's P, GET /v1/report | walk/settings-report, net-colours-report; rest/report |
| Picture: the Settings row, the Picture page, the REST form; kept, reverted by key, reverted after 8 s | walk/settings-picture-*, picture-*; rest/form-video-* |
| WiFi page: radio, DHCP, static addresses, scan, manual join (SSID, authentication, key), last, disconnect, forget | walk/wifi-* |
| FTP service on and off (Settings row, intent, REST) | walk/settings-ftp*; rest/ftp-* |
| Flash protection on, off | walk/settings-protect-* |
| Power off asked / no, power cycle asked / other key / yes (F8 and REST) | walk/settings-power-*; rest/powercycle |
| The search (C= SPACE): open, no match, a match, go to it | walk/many-find-*, menu-find-*, net-find* |
| Long lists: 80 files, 33 boot rows, paging | walk/many-*; many/*; usbkbd/* |
| Other screens: 1280 x 720 and 720 x 480 layouts | screen720/*, screen480/*, wizard-pal60/* |
| USB keyboard | usbkbd/* |

## 4. Not reached, and why

| Flow | Why not |
|---|---|
| Start of a vendor firmware entry (.cfw / .ue2 in the boot menu, with or without a .txp patch; "Boot anyway?" answered yes) | ue2emu runs only the large .cor bitstreams it is given (`--cor-dir`): the IPROG into a vendor firmware's bitstream halts it ("the flash there holds the bitstream of no large .cor of --cor-dir"). The questions before the start are reached (fileops/vendor-entry-start-asked, vendor-entry-start-no; txp/start-asked, esp-question, esp-no). |
| ESP32 firmware update before such a start (host_core_flow_esp.cc) | It runs only on the way into a vendor firmware that needs another ESP32 version, and that start halts ue2emu (row above). |
| Repair of the host application after the recovery program (T265, host_core_flow_guard.cc) | The repair needs the block the boot ROM and the recovery program leave in DDR2; ue2emu loads hostapp_emu.elf directly ("guard: started by something else"). |
| A start at power-on: Boot behaviour Auto or Last starting a core, C= held to get the menu | The walk restarts the machine only where the host comes up again (restart waits for the host's web server); an auto start hands the machine to the core before that. Not written. |
| The patch whose firmware file was replaced (T271 run 2: the patch greyed, R, "does not fit") | The harness has no verb that replaces a file on a stick between two boots. Not written. |
| Hot-plug of a USB stick or the SD card, another monitor while running | ue2emu's media and monitor are fixed for a run; the walk uses no SD card (txp-nosd), one and two sticks, and three monitors (1080p60, 720p60, 480p60), each from power-on. |

Reached only as far as ue2emu goes: power off and power cycle (the ESP32 stub records the request, the machine runs on: the host's answer and
notes are compared, no new power-on follows); WiFi (the stub's scan list, join, last, disconnect and forget answer at once, no network behind
them); the colour test's buffer numbers. The T106 page's forms are posted as a browser posts them, without a browser.
