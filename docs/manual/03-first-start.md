# 3. First start

## 3.1 Before you start

3.1.1 The host is installed (chapter 2). The medium holds the `.cor` files, normally in `/cores` (2.7).

3.1.2 The ROMs of the core that you want are in the folder of the core (chapter 12). The C64 cores need no ROM from you.

## 3.2 Open the host menu

3.2.1 At the first start after a new installation the menu comes up with the setup wizard (3.2.4), whatever the boot behaviour is. From the next start on,
the board starts the old firmware after an install (2.6.2). To open the host menu then, hold **C=** (or the fire button of joystick port 1)
from the power-on until the menu shows (4.7.3).

3.2.2 The host has five views. Each has a key on the C64 keyboard and on a USB keyboard:

| Key | View | Chapter |
|---|---|---|
| **F1** | Boot menu | 4 |
| **F3** | File Browser | 5 |
| **F5** | Edit menu | 6 |
| **F7** | Network | 7 |
| **F8** (**SHIFT** + **F7**) | Settings | 8 |

3.2.3 The header shows the address of the board (`LAN <address>` or `WiFi <address>`, the cable first; `no network` without an address), whether a USB stick (`USB`) and an SD card (`SD`) are present, the version of the host bitstream (`host <version>`, a test build adds its key) and the version of the host application (`app`, for example `0.2.0+1a2b3c4d`; a test build shows `<branch>@<commit>`) (4.1.5).

![The boot menu: three entries, the first has the tag auto](img/first-start-boot-menu.png)

*Figure 3-1. F1 Boot menu with three entries. The first has the tag `auto`: the boot behaviour `Auto` starts it at power-on. The header chips (here from the emulator and a development build: `app 0.3.0-dev+<commit>`, `host 0.3.0-dev+<commit>`, no network) are explained in 3.2.3.*

3.2.4 The setup wizard opens over the menu by itself only after a new installation. The start that makes `/Flash/trx/host.cfg` (the host makes it at
its first start) writes `Wizard=new` into its section `[Setup]`. An update of an installed host keeps that file, and a `host.cfg` without `[Setup]` counts
as `Wizard=none`, so the wizard never opens by itself after an update. A start by the recovery program shows no wizard; the next normal start does.
Before the menu opens the wizard, the host writes `Wizard=none`: **ESC**, the last page and a power cycle all end it for good. When that cannot be
written, the board starts as the boot behaviour says, without the wizard. `Wizard=update` opens the update flow once in the same way: what the update
changes and the ROM page (3.2.8). The updater writes `Wizard=update` when it has installed an update over an installed host: the update package
(`.ue2`, 2.5.3) and the update from a `.txu` (9.3.7). The host also compares itself: it keeps the version of the host application that ran last in `host.cfg`, `[Setup]`, `Version`, and a start that finds another version there (no `Version` at all counts as another; a different build stamp counts too) writes `Wizard=update` and stores its own version, so the update flow plays once however the files came, a copy by hand to the SD card included. A new installation (no `host.cfg`) is not an update: it shows the setup wizard. **F8** > `Setup` opens a list: `Whole setup` runs all pages, the rows under it play one tour by itself (3.2.9); it does
not change `Wizard` (8.11). A `host.cfg` that cannot be read shows no wizard by itself.

3.2.5 The wizard has one page per step. A page is a panel in the content area over the live menu: the rail, the header and the key bar stay visible. The title is `Setup <n>/<N> - <step>` (`Update <n>/<N> - <step>` in the update flow, 3.2.8); `<N>` counts the steps this board shows.

| Step | What it shows and does |
|---|---|
| Welcome | What the setup covers, and that the keys of the boot menu tour act for real |
| System Mode | Only when the EDID of the screen names no 50 Hz mode. The cores that have the setting `System Mode`, each with the value in force (`(its own)`: the core's saved value). `Set System Mode to PAL-60` stores `PAL 60 Hz` as the host's `System` (8.4.1); every core without its own saved `System Mode` starts in PAL-60. `Leave System Mode as it is` changes nothing. A core with its own value keeps it: start it once with `Boot safe graphics mode` (4.11.5) and set `System Mode` in its menu; the change is stored at once (4.11.5: the safe start itself stores nothing) |
| Core folders | The layout of one core folder: `<name>.cor`, `<name>/` with `<name>.cfg`, `roms/`, `saves/`, `configs/`. A line above the two choices names the cores that have no folder, as many as it holds, then `and <n> more`. The two choices: `Make the missing folders` makes their folders (what exists stays), `Leave them as they are` changes nothing. Without a missing folder there are no choices. Then the folder tour shows the File Browser in one core folder (3.2.9) |
| ROMs | Every core with a pictogram, its name and its file: `OK` (green) has every ROM file it needs, a number (red) is the count of missing files. Before the file stands its medium when that is not the SD card (`Usb0 amiga.cor`). A list longer than the page shows its position on the right of the first text line (`1-11 of 20`). The foot names each missing file of the selected core by its role and first name; then, while the two lines hold them, the other names that the core takes (VICE's names too, 12.1), or `(+<n> more names)`. Under it the folder `<core>/roms/`. The host reads the list each time the page opens: a file copied in meanwhile (FTP) shows after **LEFT** and **RETURN**. A scan stopped with **ESC** says so in the note. Then the ROM tour shows F8 > Cores and ROMs (3.2.9). The text above the list of the update flow leads with the count of the missing files |
| Boot menu | The boot menu tour over the real menu (3.2.9) |
| Done | What this run changed, one row per step that can change something (`System Mode`, `Core folders`): what it did, or `nothing changed`; then what the keys of the tour did (`Boot menu` `<core> taken in`, `Auto core` `<core>`, `Boot behaviour` `<value>`) |

![The ROM step of the setup wizard: one row per core with a pictogram, the foot names the missing file and the folder](img/host-setup-roms.png)

*Figure 3-2. Setup, ROM step (menu simulator, 720p). Red: the count of missing files. The foot names the C128's missing image with its four names and its folder.
`1-11 of 20`: the first eleven of the twenty cores are on the page.*

3.2.6 Keys of the wizard (the key bar shows them):

| Key | Action |
|---|---|
| **RETURN** | Next page; on a page with two choices (System Mode, Core folders) it first does what the selected choice says. The key bar names it: `RETURN apply and next` on the change, `RETURN next` on leaving it. On the last page it ends the wizard (`RETURN ends - F8 > Setup starts it again`) |
| **LEFT** | Previous page (not on page 1) |
| **UP**, **DOWN** | Move the cursor (System Mode and Core folders: the two choices; ROM page: the cores) |
| **+**, **-** | Page the ROM list |
| **ESC**, **RUN/STOP** | End the wizard on any page. The key bar shows `ESC ends - F8 > Setup starts it again` on page 1 and `ESC ends` on the pages after it |

3.2.7 The steps are data: the host has them built in, and a file `/Flash/trx/wizardFlow.toml` replaces them. The host reads that file each
time the wizard opens. `occasion` before the first step names when the file plays: `new` (the first start of a new installation), `update` (the first
start after an update), `hand` (F8 > `Setup`); a file without it is for `new` and `hand`. Each `[[step]]` has `type` (`info`, `picture`, `folders`,
`roms`, `tour`), `title` and `text`; `about` is the words of the step's row in the list of F8 > `Setup` (a step without it shows `a tour of this part of the real menu`); an `info` step can have `rows` (one string per row, `left | right`); the `picture` step names `setting`, `value`,
`yes` and `no`, the `folders` step `yes` and `no` (the two choices: `yes` makes the change). `tour = "<name>"` plays a tour after the page, under the same
number; a step of type `tour` is only the tour. A file that does not parse runs the built-in steps; the note of page 1 names the line.

3.2.8 The update flow is built in too; a file `/Flash/trx/updateFlow.toml` replaces it (its `occasion` is `update`). The host takes for each occasion
the first of `wizardFlow.toml` and `updateFlow.toml` whose `occasion` names it, else its built-in flow. Its three pages are titled `Update <n>/3`: `What is new`; `ROMs`, which leads with the
count from the live list (`3 ROM files are missing for VIC-20.`, or `No ROM file is missing.`); `Done`, which lists what this update changed on the machine (its `rows`), then, under
`Changed in this run`, what you changed during the run, if anything.

3.2.9 A tour shows the real menu. A small panel lies over the page; a frame in the colour of the `host` label marks the element the panel talks about (a
row, a key of the key bar, an item of the rail, a row of F8). The title is `Setup <n>/<N> - <tour>`; inside the whole setup that is the only counter, the run's. A tour played by itself (8.11) has the tour's own title and shows its position at the right
(`2/10`). The page under the panel is live: in a step that waits for a key, that key acts for real. The host has three tours:

| Tour | What it shows | Keys that act |
|---|---|---|
| Core folders | The File Browser in `cores/` of the first medium that holds a core (the SD card, then USB) and in one core folder; with no core folder on any medium (no core, or the folders were left out) the steps show their text without a mark over `cores/`: what `roms/`, `saves/` and `configs/` hold | - |
| ROMs | F8 > Cores and ROMs: the first core's line (the ROM files it needs and has, its saves, what is missing), the first core that misses a ROM with each missing file by one name (`(or another name)` where it takes more), where the file goes (VICE's names work, 12.1). A core whose line says `no folder yet` is named only on that line; without a core that has its folder and misses a ROM the tour says so | - |
| Boot menu | A row and its state, its configs; **F3**, then **A** on a core that is not in the menu takes it in (the tour adds none itself); **F5**, then **A** makes a core the auto core; **RIGHT** on `Boot behaviour`; C= at power-on; C= + SPACE | **F3**, **A**, **F5**, **A**, **RIGHT** |

Keys of a tour step (the key bar names the ones that work, each with its word: `F3 open    RETURN skip    LEFT back    ESC ends`, `RIGHT change`):

| Key | Action |
|---|---|
| **RETURN** | Next step; in a step that waits for a key: skip it, nothing is done. Never the page's own RETURN (it starts no core) |
| **LEFT** | Previous step; the page it needs comes up again |
| **ESC**, **RUN/STOP** | End the setup |
| The key the step waits for | Acts on the page; the tour goes on when it did something |
| **UP**, **DOWN** where the step lets them through | Move the cursor of the page |
| Any other key | Nothing; the panel says which key to press |

An element that is not on the page now (a row out of the window, a core without configs) is not marked; the panel shows the step's own text, which
also says what an empty page means (`No C on any row: no core has one yet.`), in the middle unless the middle hides a row. The panel keeps clear of the
element, the row it is in, the cursor's row, the status line and the key bar: beside the element when that covers no text, else where it hides the least
of the rows (their names, values and tags), a page's title and hint lines before any row; it takes the full width of a 480p screen, or a narrow column
between two columns of text, when that hides less. Each tour is a file of its own: `/Flash/trx/tours/<name>.toml` (`folders`, `roms`, `menu`) replaces the built-in tour. Its
`title` before the first step names it; its steps are `mark` (the panel and the frame, RETURN goes on) and `do` (waits for a key) with `text`, `anchor`
(the element: `nav:<intent>`, `key:<intent>`, `row:sel`, `row:#<n>`, `row:<name>`, `row:$cells` (the first line of Cores and ROMs that has cells: a core, not the heading), `part:auto|config|state|path|missing` (`missing`: on F8 > Cores and ROMs, what the first core that misses a ROM names after `missing`), `item:<row>`, `status`, `title`), `goto`
(the page it needs: `nav.menu` ... `nav.settings`, `set.cores_open`, a row of F8 such as `settings.boot`, `browse:<folder>`), `wait` and `allow` (intent
names, 4.7) and `hint`. A key that deletes, formats, updates or starts a core can never be waited for or let through; an anchor, `goto` or intent the host
does not know is left out, the step runs without it and the console names the line.

## 3.3 Add a core

3.3.1 The installer has added the cores that it copied (2.4.6). If a core is not in the menu, add it:

1. Press **F3**. The File Browser opens.
2. Press **RETURN** on a medium. Press **RETURN** on the folder `cores`. **LEFT** goes up one folder.
3. Select the `.cor` or `.cfw`. The right panel shows the manifest of the file (5.3).
4. Press **A**.

3.3.2 The host checks the bundle (SHA-256 and host contract). The note line reads `<name> is in the boot menu`. The menu holds up to 32
entries.

3.3.3 The host refuses a bundle that is built for another host contract or routed against another host. The note line says why (5.4.5).
The file cannot be added. Use the `.cor` files of the release that you installed.

## 3.4 Set the default and the boot behaviour

3.4.1 Press **F5**. Select the entry that should start by itself. Press **A** (6.2).

3.4.2 To start the default at power-on, keep the boot behaviour `Auto` (8.2). To start the core you started last, set `Last`. To get the menu at every power-on, set `Menu`. Nothing starts from the menu by itself.

## 3.5 Start a core

3.5.1 Press **F1**. Select a core. Press **RETURN**.

3.5.2 The host shows the steps of the start (4.9). The core starts.

3.5.3 A core that misses a required ROM stays held. After about 10 seconds the screen names the missing file and its folder. Put the file
there (chapter 12). The core looks again and starts by itself.

## 3.6 No picture

3.6.1 The host asks the screen for its modes (EDID) at the start and puts up the stored mode if the screen names it, else the best mode that the screen names (8.4.3). If the screen shows nothing, press **V**:
the Picture page of **F8** opens. It lists `Auto` and the modes that the screen names, or the standard television modes (576p / 480p, 1280 x 720, 1920 x 1080 and the others of the host) when the screen gives no EDID.
The cursor starts on the mode in force. **UP** and **DOWN** move the cursor and change nothing. **RETURN** or **SPACE** puts up the mode under the cursor. Without a picture, press **V**, **DOWN**, **RETURN**.

3.6.2 After a new mode comes up, the host waits 8 s for a key. Any key keeps the mode (the first key is spent on that). **LEFT**, **ESC** or no key within 8 s puts the previous mode back (8.4.8).

3.6.3 A mode that you keep is stored in `/Flash/trx/host.cfg` (8.4.1). Without a stored mode, the host asks the screen what it can do (8.4.3).
When you connect another screen, the host follows within about a second (8.4.7).

3.6.4 A mode that is narrower than 960 pixels (576p / 480p and 800 x 600) gets a compact layout of the host menu and of the menu of every core:
the same pages, narrower side bar, a footer of two lines where the key list is long, a shorter list. Nothing is cut at the right (4.10).

3.6.5 The host menu is HDMI only. The C128 core has an analogue output (S-video and composite, T140). It is built and benched. Its board check is open: the colours and the picture position are not confirmed. The core menu
of `trx64u` has the row `Analog video mode`. With every other core the analogue output stays black.

## 3.7 Back to the host

3.7.1 In the menu of a core on the common application: **F8** System (on the C64 keyboard **SHIFT** + **F7**), `Return to host menu`. No power
cycle is needed. The core first writes its media back; a medium that cannot be written back keeps the core. The entry is there only when the core application finds the ICAP loader of the host (the board has the loader for it). If it is not on the System page, use 3.7.2.

3.7.2 A core without this entry (the TRX64 cores `trx64u` and `trx64uk`): switch the power off and on (11.2.4). Hold **C=** to get the menu.

3.7.3 A full firmware (`.cfw`) replaces the host until the next power cycle (13.2).
