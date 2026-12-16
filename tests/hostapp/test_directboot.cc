// T135: the decision table of the direct start (directboot.cc), the return marker (handover.cc) and the boot.cfg key (bootcfg.cc).
#include "directboot.h"
#include "handover.h"
#include "bootcfg.h"
#include "ovtext.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// T294 nit 7: the wizard's state in host.cfg as directboot_setup_due sees it through hs_wizard_due / hs_wizard_mark
static bool fk_due, fk_lands;
static int fk_marks;
static bool fk_due_fn(void) { return fk_due; }
static bool fk_mark_fn(void) { fk_marks++; return fk_lands; }

static DirectIn base()
{
    DirectIn in;
    memset(&in, 0, sizeof(in));
    in.cfg_loaded = true;
    in.boot = BOOT_AUTO;
    in.n = 3;
    in.target = 1;
    in.dstate = DD_OK;
    return in;
}

// Issue #14: the default on a USB stick that mounts late. A fake clock and a fake medium drive the loop the host runs (directboot_look).
struct FakeMedium {
    uint32_t t;                   // ms since the start of the wait
    uint32_t mount_at;            // the root is listed from here (0xFFFFFFFF = never)
    bool file;                    // the file is on the medium
    uint32_t key_at;              // C= is held from here
    int waiting_on, waiting_off;
};
static uint32_t fm_now(void *c) { return ((FakeMedium *)c)->t; }
static void fm_sleep(void *c, uint32_t ms) { ((FakeMedium *)c)->t += ms; }
static bool fm_listed(void *c) { FakeMedium *m = (FakeMedium *)c; return m->t >= m->mount_at; }
static DbDefault fm_look(void *c) { FakeMedium *m = (FakeMedium *)c; return (m->file && fm_listed(c)) ? DD_OK : DD_MISSING; }
static bool fm_key(void *c) { FakeMedium *m = (FakeMedium *)c; return m->t >= m->key_at; }
static void fm_waiting(void *c, bool on) { FakeMedium *m = (FakeMedium *)c; if (on) m->waiting_on++; else m->waiting_off++; }
static DbDefault fm_run(FakeMedium &m, bool removable, uint32_t limit, uint32_t grace)
{
    DbEnv env = { fm_now, fm_sleep, fm_look, fm_listed, fm_key, fm_waiting, &m };
    return directboot_look(env, removable, limit, grace);
}
static DbDefault usb_case(uint32_t mount_at, bool file, uint32_t limit, uint32_t grace)
{
    FakeMedium m = { 0, mount_at, file, 0xFFFFFFFF, 0, 0 };
    return fm_run(m, true, limit, grace);
}

int main()
{
    const uint32_t OLD_WAIT = 4000, NEW_WAIT = 30000;
    // #14 S1: the stick mounts 3 s after the start, the default is on it -> starts
    CHECK(usb_case(3000, true, NEW_WAIT, DB_GRACE_MS) == DD_OK);
    // #14 S2: it mounts after 12 s (a slow stick) -> starts; the old 4 s wait with no grace says "missing" (the control, it has to differ)
    CHECK(usb_case(12000, true, NEW_WAIT, DB_GRACE_MS) == DD_OK);
    CHECK(usb_case(12000, true, OLD_WAIT, 0) == DD_MISSING);
    // #14 S3: the medium is listed and the file is not there -> missing, after the grace and not after the 30 s
    {
        FakeMedium m = { 0, 100, false, 0xFFFFFFFF, 0, 0 };
        CHECK(fm_run(m, true, NEW_WAIT, DB_GRACE_MS) == DD_MISSING && m.t < 3000);
    }
    // #14 S4: no medium ever -> missing after the limit, not before; the wait text went up once and came down once
    {
        FakeMedium m = { 0, 0xFFFFFFFF, false, 0xFFFFFFFF, 0, 0 };
        CHECK(fm_run(m, true, NEW_WAIT, DB_GRACE_MS) == DD_MISSING && m.t >= NEW_WAIT && m.waiting_on == 1 && m.waiting_off == 1);
    }
    // #14 S5: C= during the wait ends it at once
    {
        FakeMedium m = { 0, 0xFFFFFFFF, false, 2000, 0, 0 };
        CHECK(fm_run(m, true, NEW_WAIT, DB_GRACE_MS) == DD_MISSING && m.t < 2500 && m.waiting_off == 1);
    }
    // #14 S6: the medium is in the flash disk: no wait at all
    {
        FakeMedium m = { 0, 0xFFFFFFFF, false, 0xFFFFFFFF, 0, 0 };
        CHECK(fm_run(m, false, NEW_WAIT, DB_GRACE_MS) == DD_MISSING && m.t == 0 && m.waiting_on == 0);
    }
    // the file is there at once: no wait text, no sleeping
    {
        FakeMedium m = { 0, 0, true, 0xFFFFFFFF, 0, 0 };
        CHECK(fm_run(m, true, NEW_WAIT, DB_GRACE_MS) == DD_OK && m.t == 0 && m.waiting_on == 0);
    }
    // S8: boot=auto, a good default, nothing held, no marker -> start
    DirectIn in = base();
    CHECK(directboot_decide(in) == DB_START);
    // S2 / S3: C= or fire -> the menu, the default not started
    in = base(); in.key_cbm = true;
    CHECK(directboot_decide(in) == DB_KEY_CBM);
    in = base(); in.key_fire = true;
    CHECK(directboot_decide(in) == DB_KEY_FIRE);
    // S4: the default is missing / changed / refused -> the menu with the reason
    in = base(); in.dstate = DD_MISSING;
    CHECK(directboot_decide(in) == DB_MISSING);
    in = base(); in.dstate = DD_CHANGED;
    CHECK(directboot_decide(in) == DB_CHANGED);
    in = base(); in.dstate = DD_REFUSED;
    CHECK(directboot_decide(in) == DB_REFUSED);
    // S5: the return marker holds the menu; without it the same inputs start (the control)
    in = base(); in.marker = true;
    CHECK(directboot_decide(in) == DB_RETURN);
    in.marker = false;
    CHECK(directboot_decide(in) == DB_START);
    // T290 D9: a failed fast start (an unused one-shot is still there, or the marker says the bitstream did not come up): the menu with a note, no start
    in.fast_failed = true;
    CHECK(directboot_decide(in) == DB_FASTFAIL && !directboot_needs_file(in) && !strcmp(directboot_text(DB_FASTFAIL), "Fast start failed - menu"));
    in.cfg_loaded = false;
    CHECK(directboot_decide(in) == DB_FASTFAIL);
    // T297 D15 (S9): an own large core that came back with F8 > Return to host menu left the core's menu request and the boot ROM's marker: the menu, no note
    in = base(); in.fast_failed = true; in.marker = true;
    CHECK(directboot_decide(in) == DB_RETURN && !directboot_has_note(directboot_decide(in)));
    in = base();
    CHECK(directboot_decide(in) == DB_START);
    // T294 S1 / S15, review nit 7: directboot_setup_due, the condition direct_phase takes: due and the mark landed -> set (one mark); due and the mark did not
    // land -> not set (the boot behaviour decides); not due -> not set and no mark is written
    fk_due = true; fk_lands = true; fk_marks = 0;
    CHECK(directboot_setup_due(fk_due_fn, fk_mark_fn) && fk_marks == 1);
    fk_lands = false; fk_marks = 0;
    CHECK(!directboot_setup_due(fk_due_fn, fk_mark_fn) && fk_marks == 1);
    fk_due = false; fk_lands = true; fk_marks = 0;
    CHECK(!directboot_setup_due(fk_due_fn, fk_mark_fn) && fk_marks == 0);
    printf("T294: setup due: due+landed set, due+failed not set, not due not set (no mark written)\n");
    // T294 S1 / S2, D9: the first start of a new installation whose mark landed (directboot_setup_due) -> the menu with the wizard, no start and no file look,
    // no note; a held key or the marker still win; not due (an update, every later start, or a mark that did not land) -> start
    in = base(); in.setup_due = true;
    CHECK(directboot_decide(in) == DB_SETUP && !directboot_needs_file(in) && !directboot_has_note(DB_SETUP));
    in.key_cbm = true;
    CHECK(directboot_decide(in) == DB_KEY_CBM);
    in.key_cbm = false; in.marker = true;
    CHECK(directboot_decide(in) == DB_RETURN);
    in.marker = false; in.setup_due = false;
    CHECK(directboot_decide(in) == DB_START);
    printf("T294: first start of a new installation: %s; not due (a host.cfg without [Setup], a later start, a mark that did not land): start\n", directboot_text(DB_SETUP));
    // T299 S2: Wizard=update is due as new is (hs_wizard_due): the same setup case, the menu opens with the update flow (hostui.cc wiz_occ)
    fk_due = true; fk_lands = true; fk_marks = 0;
    in = base(); in.setup_due = directboot_setup_due(fk_due_fn, fk_mark_fn);
    CHECK(in.setup_due && fk_marks == 1 && directboot_decide(in) == DB_SETUP);
    printf("T299 S2: Wizard=update: marked once, %s\n", directboot_text(DB_SETUP));
    // S13: boot=menu -> the menu
    in = base(); in.boot = BOOT_MENU;
    CHECK(directboot_decide(in) == DB_OFF);
    // the marker and the keys win over boot=menu too (the person asked for the menu)
    in.marker = true;
    CHECK(directboot_decide(in) == DB_RETURN);
    // no boot.cfg: today's menu, which keeps trying to read it
    in = base(); in.cfg_loaded = false;
    CHECK(directboot_decide(in) == DB_NOCFG);
    CHECK(!strcmp(directboot_text(DB_NOCFG), "boot.cfg could not be read - menu"));
    for (int r = DB_START; r <= DB_FASTFAIL; r++) {                              // the menu shows a note for exactly the reasons the person did not cause
        bool note = r == DB_NOCFG || r == DB_NODEFAULT || r == DB_NOLAST || r == DB_MISSING || r == DB_CHANGED || r == DB_REFUSED || r == DB_FASTFAIL;
        CHECK(directboot_has_note((DbReason)r) == note);
    }
    // issue #69: C= or fire held while boot.cfg is not readable (yet): the menu
    in = base(); in.cfg_loaded = false; in.key_fire = true;
    CHECK(directboot_decide(in) == DB_KEY_FIRE);
    in = base(); in.cfg_loaded = false; in.key_cbm = true;
    CHECK(directboot_decide(in) == DB_KEY_CBM);
    // no default / no entries / a default index outside the list
    in = base(); in.target = -1;
    CHECK(directboot_decide(in) == DB_NODEFAULT);
    in = base(); in.n = 0;
    CHECK(directboot_decide(in) == DB_NODEFAULT);
    in = base(); in.target = 3;
    CHECK(directboot_decide(in) == DB_NODEFAULT);
    // the file is only looked at when everything before it says start
    in = base();
    CHECK(directboot_needs_file(in));
    in.key_cbm = true;
    CHECK(!directboot_needs_file(in));
    in = base(); in.boot = BOOT_MENU;
    CHECK(!directboot_needs_file(in));
    // the file's state does not matter once a key is held
    in = base(); in.key_fire = true; in.dstate = DD_MISSING;
    CHECK(directboot_decide(in) == DB_KEY_FIRE);
    CHECK(!strcmp(directboot_text(DB_START), "") && directboot_text(DB_MISSING)[0]);

    // D3: the marker lives in the last words of the page, outside the struct and its sum
    static uint32_t page[1024];
    memset(page, 0, sizeof(page));
    CHECK(!handover_menu_take(page));
    handover_fill((Handover *)page, "/USB1/cores/a.cor", "A", "1", 7);
    CHECK(handover_valid((Handover *)page));
    handover_menu_request(page);
    CHECK(handover_valid((Handover *)page));                // old readers still accept the block
    CHECK(handover_menu_take(page));
    CHECK(!handover_menu_take(page));                       // read and cleared
    CHECK(handover_valid((Handover *)page));
    page[1022] = HANDOVER_MENU_MAGIC;                       // one word alone is noise, not a request
    CHECK(!handover_menu_take(page));
    CHECK(HANDOVER_MENU_OFFSET >= sizeof(Handover) && HANDOVER_MENU_OFFSET + 8 == 4096);

    // T290 D8 S10, S12: Last starts the entry recorded last; with none recorded (or the entry gone) the menu with its own note
    {
        DirectIn l = base();
        l.boot = BOOT_LAST; l.target = 2;
        CHECK(directboot_decide(l) == DB_START && directboot_needs_file(l));
        l.target = -1;
        CHECK(directboot_decide(l) == DB_NOLAST && !directboot_needs_file(l) && strstr(directboot_text(DB_NOLAST), "Last core"));
        CHECK(directboot_decide(base()) == DB_START);
        // the notes of the file rules name the behaviour in force: under Last "Last core", under Auto "Auto core"
        static const DbReason file_rules[] = { DB_MISSING, DB_CHANGED, DB_REFUSED, DB_ASK };
        for (DbReason r : file_rules) {
            CHECK(!strncmp(directboot_text(r, BOOT_LAST), "Last core: ", 11) && !strncmp(directboot_text(r, BOOT_AUTO), "Auto core: ", 11) && !strncmp(directboot_text(r), "Auto core: ", 11));
        }
        DirectIn a = base();
        a.target = -1;
        CHECK(directboot_decide(a) == DB_NODEFAULT);                                  // Auto without a default keeps its own note
        l.target = 5;
        CHECK(directboot_decide(l) == DB_NOLAST);                                     // an index outside the list is no core either
        l.target = 0; l.key_cbm = true;
        CHECK(directboot_decide(l) == DB_KEY_CBM);                                    // a held key still wins
        l = base(); l.boot = BOOT_LAST; l.dstate = DD_MISSING;
        CHECK(directboot_decide(l) == DB_MISSING);                                    // the file of the recorded core rules like the default's
        l = base(); l.boot = BOOT_LAST; l.fast_failed = true;
        CHECK(directboot_decide(l) == DB_FASTFAIL);
    }

    // D5: one line when it fits 40 columns, else two
    char rows[2][41];
    CHECK(ovtext_layout("Amiga", rows) == 1 && !strcmp(rows[0], "Starting Amiga - hold C= for the menu"));
    CHECK(ovtext_layout("Commodore 64 Ultimate 1.1.0 backup", rows) == 2 && strlen(rows[0]) <= 40 && !strcmp(rows[1], "Hold C= for the menu"));

    // D13: the box is 41 x 21 cells (the gateware then scales 720p to 3x3), the text sits in its middle, the rest is blank on black
    {
        static uint8_t scr[OVTEXT_BOX_COLS * OVTEXT_BOX_ROWS], col[OVTEXT_BOX_COLS * OVTEXT_BOX_ROWS];
        CHECK(OVTEXT_BOX_COLS == 41 && OVTEXT_BOX_ROWS == 21);
        ovtext_layout("Amiga", rows);
        ovtext_fill(rows, 1, scr, col);
        int text_cells = 0, bad = 0;
        for (int r = 0; r < OVTEXT_BOX_ROWS; r++)
            for (int c = 0; c < OVTEXT_BOX_COLS; c++) {
                if (col[r * OVTEXT_BOX_COLS + c] != 0x01) bad++;
                if (scr[r * OVTEXT_BOX_COLS + c] != ' ') { text_cells++; if (r != 10) bad++; }
            }
        CHECK(bad == 0 && text_cells == (int)strlen("Starting Amiga - hold C= for the menu") - 7);   // 7 blanks inside the line
        CHECK(scr[10 * OVTEXT_BOX_COLS + (OVTEXT_BOX_COLS - 37) / 2] == 'S');
        ovtext_layout("Commodore 64 Ultimate 1.1.0 backup", rows);
        ovtext_fill(rows, 2, scr, col);
        CHECK(scr[9 * OVTEXT_BOX_COLS + (OVTEXT_BOX_COLS - (int)strlen(rows[0])) / 2] == 'S');
        CHECK(scr[10 * OVTEXT_BOX_COLS + (OVTEXT_BOX_COLS - 20) / 2] == 'H');
        CHECK(scr[0] == ' ' && scr[OVTEXT_BOX_COLS * OVTEXT_BOX_ROWS - 1] == ' ');
    }

    // T271 D20: a patch as the core to start starts from the direct boot when no question is due; when it is due the menu comes up and starts it at once
    {
        DirectIn in = base();
        in.ask = false;
        CHECK(directboot_decide(in) == DB_START);                                  // patch default, pair remembered or module fits: the direct start
        in.ask = true;
        CHECK(directboot_decide(in) == DB_ASK && directboot_needs_file(in));       // question due: the menu; the file is still looked at first
        CHECK(directboot_text(DB_ASK)[0] && strstr(directboot_text(DB_ASK), "ESP32"));
        in.dstate = DD_MISSING;
        CHECK(directboot_decide(in) == DB_MISSING);                                // the file rules come first
        in.dstate = DD_OK;
        in.key_cbm = true;
        CHECK(directboot_decide(in) == DB_KEY_CBM);                                // a held key still wins over the question
        in.key_cbm = false;
        in.boot = BOOT_MENU;
        CHECK(directboot_decide(in) == DB_OFF);
    }

    if (fails) {
        printf("%d failed\n", fails);
        return 1;
    }
    printf("directboot: ok\n");
    return 0;
}
