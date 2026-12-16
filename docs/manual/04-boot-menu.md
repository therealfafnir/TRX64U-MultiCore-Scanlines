# 4. Boot menu (F1)

## 4.1 General

4.1.1 The host application is the program in the board's flash that runs after power-on. It has five views. Each view has
a key on the C64 keyboard and in the navigation bar on the left of the screen:

| Key | View | Chapter |
|---|---|---|
| **F1** | Boot menu | 4 |
| **F3** | File Browser | 5 |
| **F5** | Edit menu | 6 |
| **F7** | Network | 7 |
| **F8** (**SHIFT** + **F7**) | Settings | 8 |

4.1.2 The footer line names the keys of the selected view. The footer changes with the selection in the File Browser.

4.1.3 The key **V** works in every view. It opens the Picture page (8.4, 4.4.3).

4.1.4 The host application starts a core without the menu when the boot behaviour is `Auto` and an auto core is set, or `Last` and a last core is recorded (8.2, 4.7). The menu
shows when the boot behaviour is `Menu`, when you hold **C=** or the fire button of joystick port 1 during the start, when a core
asks for it, or when the core to start cannot start.

4.1.5 The header shows up to five chips (a narrow canvas, 480p, leaves the `app` chip out). Left to right:

| Chip | Meaning |
|---|---|
| `app <version>` | Version of the host application: `0.2.0+<commit>` for a build of `main` (SemVer from the file `VERSION`), `<branch>@<commit>` for a test build, `0.2.0` for a release (T172) |
| `host <version>` | Version of the running host bitstream (a release: `0.3.0`). A test build adds the host key: `host <version> / <8 digits>`. The host contract is the major number of this version (a `.cor` for another contract does not start, 4.3.4); there is no separate `contract` chip |
| `SD` | Green when an SD card is present |
| `USB` | Green when a USB medium is present |
| `LAN <address>`, `WiFi <address>` or `no network` | The address of the cable (first) or of the WiFi. Green with an address |

## 4.2 Page layout

4.2.1 The page shows as many entries as fit (7 at 960 x 540, 4.10); **+** pages down and **-** pages up through a longer list. The page has the sub line `Pick a core.` The title bar shows the position (`1-5 of 12`) when the list is longer than
the window.

![The boot menu with three entries: the first is the auto entry, the second is selected](img/host-boot-menu.png)

*Figure 4-1. F1 Boot menu with three large cores. The first is the auto entry, the second is selected (RETURN starts it). The sub line is `Pick a core.` and there is no countdown line: nothing starts from the menu by itself (4.6).*

4.2.2 Each entry is one line. From the left:

| Part | Content |
|---|---|
| Picture | The 32 x 32 logo of the core. Without a logo: the core's short name (`short` in its `core.toml`, at most 4 characters), else the first four letters and digits of the name, or `FW` for a full firmware |
| Name | The name stored in `boot.cfg` (6.3). A name that does not fit is cut in the middle with `...` |
| `C` | The core has configs (the **RIGHT** key opens them, 4.11). The count shows in the config list, not in the row |
| `auto` | The entry that starts at power-on with the boot behaviour `Auto`. Only that row shows it |
| Pictogram | The state of the file (4.3): a green circle with a check mark, a yellow circle with a question mark, or a red circle with a cross |
| Version | The version of a `.cor` (`0.9.0`, without a leading `v`) or `full firmware`. Right of it a small purple square names the type of the core: `L` for a large core, `P` for a partial one. The pictogram stands directly beside it |

4.2.2a The word of the state of the selected entry (4.3) shows in the status line under the list. When the selected entry has an auto config (a config marked auto, or a patch that fits), the line goes on
with ` - RETURN starts with: <config>`; an entry without one shows the word alone. The path of an entry shows in
the Edit menu (6.1), not here.

4.2.3 The note line shows the result of the last action.

4.2.4 With no entries, the page shows `No cores yet. Press F3, open a folder on SD or USB and press A on a .cor bundle or a .cfw firmware.` (Figure 4-2).

![The boot menu with no entry: it tells you to add a core in the File Browser](img/host-menu-empty.png)

*Figure 4-2. F1 Boot menu with no entry.*

## 4.3 Badges

4.3.1 The state of the file of the entry shows as a pictogram in the row (green: `hash ok`, `ready`, `backup`, `foreign`; yellow: `changed` and `?`, check it with **R**; red: every other badge, including `missing`) and as the word below in the status line. The word is the badge. The host checks the files one entry at a time, in the
background. A badge shows `?` until the host has looked at the entry.

| Badge | Colour | Meaning | Starts |
|---|---|---|---|
| `hash ok` | green | A `.cor` bundle. The file is the one that was checked when it was added | Yes |
| `ready` | green | A full firmware (`.cfw`, `.ue2`, or a large `.cor` made by this project) that the host can start | Yes |
| `backup` | green | A large `.cor` that is a backup of this board's flash | Yes |
| `foreign` | amber | A large `.cor` made on this board from a vendor firmware (13.5) | Yes |
| `changed` | amber | The file differs from the file that was added (size, date or header). The host checks the file during the start | Yes |
| `missing` | amber | The medium or the file is not there | No |
| `unusable` | amber | The host refused the `.cfw` or `.ue2`. The File Browser says why (5.4) | No |
| `contract <n> != <m>` | amber | The `.cor` is for host contract `<n>`. This host has `<m>` | No |
| `other host` | amber | The `.cor` was routed against another host bitstream | No |
| `damaged` | red | The file is not a usable bundle | No |
| `?` | grey | Not looked at yet | Yes |

4.3.2 Press **R** on an entry to run the full check again (4.4.2). A `changed` entry is accepted again by **R**.

4.3.3 An entry that does not start shows the note `this entry cannot be started (see its badge)` when you press
**RETURN**.

4.3.4 A `.cor` of one release fits only the host of that release. Replace such a `.cor` with the file of the matching
release. Remove the old entry (6.2).

4.3.5 The host looks at a `missing` entry again when a medium appears.

## 4.4 Keys

4.4.1 Keys of the Boot menu:

| Key | Action |
|---|---|
| **UP**, **DOWN** | Select an entry |
| **RETURN** | Start the selected entry (4.5); with its auto config when it has one (4.11) |
| **R** | Check the selected entry again (4.4.2) |
| **RIGHT** | Open the configs of the core (4.11). Only when the core has configs |
| **+**, **-** | One page down, one page up |
| **V** | Open the Picture page (4.4.3) |
| **C=** + **SPACE** | Open the search (4.4.4) |
| **F3**, **F5**, **F7**, **F8** | Other view |

4.4.2 **R** reads the whole file, calculates the SHA-256 and stores the size, date and header of the file again in
`boot.cfg`. The result shows in the note line and in the badge.

4.4.3 **V** opens the Picture page (`Settings > Picture`, 8.4) from every view. The page lists `Auto` and the modes that the screen names, each with its refresh rate and the tags `now` and `native`. Browsing applies nothing. **RETURN** on a mode puts it up and starts the question `Keep this picture?`: **RETURN** or any key keeps the mode and stores it as the default, **LEFT** or **ESC** goes back at once, 8 s without a key goes back (8.4.8). **LEFT** or **ESC** closes the page.

4.4.4 **C=** + **SPACE** opens the search over the page (a USB keyboard: the **WIN** / **CMD** key and **SPACE**). It finds the pages, the rows of the pages and the keys of the WiFi page by their names in the menu, each with its place (`F8 Settings > WiFi`), never a file, a folder or a boot menu entry. Type to search: all words must be in the name or the path, a name that starts with the word comes first, the rows of the page you are on come before equal hits. With nothing typed the search shows the last five rows you opened in this session. **UP**, **DOWN**, **+**, **-** and the page keys move through the hits (8 rows at a time; the footer shows `n of m`), **DEL** takes a letter back. **RETURN** opens the page of the hit and selects its row; for a button or a key it then does what **RETURN** or that key does there, with the page's own question. A row that cannot be used now shows why, and **RETURN** does nothing. **ESC**, **RUN/STOP**, the left-arrow key or **C=** + **SPACE** again close the search (**CRSR LEFT** does nothing); while it is open every key belongs to it, its foot is the only key bar, and it does not open in a text field, a question or the Picture page.

![The Picture page: Auto and the modes that the screen names, each with its refresh rate and the tag now](img/host-picture-page.png)

*Figure 4-1a. The Picture page (V). The screen of this picture offers three modes.*

## 4.5 Start an entry

4.5.1 To start an entry:

1. Press **UP** or **DOWN** to select the entry.
2. Press **RETURN**.

4.5.2 For a `.cfw` or `.ue2` entry, the host asks `Start full firmware?`. Press **RETURN** to start. Any other key
cancels. A `.cor` and a large `.cor` start without a question.

> **WARNING** A full firmware replaces the host. The way back is to switch the power off and on. The board then starts
> the host again.

4.5.3 The start screen shows one progress bar for the whole start, its percent, and one line of text that changes with
the phase:

| Phase | Text |
|---|---|
| Check the firmware image or the bundle | `Checking the firmware image...` / `Checking the core...` |
| Read the core from the SD card | `Reading the core from the SD card...` |
| The core is in the flash already | `Checking the flash...` |
| Copy a full firmware to the flash | `Copying core to flash...`, then `Copying core to flash: application` |
| Hand over | `Handing over...` |
| Reload the FPGA | `Restarting...` (a full firmware) / `Starting the core...` |

![The start page of a core: one bar, one line of text](img/host-start.png)

*Figure 4-3. Start of a core.*

4.5.4 While the host can still stop the start, the screen shows `RUN/STOP or ESC stops the start`. Press **ESC** or **RUN/STOP**
to stop. A stop works until the handover. The host does not hand over after a stop.

4.5.5 If a step fails, the screen shows the reason and `Any key returns to the menu.` For an entry that was refused while the host
read the file (missing, changed, damaged), the text adds `Press R on the entry in the menu to check it again.`

4.5.6 A full firmware (and a large `.cor` of our own with `Core program` = `Flash`, 8.2.6) starts by a power cycle: the host arms a one-shot record and the board starts the
core from the flash drive without the host application. The boot ROM does not apply `Protect Flash from updates` to a core
started this way. Only when the power cycle cannot be done and the host hands over by itself, the host protects the first 4 MiB of
the flash first when the setting is on (8.5). If the protection does not take, the start is refused and the text reads `the
flash could not be protected (...); nothing was started`.

## 4.6 Nothing starts by itself from the menu

4.6.1 The menu never starts a core on a timer. Earlier versions had an autostart countdown; the setting, its delay and the countdown line are gone. A core starts from the menu only when you press **RETURN** (or the web page or the service starts it). The boot behaviour (4.7) decides what the power-on does before the menu is built.

4.6.2 A start at power-on asks nothing (the question of a patch, 4.7.6, excepted). A start from the web page asks as RETURN does: a `.cfw` or `.ue2` entry asks `Start full firmware?` on the screen, and an answer by the service is `no` after 60 seconds.

## 4.7 Boot behaviour at power-on

4.7.1 The Settings page (8.2) holds the boot behaviour `Auto`, `Last` or `Menu`. `Auto` starts the auto core, `Last` the core that was started last, `Menu` brings up the menu. At every power-on the host application runs first. It reads `boot.cfg` (it waits up to
1.5 s for the flash disk), shows `Starting <name>` for 1.5 s while it reads the keys **C=** and fire, then decides in this order. The first rule that applies wins:

| Order | Condition | Result |
|---|---|---|
| 1 | `boot.cfg` cannot be read | Menu with the note `boot.cfg could not be read - menu` (a held key shows no note) |
| 2 | A core asked for the menu (`Return to host menu`) | Menu |
| 3 | **C=** held | Menu |
| 4 | Fire on joystick port 1 held | Menu |
| 5 | The boot behaviour is `Menu` | Menu |
| 6 | The first start of a new installation: `host.cfg` did not exist, and the mark of the setup wizard could be written (3.2.4) | Menu with the setup wizard |
| 7 | `Auto`: no auto entry. `Last`: no core recorded, or the recorded core is not in the menu any more | Menu with a note |
| 8 | The file of the core to start is missing | Menu with a note |
| 9 | The file changed | Menu with a note |
| 10 | The entry is refused (contract, host, no bundle) | Menu with a note |
| 11 | The config to start with is a patch (`.txp`) and its ESP32 question is due (4.7.6) | Menu; the core starts at once with the question |
| 12 | None of the above | The core starts at once, with its patch if its config is one |

`Auto` starts the auto entry with its auto config. `Last` starts the core that was started last with the config it had then (`No config` too). A full firmware (a `.cfw` or a `.cor` made from one) starts through the ESP32 power cycle in both (T290, T297), a large `.cor` of our own only with `Core program` = `Flash` (8.2.6); a core that loads through the ICAP starts without it.

4.7.2 The menu shows a note for the rules 1 and 7 to 10. Under `Last` the notes of the rules 8 to 10 begin with `Last core:` instead of `Auto core:`:

| Rule | Note |
|---|---|
| 1 | `boot.cfg could not be read - menu` |
| 7 | `No auto core is set` (`Auto`), `Last core: none yet or no longer in the menu` (`Last`) |
| 8 | `Auto core: file missing` |
| 9 | `Auto core: file changed (press R to check it)` |
| 10 | `Auto core: refused (see its badge)` |

The rules 2 to 6 show no note, except the keys of rules 3 and 4 during the staging. If **C=** or fire stops a start during the staging, the note reads `Menu: C= was held` or
`Menu: fire on port 1 was held`. If a direct start fails, the note reads `Direct start failed: <reason>`.

4.7.3 The keys are read for 1.5 s from the moment the `Starting` line is up (0.5 s when no core is to start). Hold **C=** or the fire button from power-on. The keys
are read again during the staging up to the jump. A key then stops the start before anything is loaded.

4.7.4 While the host decides, the screen shows the line `Starting <name> - hold C= for the menu` (two lines when the name is long). While the host waits for the medium of the auto file the line reads `Waiting for <medium> - hold C= for the menu`. A direct start
does not start the graphics of the menu. An auto file on SD or USB that is not there yet is waited for up to 30 s
(a USB stick can take that long).

4.7.5 A direct start does not check the file again (SHA-256 and flash compare). It uses the check made when the entry was
added.

4.7.6 A patch as the auto config starts at power-on like any other config. The question `Boot anyway?` (the module's ESP32 firmware is older than the patch needs, or could not be read) comes only when no **Y** was ever given for this patch: after **Y**, the host remembers the patch with the module version (`/Flash/trx/txp.cfg`) and starts it without a question at power-on, from **RETURN** and from the network. A **Y** given while the module's version could not be read is remembered for the patch whatever the version is later. A known module version that was never answered with **Y** and is older than the patch needs asks again. When the question is due at power-on, the menu comes up and starts the auto entry at once: **Y** starts it, **N** stays in the menu.

## 4.8 Menu picture

4.8.1 The host saves the picture of the settled menu in `/Flash/menu.snap`. At the next start into the menu, it shows the
saved picture at once, while the menu is built. Keys pressed meanwhile are kept and handled in order.

4.8.2 The host saves the picture when all of these are true for 2 s without change:

- the Boot menu is open,
- the note line is empty and no entry is being checked,
- the first entry is at the top and the auto (or the first) entry is selected.

4.8.3 The host shows the saved picture only if it matches the current state: the text of `boot.cfg` and the boot behaviour of `boot.state` (not its `last=` line), the picture mode and
the build of the host application. Otherwise the host ignores the file. A picture of more than 1 MiB is not saved.
The picture is the 960 x 540 canvas: in the compact modes (4.10) it is not saved, and the first picture at the start is the splash.

4.8.4 The file is not a setting. You can delete it.

## 4.9 What the host does when it starts a core

4.9.1 For a `.cor` the host checks the bundle (SHA-256, contract), switches the old core off, sends the partial bitstream
of the core through the ICAP, hands over and jumps to the application of the core.

4.9.2 For a full firmware the host copies the image into the flash drive area, checks it, hands over and reloads the FPGA.

## 4.10 Compact layout (modes narrower than 960 px)

4.10.1 The menu is a canvas of 960 x 540 pixels. A mode that is 960 or more pixels wide shows it at a whole factor, centred in the mode: factor 2 at
1920 x 1080, factor 1 at 1280 x 720, 1024 x 768 and 1280 x 1024. A mode that is narrower than 960 pixels gets a layout of its own, drawn at the width of
the mode and never cut: **576p** (720 x 540, centred with a black band of 18 lines above and below: a PAL TV on the analogue output shows
about 550 of the 576 lines, so all 540 fit), **480p** (640 x 480) and **800 x 600**. The core menus follow the same rule (11.1.8).

4.10.2 What changes in the compact layout:

| Part | Compact |
|---|---|
| Side bar | Narrower, with shorter names (`File Brow...`) |
| Header | A chip that would run into the title is left out |
| Footer | Two lines where the key list is long. The list of keys is not cut |
| Lists | Boot menu 6 entries (480p), 7 (576p) or 9 (800 x 600), 7 at 960 x 540; File Browser 11, 13 or 15 rows, 13 at 960 x 540. Long names are cut in the middle |
| File Browser | The list and the panel have half of the width each. A long value ends in dots |
| Pages (start, question, rename) | Centred in the mode |

4.10.3 Pick a mode on the Picture page (4.4.3). The host draws the menu again for the new mode; the selection, the open page and the note stay.

![The boot menu at 800 x 600](img/host-compact-800-menu.png)

*Figure 4-4. F1 Boot menu at 800 x 600 with three entries. The footer key list fits one line here; where it does not, it wraps to two.*

![The File Browser at 800 x 600](img/host-compact-800-browser.png)

*Figure 4-5. F3 File Browser at 800 x 600. The footer has two lines.*

![The boot menu at 640 x 480 (480p)](img/host-compact-480-menu.png)

*Figure 4-6. F1 Boot menu at 480p. The `app` chip is left out of the header, and a long name ends in dots in the middle (`Amiga 120...A, 68020)`).*

![The Settings page at 576p: the compact layout with the short value of the Picture row](img/host-compact-576-settings.png)

*Figure 4-7. F8 Settings at 576p. The canvas is 720 x 540; the 576 lines of the picture have a black band above and below. The value of `Picture` is the short form `screen: 576p / 480p`. A name or a value that does not fit ends in dots.*

## 4.11 Configs of a core

4.11.1 A core can have configs: files `<core folder>/configs/<name>.cfg` (the old media sets `<core folder>/media/<name>.mnt` count too). A name has 1 to 32 characters and no `/ \ : * ? " < > |`, no leading dot and no trailing blank. A core has up to 64 configs. A row that has configs shows the marker `C`.

4.11.2 Press **RIGHT** on a row of the Boot menu, or on a `.cor`, `.cfw` or `.ue2` in the File Browser, to open the list `<name> - start with`. The first row is `No config`; the cursor opens on the auto config of the entry, else on `No config`. **RETURN** on the row of the Boot menu starts the core with its auto config (4.11.4); this list is the way to start it with another config or with none. A firmware file (`.cfw`, `.ue2`) has no configs (the list says `Firmware file`). Its first row is `Start with its settings`: the firmware starts with the settings it had when it last ran, the first time with the settings that are in the flash (4.11.6).

| Key | Action |
|---|---|
| **UP**, **DOWN** | Pick a row |
| **RETURN** | Start the core with the config (`No config`: without, whatever the auto config is) |
| **A** | Make the config the auto config of the entry. **A** again clears it. `Auto`, `Last` and **RETURN** on the row use it. Not for a core that is not in the menu |
| **R** | Rename the config |
| **DEL**, **DEL** | Delete the config file |
| **LEFT**, **ESC** | Close the list |

![The list of configs of the VIC-20 entry: No config and three configs, the footer with the keys of a config](img/host-config-overlay.png)

*Figure 4-8. RIGHT on the VIC-20 entry opens its configs. The second row is selected: the footer shows A, R and DEL.*

4.11.3 The Edit menu shows the auto config (6.1.3) and sets it with **LEFT** and **RIGHT** (6.2).

4.11.4 A core with an auto config always starts with it: at power-on with the boot behaviour `Auto`, and with **RETURN** on its row (and from the web page and the service when no config is named). The boot behaviour `Last` starts the core with the config it was started with, `No config` included. The core that is started last and its config are stored in `boot.cfg` (`last=`; 8.9).

4.11.5 The row `Boot safe graphics mode`, after the configs and patches, starts the core once as a fallback (T294 D8): every setting has the host's default
(`System Mode` is the host's `System`, 8.4.1; otherwise the default of the core), no medium is mounted and no config is read; the picture is
`Auto`, `Scale` `Integer` and `Smoothing` `Off`. The core's `.cfg` gives no value and no medium, and the start writes nothing into it (the
`Scale` `Integer` of this start included). A setting the person changes in that session is stored at once, as in a normal start; the `.cfg` then
holds the changed value and keeps every other saved value and medium. A `Picture` that you choose and do not confirm goes back to the start's, and the
`.cfg` keeps its saved `Picture`. `Persist medium mounts` set to `Off` in that session removes the stored media, as in a normal start. Without a change
the next start has the saved values and media again. A `.cfg` that could not be read at that start is not written. The core says so in a note. A firmware file (`.cfw`, `.ue2`) has no such row.

4.11.6 Every stock firmware (Commodore, Gideon) keeps its settings in the same area of the flash. The host keeps a copy for each stock firmware. For a `.cor`
(converted or backed up), the copy is in its core folder: `settings/flash_config.bin`. For a firmware file (`.cfw`, `.ue2`), the copy is beside the file:
`<name>.<ext>.settings.bin` (for example `c64u-1.2.1.ue2.settings.bin`; a `.cfw` and a `.ue2` with the same name have a copy each). At each core start, the host first saves the settings that the stock firmware started last left in the flash, as the file of that
firmware. Then it writes the file of the stock firmware that starts into the flash. A stock firmware without a file starts with the settings that are in the
flash, and gets its file at the next core start. While the host saves or writes the settings, the start panel shows `Saving the firmware settings...`. The
last row of the list of a stock firmware is `Start with default settings`. It erases the settings area of the flash before the start: the firmware starts
with its own defaults, and the next core start saves them as its file. No file is deleted. When the stock firmware that started last is not there at the
next core start (deleted, moved, or its medium is not connected), its settings of that session are not saved. Until 30 seconds after power-on, the host first waits
for the medium of that firmware; the start panel shows `Waiting for <medium> to save the firmware settings - RUN/STOP skips`, and **RUN/STOP** or **ESC** stops
the wait. A direct start (4.7) shows no such line; there **C=** or fire stops the wait. When the wait is stopped, the settings of that session are not saved.
