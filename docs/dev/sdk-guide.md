# The TRX64 SDK, step by step

This guide takes you from nothing to a `.cor` of your own core with the TRX64 SDK: get the SDK, install the tools, build the example,
set up the files of your core's app, build the app, check its menu, test it, check its registers, pack the `.cor`, start it on the board.
Each step has its command and the result to expect.

The reference is inside the package: `README.md` (its folders and tools) and `api.md` (the API contract). The application in depth is
[Writing a core application](core-app-guide.md); the gateware is [Building your own core](core-guide.md). This guide does not repeat them.

**The worked example** is the core `ddt_novic` ("DDT Look Ma, No VIC"), the smallest core of this repository with an app of its own:
three TOML files and one source file. You copy it, then make it yours.

**What was run.** The steps were run on 2026-11-28 with SDK 0.6.0 (`sdk-0.6.0-3624ec20`). The tag at each command says where:

| Tag | Meaning |
|---|---|
| **[Mac]** | Ran on a Mac (macOS 27, Apple silicon, Apple clang 21, Python 3.12, GNU Make 3.81). The result shown is the output of that run. |
| **[CI]** | Needs the RISC-V compiler, which the Mac did not have. The command and its result are the pipeline's (`ci/lane.sh`): the SDK lane's step `test` (`tools/sdk_check.sh`) for the example, the job `ddt_novic (B)` of the run of `main-3624ec20` for the core. |
| **[Board]** | Needs the board. Not run for this guide; the keys and messages are read from the host application's code. |

A starter core in a repository of its own, which only shows its menu, is planned as a later stage.

## 1. Get the SDK

1.1 This repository's pipeline publishes the SDK. A push to `integration` or `main` that changes the package publishes a pre-release
`sdk-<version>-<commit>` on [trx64mc-builds](https://github.com/Jondalar/trx64mc-builds/releases). It holds `trx64-sdk-<version>.tar.gz`,
the sub-app `unzip.u2a` and `SHA256SUMS`.

1.2 Take the newest. This guide uses `sdk-0.6.0-3624ec20`: SDK 0.6.0, base API 4.0, built from the same commit as the package `main-3624ec20`.

1. Make a working folder. Download the package and its checksums. **[Mac]**

   ```sh
   mkdir trx64 && cd trx64
   R=https://github.com/Jondalar/trx64mc-builds/releases/download/sdk-0.6.0-3624ec20
   curl -LO $R/trx64-sdk-0.6.0.tar.gz
   curl -LO $R/SHA256SUMS
   shasum -a 256 -c SHA256SUMS --ignore-missing
   ```

   Result: `trx64-sdk-0.6.0.tar.gz: OK`.

2. Unpack it. Set `SDK` to its folder. **[Mac]**

   ```sh
   tar -xzf trx64-sdk-0.6.0.tar.gz
   export SDK=$PWD/trx64-sdk-0.6.0
   head -2 $SDK/VERSION
   ```

   Result: `sdk 0.6.0` and `base_api 4.0`. The line `commit` names the source commit.

## 2. Install the tools

2.1 You need:

- Python 3. The tools use only Python's own modules.
- GNU make and a host C++ compiler (`c++`): the native tests and the menu simulator.
- SDL2, for the menu simulator only: `brew install sdl2` on a Mac.
- A RISC-V GCC for 32 bit **with the newlib C library**, for the link of the app. The pipeline's build image uses the xPack
  `riscv-none-elf-gcc` 11.3.0-1, linked under the names `riscv32-unknown-elf-*`. Set `RV_PREFIX` to the prefix of yours
  (default `riscv32-unknown-elf-`). Use that version: GCC 12 and later reject the CSR instructions of `appsvc.cc` under
  `-march=rv32im`; the SDK builds its app with the build image's compiler only.
- Pillow (`pip install pillow`), only for an icon given as `.png`.

2.2 A RISC-V compiler without newlib does not work. Homebrew's `riscv64-elf-gcc` stops at
`fatal error: stdint.h: No such file or directory` (section 11).

1. Check what you have. **[Mac]**

   ```sh
   python3 --version; make --version | head -1; c++ --version | head -1
   pkg-config --modversion sdl2
   ${RV_PREFIX:-riscv32-unknown-elf-}gcc --version | head -1
   ```

   Result on the Mac: `Python 3.12.11`, `GNU Make 3.81`, `Apple clang version 21.0.0`, `2.32.74`,
   and "command not found" for `riscv32-unknown-elf-gcc`. The steps that link are marked **[CI]**.

## 3. Build the example

3.1 The package carries an example core: a library of two source files (`example.cc`, `greet.cc`), its menu (`menu.toml`), a host
test, and the core's TOML A (`gateware/`), TOML B and description (`app/`).

1. Build the menu record. **[Mac]**

   ```sh
   cd $SDK/example
   make menu
   ```

   Result: `example.menu.bin`, 489 bytes. `python3 ../tools/descrec.py dump example.menu.bin` reads it back.

2. Run the host test. **[Mac]**

   ```sh
   make test
   ```

   Result: `test_example: ok`.

3. Link the example core's app. **[CI]**

   ```sh
   make app RV_PREFIX=riscv32-unknown-elf-
   ```

   Result: `appout/app.bin` and `appout/app.elf`. Without the compiler it stops at
   `riscv32-unknown-elf-g++: No such file or directory` (section 11).

4. Go back to the working folder.

   ```sh
   cd -
   ```

## 4. Set up the files of your core's app

4.1 A core's app is the first four rows of this table; they are the smallest set that builds. The last two belong to this repository's
pipeline:

| File | Called | What it holds |
|---|---|---|
| `sdk.toml` | TOML B | What the app is linked from: `[app]` (`name`, `toml_a`, `base_toml_a`, `base_blocks`, `desc`), `[sizes]` (optional maxima), one `[[library]]` per library (`sources`, `headers`, `register`, `exports`). `python3 $SDK/tools/app_build.py table` lists the `[sizes]` keys. |
| `gateware.toml` | TOML A | The registers of your gateware: `[io]`, `[identity]` and one `[[block]]` per register block, with its properties. The driver table and the linker symbols are made from it. |
| `desc.toml` | the description | `[core]` (`id`, `name`, `title`, `short_title`, `folder`, `store`), the picture, the tasks, the menu. It becomes record 6 of the `.cor`. It names registers as `"block.property"` of the TOML A. |
| `lib/` | the core's code | The sources and headers its `[[library]]` names: the descriptor and the hooks. |
| `tests/` | the core's units | In this repository only: the `tests` of a `[[library]]` and `tests/units.sh`, run by `tests/coreapp/run.sh`. Not in the package. |
| `ue2emu.toml` | the emulator profile | In this repository only: the emulator step of the pipeline reads it. |

4.2 `ddt_novic` compiles its descriptor into the app (`desc = "ddt_novic_desc"`) and carries its record too (`desc_record = true`).
The package's example has no descriptor in C++: its record and the library that `hooks` names are the core (package `README.md`,
"The app of a core").

1. Get the example core and its RTL from this repository. **[Mac]**

   ```sh
   git clone --depth 1 --branch main --filter=blob:none --sparse https://github.com/Jondalar/TRX64U-MultiCore.git trx64mc
   git -C trx64mc sparse-checkout set cores/ddt_novic cores/ddt_mandel/trx host
   ls trx64mc/cores/ddt_novic/app
   ```

   Result: `desc.toml gateware.toml lib sdk.toml tests ue2emu.toml`. The RTL (`cores/ddt_novic`, `cores/ddt_mandel/trx`, `host`) is for section 8.

2. Copy the four parts into the folder of your core. **[Mac]**

   ```sh
   mkdir mycore
   cp -R trx64mc/cores/ddt_novic/app/{sdk.toml,gateware.toml,desc.toml,lib} mycore/
   ```

   Result: `mycore/` holds `desc.toml gateware.toml lib sdk.toml`.

3. Make it yours. Change the names in all three TOML files and in `lib/` together:
   - `desc.toml`, `[core]`: `id` (four characters), `name`, `title`, `short_title`, `folder`, `store`.
   - `gateware.toml`: `[identity] id` (the same four characters) and the blocks of your registers.
   - `sdk.toml`: `[app] name` and `desc`, and the `[[library]]` `name`, `sources` and `headers`.
   - `lib/`: the descriptor and the hooks.

   When the record carries the TOML A, the app reads the ID and the build word from the identity block of the running bitstream at
   the start. When they are not the record's, the core stays held (`api.md` 6.14.13).

4.3 A cartridge console, with ROMs, media and pads. The `ddt_novic` files of 4.2 carry no ROM, no media slot and no pad. A console with a cartridge slot adds three kinds of declaration; the
ColecoVision (`cores/coleco/app`) is the smallest complete one, in two forms that say the same thing: `desc.toml` (the record) and
`lib/coleco.cc` (`const CoreDesc coleco_desc`, named by `[app] desc = "coleco_desc"` in `sdk.toml`, with `desc_record = true`).

| What | In `desc.toml` | In the library (`CoreDesc` field) | Code behind it |
|---|---|---|---|
| ROMs the user brings | `[[rom]]`: `role`, `names` (every file name accepted; a Commodore core adds VICE's names), `sizes`, `required`, `put_op` | `RomSpec roms[]` | `put_op` is an operation that takes the file as `ARG_BLOB` and writes it to the core (`op_put_bios`) |
| The media slot and its file types | `[[media]]` (`name`, `state`, `exts`, `mount`, `mounted_tasks`), one `[[filetype]]` with `[[filetype.action]]` per extension, `run_op` in `[core]` | `MediaSlot media[]`, `FileType filetypes[]`, `run_op` | the operations `*.cart_load` and `*.cart_eject`, and the state function `*.cartridge` that names the mounted file, all added in the `register` hook |
| Pads | `[pad]`: `output = "registers"`, `regs` (one register of the TOML A per player), `buttons`, `default`; `caps` has `"pad"` and `service_op = "pad.poll"` | `PadSpec` and the `pad.poll` service op | `needs = ["pad"]` on the core's `[[library]]` and a `[[library]] name = "pad"` with the SDK's pad sources (`pad.cc`, `hidpad.cc`, `pad_ops.cc`, `padwiz.cc`, `xinput.cc`, `usb_xinput.cc`, `pad_exports.cc`, `pad_board.cc`) |

Also in `cores/coleco/app/lib`: `hk_defaults.h`, the core's own copy of the default hotkey map (`[hotkeys]`, `&hk_console`), and the hooks
`init` and `release`.

How a cartridge reaches the core is the core's choice. The ColecoVision writes the image through a 16 KB aperture of its register block (`put_bank`
and `cart_put` in `coleco.cc`: the whole array is written, the image and then `0xFF`, so a smaller image never sees the one before). The app writes
only what the TOML A names; the register addresses come from the TOML A, never from the C++.

The BIOS and every cartridge image are the user's: no ROM or image goes into a repository, a `.cor` or a package.
Build and check this the way sections 5 to 8 do; `tests/units.sh` of `cores/coleco/app` shows the units a core of this kind has (the BIOS and
cartridge loads against a model of the register block, the mount slot kept in the `.cfg`, every menu key against its golden).

## 5. Build the app

1. Compile the description against the `[sizes]` of the TOML B. **[Mac]**

   ```sh
   mkdir -p out
   python3 $SDK/tools/descrec.py compile mycore/desc.toml out/desc.bin --maps $SDK/maps --sizes mycore/sdk.toml
   ```

   Result: no output, `out/desc.bin`, 507 bytes. It is byte for byte record 6 of the published `ddt_novic.cor`.

2. Generate the tables without a link. **[Mac]**

   ```sh
   python3 $SDK/tools/app_build.py build --sdk $SDK --toml-b mycore/sdk.toml --out out --src mycore/lib --record out/desc.bin --dry-run
   ```

   Result: `app_build: 0 sizes named in sdk.toml, 76 sources compiled for the core, 1 library sources`, and in `out/`:
   `drv/drvtab.h`, `drv/drvtab.c`, `drv/basetab.h` (the driver table), `io.ld` (the linker symbols), `lib/libtab_table.cc`,
   `lib/libslots.h` (the library table), `appsizes.h`, `blocks.txt`. `--dry-run` checks the TOML files and the record, finds every library source and writes these files;
   it compiles and links nothing.

3. Link the app. **[CI]**

   ```sh
   RV_PREFIX=riscv32-unknown-elf- python3 $SDK/tools/app_build.py build --sdk $SDK --toml-b mycore/sdk.toml --out out --src mycore/lib --record out/desc.bin
   ```

   Result: `out/app.bin` (the image the `.cor` takes), `out/app.elf`, `out/app.map`. The pipeline's `ddt_novic` app is 1,308,796 bytes.

5.1 Inside this repository a core's app is built with `tools/sdk_core_app.sh <package .tar.gz> <core id> <out dir> [--no-link]`. It
unpacks the package, compiles `cores/<id>/app/desc.toml`, runs `app_build.py build`, links, and checks the link map against the TOML B
(`tools/libtab.py mapcheck`). `--no-link` stops after the `--dry-run`: that is step 5 (`needs`) of a core's lane in the pipeline;
the full run is step 6 (`build`).

- `--no-link` **[Mac]**: `sdk_core_app: ddt_novic: generated, not linked (--no-link)`.
- The full run **[CI]**: `sdk_core_app: ok: ddt_novic: 1308796 bytes from trx64-sdk-0.6.0, blocks: cart_regs icap_id icap_data icap_enable icap_count partition audio_master ident irq ddr_cal geom machine video , link map checked`.

## 6. Check the menu in the menu simulator

6.1 The menu simulator shows the menu of your core on your computer, from `desc.toml`. A hook does nothing in it, and an operation
shows its row without running. The first start compiles the application natively; later starts compile only what changed.

6.2 **SDK 0.6.0 only; fixed from the next SDK release:** the package's simulator lacks three files and stops at `srclist: tools/core_toml.py lanes failed`
(section 11). Add them once: **[Mac]**

```sh
M=$SDK/menusim
B=https://raw.githubusercontent.com/Jondalar/TRX64U-MultiCore/main
mkdir -p $M/cores $M/app/sdkpkg/maps $M/host-app/software/components
curl -sSL -o $M/tools/core_toml.py $B/tools/core_toml.py
curl -sSL -o $M/host-app/software/components/u64_str.h $B/host-app/software/components/u64_str.h
cp $SDK/maps/*.map.toml $M/app/sdkpkg/maps/
```

1. Open the menu in a window. Change `desc.toml` and press **Cmd+R** (**Ctrl+R** elsewhere): the menu is built again.
   (Not run for this guide: it opens a window.)

   ```sh
   $SDK/bin/menusim --desc mycore/desc.toml
   ```

2. Or run it without a window: press keys, write a picture. **[Mac]**

   ```sh
   $SDK/bin/menusim --desc mycore/desc.toml --keys F1 --shot menu-f1.png
   ```

   Result: `menusim: ddt_novic (DDT Look Ma, No VIC), mode 1080p 1920x1080, menu mycore/desc.toml`,
   `key F1 -> area 0 tab 0 "Home" row 0`, and `menu-f1.png`: the Home page with the title, `352 x 200, scale 3` and the task `Reset`.

6.3 A tour of your core's menu (base 4.1, SDK 0.6.1, which also brings the menu simulator's `--tour` and `IDS`). A core can ship a tour: a small
panel over the real menu that marks one element per step (`api.md` 9.9). The application plays it at the core's first start and from F8 > Support > Menu tour.
It is the file `tours/menu.toml` of the core's folder on the card; pack it into record 8 with `cor_pack.py --files DIR`, where `DIR/tours/menu.toml` is the file.

1. Find the ids of the rows you want to mark: the key `IDS` prints the UI service's id of every row of the page and the tabs of the area. **[Mac]**

   ```sh
   $SDK/bin/menusim --desc mycore/desc.toml --keys IDS
   ```

   Result (ddt_novic): `F1 tab 1 Home  tab:home` and `row 0 Reset  item:task:reset`. A step names the row as `anchor = "item:task:reset"`.

2. Write `mycore/files/tours/menu.toml`: a `title`, then one `[[step]]` per step (`type` `mark` or `do`, `text`, `anchor`, `goto`, `wait`, `allow`).

   ```toml
   title = "Menu tour"

   [[step]]
   type = "mark"
   goto = "F1"
   anchor = "item:task:reset"
   text = ["Reset starts the machine again."]

   [[step]]
   type = "do"
   anchor = "nav:F8"
   wait = ["area:8"]
   text = ["Press F8 for the system page."]
   ```

3. Play it as the first start does, press keys, write a picture. **[Mac]**

   ```sh
   $SDK/bin/menusim --desc mycore/desc.toml --tour mycore/files/tours/menu.toml --first-start --keys RETURN --shot tour-2.png
   ```

   Result: `[core] tour: tours/menu.toml from the card, 2 steps`, and `tour-2.png`: the rail item F8 in a frame, the panel `Menu tour 2/2`
   with the text, and the key bar `F8    RETURN skip    LEFT back    <- ends`. A line `[core] tours/menu.toml line N: ...; the step runs without it`
   names an anchor or a key the application does not know; the step is then shown without it.

4. Pack the file with the core: add `--files mycore/files` to the `cor_pack.py pack` command of 9.2.

## 7. Test natively

7.1 A test of a library builds its sources with the host compiler against `$SDK/include`, registers the library against a fake
`LibApi` and calls its operations. The example's `make test` (section 3) is that pattern: read `$SDK/example/test_example.cc`.

7.2 A test of the registers builds with `-DDRV_PTR_HEADER='"drv_fake.h"'`. Every access of the generated driver table then lands in
one array, `g_drv_fake`, which the test defines (`api.md` 6.17.7).

1. Write the test. **[Mac]**

   ```sh
   mkdir -p mycore/tests
   cat > mycore/tests/test_regs.cc <<'EOF'
   #include <cstdio>
   #include "ddt_regs.h"

   uint8_t g_drv_fake[0x200000];

   int main()
   {
       DRV_machine_ctrl_WR(DDT_CTRL_HOLD);
       int bad = g_drv_fake[DRV_machine_ctrl_ADDR & 0x1FFFFF] != 0x01;
       bad += DDT_CTRL != 0xA0;
       bad += DDT_FB_ADDR != 0x01D00000u;
       printf("test_regs: %s\n", bad ? "FAIL" : "ok");
       return bad;
   }
   EOF
   ```

2. Build it against the driver table of section 5 and run it. **[Mac]**

   ```sh
   c++ -std=gnu++11 -Wall -DDRV_PTR_HEADER='"drv_fake.h"' -I $SDK/test -I out/drv -I mycore/lib mycore/tests/test_regs.cc -o test_regs
   ./test_regs
   ```

   Result: `test_regs: ok`.

7.3 In this repository a core's units are named in its TOML B (`tests = { unit = [...], service = [...], ui = [...], api = [...] }`)
and built by `cores/<id>/app/tests/units.sh` inside the shared harness `tests/coreapp/run.sh`. They need the repository.

## 8. Check the TOML A against the RTL

8.1 `rtl_check.py check` runs the I/O request through the VHDL and Verilog of the design and compares every block and property of the
TOML A with what the RTL decodes. For a partial core, `--bus` names the five ports of the core window and `--window` the part of the
I/O space the host hands to it. `--design` is the folder the paths of `--list` start from (`host/`). `api.md` 6.14.16 to 6.14.24 has the rules.

1. Run it on your core. **[Mac]**

   ```sh
   python3 $SDK/tools/rtl_check.py check --design trx64mc/host --list ../cores/ddt_novic/core_sources.tcl \
       --top layer2_ddt_novic \
       --bus layer2_ddt_novic:write=cw_we,read=cw_re,address=cw_addr,data=cw_wdata,response=cw_rdata \
       --window 0x101A0000:0x10000 --toml-a mycore/gateware.toml --maps $SDK/maps
   ```

   Result when every block holds: `rtl_check: <n> block(s), <m> properties agree with the RTL of <design>`, exit 0.
   For `ddt_novic` SDK 0.6.0 reports one finding and exits 1:

   ```
   rtl_check: block geom, property lines (dir r): byte +0x1 (0x101A0036) has no read in the RTL
   rtl_check: 1 finding(s)
   ```

   The RTL answers `GEOM_LINES[15:8]` there, which is 0 for 200 lines; the check counts a byte that answers the constant 0 as no read.

8.2 In this repository each core's lane checks the byte addresses with `tools/toml_a_list.py check <core>` (step 4, `compare`). It is not
in the package. **[Mac]**: `toml_a_list: ddt_novic: PASS (43 TOML A bytes, 43 decoded bytes) in 0.22 s`.

## 9. Pack the `.cor`

9.1 A `.cor` holds the core's bitstream, the app image, the description record and the icon. Its bitstream comes from building the
gateware ([Building your own core](core-guide.md)):

- A **partial** core is routed against one host in this repository's pipeline. Each routing is published as a pre-release
  `bit-core-<id>-<key>` with `<id>_partial.bit` and `<id>_full.bit`; its `manifest.json` names the `host_key`. Pack it with `pack`.
- A **large** core is one full bitstream (`<id>_mono.bit`, pre-release `bit-mono-<id>-<key>`). Pack it with `pack-large`
  (package `README.md`, "Build a `.cor`").

9.2 On the Mac, `out/app.bin` was the app record of the published `ddt_novic.cor` of `main-3624ec20`, the pipeline's link of the same
commit. Packed with `--version 0.1.0-dev+3624ec20`, the result was byte for byte the published `ddt_novic.cor`.

1. Get the bitstreams and read the host key from the full bitstream. **[Mac]**

   ```sh
   mkdir bits && cd bits
   B=https://github.com/Jondalar/trx64mc-builds/releases/download/bit-core-ddt_novic-62030a6e99a95682
   curl -LO $B/ddt_novic_partial.bit
   curl -LO $B/ddt_novic_full.bit
   curl -LO $B/SHA256SUMS
   shasum -a 256 -c SHA256SUMS --ignore-missing
   cd ..
   python3 $SDK/tools/cor_pack.py hostkey bits/ddt_novic_full.bit
   ```

   Result: `ddt_novic_full.bit: OK`, `ddt_novic_partial.bit: OK`, then the host key `ce06145b`.

2. Check that the app and the heap its libraries keep fit. **[Mac]** (with the app of 9.2)

   ```sh
   python3 $SDK/tools/cor_pack.py heap out/app.bin --core ddt_novic --sizes mycore/sdk.toml --heap 0
   ```

   Result: three lines, the last `heap (ddt_novic): libraries keep 0 of 11494288 bytes, 11494288 left`. `--heap 0` gives the app the
   memory left behind its image.

3. Pack. **[Mac]** (with the app of 9.2)

   ```sh
   python3 $SDK/tools/cor_pack.py pack -o ddt_novic.cor --name "DDT Look Ma, No VIC" --version 0.1.0 \
       --partial bits/ddt_novic_partial.bit --app out/app.bin --host-key ce06145b \
       --sizes mycore/sdk.toml --heap 0 --desc mycore/desc.toml --icon trx64mc/cores/ddt_novic/logo/icon.rgb565
   ```

   Result: the three heap lines and `ddt_novic.cor: 2308808 bytes`.

4. Check the bundle. **[Mac]**

   ```sh
   python3 $SDK/tools/cor_pack.py check ddt_novic.cor --contract 2 --host-key ce06145b
   ```

   Result: the manifest (`"name": "DDT Look Ma, No VIC"`, `"host_key": "ce06145b"`, `"contract": 2`, sizes and SHA-256), exit 0.

## 10. Put it on the board and start it

10.1 A partial core starts only on the host it was routed against. Install the host of the same pipeline run (here the package
`main-3624ec20`; [Manual](../manual/02-installation.md), chapter 2). The header chip `host` shows the host's version; a test build also
shows its key (`host <version> / <key>`).

1. Copy `ddt_novic.cor` into the folder `cores` of a USB stick or an SD card. **[Board]**
2. Open the host menu. Press **F3**. Open the medium and the folder `cores`. Select `ddt_novic.cor`. **[Board]**
3. Press **A**. The note line says `DDT Look Ma, No VIC is in the boot menu`. (**S** starts the file once without adding it.) **[Board]**
4. Press **F1**. Select the entry. Press **RETURN**. The core starts. **[Board]**

## 11. Where it goes wrong

| Message | Step | Cause | Fix |
|---|---|---|---|
| `make[1]: riscv32-unknown-elf-g++: No such file or directory` and `app_build: the link of the app failed` | 3, 5 | No RISC-V compiler under that prefix | Install one (2.1), set `RV_PREFIX` |
| `fatal error: stdint.h: No such file or directory` | 3, 5 | A RISC-V compiler without newlib (Homebrew `riscv64-elf-gcc`) | Use a compiler with newlib (2.1) |
| `csrc mstatus: extension zicsr required` | 3, 5 | GCC 12 or later (xPack 12 and up) | Use the build image's compiler, xPack 11.3.0-1 (2.1) |
| `FileNotFoundError: [Errno 2] No such file or directory: 'out/desc.bin'` | 5 | The folder `out` does not exist | `mkdir -p out` first |
| `app_build: the source ddt_novic.cc of a library of mycore/sdk.toml is in the package's base/ and in none of (no --src)` | 5 | `--src` is missing | Name the folder of your sources: `--src mycore/lib` |
| `sdk_core_app: FAILED: no riscv32-unknown-elf-gcc: the app of ddt_novic is linked with the compiler of the build image` | 5.1 | The repository's script without `--no-link` and no compiler | `--no-link`, or a compiler |
| `srclist: tools/core_toml.py lanes failed` | 6 | SDK 0.6.0: the simulator lacks `tools/core_toml.py` and a `cores` folder | 6.2 |
| `descrec: .../menusim/coreapp/gateware/shared.toml: .../menusim/app/sdkpkg/maps: No such file or directory` | 6 | SDK 0.6.0: the simulator lacks the module maps | 6.2 |
| `fatal error: '../../host-app/software/components/u64_str.h' file not found` | 6 | SDK 0.6.0: the simulator lacks `u64_str.h` | 6.2 |
| `menusim: SDL2 not found - brew install sdl2` | 6 | No SDL2 (from the code, not seen) | Install SDL2 |
| `rtl_check: block ..., property ... (dir r): byte +0x1 (...) has no read in the RTL` | 8 | The RTL does not read that byte, or answers a constant 0 there | Change the property or the RTL until the check passes |
| `refused: routed against host <key>, this host is <key>` | 10 | The partial was routed against another host (from the code) | Take the routing of your host's key, or install that host |
| `refused: built for another host contract` | 10 | The host has another contract (from the code) | Take the `.cor` and the host of one release |
| `The bitstream says it is the core <id>, this core's description is for <id>. They do not belong together. The core stays held.` | 10 | `[core] id` and the identity block of the bitstream differ (from the code) | Make them equal (4.1, step 3) |
