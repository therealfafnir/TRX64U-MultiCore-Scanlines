# 8. Settings (F8)

## 8.1 General

8.1.1 The Settings page sets the boot behaviour, where a large core's program comes from, the picture, the flash protection and the FTP service. It opens the pages `WiFi`, `Inspect
.cfw/.ue2 for ESP32` and `Cores and ROMs`, starts the setup wizard and writes the bug report.

8.1.2 On the C64 keyboard, **F8** is **SHIFT** + **F7**.

8.1.3 The page shows one row per setting: name and value. A help text for the selected row is at the bottom of the page.
The host applies every change at once. The note shows the result in the place of the help text; it goes when the selection moves.

8.1.4 Keys:

| Key | Action |
|---|---|
| **UP**, **DOWN** | Select a row |
| **LEFT**, **RIGHT**, **RETURN**, **SPACE** | Change the value. On the rows `WiFi`, `Inspect .cfw/.ue2 for ESP32`, `Cores and ROMs`, `Setup`, `Bug report`, `Power cycle` and `Power off` only **RIGHT**, **RETURN** and **SPACE** act. On `Picture` only **RETURN** acts: it opens the Picture page |
| **V** | Open the Picture page (4.4.3) |

![The Settings page: 14 rows, the help text of the selected row at the bottom](img/host-settings.png)

*Figure 8-1. F8 Settings with the first row, `Boot behaviour`, selected. The help text of the row stands under the list. The row `Protect Flash from updates` exists only in a build with the flash lock.*

8.1.5 Rows:

| Row | Values | Default | Effect |
|---|---|---|---|
| `Boot behaviour` | `Auto`, `Last`, `Menu`; RIGHT and RETURN step forward, LEFT back | `Auto` | 8.2 |
| `Core program` | `SD card`, `Flash`; every change key toggles it. The note reads `Core program: SD card - no fast start for large cores` or `Core program: Flash - later starts are fast starts` | `SD card` | 8.2.6 |
| `Picture` | `from the screen: <mode>` or a mode that the screen names; **RETURN** opens the Picture page | `from the screen` | 8.4 |
| `Analogue out` | `Off`, `RGB`, `S-Video`; RIGHT and RETURN step forward, LEFT back. The note reads `Analogue out: RGB`, `Analogue out: S-Video` or `Analogue out: off` | `RGB` | 8.1.7 |
| `A/V colour` | `Auto`, `NTSC`, `PAL`; RIGHT and RETURN step forward, LEFT back. The note reads `A/V colour: Auto`, `A/V colour: NTSC` or `A/V colour: PAL` | `Auto` | 8.1.8 |
| `Protect Flash from updates` | `on`, `off` | `off` | 8.5 |
| `WiFi` | `open` | none | 8.10 |
| `FTP service` | the state of the FTP row of the Network page (`on, port 21, no password`, `waiting for the network`, `off`); every change key toggles it. The note reads `FTP service on` or `FTP service off` | on | 7.2 |
| `Inspect .cfw/.ue2 for ESP32` | `open` | none | 8.6 |
| `Cores and ROMs` | `open` | none | 8.7 |
| `Setup` | `open` | none | 8.11 |
| `Bug report` | `write to SD/USB`, or the name of the last report file | none | 8.8 |
| `Power cycle` | none; asks first | none | 8.12 |
| `Power off` | none; asks first | none | 8.12 |

8.1.6 The host stores the boot behaviour (8.2) in `Flash:/trx/boot.state` (8.9.6) and, as `direct=`, in `Flash:/boot.cfg` (8.9). It stores `Picture` (8.4), `Core program` (`[Start]`), `Protect Flash from updates` and `FTP service` in its own
settings store, `Flash:/trx/host.cfg`, not in `boot.cfg`. `Analogue out` is the exception: it is the third field of the `video=` line of `boot.cfg` (`0` off, `1` RGB, `2` S-Video), and `A/V colour` the fourth (`1` NTSC, `2` PAL; Auto is not written).

8.1.7 `Analogue out` (T265 D9) puts the host menu and the picture of a frame-buffer core on the A/V port as RGB with composite sync, 15 kHz, progressive, for a SCART cable. The
menu is shown with two lines averaged into one, squeezed to 4:3. The line `Starting <name>` of a start at power-on is shown on HDMI only. The host switches it on at power-on. `S-Video` puts luma on the G pin, chroma on the B pin and composite on the R pin at the same time (T259 P5); a core's `Analog` setting `from Host` takes the value of this row.

8.1.8 `A/V colour` (T259 D32) is the colour system of the A/V port, independent of the rate, for the host menu and for every picture that comes out of the frame-buffer scan-out. `Auto` is PAL at a 50 Hz raster and NTSC at 60 Hz and for the System Mode NTSC-50; `NTSC` and `PAL` force it (a 50 Hz raster in NTSC colour is NTSC-50; an NTSC-only TV such as a Commodore 1702 shows PAL in black and white). The rate is the machine's and does not change.

## 8.2 Boot behaviour

8.2.1 The row `Boot behaviour` says what the board does at power-on. In every case the host application runs first, shows `Starting <name>` for 1.5 s and reads **C=** and the fire button of joystick port 1; with one of them held the menu comes up. The rules of the decision are in 4.7.

8.2.2 `Auto` starts the auto core (the row with the tag `auto`, 6.2) with its auto config, if it has one. `Last` starts the core that was started last, with the config it was started with. `Menu` brings up the boot menu and nothing starts until you choose. There is no autostart from the menu and no delay any more.

8.2.3 The host records the core that is started (from the menu, from a config list, by the service or at power-on) in `Flash:/trx/boot.state` (8.9.6), and writes the file only when the record differs from the one stored. If that core is no longer in the menu, `Last` shows the menu with the note `Last core: none yet or no longer in the menu`.

8.2.4 The note reads `Auto: the auto core starts at power-on`, `Last: the core started last starts at power-on` or `Menu: the boot menu comes up at power-on`.

8.2.5 A core can ask for the menu with `Return to host menu`. The menu then shows, whatever the setting is, with no note. A full firmware (a `.cfw` or a `.cor` made from one) starts through the ESP32 power cycle with `Auto` and `Last`, as from the menu (T297); a large `.cor` of our own does so only with `Core program` = `Flash` (8.2.6).

8.2.6 `Core program` (T297 D16) applies to the large `.cor` files of our own (Amiga 1200, C128 and the other large cores), not to a full firmware. `SD card`: the first start of such a core writes only its bitstream to the flash drive (the Amiga 1200 measured 22.9 s against 35.2 s with `Flash`); every start reads its program from the SD card and the host hands over by itself, without a power cycle. A second start of the same core writes nothing. `Flash`: the program goes into the flash drive too, and every start goes through the ESP32 power cycle (4.5.6). A full firmware always takes the way of `Flash`: it needs the power-on to find the keyboard board.

8.2.7 The REST service has one field for each setting: `settings.boot` (`auto`, `last` or `menu`; the action `set.boot` steps it forward) and `settings.coreapp` (`sd` or `flash`; the action `set.coreapp` toggles it). The fields `settings.direct`, `settings.auto` and `settings.secs`, and the web page's countdown, no longer exist.

## 8.4 Picture

8.4.1 The row `Picture` is the host's default picture. The host puts it up on its own screen, stores it in `Flash:/trx/host.cfg` (section
`[Video]`, items `Mode` and `System`) and hands it to the core it starts. The note reads `Picture: <mode> (saved)`. `System` is `PAL 50 Hz`,
`NTSC 60 Hz`, `PAL 60 Hz` or `NTSC 50 Hz`: the host menu runs its rate (50 Hz or 60 Hz), and every core with the setting `System Mode` and no saved
value of its own takes it as its default (`PAL`, `NTSC`, `PAL-60`, `NTSC-50`; T294 D7). The setup wizard sets `PAL 60 Hz` (3.2.5). A `System` of
`NTSC 60 Hz` therefore makes the C128 and the C64 with SuperCPU NTSC machines when they have no `System Mode` of their own.

8.4.2 The row lists only the modes that the screen names in its EDID (the screen's own list of the modes it takes). A mode that the screen
does not name is neither listed nor applied: the Picture page does not list it, and the web page and the REST route refuse it. The
possible modes are, in this order:

| Mode | Name on the page |
|---|---|
| 0 | `576p / 480p` |
| 1 | `1280 x 720` |
| 2 | `1920 x 1080` |
| 3 | `800 x 600` |
| 4 | `1024 x 768` |
| 5 | `1280 x 1024` |

8.4.3 **RETURN** on the row `Picture` (or **V**) opens the page `Settings > Picture`. The first row is `Auto (<mode> from the screen)`: the host selects the best mode of the screen: `1920 x 1080`, else `1280 x 720`, else `576p / 480p`, else a PC mode (`1024 x 768` first). The other rows are the modes that the screen names, each with its refresh rate (`50.1 Hz`) and the tags `now` (the mode that is chosen) and `native`. The line under the title reads `Your screen offers <n> modes. Nothing changes until you pick one.` **UP**, **DOWN** select and apply nothing. **RETURN** or **SPACE** uses the mode under the cursor and asks as in 8.4.8. **LEFT** or **ESC** closes the page. The row `Picture` shows the mode, or `from the screen: <mode>`.

![The Picture page: Auto and three modes, 50.1 Hz, the tag now on Auto](img/host-picture-page.png)

*Figure 8-2a. Settings > Picture (the same page opens with V from every view).*

8.4.4 There is no choice of 50 Hz or 60 Hz. The host uses 50 Hz modes (PAL). Only when the screen names no 50 Hz mode does the host use
the 60 Hz modes of the screen, without a message. A host that started with a `video=` line in `boot.cfg` keeps the system of that
line (8.9.5).

8.4.5 If the screen gives no EDID or an EDID with errors (wrong header or a block whose checksum is wrong), the host lists `576p / 480p`, `1280 x 720` and `1920 x 1080` and
selects `576p / 480p`. The same list and choice apply to a good EDID with a CEA block that names none of the six modes. A good EDID
without a CEA block (a DVI screen) lists the PC modes that its EDID names (`800 x 600`, `1024 x 768`, `1280 x 1024`), or only `1024 x 768` if it names none.

8.4.6 When the stored mode is not in the list of the screen, the host keeps the stored mode, shows `<mode> (not offered, <mode> up)`
and puts up the best mode of the screen. When a screen that names the stored mode is connected, the host puts it up again.

8.4.7 The host checks the HDMI plug and the EDID about every 500 ms, and only while the plug is in and no `Keep this picture?` question is open. If the mode that is up is not in the list of a new screen, the host
puts up the stored mode if the screen names it, else the best mode. It does this once for each EDID. The note reads `The screen
changed: Picture <mode>`.

8.4.8 A change from the Picture page or the web page is not final at once. A box `Keep this picture?` shows the mode, `In <n> s <mode> comes back.` and `RETURN keeps it      LEFT or ESC goes back now`. Any key but **LEFT** and **ESC** keeps the mode and stores it; the key does nothing else. **LEFT** or **ESC** goes back at once. If no key is pressed for 8 s, the host goes back to the last mode that was kept, and stores nothing. The question
exists only on a host that drives the mode itself; on an older host the host stores the change at once.

> **CAUTION** A core starts in the stored mode, or in the best mode of the screen when the choice is `from the screen`. If the screen cannot take the mode, the
> core's picture stays black: return to the host menu (3.7) or switch the power off and on, and select another mode with **V** (the page opens at once). A mode that
> you change in the menu of a core (`Picture`) is asked for 8 s as in 8.4.8 (11.1.8).

## 8.5 Protect Flash from updates

8.5.1 The setting protects the first 4 MiB of the flash (`0x000000` to `0x3FFFFF`: the host and the host application) against
writes while a full firmware runs. The default is `off` (the row exists only in a build with the flash lock).

8.5.2 With `on`, the host sets the write protection of the flash chip before its own handover to a full firmware (a `.cfw`, a
`.ue2`, or a large `.cor`). That handover happens only when the start by power cycle (4.5.6) cannot be done; a core started by the
power cycle is not protected, because the boot ROM does not set the lock. The lock holds until the power is switched off. A full firmware cannot change the host or the host
application. It can write the rest of the flash.

8.5.3 With `off`, the host sets nothing. A full firmware can write the whole flash, the host and the host application
included.

8.5.4 The protection is for the start of a full firmware only. It is not set for a core (`.cor`) and not for the menu. The update
(9.3) and the restore (9.4) run in the host, which never sets the protection.

8.5.5 The host reads the status registers back. If the protection did not take, the host refuses the start. The note reads
`the flash could not be protected (<reason>); nothing was started`. This also applies to a direct start.

8.5.6 The host sets the protection only on a Winbond W25Q128JV (JEDEC ID `EF 40 18`). On another chip the host does not touch the
status registers, and the firmware starts without protection.

8.5.7 The help text of the row shows the state of the status registers (`Flash chip <id>: status registers SR1 <xx>, SR2 <xx> now.`) or, on another chip, `Flash chip <id>: not a W25Q128JV, its status registers are not touched.` The note after a change reads `Flash protection on: a large core cannot write the host or its app` or `Flash protection off: a large core can write the whole flash`. The reasons in the refusal of 8.5.5 are `status register protect bit would not clear: lock-down not attempted` and `the flash status registers do not read back as set`.

> **NOTE** The setting never sets the one-time-programmable lock of the chip. The host clears the bit for it in every write.

## 8.6 Inspect .cfw/.ue2 for ESP32

8.6.1 The function reads a firmware file, shows the ESP32 image set in it and its version, and can write that image set into the ESP32 of the board (8.6.5). The inspection writes nothing.

8.6.2 To inspect a file:

1. Select the row `Inspect .cfw/.ue2 for ESP32`. Press **RETURN**. The File Browser opens in the pick mode. The note reads
   `Pick a .cfw or .ue2 and press RETURN. ESC goes back to the settings.`
2. Select the file. **RIGHT** opens a folder, **LEFT** goes up.
3. Press **RETURN** on the file. A file of another type shows `That is not a .cfw or .ue2 file`. While the host reads the file the page `Looking into <file>` shows `Searching the file for an ESP32 image set`.
4. Read the result page `ESP32 in <file>`. For a file without a whole image set any key returns to the File Browser. Press **ESC** there to go back to the Settings page.

![The result of the inspection of a firmware file without an ESP32 part](img/host-inspect-result.png)

*Figure 8-3. Result for a file without an ESP32 part (the file is `plain.cfw`). The page is titled `ESP32 in <file>`.*

8.6.3 Results:

| Line | Meaning |
|---|---|
| `ESP32 firmware <version>` and `Bootloader, partition table and the application <name>; its SHA-256 matches.` | A complete image set. The hint reads `U writes it into the ESP32    any other key returns` |
| `An ESP32 application is in this file, but not a whole image set.` and `ESP32 firmware <version>; the bootloader or the partition table is missing.` | The bootloader or the partition table is missing |
| `The ESP32 application in this file is damaged (SHA-256 differs).` | The file is damaged |
| `This file has no ESP32 part.` | The file has no ESP32 image |
| `Cancelled while reading the file.` | You stopped the read |
| `The file cannot be read.` | The file could not be opened or read |

8.6.4 Every result page ends with the line `Nothing was written.`

8.6.5 On the page of a complete image set, **U** writes the image set into the ESP32. Any other key returns. The write:

1. The host asks `Update the ESP32?`: `Writes ESP32 firmware <version> from <file>.`, `Bootloader, partition table and application. The board's flash is not touched.`, `WiFi and the control module are off while it runs, up to a minute.` and `Do not switch the power off.` **Y** writes. Any other key cancels (`ESP32 not updated. Nothing was written.`).
2. The page `Updating the ESP32` shows the stage (`Starting the ESP32's ROM loader`, `Connecting to the ROM loader`, `Setting up the ESP32's flash`, `Writing the bootloader`, `Writing the partition table`, `Writing the application`, `Starting the new firmware and asking its version`), the blocks of 1 KiB written and a bar. No key stops it.
3. The result page: `ESP32 updated` (the module reports the version of the file: `The module reports V<major>.<minor>, the version in the file.`), `ESP32 written` (the module did not report its version yet, or the file has no version text), `Nothing was written` (the write could not start: `The ESP32's flash is as it was.`) or `The ESP32 may not start` / `The ESP32 reports another version` (the write began and failed or the version differs: `The ESP32's flash holds a part of the firmware. Writing it again repairs that:`). After such a failure **RETURN** writes again and **ESC** or **LEFT** leaves. The chip's ROM loader cannot be damaged by a failed write. A successful write ends with `The board's flash was not touched.`

8.6.6 The note after the write reads `ESP32 updated.` or `ESP32 written. It did not report its version yet.`

## 8.7 Cores and ROMs

8.7.1 The page lists the folders of the cores, the ROM files and saves in them, files that belong to no core, and files that are
there twice. It deletes the files that belong to no core.

8.7.2 Press **RETURN** on the row `Cores and ROMs`. The host reads the `cores` folders of the SD card and the USB media (not `Flash`). While it reads, the note of the page names the step (`Reading cores 7 of 21 (ESC stops): c128.cor`, then `Comparing ROM files 2 of 5 (ESC stops): kernal.bin`). **ESC** or **RUN/STOP** ends the reading; the page does not open and the settings stay. Then the page opens.

![The page Cores and ROMs: one line per core with its ROMs and saves, then the files that belong to no core, then the doubles](img/host-cores-page.png)

*Figure 8-4. Cores and ROMs. The folder `ghost` holds a save and stays. `junk.txt` and `old-notes.txt` belong to no core. `/USB0/cores/roms/kernal.bin` is an old copy of a file that the folder of `vc20.cor` holds.*

8.7.3 The list has up to three blocks:

| Block | Content |
|---|---|
| `Cores` | One line per `.cor` or `.cfw`: the medium, the file name, then `ROMs <have>/<need>` (with `missing <names>`) and `saves <n>`. `ROMs: none needed` for a core without ROMs. The ROMs a core needs are the ones its `.cor` names in its description record (record 6); a `.cor` without that record is judged by the table of the cores compiled into the application. `no folder yet (made at the first start)` when the folder of the core does not exist. Green: all ROMs are there. Amber: a ROM is missing |
| `Belong to no core` | The files and folders in `cores` that no `.cor` or `.cfw` accounts for. A `.ue2` or `.cfw` in `cores` is a firmware file (the source of P, 9.5) and is never listed here or deleted; delete one over FTP. `goes` marks an entry that the delete removes. `kept` marks an entry that stays |
| `There twice or more (the same bytes)` | Files with the same content and their places |

8.7.4 A core owns the folder with the name of its `.cor` beside the `.cor` (`cores/<name>/`), and the `.cfg` and `.icon` files with that name. A firmware
file (`.cfw`, `.ue2`) owns the settings file of its name beside it (`<name>.<ext>.settings.bin`, for example `c64u-1.2.1.ue2.settings.bin`, 4.11.6). The host keeps files in a folder `saves` and the folders that hold them (`kept`, reason `saves are kept`). The old places of the ROMs are listed too:
the folder `roms` beside the cores (`cores/roms/`) and the folders `/<medium>/roms/<core>/` (for example `/SD/roms/atari800/`). The host deletes a file in
them only when a core folder holds a copy with the same bytes (12.2.3).

8.7.5 Keys:

| Key | Action |
|---|---|
| **UP**, **DOWN** | Scroll |
| **+**, **-**, **PAGE DOWN**, **PAGE UP** | One page down, one page up (the lines the page shows); the footer names `+/- page` when the list is longer than the page |
| **DEL** | Delete the files that belong to no core (8.7.6). Without such files the note reads `Nothing belongs to no core: nothing to delete.` |
| **ESC**, **RUN/STOP**, **LEFT** | Close the page |

8.7.6 To delete the files that belong to no core:

1. Press **DEL**. The page lists the entries that go, and asks `Delete these <n> entries? Press Y. RETURN or any other key is No.`
2. Press **Y**. The page asks `Really delete <n> entries? No undo. Y again; other key is No.`
3. Press **Y**.

![The first question of the delete: the entries that go are listed, Y continues](img/host-cores-delete.png)

*Figure 8-5. First question of the delete: `junk.txt`, `old-notes.txt` and the old copy `kernal.bin` go.*

8.7.7 Any other key at a question cancels (`Cancelled. Nothing was deleted.`). After the delete the note reads `Deleted <n> entries
(<size>)`, with `, some could not be deleted` when a delete failed.

8.7.8 The page shows 200 lines at most. A longer list is cut and the page shows `More than this page holds: the lists are cut.`

## 8.8 Bug report

8.8.1 Press **RETURN** on the row `Bug report`. The host writes the report (chapter 10). The row shows the file name, and the note reads
`Bug report written: <folder>/<file>` or `Bug report not written: <reason>`.

## 8.9 The file boot.cfg

8.9.1 The host stores the boot menu and its settings in `Flash:/boot.cfg`. The file is text. The host writes it at every change.

8.9.2 Lines:

| Line | Meaning | Default |
|---|---|---|
| `# TRX64 boot menu` | Comment. The host writes it | |
| `countdown=0` | Written as 0 for a host of an earlier version, never read. The old `countdown=` and `autostart_s=` values are ignored | |
| `direct=<0\|1>` | The boot behaviour as far as boot.cfg tells it: 1 for `auto` and `last`, 0 for `menu`. No `direct=` line is `auto`. The host writes the line for a core application and a host of an earlier version, and reads it when there is no `boot.state` (8.9.6) | `1` |
| `default=<n>` | Index of the default entry, from 0. -1 is none. An index above the last entry counts as -1 | -1 |
| `video=<system>,<hdmi>[,<av>[,<colour>]]` | System and HDMI are read once (8.9.5): system 0 PAL 50 Hz, 1 NTSC 60 Hz (0 to 5 are read), HDMI 0 to 5 as in 8.4.2, -1 is not chosen, a value out of range counts as -1. A/V (8.1.7): 0 off, 1 RGB, 2 S-Video, missing is RGB. A/V colour: 1 NTSC, 2 PAL, missing is Auto. The host writes the A/V field only when it is not RGB or a colour follows, the colour only when it is not Auto | `-1,-1` |
| `lib_attempt=<n>` | A counter of the host. The host writes the line only when n is above 0. Do not edit | 0 |
| `core=<path>\|<name>\|<sha256>\|<size>\|<date>\|<header>\|<config>` | One entry. The last four fields are optional. The file stores the SHA-256 of the first part for a `.cor` and nothing for a firmware. `<header>` is 8 hex digits. `<config>` is the auto config of the entry (4.11, 6.1.3); it is read only when it is a valid config name (4.11.1) | |

8.9.3 The menu holds up to 32 `core=` lines. A name holds up to 47 characters and no `|`.

8.9.6 `Flash:/trx/boot.state` holds the two values that a core application must not lose: a core application rewrites `boot.cfg` from what it knows, and a core application of an earlier version drops every line it does not know. Only the host writes `boot.state`, and only when its text changes. Lines:

| Line | Meaning |
|---|---|
| `boot=<auto\|last\|menu>` | The boot behaviour (8.2) |
| `last=<path>\|<config>` | The core started last and its config (empty = none). The path must be an entry of the menu. The line is missing until a core was started |

Without `boot.state` (the first start after an update, or after a downgrade and an upgrade) the host takes the behaviour from `direct=` in `boot.cfg` (1 is `Auto`, 0 is `Menu`) and writes `boot.state` at the next change. If `boot.state` says `Menu` and `direct=` is 1, or the other way round (a host of an earlier version changed the row), `direct=` wins and `last=` is kept.

8.9.4 The host reads the file once at the start. You can edit it over FTP (7.2) when the host application does not run.

8.9.5 The host reads the line `video=` once. When it finds a choice there (not `-1,-1`) and `host.cfg` holds no mode (`Mode=From the screen`),
it copies the system and the mode to `[Video]` in `Flash:/trx/host.cfg` and sets both to -1 in `boot.cfg` (`video=-1,-1`). After that they have no effect; the A/V
fields after them stay and are read at every start.

## 8.10 WiFi

8.10.1 **RETURN** on the row `WiFi` opens the WiFi page. It shows `State`, `Connected to`, `IP address` and the rows `WiFi` (radio), `Use DHCP`, `Static IP`, `Static Netmask`, `Static Gateway` and `Static DNS` (the static rows count with DHCP off). Keys: **UP**, **DOWN** select, **LEFT**, **RIGHT**, **RETURN**, **SPACE** change a row, **S** list of access points, **M** enter an access point, **L** connect to the last access point, **D** disconnect, **F** **F** forget the stored access points, **ESC** back.

![The WiFi page: State, Connected to, IP address, then the radio, DHCP and the static addresses; the footer lists the keys](img/host-wifi-page.png)

*Figure 8-6. F8 WiFi. The radio is on, DHCP is on, the board has no link yet.*

## 8.11 Setup

8.11.1 Press **RETURN** on the row `Setup`. A list opens: `Whole setup` runs all pages from page 1 (3.2.4 to 3.2.7); `Core folders` (the folders `roms/`, `saves/`, `configs/` of a core), `ROMs` (which ROM files each core is missing) and
`Boot menu` (boot menu, auto core and boot behaviour) play that tour by itself (3.2.9) and end on the page it showed, without the Done page. The list is a panel over the menu, as the wizard's pages are (3.2.5). **UP**/**DOWN** choose, **RETURN** starts, **ESC** ends. This
start does not read or write `Wizard` in `host.cfg` (3.2.4).

## 8.12 Power cycle and power off

8.12.1 Press **RETURN** on the row `Power cycle` or `Power off`. The note asks `Power cycle? RETURN = yes, ESC = no` or `Power off? RETURN = yes, ESC = no`; the bar at the foot reads `RETURN yes    ESC no` while the question stands.

8.12.2 Press **RETURN** again: the ESP32 control module switches the board off and on (`Power cycle`) or off (`Power off`), as the power button does. The note reads
`Power cycle requested` or `Power off requested`. When the module does not answer, the note reads `Power cycle failed: <reason>` or `Power off failed: <reason>` and the board stays on.

8.12.3 **ESC**, or any other key, does nothing. The note reads `Not done. Nothing was changed.`. An F key or **V** also ends the question; nothing runs.

8.12.4 Use `Power cycle` to unlock the flash after a large core with `Protect Flash from updates` (8.5): the lock stays until the power goes off.
