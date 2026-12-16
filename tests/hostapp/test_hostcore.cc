// T192.2 P1/P4 (T192 D23): the host's key map as ONE table (host_core.cc).
//  - T192.2-S10: the legends the screen shows are GENERATED from the table; they equal the footers the screen showed before the cut (the strings below are the
//    expected values, kept from the old hostui.cc).
//  - the table: no (context, key) twice, HC_KEY_ANY last in its context, every intent has a name and the names round-trip, every intent is bound somewhere.
//  - resolve: the keys of each context take the intent the old on_key took (a sample per context, the corner cases of the old code).
#include "host_core.h"
#include "host_core_txp.h"
#include "keyboard.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <set>
#include <utility>
#include <vector>
#include "bootcfg.h"

// the stubs of hostcore_stubs.cc
extern int stub_pic_calls, stub_pic_last, stub_keep_calls, stub_protect, stub_ftp, stub_load_default_calls, stub_video_sys, stub_video_hdmi;
extern bool stub_pic_ok, stub_pending, stub_video_moves;
extern std::vector<std::string> stub_calls;
extern bool stub_stage_ok, stub_swap_ok, stub_lock_ok;
extern bool stub_fast_arm_ok, stub_fast_cycle;
extern int stub_fast_clear_calls, stub_bling_calls, stub_cor_origin;
extern int stub_stage_cb_abort;
extern int stub_av_applied, stub_avcol_applied, stub_av_core_calls;
struct StubJump { };

static int g_fail = 0, g_pass = 0;
#define CHECK(c) do { if (c) { g_pass++; } else { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_S(a, b) do { std::string x_ = (a), y_ = (b); if (x_ == y_) { g_pass++; } else { g_fail++; printf("  FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, x_.c_str(), y_.c_str()); } } while (0)

static void legends()
{
    CHECK_S(hc_foot(HCF_MENU), "UP/DOWN select    RETURN start    RIGHT configs    R check entry    V picture");
    CHECK_S(hc_foot(HCF_BROWSE), "UP/DOWN select    RETURN open    A add    S start    RIGHT configs    C copy    M move    DEL twice deletes    LEFT up    V picture");
    CHECK_S(hc_foot(HCF_EDIT), "UP/DOWN select    +/- move    A auto    C rename    LEFT/RIGHT config of this core    DEL twice removes");
    CHECK_S(hc_foot(HCF_NET), "C colours    V picture");
    CHECK_S(hc_foot(HCF_SET), "UP/DOWN select    LEFT/RIGHT or RETURN change    V picture");
    CHECK_S(hc_foot(HCF_BR_MEDIA), "UP/DOWN select    RETURN open    F format as exFAT    V picture");
    CHECK_S(hc_foot(HCF_BR_PLAIN), "UP/DOWN select    RETURN open folder    LEFT up a folder    V picture");
    CHECK_S(hc_foot(HCF_BR_FILE), "UP/DOWN select    RETURN open folder    C copy    M move    DEL twice deletes    LEFT up a folder    V picture");
    CHECK_S(hc_foot(HCF_BR_DIR), "UP/DOWN select    RETURN open folder    DEL twice deletes an empty folder    LEFT up a folder    V picture");
    CHECK_S(hc_foot(HCF_BR_PICK_COPY), "UP/DOWN select    RETURN opens a folder    LEFT up a folder    RETURN on .. or a file copies here    ESC cancels");
    CHECK_S(hc_foot(HCF_BR_PICK_MOVE), "UP/DOWN select    RETURN opens a folder    LEFT up a folder    RETURN on .. or a file moves here    ESC cancels");
    CHECK_S(hc_foot(HCF_BR_ASK), "RETURN replaces the file    any other key cancels");
    CHECK_S(hc_foot(HCF_BR_ASK_REG), "RETURN or Y replaces the file    any other key cancels");      // T271 D14: Replace? Y/N
    CHECK_S(hc_foot(HCF_BR_TXP), "UP/DOWN select    P register patch    C copy    M move    DEL twice deletes    LEFT up a folder    V picture");
    CHECK_S(hc_foot(HCF_BR_PATCH), "UP/DOWN select    P make patch    C copy    M move    DEL twice deletes    LEFT up a folder    V picture");      // T292 P2: an application only
    CHECK_S(hc_foot(HCF_CFG_PATCH), "UP/DOWN pick    RETURN start    LEFT back    A auto");
    CHECK_S(hc_foot(HCF_BR_BACKUP), "UP/DOWN select    A add    S start    R restore    C copy    M move    DEL twice deletes    LEFT up    V picture");
    CHECK_S(hc_foot(HCF_BR_TXU), "UP/DOWN select    U update    C copy    M move    DEL twice deletes    LEFT up a folder    V picture");
    CHECK_S(hc_foot(HCF_BR_INSPECT), "UP/DOWN select    RIGHT open folder    LEFT up a folder    RETURN inspects a .cfw/.ue2    ESC back");
    CHECK_S(hc_foot(HCF_BR_CFW), "UP/DOWN select    A add    S start    P package    R restore    C copy    M move    DEL twice deletes    LEFT up    V picture");
    CHECK_S(hc_foot(HCF_CM_LIST), "UP/DOWN scroll    DEL delete the files that belong to no core    ESC back");
    CHECK_S(hc_foot(HCF_CM_ASK1), "Y continues    RETURN or any other key cancels (No)");
    CHECK_S(hc_foot(HCF_CM_ASK2), "Y deletes the entries listed    RETURN or any other key cancels (No)");
    CHECK_S(hc_foot(HCF_WM), "UP/DOWN select    LEFT/RIGHT or RETURN change    S AP list    M enter AP    L last AP    D disconnect    F forget    ESC back");
    CHECK_S(hc_foot(HCF_PM), "UP/DOWN select    RETURN use this mode    LEFT back");      // T187 D5: the key bar of the Picture page
    CHECK(hc_resolve(HCX_PICMODES, KEY_RETURN) == HCA_PM_APPLY && hc_resolve(HCX_PICMODES, KEY_LEFT) == HCA_BACK && hc_resolve(HCX_PICMODES, KEY_ESCAPE) == HCA_BACK
          && hc_resolve(HCX_PICMODES, KEY_RIGHT) == HCA_NONE && hc_resolve(HCX_PICMODES, 'x') == HCA_NONE);
    CHECK(hc_resolve(HCX_PICMODES, 'v') == HCA_PICTURE_STEP);                                   // V opens the page; on the page it is the global key again
    CHECK(hc_resolve(HCX_SET, KEY_LEFT) == HCA_SET_DEC);       // the closed Picture row is a row of the list: LEFT / RIGHT are consumed in settings_key (Q-D5.1)
    CHECK_S(hc_foot(HCF_CM_EMPTY), "UP/DOWN scroll    ESC back");
    CHECK_S(hc_nav_key(0), "F1");
    CHECK_S(hc_nav_key(1), "F3");
    CHECK_S(hc_nav_key(2), "F5");
    CHECK_S(hc_nav_key(3), "F7");
    CHECK_S(hc_nav_key(4), "F8");
    CHECK_S(hc_foot_of_view(2), hc_foot(HCF_EDIT));
}

static void table()
{
    int n;
    const HcKey *k = hc_keymap(&n);
    std::set<std::pair<int, int> > seen;
    int last_any[HCX_LIST + 1];            // the pseudo contexts HCX_GLOBAL (= HCX_N) and HCX_LIST are indexes too
    for (int i = 0; i <= HCX_LIST; i++) {
        last_any[i] = -1;
    }
    for (int i = 0; i < n; i++) {
        CHECK(seen.insert(std::make_pair((int)k[i].ctx, k[i].key)).second);       // no (context, key) twice
        CHECK(k[i].act > HCA_NONE && k[i].act < HCA_N);
        if (k[i].key == HC_KEY_ANY) {
            last_any[k[i].ctx] = i;
        }
    }
    for (int i = 0; i < n; i++) {
        CHECK(last_any[k[i].ctx] < 0 || i <= last_any[k[i].ctx]);                     // HC_KEY_ANY is the last entry of its context
    }
    for (int a = 1; a < HCA_N; a++) {
        CHECK(hc_act_name(a)[0]);
        CHECK(hc_act_by_name(hc_act_name(a)) == a);
        bool bound = false;
        for (int i = 0; i < n; i++) {
            bound = bound || k[i].act == a;
        }
        CHECK(bound);                                                              // an intent no key reaches would be dead
    }
    CHECK(hc_act_by_name("no.such") == HCA_NONE);
    CHECK(HC_IS_ACT_KEY(HC_ACT_KEY(HCA_ENTRY_START)) && !HC_IS_ACT_KEY(KEY_F8) && HC_ACT_OF_KEY(HC_ACT_KEY(HCA_ENTRY_START)) == HCA_ENTRY_START);
}

static void resolve()
{
    // the global keys beat the context's, except while a picture change waits
    CHECK(hc_resolve(HCX_MENU, KEY_F3) == HCA_NAV_BROWSE);
    CHECK(hc_resolve(HCX_COLORS, KEY_F8) == HCA_NAV_SETTINGS);
    CHECK(hc_resolve(HCX_COLORS, 'v') == HCA_PICTURE_STEP && hc_resolve(HCX_COLORS, 'V') == HCA_PICTURE_STEP);       // V is the picture even in the colour test
    CHECK(hc_resolve(HCX_PICTURE, KEY_F3) == HCA_PICTURE_KEEP && hc_resolve(HCX_PICTURE, KEY_RETURN) == HCA_PICTURE_KEEP && hc_resolve(HCX_PICTURE, 'v') == HCA_PICTURE_KEEP
          && hc_resolve(HCX_PICTURE, KEY_LEFT) == HCA_PICTURE_REVERT && hc_resolve(HCX_PICTURE, KEY_ESCAPE) == HCA_PICTURE_REVERT);   // T187 D5: LEFT / ESC goes back, V keeps like any key
    // the menu
    CHECK(hc_resolve(HCX_MENU, KEY_RETURN) == HCA_ENTRY_START && hc_resolve(HCX_MENU, 'R') == HCA_ENTRY_RECHECK && hc_resolve(HCX_MENU, 'x') == HCA_NONE);
    // the browser: the normal mode, the pick, the inspect, the question
    CHECK(hc_resolve(HCX_BROWSE, KEY_DELETE) == HCA_BROWSE_DELETE && hc_resolve(HCX_BROWSE, KEY_BACK) == HCA_BROWSE_DELETE);
    CHECK(hc_resolve(HCX_BROWSE, KEY_RIGHT) == HCA_CONFIG_LIST);                                                // T198: RIGHT lists the configs of a core (the browser's hc_ui_input turns it into BROWSE_OPEN on a folder row; a pick enters through HCA_BROWSE_ENTER)
    CHECK(hc_resolve(HCX_BROWSE_PICK, KEY_RIGHT) == HCA_BROWSE_ENTER && hc_resolve(HCX_BROWSE_INSPECT, KEY_RIGHT) == HCA_BROWSE_ENTER);
    CHECK(hc_resolve(HCX_BROWSE_PICK, 'c') == HCA_NONE && hc_resolve(HCX_BROWSE_INSPECT, 'a') == HCA_NONE);           // the copy / add keys do nothing in a pick
    CHECK(hc_resolve(HCX_BROWSE_PICK, KEY_BREAK) == HCA_BROWSE_PICK_CANCEL && hc_resolve(HCX_BROWSE_INSPECT, KEY_ESCAPE) == HCA_BROWSE_PICK_CANCEL);
    CHECK(hc_resolve(HCX_BROWSE_ASK, KEY_RETURN) == HCA_BROWSE_REPLACE && hc_resolve(HCX_BROWSE_ASK, 'y') == HCA_BROWSE_REPLACE_CANCEL && hc_resolve(HCX_BROWSE_ASK_REG, 'y') == HCA_BROWSE_REPLACE && hc_resolve(HCX_BROWSE_ASK_REG, 'N') == HCA_BROWSE_REPLACE_CANCEL && hc_resolve(HCX_BROWSE_ASK, KEY_ESCAPE) == HCA_BROWSE_REPLACE_CANCEL);
    // the editor
    CHECK(hc_resolve(HCX_EDIT, '+') == HCA_ENTRY_MOVE_UP && hc_resolve(HCX_EDIT, '=') == HCA_ENTRY_MOVE_UP && hc_resolve(HCX_EDIT, '-') == HCA_ENTRY_MOVE_DOWN);
    CHECK(hc_resolve(HCX_EDIT, KEY_BACK) == HCA_ENTRY_REMOVE && hc_resolve(HCX_EDIT, 'A') == HCA_ENTRY_DEFAULT && hc_resolve(HCX_EDIT, 'C') == HCA_ENTRY_RENAME);
    // the settings: LEFT is -1, RIGHT / SPACE +1, RETURN +1 (its own intent for the legend)
    CHECK(hc_resolve(HCX_SET, KEY_LEFT) == HCA_SET_DEC && hc_resolve(HCX_SET, KEY_RIGHT) == HCA_SET_INC && hc_resolve(HCX_SET, KEY_SPACE) == HCA_SET_INC && hc_resolve(HCX_SET, KEY_RETURN) == HCA_SET_ACTIVATE);
    // the WiFi page and Cores and ROMs
    CHECK(hc_resolve(HCX_WIFI, KEY_BREAK) == HCA_BACK && hc_resolve(HCX_WIFI, 'F') == HCA_WIFI_FORGET && hc_resolve(HCX_WIFI, 'f') == HCA_WIFI_FORGET);
    CHECK(hc_resolve(HCX_CORES, KEY_LEFT) == HCA_BACK && hc_resolve(HCX_CORES, KEY_BACK) == HCA_CORES_DELETE);
    CHECK(hc_resolve(HCX_CORES_ASK1, 'Y') == HCA_CORES_YES && hc_resolve(HCX_CORES_ASK1, KEY_RETURN) == HCA_CORES_NO && hc_resolve(HCX_CORES_ASK1, 'q') == HCA_CORES_NO);
    CHECK(hc_resolve(HCX_CORES_ASK2, KEY_UP) == HCA_CURSOR_UP);                                                  // the list still scrolls while the question is up
    // the colour test: X and x differ, only the lower case patterns
    CHECK(hc_resolve(HCX_COLORS, 'x') == HCA_COLORS_SINGLE && hc_resolve(HCX_COLORS, 'X') == HCA_COLORS_MULTI && hc_resolve(HCX_COLORS, 'r') == HCA_COLORS_PATTERN);
    CHECK(hc_resolve(HCX_COLORS, 'R') == HCA_NONE && hc_resolve(HCX_COLORS, KEY_RETURN) == HCA_COLORS_CLOSE);
    CHECK(hc_resolve(HCX_NET, 'C') == HCA_NET_COLORS);
    // an intent that no key reaches in a context does nothing there
    CHECK(hc_act_in_ctx(HCX_WIFI, HCA_WIFI_SCAN) && !hc_act_in_ctx(HCX_SET, HCA_WIFI_SCAN) && hc_act_in_ctx(HCX_SET, HCA_NAV_MENU));
}

// ---- the boot menu commands (T192.2-S2): each one equals the old call path of hostui.cc on the same boot.cfg ----------------------------------------------
static std::string g_disk;                 // what the board's boot.cfg holds
static bool g_disk_ok = true, g_disk_save_ok = true;
static int g_saves, g_changed;
static int p_load(char *buf, int cap)
{
    if (!g_disk_ok) return -1;
    int n = (int)g_disk.size() < cap ? (int)g_disk.size() : cap;
    memcpy(buf, g_disk.data(), n);
    return n;
}
static bool p_save(const char *text, int n)
{
    g_saves++;
    if (!g_disk_save_ok) return false;
    g_disk.assign(text, n);
    return true;
}
static void p_changed() { g_changed++; }
static std::string g_state_disk;           // what the board's Flash:/trx/boot.state holds
static bool g_state_present, g_state_save_ok = true;
static int g_state_saves;
static int p_sload(char *buf, int cap)
{
    if (!g_state_present) return -1;
    int n = (int)g_state_disk.size() < cap ? (int)g_state_disk.size() : cap;
    memcpy(buf, g_state_disk.data(), n);
    return n;
}
static bool p_ssave(const char *text, int n)
{
    g_state_saves++;
    if (!g_state_save_ok) return false;
    g_state_disk.assign(text, n);
    g_state_present = true;
    return true;
}
static void state_reset() { g_state_disk.clear(); g_state_present = false; g_state_save_ok = true; g_state_saves = 0; }

static const char *FIXTURE =
    "countdown=0\ndirect=0\ndefault=1\n"
    "core=/SD/a.cor|Alpha|aa|100|7|1\ncore=/SD/b.cor|Beta|bb|200|8|2\ncore=/SD/c.cor|Gamma|cc|300|9|3\n";

static std::string fmt(const BootCfg &c)
{
    char b[BOOT_MAX * 260 + 128];
    int n = bootcfg_format(&c, b, sizeof(b));
    return n < 0 ? std::string() : std::string(b, n);
}

static void commands()
{
    static const HcPlatform plat = { p_load, p_save, p_changed, 0, 0, 0, 0, p_sload, p_ssave };
    hc_init(&plat);
    BootCfg ref;
    auto fresh = [&]() { bootcfg_init(&ref); bootcfg_parse(&ref, FIXTURE); state_reset(); hc_cfg_reset(FIXTURE); g_saves = g_changed = 0; g_disk.clear(); g_disk_ok = g_disk_save_ok = true; };

    // the start state: empty, not loaded, not edited; a reset loads
    hc_cfg_clear();
    CHECK(!hc_cfg_loaded() && !hc_cfg_edited() && hc_cfg().n == 0);
    fresh();
    CHECK(hc_cfg_loaded() && !hc_cfg_edited() && hc_cfg().n == 3 && fmt(hc_cfg()) == fmt(ref));

    // move: the old path was bootcfg_move then the save
    fresh();
    bootcfg_move(&ref, 1, -1);
    CHECK(hc_entry_move(1, -1) == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref) && g_saves == 1 && g_changed == 1 && hc_cfg_edited());
    CHECK(hc_cfg().def == 0);                                                 // the default follows
    // default
    fresh();
    ref.def = 2;
    CHECK(hc_entry_default(2) == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref));
    // remove
    fresh();
    bootcfg_remove(&ref, 0);
    CHECK(hc_entry_remove(0) == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref) && hc_cfg().n == 2);
    // rename: a good name, then a refused one saves nothing
    fresh();
    bootcfg_rename(&ref, 2, "Gamma 2");
    CHECK(hc_entry_rename(2, "Gamma 2") == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref));
    int saves = g_saves, changed = g_changed;
    CHECK(hc_entry_rename(2, "a|b") == HCR_REFUSED && fmt(hc_cfg()) == fmt(ref) && g_saves == saves && g_changed == changed);
    CHECK(hc_entry_rename(2, "") == HCR_REFUSED && hc_entry_rename(9, "x") == HCR_REFUSED);
    // add: a good entry; a name with '|' is refused and nothing is saved; a full menu is refused
    fresh();
    bootcfg_add(&ref, "Delta", "/SD/d.cor", "dd", 400, 10, 4);
    CHECK(hc_entry_add("Delta", "/SD/d.cor", "dd", 400, 10, 4) == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref));
    saves = g_saves;
    CHECK(hc_entry_add("D|elta", "/SD/e.cor", "ee", 1, 1, 1) == HCR_REFUSED && g_saves == saves && hc_cfg().n == 4);
    for (int i = hc_cfg().n; i < BOOT_MAX; i++) {
        char nm[16], pa[32];
        snprintf(nm, sizeof(nm), "E%d", i);
        snprintf(pa, sizeof(pa), "/SD/x%d.cor", i);
        CHECK(hc_entry_add(nm, pa, "", 1, 1, 1) == HCR_OK);
    }
    CHECK(hc_entry_add("one too many", "/SD/y.cor", "", 1, 1, 1) == HCR_REFUSED && hc_cfg().n == BOOT_MAX);
    // T254 D7: A on a firmware whose entry still has the name A gave it before T254 (the .bit header's) renames the entry in the same
    // save; an entry with another name keeps it (T198 D17); the rename goes by the path, never by the name alone
    fresh();
    bootcfg_rename(&ref, 1, "Gideon 3.15");
    bootcfg_add(&ref, "Gideon 3.15", "/SD/b.cor", "", 5, 6, 0);
    CHECK(hc_entry_add("Gideon 3.15", "/SD/b.cor", "", 5, 6, 0, "Beta") == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref) && g_saves == 1);
    fresh();
    bootcfg_add(&ref, "Gideon 3.15", "/SD/b.cor", "", 5, 6, 0);
    CHECK(hc_entry_add("Gideon 3.15", "/SD/b.cor", "", 5, 6, 0, "u64_mk2_artix 2026/10/25 12:00:00") == HCR_OK && fmt(hc_cfg()) == fmt(ref)
          && !strcmp(hc_cfg().e[1].name, "Beta"));
    fresh();
    bootcfg_add(&ref, "Gideon 3.15", "/SD/n.cor", "", 5, 6, 0);
    CHECK(hc_entry_add("Gideon 3.15", "/SD/n.cor", "", 5, 6, 0, "Alpha") == HCR_OK && fmt(hc_cfg()) == fmt(ref) && !strcmp(hc_cfg().e[0].name, "Alpha"));
    // T290 D8 S18: the boot behaviour is one setting: set by value, cycled forward and back; every change is written at once; a value out of range changes nothing
    fresh();
    CHECK(hc_cfg().boot == BOOT_MENU);
    ref.boot = BOOT_AUTO;
    CHECK(hc_boot_set(BOOT_AUTO) == HCR_OK && fmt(hc_cfg()) == fmt(ref) && g_disk == fmt(ref) && g_saves == 1 && hc_cfg().boot == BOOT_AUTO);
    CHECK(hc_boot_set(7) == HCR_REFUSED && hc_boot_set(-1) == HCR_REFUSED && hc_cfg().boot == BOOT_AUTO && g_saves == 1);
    CHECK(hc_boot_cycle(+1) == HCR_OK && hc_cfg().boot == BOOT_LAST);
    CHECK(hc_boot_cycle(+1) == HCR_OK && hc_cfg().boot == BOOT_MENU);
    CHECK(hc_boot_cycle(+1) == HCR_OK && hc_cfg().boot == BOOT_AUTO);                 // Auto, Last, Menu, round
    CHECK(hc_boot_cycle(-1) == HCR_OK && hc_cfg().boot == BOOT_MENU);
    CHECK(hc_boot_cycle(-1) == HCR_OK && hc_cfg().boot == BOOT_LAST);
    CHECK(g_state_disk == "boot=last\n" && g_disk.find("direct=1\n") != std::string::npos && g_disk.find("boot=") == std::string::npos);
    // boot.state is written only when its text changes (flash wear): a change of the entries or of the picture writes boot.cfg alone
    int ss = g_state_saves;
    CHECK(hc_entry_default(1) == HCR_OK && g_state_saves == ss);
    CHECK(hc_boot_set(BOOT_MENU) == HCR_OK && g_state_saves == ss + 1 && g_state_disk == "boot=menu\n" && g_disk.find("direct=0\n") != std::string::npos);
    // a save of boot.state that fails is a failed save (the change stays in memory)
    g_state_save_ok = false;
    CHECK(hc_boot_set(BOOT_LAST) == HCR_SAVE_FAILED && hc_cfg().boot == BOOT_LAST);
    g_state_save_ok = true;
    // S19 (older core application): a core application built before T290 D8 rewrites boot.cfg through its own BootCfg and drops what it does not know; boot.state is not its file
    fresh();
    CHECK(hc_boot_set(BOOT_LAST) == HCR_OK && hc_cfg().n == 3);
    {
        BootCfg app;                                                          // the core application's round trip
        bootcfg_parse(&app, g_disk.c_str());
        char t[BOOT_MAX * 260 + 128];
        int tn = bootcfg_format(&app, t, sizeof(t));
        CHECK(tn > 0);
        g_disk.assign(t, tn);
        g_disk += "lib_attempt=0\n";
    }
    hc_cfg_clear();
    CHECK(hc_cfg_try_load() && hc_cfg().boot == BOOT_LAST && hc_cfg().n == 3);
    // no boot.state (the first start after the update, a downgrade and an upgrade): direct= decides, boot.state is written at the next change
    state_reset();
    hc_cfg_clear();
    CHECK(hc_cfg_try_load() && hc_cfg().boot == BOOT_AUTO && g_state_saves == 0);
    CHECK(hc_boot_set(BOOT_LAST) == HCR_OK && g_state_disk == "boot=last\n");
    // boot.state against direct=: an older host changed the row to Menu in boot.cfg (direct=0): the file wins over the state
    g_state_disk = "boot=last\nlast=/SD/a.cor|\n"; g_state_present = true;
    g_disk = "direct=0\ndefault=1\ncore=/SD/a.cor|Alpha|aa|100|7|1\n";
    hc_cfg_clear();
    CHECK(hc_cfg_try_load() && hc_cfg().boot == BOOT_MENU && !strcmp(hc_cfg().last_path, "/SD/a.cor"));
    // a save that fails: the change stays in memory, the result says so (the screen shows its note)
    fresh();
    g_disk_save_ok = false;
    bootcfg_move(&ref, 2, -1);
    CHECK(hc_entry_move(2, -1) == HCR_SAVE_FAILED && fmt(hc_cfg()) == fmt(ref) && g_disk.empty() && hc_cfg_edited());

    // try_load: nothing readable yet = false and nothing changed; then the file is read, a late boot.cfg is not "edited"
    hc_cfg_clear();
    g_disk_save_ok = true;
    g_disk_ok = false;
    stub_load_default_calls = 0;
    CHECK(!hc_cfg_try_load() && !hc_cfg_loaded() && stub_load_default_calls == 0);
    g_disk_ok = true;
    g_disk = FIXTURE;
    g_saves = 0;
    CHECK(hc_cfg_try_load() && hc_cfg_loaded() && !hc_cfg_edited() && hc_cfg().n == 3 && hc_cfg().def == 1 && g_saves == 0 && stub_load_default_calls == 1);
    // ... a boot.cfg with the old video= moves it to host.cfg once and rewrites the file without it
    hc_cfg_clear();
    g_disk = std::string(FIXTURE) + "video=0,2\n";
    stub_video_moves = true;
    g_saves = 0;
    CHECK(hc_cfg_try_load() && stub_video_sys == 0 && stub_video_hdmi == 2 && g_saves == 1 && hc_cfg().vid_sys == -1 && hc_cfg().vid_hdmi == -1 && g_disk.find("video=-1,-1\n") != std::string::npos && stub_av_applied == 1);
    stub_video_moves = false;

    // the module settings go through the core
    hc_protect_set(true);
    CHECK(stub_protect == 1);
    hc_protect_set(false);
    CHECK(stub_protect == 0);
    hc_ftp_set(true);
    CHECK(stub_ftp == 1);
    // T265 P4: the A/V port setting is kept in boot.cfg `video=` and written to the host at once
    g_saves = 0;
    hc_av_set(false);
    CHECK(hc_cfg().vid_av == 0 && stub_av_applied == 0 && g_saves == 1 && g_disk.find(",0\n") != std::string::npos);
    hc_av_set(1);
    CHECK(hc_cfg().vid_av == 1 && stub_av_applied == 1 && g_saves == 2);
    hc_av_set(2);                                     // T259 P5: S-Video, stored as 2 and written as 2
    CHECK(hc_cfg().vid_av == 2 && stub_av_applied == 2 && g_saves == 3 && g_disk.find(",2\n") != std::string::npos);
    // T259 D32: the colour system is the fourth field (Auto is not written), goes out with the mode, a mode change keeps it
    hc_avcol_set(1);
    CHECK(hc_cfg().vid_avcol == 1 && stub_avcol_applied == 1 && stub_av_applied == 2 && g_disk.find(",2,1\n") != std::string::npos);
    hc_avcol_set(2);
    CHECK(hc_cfg().vid_avcol == 2 && stub_avcol_applied == 2 && g_disk.find(",2,2\n") != std::string::npos);
    hc_av_set(1);
    CHECK(hc_cfg().vid_av == 1 && hc_cfg().vid_avcol == 2 && stub_av_applied == 1 && stub_avcol_applied == 2 && g_disk.find(",1,2\n") != std::string::npos);
    hc_avcol_set(0);
    CHECK(hc_cfg().vid_avcol == 0 && stub_avcol_applied == 0 && g_disk.find(",1,") == std::string::npos);
    hc_av_set(1);
    char why[64] = "";
    stub_pic_ok = true;
    CHECK(hc_picture_set(2, why, sizeof(why)) && stub_pic_last == 2);
    stub_pic_ok = false;
    CHECK(!hc_picture_set(4, why, sizeof(why)) && !strcmp(why, "the screen does not name it"));
    stub_pending = true;
    CHECK(hc_picture_keep());
    stub_pending = false;
    CHECK(!hc_picture_keep());
}

// ---- the start sequence (T192.2-S6, S7, S8, S13): the order of the calls, the last checks, the lock rule, one start at a time ------------------------
// The fakes of hostcore_stubs.cc and the hooks below write ONE list, in the order things happened.
static int g_abort_at, g_pn;                        // progress() answers "abort" at this call (1-based); 0 never
static bool g_key_abort, g_nested;                  // the last key check says abort; the first progress call tries a second start
static std::string g_nested_why;
static HcStartHooks g_h;

static void ev(const std::string &s) { stub_calls.push_back(s); }
static int h_progress(int step, int pct, const char *, void *)
{
    g_pn++;
    ev("progress " + std::to_string(step) + " " + std::to_string(pct));
    if (g_nested && g_pn == 1) {
        HcStartEntry e2 = { "/SD/b.cor", false, 0, false };
        const char *w = hc_start_sequence(e2, HC_START_MENU, g_h, 0);
        g_nested_why = w ? w : "(null)";
    }
    return g_abort_at && g_pn == g_abort_at;
}
static bool h_abort_key(void *) { ev("abort_key"); return g_key_abort; }
static void h_pause(void *, int ms) { ev("pause " + std::to_string(ms)); }
static void h_settle(void *) { ev("settle"); }
static void h_lap(void *, const char *w) { ev(w ? std::string("lap ") + w : std::string("lap start")); }
static void h_before(void *, bool full) { ev(full ? "before_jump full" : "before_jump core"); }

struct SeqRun {
    std::string calls, why;
    bool jumped, staged;
};
static std::string join(const std::vector<std::string> &v)
{
    std::string o;
    for (size_t i = 0; i < v.size(); i++) {
        o += (i ? "|" : "") + v[i];
    }
    return o;
}
static SeqRun run_seq(bool full, bool trusted, bool verify, int mode, int abort_at = 0, bool key_abort = false, const char *path = "/SD/a.cor")
{
    static BootEntry be;
    g_h = { h_progress, h_abort_key, h_pause, h_settle, h_lap, h_before, 0 };
    stub_calls.clear();
    g_pn = 0;
    g_abort_at = abort_at;
    g_key_abort = key_abort;
    HcStartEntry e = { path, full, trusted ? &be : 0, verify };
    HcStartOutcome oc;
    SeqRun r;
    r.jumped = false;
    const char *w = 0;
    try {
        w = hc_start_sequence(e, mode, g_h, &oc);
    } catch (StubJump &) {
        r.jumped = true;
    }
    r.why = w ? w : "";
    r.staged = oc.staged;
    r.calls = join(stub_calls);
    return r;
}
static bool has(const std::string &hay, const char *needle) { return hay.find(needle) != std::string::npos; }

static void start_sequence()
{
    stub_stage_ok = stub_swap_ok = stub_lock_ok = true;
    stub_stage_cb_abort = 0;
    g_nested = false;
    // the menu, a core: stage, the check, swap, the last steps, the pause, the last key check, jump
    SeqRun r = run_seq(false, true, false, HC_START_MENU);
    CHECK_S(r.calls, "lap start|core_stage trusted|progress 0 50|lap bundle ready|progress 0 100|lap start|core_swap cb|lap core loaded|progress 2 100|progress 3 0|progress 4 0|settle|pause 200|abort_key|av_core|before_jump core|core_jump");
    CHECK(r.jumped && r.staged && !hc_start_running());
    CHECK(stub_bling_calls == 1);                                      // T290 D4: the keyboard LED chain is on before a core starts
    CHECK(stub_av_core_calls == 1);                                   // T259 D33: the A/V standard goes back to the core's raster before the jump
    // ... a direct start: the held keys are the check, the swap reports nothing, no pause
    r = run_seq(false, true, false, HC_START_DIRECT);
    CHECK_S(r.calls, "lap start|core_stage skip trusted|progress 0 50|progress 0 0|lap bundle ready|lap start|core_swap nocb|lap core loaded|av_core|before_jump core|core_jump");
    CHECK(r.jumped);
    // a firmware (a .cfw, a large .cor): the menu: stage, the last steps, the key check, the lock, jump; the direct start: stage, the check, the lock, jump
    r = run_seq(true, false, false, HC_START_MENU);
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|lap firmware ready|progress 2 100|progress 3 0|progress 4 0|settle|pause 200|abort_key|fast_oneshot|lock_flash|av_core|before_jump full|legacy_jump");   // T297 D8: every large core is armed
    r = run_seq(true, false, true, HC_START_MENU);
    CHECK(has(r.calls, "legacy_stage verify|"));      // a firmware started once is checked
    r = run_seq(true, false, false, HC_START_DIRECT);
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|fast_oneshot|lock_flash|av_core|before_jump full|legacy_jump");

    // T290 D9: a stock firmware (.cfw): menu start and direct start alike write a one-shot record and ask for the power cycle (nothing after it when it goes out), and start from
    // here when it cannot; the host writes no persistent record; a large .cor and a partial core leave no record
    stub_fast_arm_ok = true;
    stub_fast_cycle = true;
    stub_fast_clear_calls = 0;
    r = run_seq(true, false, false, HC_START_DIRECT, 0, false, "/SD/stock.cfw");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|fast_oneshot");
    CHECK(r.jumped && !has(r.calls, "lock_flash") && !has(r.calls, "legacy_jump") && !has(r.calls, "persistent"));
    stub_fast_cycle = false;                                          // the power cycle cannot go out: the old start
    r = run_seq(true, false, false, HC_START_DIRECT, 0, false, "/SD/stock.cfw");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|fast_oneshot|lock_flash|av_core|before_jump full|legacy_jump");
    stub_fast_cycle = true;
    r = run_seq(true, false, false, HC_START_MENU, 0, false, "/SD/stock.cfw");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|lap firmware ready|progress 2 100|progress 3 0|progress 4 0|settle|pause 200|abort_key|fast_oneshot");
    CHECK(r.jumped && !has(r.calls, "lock_flash") && !has(r.calls, "legacy_jump"));
    stub_fast_cycle = false;
    r = run_seq(true, false, false, HC_START_MENU, 0, false, "/SD/stock.cfw");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|lap firmware ready|progress 2 100|progress 3 0|progress 4 0|settle|pause 200|abort_key|fast_oneshot|lock_flash|av_core|before_jump full|legacy_jump");
    stub_fast_clear_calls = 0;
    // T297 S3 (D8): a large .cor of ours arms the one-shot like a stock firmware, and the power cycle (nothing after it when it goes out); the DFX start (S8) below arms nothing
    stub_fast_cycle = true;
    r = run_seq(true, false, false, HC_START_DIRECT);
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|fast_oneshot");
    CHECK(r.jumped && !has(r.calls, "lock_flash") && !has(r.calls, "legacy_jump") && !has(r.calls, "restage"));
    stub_fast_cycle = false;
    r = run_seq(true, false, false, HC_START_MENU);
    CHECK(has(r.calls, "|abort_key|fast_oneshot|lock_flash|") && has(r.calls, "legacy_jump") && stub_fast_clear_calls == 0);
    // a .cor converted from or backed up as a stock firmware (commodore-121.cor) arms like a .cfw (T290 review of 65cb23d6c)
    stub_cor_origin = 2;                                              // COR_ORIGIN_BACKUP
    stub_fast_cycle = true;
    r = run_seq(true, false, false, HC_START_DIRECT, 0, false, "/SD/commodore-121.cor");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|fast_oneshot");
    CHECK(r.jumped && !has(r.calls, "persistent"));
    stub_fast_cycle = false;
    stub_cor_origin = 0;

    // D13: the lock for a firmware, never for a partial core (menu and direct)
    for (int mode = 0; mode < 2; mode++) {
        r = run_seq(false, true, false, mode);
        CHECK(!has(r.calls, "lock_flash") && r.jumped);
        r = run_seq(true, false, false, mode);
        CHECK(has(r.calls, "lock_flash") && r.jumped);
    }
    // a lock that did not take refuses the start: no jump, the reason is the lock's
    stub_lock_ok = false;
    for (int mode = 0; mode < 2; mode++) {
        r = run_seq(true, false, false, mode);
        CHECK(!r.jumped && has(r.calls, "lock_flash") && !has(r.calls, "legacy_jump"));
        CHECK_S(r.why, "the flash could not be protected (the status register did not take it); nothing was started");
    }
    stub_lock_ok = true;

    // the last checks: a key before the swap stops with nothing loaded; after the swap the core is loaded but not started; the firmware stops before the lock
    r = run_seq(false, true, false, HC_START_MENU, 2);                       // progress call 2 is (VERIFY, 100) after the stage
    CHECK_S(r.why, CORE_ABORTED);
    CHECK(!r.jumped && !has(r.calls, "core_swap") && !has(r.calls, "core_jump"));
    r = run_seq(false, true, false, HC_START_DIRECT, 2);                     // the direct start's check
    CHECK_S(r.why, CORE_ABORTED);
    CHECK(!r.jumped && !has(r.calls, "core_swap"));
    r = run_seq(false, true, false, HC_START_MENU, 3);                       // call 3 is the last steps after the swap
    CHECK_S(r.why, CORE_LOADED_NOT_STARTED);
    CHECK(!r.jumped && has(r.calls, "core_swap") && !has(r.calls, "pause") && !has(r.calls, "core_jump"));
    r = run_seq(false, true, false, HC_START_MENU, 0, true);                 // the key after the pause
    CHECK_S(r.why, CORE_LOADED_NOT_STARTED);
    CHECK(!r.jumped && has(r.calls, "abort_key") && !has(r.calls, "before_jump"));
    r = run_seq(true, false, false, HC_START_MENU, 2);
    CHECK_S(r.why, CORE_ABORTED);
    CHECK(!r.jumped && !has(r.calls, "lock_flash") && !has(r.calls, "legacy_jump"));
    r = run_seq(true, false, false, HC_START_MENU, 0, true);
    CHECK_S(r.why, CORE_ABORTED);
    CHECK(!r.jumped && !has(r.calls, "lock_flash"));
    r = run_seq(true, false, false, HC_START_DIRECT, 2);
    CHECK_S(r.why, CORE_ABORTED);
    CHECK(!r.jumped && !has(r.calls, "lock_flash"));
    // a key while the stage reads (the real stage honours the callback's answer)
    stub_stage_cb_abort = 1;
    r = run_seq(false, true, false, HC_START_MENU, 1);
    CHECK_S(r.why, CORE_ABORTED);
    CHECK(!r.staged && !r.jumped && !has(r.calls, "core_swap"));
    stub_stage_cb_abort = 0;
    // a stage that fails is not the entry's fault of a later step; a swap that fails leaves the staged flag set
    stub_stage_ok = false;
    r = run_seq(false, true, false, HC_START_MENU);
    CHECK(!r.staged && r.why == "cannot read the bundle" && !r.jumped);
    stub_stage_ok = true;
    stub_swap_ok = false;
    r = run_seq(false, true, false, HC_START_MENU);
    CHECK(r.staged && r.why == "the ICAP did not answer" && !r.jumped && !has(r.calls, "core_jump"));
    stub_swap_ok = true;

    // T297: the staging outcome (S2 in the flash, S1 copied) and the start log line (S7, also for the direct boot); the in-flash start stages no application, so a start that
    // cannot cycle the power reads it for the hand-over from here (D5); a DFX start (S8) never arms
    {
        static std::vector<std::string> lines;
        static std::vector<std::string> rec;                               // T297 M2: what reaches startlog.txt (through the platform's record hook)
        static const HcPlatform plat = { p_load, p_save, p_changed, 0, [](const char *l) { lines.push_back(l); }, 0, 0, 0, 0,
                                         [](const char *l) { rec.push_back(l); }, []() { stub_calls.push_back("record_flush"); }, 0 };
        hc_init(&plat);
        extern bool stub_in_flash, stub_restage_ok;
        auto line_with = [&](const char *needle) {
            for (size_t i = 0; i < lines.size(); i++) {
                if (lines[i].find(needle) != std::string::npos) {
                    return lines[i];
                }
            }
            return std::string("(none)");
        };
        stub_in_flash = true;
        stub_fast_cycle = true;
        lines.clear();
        r = run_seq(true, false, false, HC_START_DIRECT);                  // S2 + S3: in the flash, an own large core: arm, power cycle, nothing else
        CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|record_flush|fast_oneshot");
        CHECK(r.jumped && !has(r.calls, "restage") && !has(r.calls, "lock_flash"));
        CHECK_S(line_with("staging:"), "[host] staging: core in flash (checked 4000 ms), 4100 ms in all, largest free flash run 2000 KiB");
        CHECK(rec.size() == 1 && rec[0] == "staging: core in flash (checked 4000 ms), 4100 ms in all, largest free flash run 2000 KiB");   // M2: the same line, no prefix, in the start log
        stub_fast_cycle = false;                                           // the power cycle does not go out: the application is staged, then the start from here
        r = run_seq(true, false, false, HC_START_DIRECT);
        CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|record_flush|fast_oneshot|record_flush|restage|lock_flash|av_core|before_jump full|legacy_jump");
        stub_restage_ok = false;                                           // ... and cannot read it: the start stops with the reason, nothing is handed over
        r = run_seq(true, false, false, HC_START_DIRECT);
        CHECK(!r.jumped && r.why == "stub: cannot read the application" && !has(r.calls, "lock_flash") && !has(r.calls, "legacy_jump"));
        stub_restage_ok = true;
        stub_in_flash = false;                                             // S1: copied; the application is in RAM already, no second read
        stub_fast_cycle = false;
        lines.clear();
        rec.clear();
        r = run_seq(true, false, false, HC_START_MENU);
        CHECK(!has(r.calls, "restage") && has(r.calls, "fast_oneshot"));
        CHECK_S(line_with("staging:"), "[host] staging: core copied to flash (SD read 9000 ms, bitstream 2500 ms, application 1800 ms), 14000 ms in all, largest free flash run 2000 KiB");
        CHECK(!rec.empty() && rec[0].compare(0, 8, "staging:") == 0 && has(r.calls, "record_flush"));
        // T297 D16 (S10): [Start] Core program = SD card: an own large core is staged with app_sd, arms no record, cycles no power and hands over from here; in the flash
        // already, its application is read from the SD card for that; a stock firmware takes the flash way whatever the setting says
        {
            extern bool stub_app_flash;
            stub_app_flash = false;
            stub_fast_cycle = true;                                        // a power cycle would go out: none is asked for
            stub_in_flash = false;
            stub_cor_origin = COR_ORIGIN_TRX;
            lines.clear();
            rec.clear();
            r = run_seq(true, false, false, HC_START_MENU);
            CHECK(has(r.calls, "legacy_stage sd|") && !has(r.calls, "fast_oneshot") && !has(r.calls, "restage") && has(r.calls, "record_flush|lock_flash|av_core|before_jump full|legacy_jump"));
            CHECK_S(line_with("staging:"), "[host] staging: bitstream copied to flash, program from the SD card (SD read 9000 ms, bitstream 2500 ms), 14000 ms in all, largest free flash run 2000 KiB");
            stub_in_flash = true;
            lines.clear();
            r = run_seq(true, false, false, HC_START_DIRECT);
            CHECK_S(r.calls, "lap start|legacy_stage sd|progress 0 50|progress 0 0|lap firmware ready|record_flush|restage|lock_flash|av_core|before_jump full|legacy_jump");
            CHECK_S(line_with("staging:"), "[host] staging: bitstream in flash (checked 4000 ms), 4100 ms in all, largest free flash run 2000 KiB");
            r = run_seq(true, false, false, HC_START_DIRECT, 0, false, "/SD/stock.cfw");     // a stock firmware: armed as before
            CHECK(has(r.calls, "fast_oneshot") && r.jumped && !has(r.calls, "legacy_jump"));
            stub_cor_origin = 2;                                           // COR_ORIGIN_BACKUP: a converted stock firmware is no own core either
            r = run_seq(true, false, false, HC_START_DIRECT, 0, false, "/SD/commodore-121.cor");
            CHECK(has(r.calls, "fast_oneshot"));
            stub_cor_origin = 0;
            stub_in_flash = false;
            stub_app_flash = true;
        }
        // S8: a core that loads through the ICAP arms nothing, writes nothing to the flash drive, power cycles nothing
        stub_fast_cycle = true;
        lines.clear();
        r = run_seq(false, true, false, HC_START_DIRECT);
        CHECK(r.jumped && !has(r.calls, "fast_") && !has(r.calls, "restage") && !has(r.calls, "legacy_") && line_with("staging:") == "(none)");
        stub_fast_cycle = false;
    }

    // S13: one start at a time. A second one from inside the first is refused and changes nothing; the slot is free again afterwards, also after an abort
    g_nested = true;
    g_nested_why.clear();
    r = run_seq(false, true, false, HC_START_MENU);
    CHECK_S(g_nested_why, HC_START_BUSY);
    CHECK(r.jumped && !hc_start_running());
    CHECK(!has(r.calls, "lap start|core_stage trusted|progress 0 50|lap start"));                     // the refused start called no module
    g_nested = false;
    r = run_seq(false, true, false, HC_START_MENU, 2);
    CHECK(!r.jumped && !hc_start_running());
    r = run_seq(false, true, false, HC_START_MENU);
    CHECK(r.jumped);
    // T198 S6/S5 (D7): a start with a config hands its name over, a plain start hands over "" (never the previous one)
    {
        extern std::string stub_start_config;
        g_h = { h_progress, h_abort_key, h_pause, h_settle, h_lap, h_before, 0 };
        static BootEntry be2;
        HcStartEntry e = { "/SD/a.cor", false, &be2, false, "Demo collection" };
        HcStartOutcome oc;
        try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
        CHECK(stub_start_config == "Demo collection");
        e.config = "";
        try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
        CHECK(stub_start_config.empty());
        hc_start_config_set("Games");                      // D8: the overlay arms it, the start takes it once
        try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
        CHECK(stub_start_config == "Games");
        try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
        CHECK(stub_start_config.empty());
    }
}

// ---- the entries' state and the lazy reader (T101 S10): in the order the loop meant it. The files are not there (a fake file system); the render bench
// reads real bundles through the same code. -----------------------------------------------------------------------------------------------------
class NoFs : public StartFs {
public:
    int stats = 0, opens = 0;
    bool stat(const char *, FileStat *) override { stats++; return false; }
    CorSource *open(const char *) override { opens++; return 0; }
    int list(const char *) override { return 0; }
};

static void entries()
{
    static NoFs fs;
    static std::vector<std::string> lines;
    static const HcPlatform plat = { p_load, p_save, p_changed, &fs, [](const char *l) { lines.push_back(l); }, 0 };
    hc_init(&plat);
    hc_cfg_reset(FIXTURE);                                                    // default 1, three entries
    hc_lazy_reset();
    CHECK(hc_est(0) == ES_UNKNOWN && hc_est(1) == ES_UNKNOWN && !hc_efull(0));
    CHECK(hc_startable(0) && hc_startable(2) && !hc_startable(3) && !hc_startable(-1));           // an entry not read yet starts too
    CHECK(hc_lazy_next(2) == 1);                                              // the default first
    HcLazy z;
    CHECK(hc_lazy_step(false, 2, &z) && z.index == 1 && z.unit == HCL_STATE && !z.icon_next && hc_est(1) == ES_MISSING);        // not there: no icon follows
    CHECK(!hc_startable(1) && hc_efull(1) == false);
    CHECK(hc_lazy_next(2) == 2);                                              // then the cursor's entry
    CHECK(hc_lazy_step(false, 2, &z) && z.index == 2);
    CHECK(hc_lazy_next(2) == 0 && hc_lazy_step(false, 2, &z) && z.index == 0);
    CHECK(hc_lazy_next(2) == -1 && !hc_lazy_step(false, 2, &z));
    CHECK(fs.opens > 0 && fs.stats > 0);
    // a quiet pass migrates an old entry (no mtime) only when it exists: these do not
    CHECK(!hc_lazy_step(true, 0, &z) || z.unit != HCL_ICON);
    // mark: one entry is read again; reset: all of them
    hc_lazy_mark(0);
    CHECK(hc_lazy_next(1) == 0 && hc_est(0) == ES_MISSING);                   // the old state stays until the new one is in
    hc_lazy_reset();
    CHECK(hc_est(0) == ES_UNKNOWN && hc_lazy_next(0) == 1);
    CHECK(hc_in_menu("/SD/b.cor") == 1 && hc_in_menu("/SD/zzz.cor") == -1);
    hc_entry_origin(0, 3);
    CHECK(hc_einfo(0).origin == 3);
    CHECK(!hc_is_full("/SD/a.cor") && hc_is_full("/SD/x.cfw"));              // a .cfw is full by its name; a .cor that cannot be opened is not
}

// ---- T290 D8: what a power-on starts (S8-S12) and the record of the core started last (S10, S12) ---------------------------------------------------------------
static void boot_behaviour()
{
    static NoFs fs;
    static const HcPlatform plat = { p_load, p_save, p_changed, &fs, 0, 0, 0, p_sload, p_ssave };
    hc_init(&plat);
    char cfgn[CONFIG_NAME_MAX + 1];
    static const char *TXT = "direct=1\ndefault=1\ncore=/SD/a.cor|Alpha|aa|100|7|1\ncore=/SD/b.cor|Beta|bb|200|8|2|nice\ncore=/SD/c.cor|Gamma|cc|300|9|3\n";
    auto fresh = [&](const char *t) { state_reset(); hc_cfg_reset(t); g_saves = g_changed = 0; g_disk.clear(); g_disk_ok = g_disk_save_ok = true; };
    // S8, S9: Auto starts the default entry with its auto config; an entry with none starts plain; no default, no core
    fresh(TXT);
    CHECK(hc_boot_target(cfgn, sizeof(cfgn)) == 1 && !strcmp(cfgn, "nice"));
    CHECK(!strcmp(hc_boot_wanted_config(), "nice"));
    CHECK(hc_entry_default(0) == HCR_OK && hc_boot_target(cfgn, sizeof(cfgn)) == 0 && !cfgn[0]);
    // S13: Menu starts nothing
    CHECK(hc_boot_set(BOOT_MENU) == HCR_OK && hc_boot_target(cfgn, sizeof(cfgn)) == -1 && !cfgn[0]);
    // S12: Last with nothing recorded has no core; Auto's default does not stand in for it
    CHECK(hc_boot_set(BOOT_LAST) == HCR_OK && hc_boot_target(cfgn, sizeof(cfgn)) == -1);
    // S10: the start records the entry and the config it started with (also "no config": it beats the entry's auto config), written once
    fresh(TXT);
    CHECK(hc_boot_set(BOOT_LAST) == HCR_OK);
    g_saves = 0; g_state_saves = 0;
    HcStartEntry e = { "/SD/c.cor", false, 0, false, "Games" };
    stub_stage_ok = stub_swap_ok = stub_lock_ok = true;
    g_h = { h_progress, h_abort_key, h_pause, h_settle, h_lap, h_before, 0 };
    HcStartOutcome oc;
    g_abort_at = 0; g_pn = 0; g_key_abort = false; g_nested = false;
    try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
    CHECK(!strcmp(hc_cfg().last_path, "/SD/c.cor") && !strcmp(hc_cfg().last_cfg, "Games") && g_saves == 0 && g_state_saves == 1);
    CHECK(g_state_disk == "boot=last\nlast=/SD/c.cor|Games\n" && g_disk.find("last=") == std::string::npos);
    CHECK(hc_boot_target(cfgn, sizeof(cfgn)) == 2 && !strcmp(cfgn, "Games"));
    try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
    CHECK(g_state_saves == 1);                                                // the same core with the same config again: nothing written
    e.path = "/SD/b.cor"; e.config = "";
    try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
    CHECK(g_state_saves == 2 && hc_boot_target(cfgn, sizeof(cfgn)) == 1 && !cfgn[0]);   // Beta has the auto config "nice": a plain start was chosen, Last starts plain
    e.path = "/SD/zzz.cor";
    try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
    CHECK(g_state_saves == 2 && g_saves == 0 && !strcmp(hc_cfg().last_path, "/SD/b.cor"));         // a core that is no entry of the menu is not recorded
    // a start that stops before the jump (key held, S10) records nothing: the staging is the first thing that can fail
    e.path = "/SD/a.cor";
    stub_stage_ok = false;
    try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
    stub_stage_ok = true;
    CHECK(g_state_saves == 2 && g_saves == 0 && !strcmp(hc_cfg().last_path, "/SD/b.cor"));
    // "Boot safe graphics mode" is a one-off: Last records the core with its auto config, not "no config"; a rename or a delete of that config is followed
    e.path = "/SD/b.cor"; e.config = "";
    hc_start_safe_set(true);
    try { hc_start_sequence(e, HC_START_MENU, g_h, &oc); } catch (StubJump &) { }
    CHECK(g_state_saves == 3 && !strcmp(hc_cfg().last_path, "/SD/b.cor") && !strcmp(hc_cfg().last_cfg, "nice") && g_saves == 0);
    hc_last_follow("other", "x");
    CHECK(g_state_saves == 3 && !strcmp(hc_cfg().last_cfg, "nice"));
    hc_last_follow("nice", "nicer");
    CHECK(g_state_saves == 4 && !strcmp(hc_cfg().last_cfg, "nicer") && g_state_disk == "boot=last\nlast=/SD/b.cor|nicer\n");
    hc_last_follow("nicer", "");
    CHECK(g_state_saves == 5 && !hc_cfg().last_cfg[0]);
    // S12: the recorded core leaves the menu: Last has no core and the record stays harmless
    CHECK(hc_entry_remove(1) == HCR_OK && hc_boot_target(cfgn, sizeof(cfgn)) == -1);
    // S14: the config an entry starts with when RETURN is pressed on its row is its auto config
    fresh(TXT);
    hc_entry_start_config(1, cfgn, sizeof(cfgn));
    CHECK(!strcmp(cfgn, "nice"));
    hc_entry_start_config(0, cfgn, sizeof(cfgn));
    CHECK(!cfgn[0]);
}

// T192.4: the search overlay's keys. C= SPACE opens it in the list pages and the network page only (no letter does), and while it is open every key of the board is its own: the global keys are not consulted.
static void find_keys()
{
    static const int open_in[] = { HCX_MENU, HCX_BROWSE, HCX_EDIT, HCX_SET, HCX_WIFI, HCX_CORES, HCX_NET };
    for (unsigned i = 0; i < sizeof(open_in) / sizeof(open_in[0]); i++) {
        CHECK(hc_resolve(open_in[i], KEY_CBM_SPACE) == HCA_FIND_OPEN);
    }
    for (int c = 0; c < HCX_N; c++) {
        bool ok = false;
        for (unsigned i = 0; i < sizeof(open_in) / sizeof(open_in[0]); i++) {
            ok = ok || open_in[i] == c;
        }
        CHECK(ok || hc_resolve(c, KEY_CBM_SPACE) != HCA_FIND_OPEN);      // the picture question, the config overlay, the replace and delete questions, the pick modes, the colour test: not taken
        CHECK(c == HCX_FIND || hc_resolve(c, KEY_SPACE) != HCA_FIND_OPEN);   // SPACE alone is no chord
        for (int ch = 'a'; ch <= 'z' && c != HCX_FIND; ch++) {
            CHECK(hc_resolve(c, ch) != HCA_FIND_OPEN && hc_resolve(c, ch) != HCA_FIND_KEY);   // no letter opens it
        }
    }
    static const int keys[] = { KEY_F1, KEY_F3, KEY_F5, KEY_F7, KEY_F8, 'v', 'V', KEY_RETURN, KEY_ESCAPE, KEY_BREAK, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_BACK, KEY_DELETE, ' ', 'a', '+', '-', KEY_PAGEUP, KEY_PAGEDOWN, KEY_CBM_SPACE };
    for (unsigned i = 0; i < sizeof(keys) / sizeof(keys[0]); i++) {
        CHECK(hc_resolve(HCX_FIND, keys[i]) == HCA_FIND_KEY);
    }
    CHECK(strcmp(hc_act_name(HCA_FIND_OPEN), "find.open") == 0 && hc_act_by_name("find.key") == HCA_FIND_KEY);
}

// ---- T304: the settings seesaw is called once per start, after the last point to stop and before anything is handed over (the record, the power cycle, the jump) -------
static bool g_seesaw_ok = true;
static bool p_seesaw(const char *, bool gideon, bool defaults, int (*say)(int, int, const char *, void *), void *, const char **why)
{
    stub_calls.push_back(std::string("seesaw") + (gideon ? " stock" : "") + (defaults ? " defaults" : "") + (say ? "" : " no-progress"));
    *why = g_seesaw_ok ? "" : "stub: the settings could not be written";
    return g_seesaw_ok;
}
static void seesaw_wiring()
{
    static NoFs fs;
    static const HcPlatform plat = { p_load, p_save, p_changed, &fs, 0, 0, 0, p_sload, p_ssave, 0, 0, p_seesaw };
    hc_init(&plat);
    stub_stage_ok = stub_swap_ok = stub_lock_ok = true;
    stub_fast_cycle = false;
    // a stock firmware (a .cor of origin backup): before the one-shot record; D3's flag goes with this start only
    stub_cor_origin = 2;
    hc_start_defaults_set(true);
    SeqRun r = run_seq(true, false, false, HC_START_MENU, 0, false, "/SD/commodore-121.cor");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|lap firmware ready|progress 2 100|progress 3 0|progress 4 0|settle|pause 200|abort_key|seesaw stock defaults|fast_oneshot|lock_flash|av_core|before_jump full|legacy_jump");
    r = run_seq(true, false, false, HC_START_DIRECT, 0, false, "/SD/commodore-121.cor");
    CHECK_S(r.calls, "lap start|legacy_stage|progress 0 50|progress 0 0|lap firmware ready|seesaw stock|fast_oneshot|lock_flash|av_core|before_jump full|legacy_jump");
    // a large core of ours is no stock firmware (origin trx); a .cfw is one (D4: every start that writes the store takes part); a DFX core is none
    stub_cor_origin = 0;
    r = run_seq(true, false, false, HC_START_MENU);
    CHECK(has(r.calls, "|abort_key|seesaw|fast_oneshot|"));
    r = run_seq(true, false, false, HC_START_MENU, 0, false, "/SD/stock.cfw");
    CHECK(has(r.calls, "|abort_key|seesaw stock|fast_oneshot|"));
    hc_start_defaults_set(true);
    r = run_seq(true, false, false, HC_START_MENU, 0, false, "/SD/stock.ue2");
    CHECK(has(r.calls, "|abort_key|seesaw stock defaults|fast_oneshot|"));
    r = run_seq(false, true, false, HC_START_MENU);
    CHECK_S(r.calls, "lap start|core_stage trusted|progress 0 50|lap bundle ready|progress 0 100|lap start|core_swap cb|lap core loaded|progress 2 100|progress 3 0|progress 4 0|settle|pause 200|abort_key|seesaw|av_core|before_jump core|core_jump");
    // a stop before the jump calls no seesaw; a seesaw that refuses starts nothing and says why
    r = run_seq(true, false, false, HC_START_MENU, 0, true);
    CHECK(!has(r.calls, "seesaw") && r.why == CORE_ABORTED);
    g_seesaw_ok = false;
    stub_cor_origin = 2;
    r = run_seq(true, false, false, HC_START_MENU, 0, false, "/SD/commodore-121.cor");
    CHECK(has(r.calls, "|seesaw stock") && !has(r.calls, "fast_oneshot") && !has(r.calls, "legacy_jump") && !r.jumped && r.why == "stub: the settings could not be written");
    g_seesaw_ok = true;
    stub_cor_origin = 0;
}

int main()
{
    find_keys();
    legends();
    table();
    resolve();
    commands();
    start_sequence();
    entries();
    boot_behaviour();
    seesaw_wiring();
    printf("test_hostcore: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
