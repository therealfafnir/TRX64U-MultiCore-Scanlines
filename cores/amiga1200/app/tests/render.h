// T239 D17: the Amiga 1200's cases of the coreapp render bench, moved out of tests/coreapp/render/render.cc (2026-11-27). Its TOML B says
// render = true, so tests/coreapp/render/run.sh builds it as a render build of its own (RENDER_CORE=amiga1200, step 9 of its lane) and passes this file as RENDER_CORE_FILE;
// render.cc includes it three times: RENDER_PART 1 its headers, 2 the floors of its walks and the rows it adds to the shared walks, 3 its cases and the calls of main().
#if RENDER_PART == 1
#include "corefolder.h"                                             // T307: the core folder of the hand-over's .cor (start_paths)
#include "mediamounts.h"                                            // T307: config_start, the start that reads the configs again
#elif RENDER_PART == 2
static const Floors FLOOR = { 18, 414, 0, 648, 81, 1, 12, 38, 21, 27, 135, 3, 21, 21, 2 };   // measured 2026-11-27 (T239 D17) T273 (2026-11-29): the input rows on their own tab, walk measured again
#define HKL_PIC(s) ((s) == &amiga1200_desc)            // its learned keys are pictured (hotkey_learn)
// its pages of the UX shots (ux_shots, the rows of jobs[])
#define RENDER_UX_JOBS \
        { &amiga1200_desc, "a1200", { { "F5-core-top", KEY_F5, 0, 0 }, { "F5-core-end", KEY_F5, 0, 1 }, { "F5-video", KEY_F5, "Video", 0 }, { "F5-audio", KEY_F5, "Audio", 0 }, \
                                             { "F5-input", KEY_F5, "Input", 0 }, { "hotkeys", KEY_F5, "Input", 2 }, { "F1-home", KEY_F1, 0, 0 }, { "F8-system", KEY_F8, 0, 0 } }, 8 },
#define RENDER_RTC_CORE { &amiga1200_desc, "a1200", "amiga1200" }   // its Settings page with the real-time clock row (rtc_menu, follow_menu)
#define RENDER_PM_CORE &amiga1200_desc, "a1200"                     // the core of the picture-mode pages (pm_page_fixtures)
#elif RENDER_PART == 3
// T107 5.9, the A1200 (the core with picture modes of its own): the Settings page as the monitor gets it in 1080p, in 720p, and after the mode was
// changed from the menu itself (720p -> 1080p with the menu up). The video service hands the layer's place to the port; the bench puts the canvas there.
// (T239 D17: the checks of the row itself and of the reset ring that followed here name no core: render.cc row_rules, on the made-up core)
static void a1200_menu(const char *out)
{
    char p[512];
    static CoreDesc a12;                                               // the descriptor as the board runs it: the core's own items plus the application's whole chain (T187)
    PictureEnv env = { EDID_ROW_MASK, 0, true, VID_SYS_PAL50 };           // T164: a host whose gateware answers, a screen that names every row
    a12 = *board_desc(&amiga1200_desc, &env);
    Rig r(&a12, "/usb0/cores/amiga1200.cfg");
    r.c.started = true;
    r.c.program_loaded = true;
    ui_open(&a12);
    picture_start(&r.c, VID_SYS_PAL50, VID_HDMI_1080P);
    r.vid->init();
    r.m->open();
    r.m->key(KEY_F5);
    r.m->key('1');
    ui_menu_render(*r.m);
    lv_timer_handler();
    struct { const char *name; int value; int fw, fh; } steps[] = {
        { "1080", pic_value50(VID_HDMI_1080P), 1920, 1080 },
        { "720", pic_value50(VID_HDMI_720P), 1280, 720 },
        { "after-switch-1080", pic_value50(VID_HDMI_1080P), 1920, 1080 },
        { "800x600", pic_value50(VID_HDMI_800x600), 800, 600 },
    };
    for (unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]); i++) {
        if (i > 0) {
            picture_apply(&r.c, steps[i].value);               // from the menu's Picture item: the layer is the menu's, the picture is off
        }
        CHECK(!r.px.place.empty());
        PxRec::Pl g = r.px.place.empty() ? PxRec::Pl{ 0, 0, 960, 540 } : r.px.place.back();
        TrxCanvas want = trx_canvas_for(steps[i].fw, steps[i].fh);        // D10a: 960 x 540 at a whole factor, or the mode's own size below 960 wide
        CHECK(g.w == want.w * want.factor && g.h == want.h * want.factor);   // a whole factor of the canvas, nothing stretched
        CHECK(trx_canvas_w() == want.w && trx_canvas_h() == want.h);
        CHECK(g.x == (steps[i].fw > g.w ? (steps[i].fw - g.w) / 2 : 0));       // centred horizontally ...
        CHECK(g.y == (steps[i].fh > g.h ? (steps[i].fh - g.h) / 2 : 0));       // ... and vertically
        ui_menu_render(*r.m);
        lv_timer_handler();
        CHECK(view_bounds(steps[i].name, want.w, want.h) == 0);             // nothing of the page lies outside the canvas
        snprintf(p, sizeof(p), "%s/a1200-settings-%s.png", out, steps[i].name);
        png_out(p, steps[i].fw, steps[i].fh, g.x, g.y, g.w, g.h);
    }
    {   // T209: the Home page at 480p (canvas 720 x 480) and at the full canvas: the title is one line and no text lies on another
        r.m->key(KEY_F1);
        for (int k = 0; k < 2; k++) {
            TrxCanvas c480 = trx_canvas_for(720, 480);
            if (k == 0) {
                trx_canvas_set(c480.w, c480.h);
                trx_shell_forget();
            }
            ui_menu_render(*r.m);
            lv_timer_handler();
            CHECK(txt_overlaps(k == 0 ? "a1200 home 480p" : "a1200 home") == 0);
            {   // T212 (the drive rows and the machine line lengthen Home): the last row of Home stands inside the panel that holds it, at 480p and at the full canvas
                char l[120], v[120]; bool ap;
                int nr = r.m->rows();
                r.m->row(nr - 1, l, sizeof(l), v, sizeof(v), &ap);
                lv_obj_t *lb = find_label(lv_screen_active(), l);
                CHECK(lb != 0);
                if (lb) {
                    lv_area_t ra, pa;
                    lv_obj_t *row = lv_obj_get_parent(lb), *panel = lv_obj_get_parent(row);
                    lv_obj_get_coords(row, &ra);
                    lv_obj_get_coords(panel, &pa);
                    printf("HOME %s: %d rows, last row \"%s\" y %d..%d, panel y %d..%d\n", k == 0 ? "480p" : "full", nr, l, (int)ra.y1, (int)ra.y2, (int)pa.y1, (int)pa.y2);
                    CHECK(ra.y2 <= pa.y2);
                }
            }
            if (k == 0) {
                TrxCanvas full = trx_canvas_for(1920, 1080);
                trx_canvas_set(full.w, full.h);
                trx_shell_forget();
            }
        }
        r.m->key(KEY_F5);                                    // back to the Settings page (F5, tab 1)
        r.m->key('1');
        ui_menu_render(*r.m);
        lv_timer_handler();
    }
    // T190: the Amiga's Mouse sensitivity / Mouse acceleration rows (group "input") on the Settings page, each selected in turn at 1080p: the selected row
    // is inside the view (R1) and nothing lies outside the canvas.
    {
        Rig m(&a12, "/usb0/cores/amiga1200.cfg");
        m.c.started = true;
        m.c.program_loaded = true;
        ui_open(&a12);
        picture_start(&m.c, VID_SYS_PAL50, VID_HDMI_1080P);
        m.vid->init();
        m.m->open();
        m.m->key(KEY_F5);
        m.m->key('4');                                       // the core, Video, Audio, Input: the Amiga's mouse rows are the fourth tab here
        int found = 0;
        for (int i = 0; i < m.m->rows(); i++) {
            char l[120], v[120]; bool ap;
            m.m->row(i, l, sizeof(l), v, sizeof(v), &ap);
            if (strncmp(l, "Mouse ", 6)) continue;
            found++;
            select_row(m, i);
            CHECK(m.m->selected() == i);
            TrxCanvas want = trx_canvas_for(1920, 1080);
            CHECK(view_bounds("a1200 mouse row", want.w, want.h) == 0);
            PxRec::Pl g = m.px.place.empty() ? PxRec::Pl{ 0, 0, 960, 540 } : m.px.place.back();
            snprintf(p, sizeof(p), "%s/a1200-settings-mouse%d.png", out, found);
            png_out(p, 1920, 1080, g.x, g.y, g.w, g.h);
        }
        CHECK(found == 2);
    }
}

// ---- T205 ux-review finding 1: a 31-character file name on a Home media row (DF0) at 480p and 1080p: the value is cut in the middle, the slot label stays whole ------------
static void ux_longname()
{
    static const struct { const char *name; int fw, fh; } cvs[] = { { "1080p", 1920, 1080 }, { "480p", 640, 480 } };
    static const char *LONG = "/usb0/games/Turrican_II_The_Final_Fight_disk1.adf";           // the file's name is 31 characters
    PictureEnv env = { EDID_ROW_MASK, 0, true, VID_SYS_PAL50 };
    for (const auto &cv : cvs) {
        TrxCanvas want = trx_canvas_for(cv.fw, cv.fh);
        ui_set_canvas(want.w, want.h);
        CoreDesc *d = board_desc(&amiga1200_desc, &env);
        Rig r(d, "/usb0/cores/uxl.cfg");
        std::vector<uint8_t> img(901120, 0);
        r.fs.put(LONG, img);
        r.c.started = true; r.c.program_loaded = true;
        ui_open(d);
        OpIn in[2] = { in_str("path", LONG), in_int("slot", 0) };
        OpResult res;
        CHECK(ops_call(&r.c, "window.mount", in, 2, &res) == 0);
        r.m->open(); ui_menu_forget_rows();
        r.m->key(KEY_F1);
        ui_menu_render(*r.m); lv_timer_handler();
        int found = 0;
        for (int i = 0; i < r.m->rows(); i++) {
            char l[200], v[200], sub[200] = ""; bool a;
            r.m->row(i, l, sizeof(l), v, sizeof(v), &a, sub, sizeof(sub));
            if (!strcmp(l, "DF0")) { found = 1; UXCHECK(strstr(v, "Turrican_II_The_Final_Fight_disk1.adf") != 0, "long name: row DF0 holds \"%s\"", v); }
        }
        UXCHECK(found, "long name %s: no DF0 row on Home", cv.name);
    }
    ui_set_canvas(960, 540);
}

// ---- T307 (#307): F1 > Home > "Load config..." with more configs than the screen holds, in every HDMI mode: the selected row is always one of the rows drawn (R1) ---------
#define T307CHECK(c, ...) do { int f0_ = fails; CHECK(c); if (fails > f0_) { printf("  T307 context: " __VA_ARGS__); printf("\n"); } } while (0)

// One key's frame of the pick screen as drawn: the list path's window holds the selection, the selected row lies whole inside the rows' room and inside every box
// that holds it, and the window is the rows the screen draws. Returns the probe for the paging checks.
static UiListProbe t307_frame(Rig &r, const char *what)
{
    ui_menu_render(*r.m);
    lv_timer_handler();
    UiListProbe p;
    const bool listed = ui_list_probe(&p);
    const int n = r.m->rows(), sel = r.m->selected();
    T307CHECK(listed && r.m->picking() && !strcmp(r.m->title(), "Load config"), "%s sel %d: the pick screen is not drawn as a list with a window", what, sel);
    if (!listed) {
        return p;
    }
    T307CHECK(p.sel == sel && p.sel_seen, "%s: selected row %d of %d is not among the %d rows drawn (first %d)", what, sel, n, p.nrows, p.first);
    T307CHECK(p.sel_y1 >= p.rows_top && p.sel_y2 <= p.rows_bottom, "%s: selected row %d at y %d-%d, the rows' room is %d-%d", what, sel, p.sel_y1, p.sel_y2, p.rows_top, p.rows_bottom);
    T307CHECK(p.drawn_h <= p.rows_bottom - p.rows_top, "%s sel %d: the rows drawn take %d px, the room is %d px", what, sel, p.drawn_h, p.rows_bottom - p.rows_top);
    T307CHECK(p.nrows == n || (p.pos[0] && (strstr(p.pos, "above") || strstr(p.pos, "below"))), "%s sel %d: %d of %d rows drawn and the position says \"%s\"", what, sel, p.nrows, n, p.pos);
    T307CHECK(r.m->paged() == (p.nrows < n), "%s sel %d: the foot's paging (%d) does not follow the window (%d of %d rows)", what, sel, (int)r.m->paged(), p.nrows, n);
    char foot[200];
    r.m->footer_legend(foot, sizeof(foot));
    T307CHECK((strstr(foot, "+/- PAGE") != 0) == (p.nrows < n), "%s sel %d: the foot \"%s\" with %d of %d rows drawn", what, sel, foot, p.nrows, n);
    char l[120], v[120];
    bool a;
    r.m->row(sel, l, sizeof(l), v, sizeof(v), &a);
    lv_obj_t *lb = find_label(lv_screen_active(), l);
    T307CHECK(lb != 0, "%s: no label \"%s\" of the selected row on the screen", what, l);
    if (lb) {
        lv_area_t la;
        lv_obj_get_coords(lb, &la);
        for (lv_obj_t *o = lv_obj_get_parent(lb); o; o = lv_obj_get_parent(o)) {             // every box that holds the row shows it whole (LVGL clips a child to its parent)
            lv_area_t oa;
            lv_obj_get_coords(o, &oa);
            T307CHECK(la.y1 >= oa.y1 && la.y2 <= oa.y2, "%s: the selected row \"%s\" (y %d-%d) lies outside a box that holds it (y %d-%d)", what, l, (int)la.y1, (int)la.y2, (int)oa.y1, (int)oa.y2);
        }
    }
    return p;
}

static void t307_load_config(const char *out)
{
    PictureEnv env = { EDID_ROW_MASK, 0, true, VID_SYS_PAL50 };
    static CoreDesc d;
    d = *board_desc(&amiga1200_desc, &env);
    char cfg[260], dir[260];
    CHECK(corefolder_cfg("/usb0/cores/amiga1200.cor", cfg, sizeof(cfg)));     // the .cfg start_paths takes from the hand-over's .cor
    CHECK(corefolder_sub("/usb0/cores/amiga1200.cor", CONFIG_DIR, dir, sizeof(dir)));
    struct { const char *name; int sys, hdmi; } modes[] = {                   // every HDMI mode (VID_HDMI_*), 480 and 576 lines by the family
        { "1080p", VID_SYS_PAL50, VID_HDMI_1080P }, { "720p", VID_SYS_PAL50, VID_HDMI_720P }, { "576p", VID_SYS_PAL50, VID_HDMI_480_576 },
        { "480p", VID_SYS_NTSC60, VID_HDMI_480_576 }, { "800x600", VID_SYS_NTSC60, VID_HDMI_800x600 }, { "1024x768", VID_SYS_NTSC60, VID_HDMI_1024x768 },
        { "1280x1024", VID_SYS_NTSC60, VID_HDMI_1280x1024 },
    };
    static const int counts[] = { 15, 40 };
    for (auto &md : modes) {
        int fw = 0, fh = 0;
        video_active_size(md.hdmi, md.sys, &fw, &fh);
        for (int cnt : counts) {
            char what[96];
            snprintf(what, sizeof(what), "a1200 load config %s %d configs", md.name, cnt);
            Rig r(&d, cfg);
            snprintf(r.c.cfg_path, sizeof(r.c.cfg_path), "%s", cfg);
            for (int i = 0; i < cnt; i++) {
                char p[400];
                snprintf(p, sizeof(p), "%s/Cfg %02d%s", dir, i + 1, CONFIG_EXT);
                r.fs.put_text(p, "Mount DF0=\n");
            }
            config_start(&r.c, "");                                              // the start with no config named: the list is read again
            r.c.started = true;
            r.c.program_loaded = true;
            ui_open(&d);
            picture_start(&r.c, md.sys, md.hdmi);
            r.vid->init();
            TrxCanvas want = trx_canvas_for(fw, fh);
            T307CHECK(trx_canvas_w() == want.w && trx_canvas_h() == want.h, "%s: canvas %dx%d, the mode's is %dx%d", what, trx_canvas_w(), trx_canvas_h(), want.w, want.h);
            r.m->open();
            ui_menu_forget_rows();
            r.m->key(KEY_F1);
            r.m->key('1');
            ui_menu_render(*r.m);
            lv_timer_handler();
            T307CHECK(r.m->is_home(), "%s: F1 tab 1 is not Home", what);
            int row = -1;
            for (int i = 0; i < r.m->rows(); i++) {
                char l[120], v[120];
                bool a;
                r.m->row(i, l, sizeof(l), v, sizeof(v), &a);
                row = !strcmp(l, "Load config...") ? i : row;
            }
            T307CHECK(row >= 0, "%s: no row \"Load config...\" on Home", what);
            if (row < 0) {
                continue;
            }
            {   // what Home's panel holds below its session lines: the rows a pick drawn there showed before T307 (Home opens on its first row, so its window starts at row 0 and the label's row counts back to it)
                lv_obj_t *lb = find_label(lv_screen_active(), "Load config...");
                if (lb) {
                    lv_area_t ra, pa;
                    lv_obj_t *ro = lv_obj_get_parent(lb);
                    lv_obj_get_coords(ro, &ra);
                    lv_obj_get_coords(lv_obj_get_parent(ro), &pa);
                    const int pitch = trx_row_h() + 1, top = ra.y1 - row * pitch;
                    printf("T307 HOME %s: rows from y %d, panel to y %d: a list there held %d rows\n", md.name, top, (int)pa.y2, (pa.y2 - top) / pitch);
                }
            }
            select_row(r, row);
            r.m->key(KEY_RETURN);
            const int n = r.m->rows();
            T307CHECK(r.m->picking() && n == (cnt < CONFIGS_MAX ? cnt : CONFIGS_MAX), "%s: the pick screen has %d rows", what, n);
            UiListProbe p = t307_frame(r, what);
            printf("T307 PICK %s %d configs: %d rows, the window draws %d (canvas %dx%d)\n", md.name, cnt, n, p.nrows, trx_canvas_w(), trx_canvas_h());
            if (cnt == 40) {                                                    // T307 D5: 40 configs are longer than the window in every mode, so the scrolling and the paging below really run
                T307CHECK(p.nrows < n && p.pos[0] && strstr(p.pos, "below"), "%s: 40 configs and the window draws %d of %d rows, position \"%s\"", what, p.nrows, n, p.pos);
            }
            for (int k = 1; k < n; k++) {                                       // DOWN to the end
                r.m->key(KEY_DOWN);
                p = t307_frame(r, what);
            }
            T307CHECK(r.m->selected() == n - 1 && p.first + p.nrows == n, "%s: DOWN ends at row %d, window %d+%d", what, r.m->selected(), p.first, p.nrows);
            if (!strcmp(md.name, "480p") || !strcmp(md.name, "720p") || !strcmp(md.name, "1080p")) {
                char png[512];
                snprintf(png, sizeof(png), "%s/t307-load-config-%s-%d-end.png", out, md.name, cnt);
                PxRec::Pl g = r.px.place.empty() ? PxRec::Pl{ 0, 0, 960, 540 } : r.px.place.back();
                lv_obj_invalidate(lv_screen_active());                          // the whole page into the picture, not only what the last key changed
                lv_timer_handler();
                png_out(png, fw, fh, g.x, g.y, g.w, g.h);
            }
            for (int k = 1; k < n; k++) {                                       // UP back
                r.m->key(KEY_UP);
                p = t307_frame(r, what);
            }
            T307CHECK(r.m->selected() == 0 && p.first == 0, "%s: UP ends at row %d, window from %d", what, r.m->selected(), p.first);
            int pages = 0;
            for (int guard = 0; guard < 2 * CONFIGS_MAX; guard++) {             // + pages: the window moves by exactly the rows it draws (clamped to the end), no row skipped
                const int f0 = p.first, k0 = p.nrows;
                r.m->key('+');
                p = t307_frame(r, what);
                if (f0 + k0 >= n) {
                    T307CHECK(r.m->selected() == n - 1, "%s: + at the end selects row %d", what, r.m->selected());
                    break;
                }
                T307CHECK(p.first == (f0 + k0 < n - k0 ? f0 + k0 : n - k0), "%s: + moved the window from %d to %d (%d rows drawn)", what, f0, p.first, k0);
                pages++;
            }
            T307CHECK(r.m->selected() == n - 1 && p.first + p.nrows == n, "%s: + ends at row %d, window %d+%d", what, r.m->selected(), p.first, p.nrows);
            int back = 0;
            for (int guard = 0; guard < 2 * CONFIGS_MAX; guard++) {             // - pages back
                const int f0 = p.first, k0 = p.nrows;
                r.m->key('-');
                p = t307_frame(r, what);
                if (f0 == 0) {
                    T307CHECK(r.m->selected() == 0, "%s: - at the top selects row %d", what, r.m->selected());
                    break;
                }
                T307CHECK(p.first == (f0 - k0 > 0 ? f0 - k0 : 0), "%s: - moved the window from %d to %d (%d rows drawn)", what, f0, p.first, k0);
                back++;
            }
            T307CHECK(r.m->selected() == 0 && p.first == 0, "%s: - ends at row %d, window from %d", what, r.m->selected(), p.first);
            if (cnt == 40) {
                T307CHECK(pages > 0 && back > 0, "%s: 40 configs paged %d times forward and %d back", what, pages, back);
            }
            printf("T307 PAGE %s %d configs: %d pages forward to the end, %d back to the top\n", md.name, cnt, pages, back);
            r.m->key(KEY_LEFT);                                                 // <- cancels: Home's panel again (S4)
            ui_menu_render(*r.m);
            lv_timer_handler();
            T307CHECK(!r.m->picking() && r.m->is_home(), "%s: <- did not go back to Home", what);
            UiListProbe hp;
            T307CHECK(!ui_list_probe(&hp) && ui_home_probe(&hp), "%s: after <- the page is not Home's panel (a list is drawn, or no Home rows)", what);
            T307CHECK(find_label(lv_screen_active(), "Load config...") != 0, "%s: after <- the row \"Load config...\" is not on the screen", what);
        }
    }
    ui_set_canvas(960, 540);
}

// T228: its area shots (mock_shots: every area and every tab, the click dummy's pictures), with a library of its media and the pages the concept names
static const MockJob a1200_mock[] = {
    { "a1200", &amiga1200_desc,
      { { "/usb0/games/Turrican_II.adf", 901120 }, { "/usb0/games/Lotus_III.adf", 901120 }, { "/usb0/games/Workbench.hdf", 1048576 }, { "/usb0/games/notes.txt", 100 } }, 4,
      { { "F1", "home", "DF0", true, "df0" }, { "F7", "settings", "Hotkeys", false, "hotkeys" } }, 2, "Turrican" },
};

static int render_core_first(const char *out, int, char **)        // before the shared pages; a return of 0 or more ends main() with it
{
    if (getenv("MOCK_ONLY")) {                                      // T228: only the area shots (mock_shots, the click dummy's pictures), without the rest of the bench
        mock_shots(out, a1200_mock, 1);
        printf("coreapp render (MOCK_ONLY): %d checks, %d failed\n", checks, fails);
        return fails ? 1 : 0;
    }
    a1200_menu(out);
    modes_menu(out, &amiga1200_desc, "a1200", ".adf");              // the menu in every mode the host offers, with its library
    return -1;
}
#define RENDER_CORE_FIRST render_core_first

static void render_core_late(const char *out)                       // after the shared pages
{
    ux_longname();
    CHECK(hw_cut >= 1);                                             // T307 D6: the shared Home walk (home_rules) cut the A1200's 11 Home rows on its 400-line fixture: the window moved
    CHECK(hw_paged >= 1 && hw_kept >= 1);                           // T307 review: there PAGE DOWN paged Home's window, and a list of another tab kept its own window after
    t307_load_config(out);                                          // T307: the Load config pick of Home in every HDMI mode (R1, + and -)
    ux_wifi(out, &amiga1200_desc, "a1200");
    mock_shots(out, a1200_mock, 1);                                 // T228: its area shots, last, so every check above runs as before
}
#define RENDER_CORE_LATE render_core_late
#endif
