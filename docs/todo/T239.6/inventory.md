# T239.6 (reopened, D16) - inventory: the host menu against the SDK's pattern library

Read-only, code only. Tree: `integration` at 6fad73777 (2026-12-16). No build, test, emulator or simulation was run.
Counts of key words come from a one-off script that read C/C++ string literals outside comments (and TOML strings outside `#` lines); it was not kept.

Terms: "SDK" = what the core app's base compiles (`coreapp/src`, `uicore/`, `app/view`, `app/edit`). "Host menu" = `host/app/lib/hostui.cc`
(drawing) plus the host's headless model `host_core*.cc` (what it draws), `hostdecl.cc`, `menurows.cc`, `menukeys.cc`.

Main fact up front: the host draws its whole screen with raw LVGL calls in ONE file (`hostui.cc`: 606 lines with `lv_`; the only other host
files with `lv_` are `legacy.cc` and `coreboot.cc`, 2 each). Of the shared view layer `app/view/trxview.h` ("The shared view layer of both
applications", trxview.h:1) the host uses only primitives and containers: `trx_box`/`trx_txt` (wrapped as `box`/`txt`, hostui.cc:280-288),
`trx_overlay`, `TrxPage`/`trx_page_hide`, `trx_pbar`, `trx_splash_*`, `trx_find_*`, `trx_theme`, canvas calls. It never calls `trx_shell`,
`trx_row*`, `trx_status_row`, `trx_setting_row`, `trx_head`, `trx_kicker`, `trx_btn`, `trx_kv_row`, `trx_window*`, `trx_chip` (measured: `rg -o
'trx_[a-z_0-9]+\('` over `host/app/lib` vs `coreapp/src/ui.cc`+`screens.cc`).

---

## 1. The SDK's pattern catalogue today

| # | Pattern | Where it is implemented | One implementation, or copied / literal at call sites |
|---|---|---|---|
| 1 | Screen frame: top bar (product, section, activity, chips), rail of areas, tab strip, content pane, foot | `trx_shell` (app/view/trxview.h:95; `TrxShellInfo` :78-87, `TrxRoute` :68-72), fed by `shell_info` (coreapp/src/ui.cc:133-206) and `build_route` (ui.cc:221-253) | ONE (`trx_shell` called from ui.cc:1166, 2165; screens.cc:1788, 1966). Literals in the feed: product "TRX64" (ui.cc:137), `footer_left = "R/S  CLOSE"` (ui.cc:184), section "/ APP" (ui.cc:186) |
| 2 | Page / tab (F key = area, number = tab; hidden tabs = pages a row opens) | `MenuTree` areas/tabs (coreapp/src/menutree.h:84-127; `MenuTab` :91, `MenuArea` :104), built by `menu_build_for` (menutree.h:160, menutree.cc:1047) from the descriptor + `menu.toml` record + library contributions; route grammar menuctl.h:4-6; hidden/`show` tabs menuctl.cc:4313-4340; app mode (no rail) `MenuCtl::set_app_mode` menuctl.h:127, `TrxRoute.app_mode` trxview.h:71 | ONE |
| 3 | List row with value and badge | `TrxRow` (trxview.h:115-123: label, value right, selected, strong, dim, `mark` = reset ring, `heading`) via `trx_row_at`; `TrxStatusRow` (trxview.h:197: tone dot, title, meta word); `TrxSettingRow` (trxview.h:208: switch or value, ring); the row data from `MenuCtl::row` (menuctl.h:114) and `MenuCtl::item` (menuctl.h:166-186, `Item`: title/sub/chip/value/kind/tone/toggle/bkey/reset); file row `FileMgr::BrowseRow` with badge [A]/[C]/[P] (filemgr.h:24-28) | ONE primitive per kind. Callers: flat list ui.cc:1204-1217, list view ui.cc:874, layouts screens.cc:410 (`trx_setting_row`), :413/:1154/:1316 (`trx_status_row`) |
| 4 | List window and scroll position | Drawing: `trx_window` / `trx_window_h` (trxview.h:240-247, `TRX_SCROLL_MARGIN 2` :242), used ui.cc:391, :772; screens.cc:556, 994, 1011, 1028, 1049, 1130, 1307, 1864. Paging: `listwin_fix` / `listwin_page` (coreapp/src/listwin.h, `LISTWIN_MARGIN 2` :6), used menuctl.cc:1424-1460, 2304, 6159; appdlg.cc:621; find.h:278-290; menukeytab.cc:88 | TWO implementations of the same window rule (margin 2 in both). Position text "a-b of n" written 4 times: ui.cc:404-427 (adds "(n above, n below)"), menuctl.cc:1473-1488, screens.cc:692, ui.cc:1966-1967 (dialog) |
| 5 | Section heading | `TrxRow.heading` (trxview.h:122), `EK_HEADING` (menutree.h enum EntryKind), `MenuCtl::heading`/`title_row` (menuctl.h:117-118), group heading screens.cc:188 `group_title`; panel kicker `trx_kicker` (trxview.h:155) | ONE primitive; kicker words are literals at call sites: "MEDIA", "MACHINE" (screens.cc:844, 847), "SELECTED" (screens.cc:934, ui.cc:804) |
| 6 | Foot / key bar, and how key names are produced | `MenuCtl::footer_legend` (menuctl.cc:4055-4068) + `footer_legend_keys` (menuctl.cc:4093-4290): one hand-written string per state ("RETURN  YES   <-  NO" :4096, "TYPE   DEL  DELETE   RETURN  OK   <-  CANCEL" :4108, browser branch :4181-4217, list default :4233). Paging suffix "  +/- PAGE" literal (:4066). Fit: `legend_fit` cuts after the word "BACK" (ui.cc:70-90). Dialog hints literal (ui.cc:1990-1995); message pane foot literal "RETURN KEEP  <- BACK NOW" (ui.cc:2192). Only the core's own key-table rows get a key NAME from a table: `legend_key_name` (menuctl.cc:4071-4090; 0x1B -> "ESC", 0x11 -> "R/S"). A second name table for hotkeys: `g_keys` (hotkeys.cc:15-24: "RUN/STOP", "LEFT ARROW"), `pc_name` (hotkeys.cc:38: RUN/STOP -> "ESC" on a PC keyboard) | LITERAL at call sites. The base's own keys have no name generator: 26 `<-` literals inside `footer_legend_keys`, 51 more in status/prompt sentences of menuctl.cc (e.g. :956, :1106 "RETURN yes   <- no", :1643, :1828, :2710). The same key code is named "ESC" by `legend_key_name` and "<-" by the literals; the back intent `MI_BACK` is bound to `KEY_ESCAPE` (menukeytab.cc:120) |
| 7 | Pick list | `PickRows`/`PickRow` (picklist.h:15-26, picklist.cc 205 lines) behind `MenuCtl` pick modes (`pick_dyn_`, `PL_OP/PL_NODE/PL_LIST` menuctl.h:470-482; `begin_pick_list` / `begin_list_view`), drawn as flat rows or as the list view with side panel (`ui_listv` ui.cc:856, `listv_panel` ui.cc:801); folder/file picker `MenuCtl::begin_pick*` (menuctl.h:358-361); application dialog `AppDlg::choose` / pickers (appdlg.h:83-96), drawn in the question card (ui.cc:1946-1963) | Model one per kind; THREE pick routes (MenuCtl folder pick, PickRows list, AppDlg card) with their own legends |
| 8 | Question / confirm dialog | `MenuCtl::begin_confirm` (menuctl.h:352), `begin_confirm_job` (:328), `remote_ask` (:268): the question is a row ("RETURN yes   <- no", menuctl.cc:1104-1106) plus the foot (menuctl.cc:4095-4097). `AppDlg::buttons/confirm/buttons_timed/buttons_live` (appdlg.h:73-80) drawn as a card with YES/NO buttons and a seconds counter (ui.cc:1974-1989), a 50 % veil (ui.cc:2031-2035) | TWO drawings (a row in the list vs a card over a veil) |
| 9 | Text entry | Model `LineEdit` (app/edit/lineedit.h:9-15, shared with the host: lineedit.h:1-3). Drawing: `MenuCtl` entry/prompt as the row's value with its cursor (`entry_row`, menuctl.h:481; prompt sentences menuctl.cc:1116-1168), `AppDlg::text` card with input box (ui.cc:1939-1945) | Model ONE; two drawings |
| 10 | Toast / note / status line | Toast: `MenuCtl::toast` (menuctl.h:144-150, `TOAST_MS` 2000 menuctl.h:410) drawn as a chip in the top bar (ui.cc:151-158). Status/info line: `MenuCtl::foot_line` (menuctl.cc:1369-1378: the status, else the selected row's `sel_detail`, else the reset-ring legend) drawn at the pane's foot (ui.cc:1244-1251) | ONE each |
| 11 | Progress line | `AppDlg` bar (`progress_open/set/close` appdlg.h:96-98; `DlgView.bar*` :44-46) drawn as a card with its own track and fill boxes (ui.cc:2058-2092; not `trx_pbar`); a node's/file job as the busy page or a row's percentage (`busy_page`, `job_text`, menuctl.h:534-540); splash bar (`trx_splash_*`, trxview.cc:1621 uses `trx_pbar`). The primitive `trx_pbar` (trxview.h:250) is not called by ui.cc or screens.cc | NOT one: card bar, row text, splash |
| 12 | State pictograms (green / yellow / red) | None. The SDK's state vocabulary is the tone: `TrxTone` muted/cyan/violet/amber/coral (trxview.h:180), tone dot rows `trx_state_chip` (:189), `TrxStatusRow` (:197), `Item.tone` 0..5 (menuctl.h:172). `coreapp/src/menu_pictos.h` (76 lines, PICTO_OK/CHECK/BAD) is in the base but no SDK source includes it (only hostui.cc:27) | No SDK pattern |
| 13 | F3 file browser | Model `FileMgr` (filemgr.h:13-149: folder, marks, clipboard copy/cut, home folder, rename, new folder, seek, search, viewer; copy/move/delete tasks :130-146). Drawn by screens.cc `build_library` (:1077), `draw_medium_panel` (:893), `draw_selpan` SELECTED panel (:922), `build_sheet` action sheet (:1293), `build_viewer` (:1236), source chips `trx_source_chips` (:1095). Keys: menuctl.cc:4181-4217 | ONE (core side). `coreapp/src/fileops.cc` (host copy/move/delete rules, 243 lines) is in the base but only host files include `fileops.h` |
| 14 | Settings page from a descriptor | `Setting` (desc.h:93), the three layers (settings.h:1-8), tab widget `TW_SETTINGS` (menutree.h:46), `EK_SETTING`, `EK_OPENS` (a row opens a page), `MenuCtl::change_setting`/`on_setting`; drawn as flat rows with value and reset ring (ui.cc:1204-1217) or by the `settings`/`split` layout with `trx_setting_row` (screens.cc:410, screens.h:5-7) | ONE |
| 15 | Overlays / tours | Search overlay: `trx_find_show(TrxFindView)` (trxview.h:289-301) + `find.h` (pure, shared: find.h:2) - both apps. Tour: `tour.h` shared model (step types :19, `TOUR_TYPES_CORE` = info, mark, do :21; `tour_parse` :79; `tour_place` :135); the coach panel drawn by ui.cc `co_*` (:1286-1620). In-game overlay service (overlay.h, `ui_overlay_start` ui.cc:2400; host has none) | Find: ONE shared. Tour model shared; coach drawing per app |
| 16 | Message pane and picture question | `ui_message` (ui.cc:2145-2180), `ui_picture_question` (ui.cc:2182-2196); text from `picmodes_confirm_hint` (picmodes.cc:166-177, shared with the host) | Text ONE (picmodes). Two key wordings on the same screen: body "RETURN keeps it      LEFT or ESC goes back now" (picmodes.cc:151) and foot "RETURN KEEP  <- BACK NOW" (ui.cc:2192) |
| 17 | Splash | `trx_splash_open/step/close` (trxview.h:279-285) | ONE, shared (host: hostui.cc:5760) |
| 18 | Page head, buttons, key/value lines, chips | `trx_head` (trxview.h:193; screens.cc:647, 1085, 1244, 1303), `trx_btn` (:224), `trx_kv_row` (:219; screens.cc:674, 1319-1342), `trx_chip` (:175) | ONE |
| 19 | UI service (REST/state snapshot) | `uicore/` (uic.h:1-9: "the UI service layer both apps compile"); core side `CoreDomain` (uiapp.cc:503, `uic_init` :1165) | ONE, shared (host: `HostDomain` hostdomain.cc:453, `uic_init` :1196) |

---

## 2. The host's screens and elements

### 2.0 Frame and common elements (hostui.cc)

| Element | What is drawn | Where |
|---|---|---|
| Top bar | "TRX64" (literal), "host" (literal), chips at the right | build_ui hostui.cc:2864-2883; `chip()` :1417-1430; `update_chips` :1432-1447; chip data `hc_chips` (host_core_rows.h, `HcChip`: network, USB, SD, host SemVer, app) |
| Navigation rail | 5 entries, F-key box + view title, accent bar on the current one; no tab strip | hostui.cc:2885-2897; titles from `hostdecl.cc` PAGES (:138-147) via `nav_title` :145-152; key names `hc_nav_key` (host_core.cc:385-396); `update_nav` :2924-2935 |
| Foot (key bar) | one label; compact: two lines, broken between two keys | :2898-2907; `set_foot` :1038-1069 |
| Views | 6 containers (`View` enum :169: menu, browse, edit, net, settings, colours), built lazily | `view_box` :1477-1483; `show_view` :2953-2974; `refresh_current` :2938-2951; lazy build `BSTEP`/`EN` :1485-1504 |
| Selection mark | 4 strips per row (frame + left bar) | `marks_build` :1101-1111, `marks_show` :1113-1121 |
| Note line | per view, at `CH - 26`, coloured by `nv.note_tone` | e.g. :1519, :1607, :1690, :2046, :2121, :2172, :2248; model `hc_note_set` (host_core_nav.h:108) |
| Title and sub line | title in `F_TITLE` from the declaration, sub line in `F_SMALL` | `sub1` :940-947; titles `page_title` :139-143 |
| Foot texts | generated from the key map (see 2.3) | `hc_foot`, `hc_menu_foot`, `hc_edit_foot`, `hc_browse_foot` (host_core_rows.h:96-98) |

### 2.1 Pages and areas

| Host page / area | Patterns it draws | Where (draw) | Model / data |
|---|---|---|---|
| F1 Boot menu | title, sub, position "a-b of n", hint when empty, logo rows, status line | build_menu :1508-1522, update_menu :1561-1586 | `hc_menu_texts`, `HcMenuTexts` (host_core_rows.h); hint `HC_NO_CORES_HINT` (host_core_rows.h:70); `hc_pos_text` (host_core_rows.cc:221-229) |
| F1 logo row | icon tile 48 px with 32x32 RGB565 image or text tile; name; version column (one width for the whole list); core-type badge "L"/"P"; state pictogram (A8 mask, green/yellow/red); "auto" badge; "N configs" badge / "C" marker; 4-strip selection | build_mrow :1189-1225; fill_mrow :1228-1414; pictogram :1142-1156 (`PIC_GREEN/YELLOW/RED` :1143-1145, `PICTO_*` from menu_pictos.h); version column `ver_col_w` :1170-1180; badge sizes :1128-1135, :1184-1187 | `HcEntryRow` (host_core_rows.h: name, tile, ver, badge, pic HCP_OK/CHECK/BAD, def, ctype, cfgmark, cfgbadge) |
| F1 status line | the selected row's state word in its pictogram colour, then " - RETURN starts with: <config>" | menu_status :1525-1559 | `hc_entry_auto_text` (host_core_rows.cc:269 literal "RETURN starts with: %s") |
| Config overlay (T198, over F1/F3) | 72 % dimmer, panel, title cut before " - start with", one-line rows, "auto" badge, patch badge, message; keys in the screen's foot | build_wifi_panels :2624-2657; oc_fill :2699-2759 | `hc_cfgov_pick` (host_core_cfgov.cc:542) fills an `HcWifiPick` with `cfgov = true` (host_core_flow_wifi.h:23-33); foot F_CFG / F_CFG_PATCH / F_CFG_PLAIN (host_core.cc:281-284) |
| F5 Edit menu | title, literal sub "Order, auto entry and names ... Boot behaviour: F8." (:1593), position, info panel of two lines, entry rows (pictogram, version), note | build_edit :1588-1609; build_erow :1335; fill_erow :1365; update_edit :1611-1629 | `hc_edit_texts`, `HcEditTexts`; remove = DEL DEL arm (hostdecl.cc:44) |
| Rename panel (entry, config) | overlay panel, title, path, input box with cursor bar, message, literal key line | build_rename :2521-2535 (keys :2533), rename_set :2538-2553 (keys again for the service :2542) | `HcRenamePage` (host_core_ui.h:46-53), `hc_rename_job`; `LineEdit` |
| F3 File Browser | title; literal key sentence sub (A adds, C copy, M move, DEL delete, F format, Z unzip); left panel: path, position, "(empty)", rows mark + name (cut in the middle) + size, 4-strip mark; right panel: title, 7 key/value lines, message, error; note | build_browse :1631-1692; browse_sub_update :1767-1786 (four literal sentences :1770-1773); update_browse :1788-1822; browse_right_update :1718-1736; browse_mark :1741-1756 | `hc_browse_row`, `hc_browse_panel` (`HcPanel`), `hc_browse_title`, `hc_browse_empty_text` (host_core_rows.h); `hc_browse_pos_text` (host_core_nav.cc:209-221); modes normal / copy-move target pick / inspect (`BrMode` :207); foots F_BR_* (host_core.cc:237-265) |
| F3 delete, copy, move | delete = DEL DEL arm (hostdecl.cc:62); copy/move pick the target with the browser itself; "replace?" question in the foot (F_BR_ASK host_core.cc:250, "any other key cancels"); progress as note text "Copying x: 37%    ESC cancels" | fo_progress_ui hostui.cc:4742-4751 | host_core_flow_fileops.cc:55-75; rules fileops.cc (coreapp/src) |
| F7 Network | title, literal sub, two panels of 4 key/value lines, note | build_net :1833-1872; update_net :1883-1897 | `HcNetTexts` (host_core_rows.h); labels hostdecl ITEMS (:128-135); literal "REST" (:1852) |
| F8 Settings | title, literal sub "... UP/DOWN select, LEFT/RIGHT or RETURN change." (:2230); up to 14 row boxes name + value (toggles as text, no switch), 4-strip mark; help text of the selected row under the rows; the note in the help's place | build_settings :2203-2253; update_settings :2255-2294 | rows from hostdecl ITEMS (:104-117, kinds HI_CHOICE/TOGGLE/BUTTON hostdecl.h) via `hc_set_kinds`, `hc_set_row_text` (host_core_rows.h); help texts host_core_rows.cc:968-1030 |
| F8 Power cycle / off question | the question as the settings note "Power off? RETURN = yes, ESC = no"; any other key = no | host_core_ui.cc:342-350; foot F_SET_ASK host_core.cc:272; keymap host_core.cc:93 | `HCX_SET_ASK` (host_core.h ctx list) |
| F8 > Cores and ROMs | title, position, head line, up to 24 lines with 3 more cells at fixed columns, note; scan progress in the settings note "Reading cores 7 of 21 (ESC stops): c128.cor" | build_cm :2024-2048; cm_update :2050-2085; cm_progress :1927-1950 (literals :1938, :1941) | host_core_cm.cc (`hc_cm_line`, `hc_cm_cell`, `hc_cm_pos` :171); two questions "Press Y. RETURN or any other key is No." (host_core_cm.cc:250, 302); foots F_CM_* (host_core.cc:273-276) |
| F8 > WiFi page | title, literal sub, panel of 3 state lines, NS_N row boxes name + value, note; forget = F F arm | build_wm :2090-2123; wm_update :2125-2143 | `HcWifiTexts`; foot F_WM (host_core.cc:277-278); hostdecl.cc:95 |
| WiFi modals | pick panel: title, sub, rows of 3 columns (a, b, c with tone), message, literal key line inside the panel; entry panel: title, sub, input, message, key line | build_wifi_panels :2595-2623, :2658-2667; wl_fill :2672-2696; we_draw :2787-2793; wifi_pick_show :2762-2785 | host_core_flow_wifi.cc (keys literal :13-15, :255, :307; `hc_wifi_aps_pick` :579, `hc_wifi_auth_pick` :610; window `listwin_fix` :185-206, :382-444) |
| F8 > Picture page | literal title "Settings > Picture" (:2159), info line, rows name + Hz + tag, 4-strip mark, note; foot = `picmodes_confirm_keys()` while a change waits | build_pm :2152-2174; pm_update :2176-2201 | `hc_ui_pm` (`PicPage`), picmodes texts (shared) |
| Picture question | centred box: "Keep this picture?", two lines, key line | pq built :3131-3139; pq_update :2403-2448 | `picmodes_confirm` (shared text) |
| F8 > Inspect for ESP32 | F3 in inspect mode, note "Pick a .cfw or .ue2 and press RETURN. ESC goes back to the settings." | host_core_ui.cc:259 | foot F_BR_INSPECT (host_core.cc:262-263) |
| Colour test | colour swatches, its own text "... Esc returns." | build_colors :2806-2836; update_colors :2837 | `HC_COLORS_TEXT` (host_core_rows.h:171) |
| Flow page (format, restore, convert, ESP32, patch, .txu update, unzip, recovery guard) | one panel over the content: frame in a tone, title, 8 toned lines, input box, percentage, bar (`trx_pbar`), message, key line at the end; the page's key line also replaces the foot while the page is up | panel :3140-3160; `FmPage` :4330; fm_apply :4386-4435; fm_draw :4464-4499; fm_close :4504-4521; page_to_fm :4589-4605; fe_draw :4607-4612 | `HcPage` (host_core_flow.h:18-33: title, border, line[8], lcol, input, typed, msg, bar, hint, pct, hint_foot); `HcFlowEnv` (host_core_flow.h:39-62). The hint is written by hand in 59 places (`snprintf(pg.hint, ...)`) |
| Pick lists inside flows | text lines of the flow page with a ">" marker, own window code, own keys | unzip host_core_flow_zip.cc:193-212 (window by hand :196-197, selected tone HCT_OK); patch host_core_flow_patch.cc:164-179 (selected tone HCT_INK) | - |
| Per flow (pages, literal keys) | format host_core_flow_format.cc (4 `hp_page`; keys :77, :80, :110); restore host_core_flow_restore.cc (5; :180); convert host_core_flow_convert.cc (6; :55, :82); ESP32 host_core_flow_esp.cc (6; :115); patch host_core_flow_patch.cc (8; :124, :177, :194, :244) + host_core_txp*.cc; update host_core_flow.cc (8; :212, :569); zip host_core_flow_zip.cc (8; :173, :205); guard host_core_flow_guard.cc (5; "any key ..." :51, :112, :128, :164, :184) | via the flow page | `rg -c 'hp_page\('` |
| Start panel | title, step text, percentage, bar (`trx_pbar`), hint "RUN/STOP or ESC stops the start", error | build_start :3063-3077; start_screen_open :4051-4073 (hint :4064); start_screen_update :4084-4119 (hint :4103) | `progress()` :4150-4170; abort keys :4139-4148 |
| Start confirm (foreign firmware) | panel, title, text, "RETURN starts    any other key cancels" | :3078-3084 | - |
| Direct start text (no LVGL) | hardware text layer: "Starting <name> - hold C= for the menu", "Waiting for <medium> - hold C= for the menu" | ovtext.cc:30-37; hostui.cc:5340-5358 | ovtext.h:1-3; direct boot notes `directboot_text` (directboot.cc:63-74), set_note hostui.cc:5490-5504 |
| Splash, saved menu picture | `trx_splash_open(..., "TRX64", "host", ...)`; the menu picture saved on the flash and shown at power-on | startup :5725-5838 (splash :5760); snap_* :5526-5700 | menusnap.h:1-3; row cache menurows.h:1-3 (data, not drawing) |
| Setup wizard and update flow | panel in the content area (2 px frame), title, text, position, rows of two columns with marks, green/red count boxes ("OK" / number), foot1, foot2, note; keys in the screen's foot | build_start :3085-3115; wz_fill :3196-3317 (count boxes :3291-3295, keys :3316) | host_core_wiz.cc (`HcWizView`); flows host/app/wizardFlow.toml, updateFlow.toml, tours/*.toml read by the shared `tour_parse` (wizard.cc:125); page types `TOUR_TYPES_HOST` (tour.h:20) |
| Coach (tour steps mark/do) | transparent root, 4 mark strips, connector, panel title/pos/text/hint | :3116-3130; co_* :3320-3850 | shared `tour_place` (hostui.cc:3835) |
| Search overlay (C= SPACE) | the shared overlay | `trx_find_show` (hostui.cc, 1 call) | `hc_find_state` (host_core_ui.h) + find.h |

### 2.2 Not drawing, but in the host menu's line count
`menurows.cc` (148: the boot menu row cache file Flash:/menu.rows, menurows.h:1-3), `menukeys.cc` (51: C= / fire latch at power-on, menukeys.h:1-3),
`hostdecl.cc` (221: pages, items, actions as tables for the screen and the API, hostdecl.cc:1), `hostui.cc:6115-7026` (912 lines of
`hostui_test_*` hooks for the benches).

### 2.3 How the host makes its key words
- Main views and sub-pages: ONE generator. `KEYMAP` (host_core.cc:48-) is the (context, key) -> intent table; `name_of` (host_core.cc:173-199)
  names a key (`KEY_ESCAPE`/`KEY_BREAK` -> "ESC"); foot patterns `Seg`/`Foot` with `%` placeholders (host_core.cc:218-293) are filled by
  `build_foot` (:299-322); paging suffix `hc_foot_page` (:370-377); a coach segment `hc_seg_text` (:337-368). So F1/F3/F5/F7/F8 foots carry no
  key word in the source.
- Everywhere else: literal. Flow page hints (59 sites), Wi-Fi modal keys (host_core_flow_wifi.cc:13-15, 255, 307), rename (hostui.cc:2533,
  2542), start hint (:4064, :4103), progress notes (:1938, :1941, :1985; host_core_flow_fileops.cc:66), questions in notes (host_core_ui.cc:259,
  346; host_core_cm.cc:250, 302), sub lines (hostui.cc:1593, 1654, 1770-1773, 2230), settings help (host_core_rows.cc:968-1030), API catalogue
  notes (hostdecl.cc:23-28, 86-87, 99), the wizard's TOML text (wizardFlow.toml, wizflow_default.inc:26, 164, 191).

---

## 3. Mapping: host element -> SDK pattern

| Host element | SDK pattern | Verdict |
|---|---|---|
| Frame: top bar + rail + foot (hostui.cc:2862-2922) | 1 `trx_shell` | Close. Differs: host rail has 5 entries and NO tab strip; product "TRX64 host"; host chips (net, USB, SD, host SemVer, app) vs SDK chips (core, toast, UNSAVED, media, net, ui.cc:140-182); host foot is one label with its own compact wrap (`set_foot`) vs `legend_fit` |
| Views F1/F3/F5/F7/F8 | 2 page/tab (areas) | Close: the host has areas without tabs; its sub-pages (Cores and ROMs, WiFi, Picture) are pages over F8 (`hd_current_page` hostdecl.cc:208-221), like `EK_OPENS` pages |
| F1 logo row | 3 list row | No SDK pattern (icon tile/image, version column, type badge, 3-colour pictogram, auto badge, configs badge) |
| F1/F5 state pictogram green/yellow/red | 12 | No SDK pattern (SDK tones are muted/cyan/violet/amber/coral) |
| F1 status line (state word + auto config) | 10 status/info line (`foot_line`) | Close: host colours the line by the pictogram; SDK has status or `sel_detail` |
| Position "a-b of n" (hc_pos_text, hc_browse_pos_text, host_core_cm.cc:171, host_core_wiz.cc:1141) | 4 | Same text, written again (4 host writers + 4 SDK writers) |
| List window (listwin_fix in host_core_nav.cc, hostui.cc:5218, 6710-6716; host_core_flow_wifi.cc) | 4 `listwin` | Same (`listwin.h` is the SDK base's); but the zip pick has its own window (host_core_flow_zip.cc:196-197) |
| Selection mark (4 strips, `marks_build`) | 3 `trx_row_select` (4 strips, trxview.h:136-141) | Close: same idea, own code |
| F5 edit rows | 3 | No SDK pattern for the entry row (pictogram + version); info panel = close to `trx_card` + `trx_kv_row` |
| F8 settings rows (name + value boxes) | 14 settings from a descriptor (`trx_row` / `trx_setting_row`) | Close. Differs: host rows come from `hostdecl.cc` ITEMS, not a `Setting` descriptor; toggles are text, no switch; help text under the rows vs SDK `sel_detail` in the foot line; no headings; no reset ring |
| F8 power question as note + foot | 8 question (`begin_confirm`, foot "RETURN  YES   <-  NO") | Close: same keys (RETURN yes, other no), different drawing and words |
| Cores and ROMs tabbed-cell list | 3 / 7 list view | No SDK pattern (columns of cells) |
| Cores delete: two questions, only Y = yes | 8 | No SDK pattern (SDK question: RETURN yes) |
| DEL DEL / F F arm (hostdecl.cc:44, 62, 95) | 8 | No SDK pattern (SDK asks a question) |
| F3 File Browser (media level, panel of manifest keys, copy/move by picking a folder, add/start/convert/restore/update/unzip/format/patch) | 13 `FileMgr` + `build_library` | Close in shape (list + side panel, source = media level); differs in model (no FileMgr, no clipboard, no marks, no viewer, no action sheet), in keys and in the right panel's content |
| F7 network panels | 18 `trx_kv_row`, `trx_card` | Close (key/value lines) |
| Rename / Wi-Fi entry panels | 9 text entry (model `LineEdit` shared) | Close: model same, drawing own (SDK: row value or `DK_TEXT` card) |
| Wi-Fi pick panel (3 columns) | 7 pick list (`PickRows` with side lines, list view) | Close: differs in columns and drawing |
| Config overlay (dimmer, auto/patch badges) | 7 / `EK_SAVE_SET`, `EK_LOAD_SET` (menutree.h) | Close in purpose (choose a config); host-only look |
| Flow page (`HcPage` / `FmPage`) | 8 + 11 (`AppDlg` card + bar card) | Close: both are a card over the screen with text, input, bar; differs: 8 toned lines, frame tone, pct beside the last line, key line inside the page and in the foot, no buttons |
| Flow pick lists (">" text lines) | 7 | Copy of a pick list in text form |
| Start panel (steps, bar, RUN/STOP hint) | 11 / 17 splash | Close to the splash's bar; no SDK start panel |
| Picture question box | 16 | Text same (picmodes); drawing differs (host box vs core message pane) |
| Picture page | 7 + `begin_pick_modes` (menuctl.h:362) | Same model (picmodes); drawing own |
| Notes (per view at CH-26) | 10 status line | Same role; host has no timed toast (its note goes to the service as a toast event, hostdomain.h:85, hostdomain.cc:1458) |
| Setup wizard / update flow pages | 15 tour (model shared) | No SDK pattern for page types picture, folders, roms, tour (`TOUR_TYPES_HOST` vs `TOUR_TYPES_CORE`, tour.h:20-21) |
| Wizard count boxes (green "OK" / red number) | 12 | No SDK pattern; also differs from the host's own F1 pictograms |
| Coach | 15 (ui.cc co_*) | Same model and placement (`tour_place`), drawing written twice (hostui.cc:3320-3850, ui.cc:1286-1620) |
| Search overlay | 15 find | Same (one implementation) |
| Splash | 17 | Same |
| Direct start text layer (ovtext) | - | No SDK pattern (outside LVGL) |
| Colour test | - | No SDK pattern |
| Header chips | 1 | Close (different chip set) |
| Key words | 6 foot | The host's views use a generator; the SDK uses literals. Neither side has one key-name table for both |

**Host-only needs the SDK would have to gain as a pattern (from the code):**
1. Logo row: icon tile / 32x32 image, name, version column shared by the list, core-type badge, auto badge, configs badge / marker (hostui.cc:1189-1414).
2. Three-colour state pictogram (menu_pictos.h; hostui.cc:1142-1156) - or a mapping to the SDK's tones.
3. A rail of areas without a tab strip, with the host's chip set (hostui.cc:2862-2922).
4. Flow page: toned lines, frame tone, input, bar with percentage, key line (`HcPage`, host_core_flow.h:18-33).
5. Start panel with step bar and stop hint (hostui.cc:3063-3077, 4051-4119).
6. Cells at fixed columns in a list (Cores and ROMs, hostui.cc:1915-1918, 2035-2044).
7. Destructive arm by a second key press (DEL DEL, F F) and the Y-only double question (host_core_cm.cc:250, 302).
8. A pick list with three columns and a tone on the last (Wi-Fi APs, hostui.cc:2610-2619).
9. Overlay with dimmer and badges for configs (hostui.cc:2624-2657).
10. Wizard page types picture, folders, roms, tour and their count boxes (tour.h:20; hostui.cc:3196-3317).
11. A help area under a settings list (hostui.cc:2245-2248) - unless the SDK's `sel_detail` foot line is taken.
12. A foot generated from the key map (host_core.cc:218-322) - the SDK has none for its own keys.
13. Direct-start text on the hardware text layer (ovtext.cc) - outside LVGL.

---

## 4. How each app reaches its screens, and what would connect them

### Host today
- Start: `ultimate_main` (host/app/lib/hostapp.cc:68) -> `ui_task` -> `hostui_run` (hostui.cc:5935; `startup` :5725, loop `for (;;)` :5946).
  Build: `host/app/sdk.toml` `[app] kind = "host"`, `start = "own"`, `sources = ["hostapp.cc"]`; `tools/app_build.py:367-371` refuses a host
  TOML B with a `desc`, a `--record` or `start != "own"`. So the build gives the host no descriptor, no record and no SDK start.
- Keys -> intents: `on_key` (hostui.cc:5271-5288) -> `hc_ui_input` (host_core_ui.h, `HcUiResult`) -> `KEYMAP` (host_core.cc:48) by context
  `HcCtx` (host_core.h:18-42) -> intent `HcAct` (host_core.h:47-74) -> model (host_core_nav, `hc_*`).
- What is shown: view enum (hostui.cc:169) and per-view builders; texts from the headless view model `host_core_rows.h` (`HcEntryRow`,
  `HcMenuTexts`, `HcEditTexts`, `HcBrowseRow`, `HcPanel`, `HcNetTexts`, `HcWifiTexts`, `hc_set_row_text`, `HcChip`), the declaration
  `hostdecl.cc` (`HPage` :138-147, `HItem` :103-136, `HAction` :15-101; structs hostdecl.h), `HostModel` (hostmodel.h:39).
- Screens the model asks for: `HcUiEnv` (host_core_ui.h:24-50: redraw, show, flow, picture, start, ask, footer, job); flows `HcFlowEnv` +
  `HcPage` (host_core_flow.h:18-62); pick/entry `HcWifiPick`/`HcWifiEntry` (host_core_flow_wifi.h:23-45); wizard `HcWizView` (host_core_wiz.h).
- Service: `HostDomain : UicDomain` (hostdomain.cc:453), `uic_init` (:1196).

### Core app today
- Start: `ultimate_main` (coreapp/src/coreapp.cc:90) -> `app_task` (:53) -> `start_identify` -> `CoreDesc` (desc.h:269; from the compiled
  descriptor or the bundle's data record, coreapp.cc:66-79) -> `coreapp_run(desc, hp, &board)` (run.cc:588).
- Menu: `new MenuCtl(&ctx, &board_host)` (run.cc:739) -> `MenuTree` by `menu_build_for` (menutree.cc:1047) from `CoreDesc` (`Setting`
  desc.h:93, `Task` :128, `FileType` :179, `MediaSlot` :189), fixed entries (`FixedDef`, menutree.h), the `menu.toml` record and library
  contributions (`MenuMerge`, contrib.h). Keys: `KeyRow` table (menukeytab.cc) -> `MenuIntent` -> `MenuCtl::apply`.
- Drawing: `ui_menu_render(MenuCtl&)` (ui.h:57, ui.cc:1623) -> `trx_shell` + flat list (`MenuCtl::row`) or `screens_render` (screens.cc:1773;
  `MenuCtl::item`, layouts home/split/settings/status/library, screens.h:3-11); dialogs `ui_dialog_render(AppDlg&)` (ui.h:63, ui.cc:2002).
- Service: `CoreDomain : UicDomain` (uiapp.cc:503), `uic_init` (:1165).

### An existing SDK route for screens without a core descriptor
An application's screens (T104.3): `apphost.cc:296-319` builds a synthetic `CoreDesc` (`vdesc`, empty filetypes/romset/menu_rec), merges the
application's screens record with `contrib_merge`, makes `new MenuCtl(&s->vctx, mh_)` and `set_app_mode(true)` (no rail, `TrxRoute.app_mode`).
This is the code path by which something that is not a core gets SDK screens from a record.

### Entry points and data structures on both sides (what a connection would have to meet)
| Concern | SDK side | Host side |
|---|---|---|
| Start | `coreapp_run(const CoreDesc*, const Handover*, const BoardProfile*)` run.cc:588 | `hostui_run()` hostui.cc:5935 (own start, D11.1) |
| Description of pages/rows | `CoreDesc` + `menu.toml` record -> `MenuTree` (`MenuArea`/`MenuTab`/`MenuEntry`/`MenuNode`, menutree.h:84-127) | `HostDecl` (`HPage`/`HItem`/`HAction`, hostdecl.h) + view enum |
| Settings | `Setting` + `Settings` layers (settings.h) | `HItem` HI_* + `hc_set_*` (host_core_rows.h); stored in boot.cfg and `/Flash/trx/host.cfg` (hostcfg.h:1-7, a store backend in the base, not a settings page) |
| Key table | `KeyRow` (menukeytab.cc) -> `MenuIntent` | `HcKey KEYMAP` (host_core.cc:48) -> `HcAct` |
| View model | `MenuCtl` (`row`, `item`, `footer_legend`, `foot_line`, `browse_row`, `dialog`) | `host_core_rows.h` structs, `hc_nav()` (host_core_nav.h), `HcPage`, `HcWifiPick`, `HcWizView` |
| Renderer | `ui_menu_render`, `screens_render`, `ui_dialog_render` | hostui.cc builders (`build_*`/`update_*`, `fm_draw`, `wz_fill`, `oc_fill`, `wl_fill`) |
| F3 model | `FileMgr` (filemgr.h) | `hc_browse_*` (host_core_nav.cc, host_core_rows.h), `hostfs.cc`, `fileops.cc` |
| Dialogs | `AppDlg` / `DlgView` (appdlg.h) | `HcPage`/`FmPage`, `HcWifiPick`/`HcWifiEntry`, `HcRenamePage` |
| Tour | `tour.h` (shared), player in menuctl.cc, coach ui.cc | `tour.h` (shared), player host_core_wiz.cc, coach hostui.cc |
| Service | `uicore` `UicDomain` (uiapp.cc) | `uicore` `UicDomain` (hostdomain.cc) |
| Shared already | `trxview` primitives, splash, find overlay, `LineEdit`, `listwin`, `picmodes`, `tour` parse/place, `uicore` | same |

---

## 5. Numbers

### Lines per host UI file (host/app/lib)
hostui.cc 7,026 (of it 912 `hostui_test_*`, :6115-7026) - hostdomain.cc 1,466 - host_core_ui.cc 1,432 - host_core.cc 1,345 - host_core_rows.cc 1,317 -
host_core_wiz.cc 1,188 - host_core_flow.cc 845 - host_core_flow_wifi.cc 757 - host_core_nav.cc 683 - host_core_cfgov.cc 604 - host_core_model.cc 599 -
wizard.cc 560 - host_core_txp.cc 559 - host_core_flow_fileops.cc 559 - host_core_flow_patch.cc 488 - host_core_flow_zip.cc 426 -
host_core_flow_restore.cc 404 - host_core_cm.cc 371 - host_core_flow_format.cc 335 - host_core_flow_esp.cc 295 - host_core_flow_convert.cc 253 -
menusnap.cc 247 - hostdecl.cc 221 - host_core_flow_guard.cc 193 - menurows.cc 148 - ovtext.cc 106 - menukeys.cc 51 - host_core_txp_page.cc 24 -
host_core_txp_io.cc 15. Headers: host_core.h 272, host_core_rows.h 183, host_core_nav.h 168, host_core_ui.h 127, host_core_txp.h 105, ...

- `hostui.cc` + `host_core*.cc` + `menurows.cc` + `menukeys.cc` + `hostdecl.cc` = **20,138 lines** (with their headers 21,936).
- Comparison, SDK UI files: menuctl.cc 6,461, menuctl.h 568, ui.cc 2,523, screens.cc 2,016, trxview.cc 1,805, uiapp.cc 1,359, menutree.cc 1,196,
  filemgr.cc 1,105, overlay.cc 940, tour.cc 901, settings.cc 803, appdlg.cc 706, find.h 333, picmodes.cc 251, menukeytab.cc 220, picklist.cc 205.

### Hand-written key words (string literals outside comments, case as written)
| Side | ESC | RETURN | `<-` | LEFT | RUN/STOP | R/S | other |
|---|---|---|---|---|---|---|---|
| Host `host/app/lib` (.cc/.h/.inc) | **51** | 59 | 0 | 24 | 6 | 0 | "Esc" 1 (host_core_rows.h:171), BACKSPACE 2, DEL 19, UP/DOWN 7 |
| of it hostui.cc | 14 (7 product: :1938, 1941, 1985, 2533, 2542, 4064, 4103; 7 in `hostui_test_*`) | 10 | 0 | 10 | 3 | 0 | |
| of it hostdecl.cc (API catalogue notes) | 6 | 4 | 0 | 2 | 0 | 0 | |
| of it the generator's name table (host_core.cc:181) | 1 | 1 | 0 | 1 | 0 | 0 | |
| Host TOMLs (host/app/*.toml, tours) | 0 | 4 | 0 | 0 | 0 | 0 | |
| SDK `coreapp/src` | 5 | 93 | **84** | 15 | 10 | 8 | "left arrow" 5 (diag.cc:122, 144; padwiz.cc:233-240), DEL 15, UP/DOWN 17 |
| of it menuctl.cc | 3 | 73 | 77 (26 in `footer_legend_keys` :4093-4290, 51 in status/prompt sentences) | 8 | 0 | 3 | |
| of it ui.cc | 0 | 7 | 5 (:1990-1993, :2192) | 2 | 0 | 2 | |
| SDK `app/view/trxview.cc` (find overlay) | 2 (:1800) | 1 | 0 | 0 | 0 | 0 | |
| SDK `uicore`, `app/edit`, `app/sdk` | 0 | 0 | 0 | 0 | 0 | 0 | |
| SDK TOMLs (coreapp, cores/*) | 2 | 21 | 0 | 7 | 3 | 0 | (most in cores/diag test TOMLs) |

Names for one key code (`KEY_ESCAPE`): "ESC" in the host generator (host_core.cc:181), "ESC" in the SDK's `legend_key_name` (menuctl.cc:4075) and
in the shared find overlay (trxview.cc:1800), "<-" in 84 SDK literals, "left arrow" in 5 SDK literals; `KEY_BREAK` is "ESC" in the host generator and
"R/S" / "RUN/STOP" in SDK literals.

---

## Open questions for Alex (one line each)

1. Which word is the one standard for the back key in every legend: "ESC", "<-", or a pair?
2. Which key-word mechanism becomes the SDK's: the host's foot generated from its key map, or the SDK's per-state literals?
3. Does the host keep a rail of 5 views without tabs, or take `trx_shell`'s rail with the numbered tab strip?
4. Is the boot menu's logo row a new SDK pattern for every app, or a host-library widget?
5. Green/yellow/red pictograms or the SDK's tones (muted/cyan/violet/amber/coral): which state vocabulary is the standard?
6. Which F3 is "the" F3 browser - the host's File Browser or the SDK's Library (FileMgr) - and how do the host's file actions (add, convert, restore, update, unzip, format, patch) enter it?
7. Destructive actions: the host's second key press (DEL DEL, F F) and Y-only double question, or the SDK's "RETURN yes / back no" question?
8. Do the host's flow pages (`HcPage`) become an SDK pattern, or do the flows move onto `AppDlg` cards and bars?
9. Is the host's F8 to be described by a TOML record like a core's settings (today `hostdecl.cc` tables; `app_build.py:370` forbids a host record)?
10. Are the wizard page types picture, folders, roms, tour SDK patterns for every app, or host library?
11. One chip set in the top bar for both apps, or each app its own?
12. The picture question: the host's centred box or the core's message pane, and which of its two key wordings?
13. One pick list for all the host's variants (Wi-Fi panel, config overlay, ">" text lists, wizard rows, Picture page)?
14. Does P8 ("same behaviour") still bind the host's look, now that D16 overturns its drawing?
15. Toast: the SDK's timed chip in the top bar, or the host's note line?
16. The key sentences in sub lines and help texts (F3 "A adds to the menu, C copy ...", F8 "UP/DOWN select ..."): generated, or dropped?

## Not covered
- `fill_mrow`/`fill_erow` bodies (hostui.cc:1228-1414) and the coach resolver (hostui.cc:3320-3850) were read only at their heads.
- `host_core_wiz.cc`, `host_core_cfgov.cc`, `host_core_txp*.cc`, `hostdomain.cc` were read only where cited (no full walk of their texts).
- `screens.cc` layouts `build_app`, `build_grid`, `build_terminal`, `build_timeline`, `draw_map` (application screens) are listed by name only.
- `webui.cc`/`webnet.cc` (the host's web page) and the core app's `rest.cc` were not inventoried as UI.
- Key-word counts do not judge whether a literal is shown on screen, sent to the API, or written to the console (e.g. hostdecl.cc notes are API text; hostui.cc:4170 is a console line).
