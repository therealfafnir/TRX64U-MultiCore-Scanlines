// T163 S1/S2: the host's own settings store (hostcfg.cc + the backend hooks in config.cc), against the real ConfigManager / ConfigStore with a
// fake SPI flash (Gideon's config pages: counts every read and write) and a fake file. Store definitions are those of "Network Settings"
// in miniature (same FTP item: id 0x24, "FTP File Service", Disabled / Enabled, default Enabled).
#include "hostcfg.h"
#include "hostsetup.h"
#include "cfgfile.h"
#include "init_function.h"
#include "gitinfo.h"
#include "filemanager.h"
#include <stdio.h>
#include <unistd.h>
#include <string.h>

int FileManager::calls = 0;
void init_flash_disk(void) { }

// ---- the fake SPI flash with Gideon's config pages --------------------------------------------------------------------------------------------
#define NPAGES 4
#define PSIZE 512
class FakeFlash : public Flash
{
public:
    uint8_t page[NPAGES][PSIZE];
    int reads = 0, writes = 0;
    FakeFlash() { memset(page, 0xFF, sizeof(page)); }
    int get_config_page_size(void) override { return PSIZE; }
    int get_number_of_config_pages(void) override { return NPAGES; }
    void read_config_page(int p, int len, void *buf) override { reads++; memcpy(buf, page[p], len); }
    void write_config_page(int p, void *buf) override { writes++; memcpy(page[p], buf, PSIZE); }
    void clear_config_page(int) override { writes++; }
    // Gideon's firmware writing its page: id, then "FTP File Service" and "Host Name"
    void foreign(int slot, uint32_t id, int ftp, const char *host)
    {
        uint8_t *p = page[slot];
        memset(p, 0xFF, PSIZE);
        memcpy(p, &id, 4);
        int n = 4;
        p[n++] = 0x24; p[n++] = CFG_TYPE_ENUM; p[n++] = 1; p[n++] = (uint8_t)ftp;
        p[n++] = 0x30; p[n++] = CFG_TYPE_STRING; p[n++] = (uint8_t)strlen(host); memcpy(p + n, host, strlen(host)); n += strlen(host);
        p[n] = 0xFF;
    }
};
static FakeFlash fake;
Flash *get_flash(void) { return &fake; }

// ---- the fake file ----------------------------------------------------------------------------------------------------------------------------
static char file[HOSTCFG_MAX];
static int  flen = -1;              // -1: no file
static int  read_err = 0;           // 1: the read fails although the file may exist
static int  fwrites = 0;
static int  write_err = 0;          // 1: the write fails (a host.cfg that reads but cannot be written)
static int  io_read(char *buf, int max)
{
    if (read_err) return -2;
    if (flen < 0) return -1;
    memcpy(buf, file, flen);
    (void)max;
    return flen;
}
static bool io_write(const char *buf, int len) { if (write_err) return false; memcpy(file, buf, len); flen = len; fwrites++; return true; }
static const HostCfgIo memio = { io_read, io_write };
static void set_file(const char *t) { strcpy(file, t); flen = (int)strlen(t); }
static bool has(const char *s) { return flen >= 0 && (file[flen] = 0, strstr(file, s) != NULL); }

// ---- the store ----------------------------------------------------------------------------------------------------------------------------
static const char *en_dis_t[] = { "Disabled", "Enabled" };
static t_cfg_definition defs[] = {
    { 0xFE, CFG_TYPE_SEP,    "Services",         "",   NULL,   0, 0, 0 },
    { 0x24, CFG_TYPE_ENUM,   "FTP File Service", "%s", en_dis_t, 0, 1, 1 },
    { 0x30, CFG_TYPE_STRING, "Host Name",        "%s", NULL,   3, 31, (long)"def-host" },
    { 0x31, CFG_TYPE_VALUE,  "Zone",             "%d", NULL,   0, 40, 16 },
    { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 }
};
static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// A power-on: the file io starts over (hostcfg_install), the store registers.
static ConfigStore *boot(uint32_t id, const char *name, bool fresh_boot = true)
{
    ConfigManager *cm = ConfigManager::getConfigManager();
    ConfigStore *old = cm->find_store(name);
    if (old) cm->remove_store(old);
    if (fresh_boot) hostcfg_install(&memio);
    return cm->register_store(id, name, defs, NULL);
}
static void counters(void) { fake.reads = fake.writes = 0; fwrites = 0; }

// T294, T297 D16: hostsetup_board.cc registers two stores; each case starts from none (register_store would hand back a store left over from the case before)
static void drop_host_stores(ConfigManager *cm)
{
    if (ConfigStore *s = cm->find_store("Setup")) cm->remove_store(s);
    if (ConfigStore *s = cm->find_store("Start")) cm->remove_store(s);
}

int main()
{
    // The first start without anything: our default stands, the file is made.
    flen = -1; counters();
    ConfigStore *s = boot(0x5100, "T-default");
    CHECK(s && s->get_value(0x24) == 1);
    CHECK(!strcmp(s->get_string(0x30), "def-host") && s->get_value(0x31) == 16);
    CHECK(has("[T-default]") && has("FTP File Service=Enabled") && has("Host Name=def-host") && has("Zone=16"));
    CHECK(fake.writes == 0);

    // S1: foreign firmware does not change ours. FTP on in our file; Gideon's page says Disabled.
    set_file("[S1]\nFTP File Service=Enabled\nHost Name=ours\n"); counters();
    fake.foreign(0, 0x5101, 0, "gideon");
    s = boot(0x5101, "S1");
    CHECK(s->get_value(0x24) == 1);                                  // FTP stays on
    CHECK(!strcmp(s->get_string(0x30), "ours"));
    CHECK(fake.reads == 0);                                          // the foreign page is not even looked at (id scan included)
    CHECK(fake.writes == 0 && fwrites == 0);
    // the foreign firmware writes again, we start again
    fake.foreign(0, 0x5101, 0, "gideon2"); counters();
    s = boot(0x5101, "S1");
    CHECK(s->get_value(0x24) == 1 && !strcmp(s->get_string(0x30), "ours") && fake.reads == 0);

    // S2: no store of ours, Gideon's page present: taken over once, the file is made, flash only read.
    flen = -1; counters();
    fake.foreign(1, 0x5102, 0, "gideon");
    s = boot(0x5102, "S2");
    CHECK(s->get_value(0x24) == 0 && !strcmp(s->get_string(0x30), "gideon"));
    CHECK(has("[S2]") && has("FTP File Service=Disabled") && has("Host Name=gideon"));
    CHECK(fwrites == 1 && fake.writes == 0 && fake.reads > 0);
    // a later change in Gideon's page is not seen
    fake.foreign(1, 0x5102, 1, "changed"); counters();
    s = boot(0x5102, "S2");
    CHECK(s->get_value(0x24) == 0 && !strcmp(s->get_string(0x30), "gideon"));
    CHECK(fake.reads == 0 && fwrites == 0);

    // two stores in the first boot: both are taken over (the file exists after the first one's section)
    flen = -1; counters();
    fake.foreign(0, 0x5103, 0, "first"); fake.foreign(1, 0x5104, 1, "second");
    ConfigStore *a = boot(0x5103, "S2-A");
    ConfigStore *b = boot(0x5104, "S2-B", false);
    CHECK(a->get_value(0x24) == 0 && !strcmp(a->get_string(0x30), "first"));
    CHECK(b->get_value(0x24) == 1 && !strcmp(b->get_string(0x30), "second"));
    CHECK(has("[S2-A]") && has("[S2-B]") && fake.writes == 0);

    // the file exists, a store has no section in it: the defaults stay, the flash page is not taken over (the first start is over)
    set_file("[Other]\nkeep=me\n"); counters();
    fake.foreign(2, 0x5105, 0, "foreign");
    s = boot(0x5105, "S2-late");
    CHECK(s->get_value(0x24) == 1 && !strcmp(s->get_string(0x30), "def-host") && fake.reads == 0 && fwrites == 0);
    // ... and a save keeps the section we do not know
    s->set_string(0x30, "mine"); s->write();
    CHECK(has("[Other]\nkeep=me\n") && has("[S2-late]") && has("Host Name=mine") && fake.writes == 0);

    // a change is saved to our file, never to the flash; the next boot reads it
    counters();
    s->set_value(0x24, 0); s->set_value(0x31, 3); s->write();
    CHECK(has("FTP File Service=Disabled") && has("Zone=3") && fwrites == 1 && fake.writes == 0);
    s->get_page()->write();                                          // the page itself must not reach the flash either
    CHECK(fake.writes == 0);
    s = boot(0x5105, "S2-late");
    CHECK(s->get_value(0x24) == 0 && s->get_value(0x31) == 3 && !strcmp(s->get_string(0x30), "mine") && fake.reads == 0);

    // an enum label is read as Gideon's reader does (case, outer spaces); a wrong number is ignored; a long string is cut to the item
    set_file("[T-parse]\nFTP File Service = disabled \nZone=99\nHost Name=a-name-that-is-much-longer-than-thirty-one-chars\nunknown=1\n");
    s = boot(0x5106, "T-parse");
    CHECK(s->get_value(0x24) == 0 && s->get_value(0x31) == 16 && strlen(s->get_string(0x30)) == 31);

    // the file cannot be read (disk trouble): defaults, nothing taken over, nothing written
    set_file("[T-unreadable]\nFTP File Service=Disabled\n"); counters(); read_err = 1;
    fake.foreign(3, 0x5107, 0, "gideon");
    s = boot(0x5107, "T-unreadable");
    CHECK(s->get_value(0x24) == 1 && fake.reads == 0);
    s->set_value(0x24, 0); s->write();
    CHECK(fwrites == 0 && fake.writes == 0);
    read_err = 0;

    // T164 picsave: the picture's store (the definitions of hostvideo_board.cc) keeps every row across a reboot, labels with spaces and slashes included
    {
        static const char *mode_items[] = { "From the screen", "576p / 480p", "1280 x 720", "1920 x 1080", "800 x 600", "1024 x 768", "1280 x 1024" };
        static const char *sys_items[] = { "PAL 50 Hz", "NTSC 60 Hz" };
        static t_cfg_definition vdefs[] = {
            { 0x01, CFG_TYPE_ENUM, "Mode",   "%s", mode_items, 0, 6, 0 },
            { 0x02, CFG_TYPE_ENUM, "System", "%s", sys_items,  0, 1, 0 },
            { CFG_TYPE_END, CFG_TYPE_END, "", "", NULL, 0, 0, 0 }
        };
        flen = -1;
        for (int m = 0; m <= 6; m++) {
            for (int y = 0; y <= 1; y++) {
                ConfigManager *cm = ConfigManager::getConfigManager();
                ConfigStore *old = cm->find_store("Video");
                if (old) cm->remove_store(old);
                hostcfg_install(&memio);
                s = cm->register_store(0x48535401, "Video", vdefs, NULL);
                s->set_value(0x01, m);
                s->set_value(0x02, y);
                s->write();
                cm->remove_store(s);
                hostcfg_install(&memio);                                 // the reboot: the file is read again
                s = cm->register_store(0x48535401, "Video", vdefs, NULL);
                CHECK(s->get_value(0x01) == m && s->get_value(0x02) == y);
            }
        }
    }

    // T294 D6, D20 (S1): the [Setup] store of hostsetup_board.cc, registered as the board does (its init function): the boot that makes host.cfg writes
    // Wizard=new into it, the mark writes none, and the next start reads it back
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        flen = -1;
        read_err = 0;
        hostcfg_install(&memio);
        InitFunction::executeAll();                                      // the init functions linked here: the [Setup] and [Start] stores of hostsetup_board.cc
        CHECK(has("[Setup]") && has("Wizard=new"));                      // written by the boot that made the file
        CHECK(hs_wizard_due());
        CHECK(hs_wizard_mark());
        CHECK(!hs_wizard_due() && has("Wizard=none"));
        drop_host_stores(cm);
        hostcfg_install(&memio);                                         // the next start: the file is read again
        InitFunction::executeAll();
        CHECK(!hs_wizard_due());
        printf("T294 D20 [Setup]: a new file says new, marked none, not due at the next start\n");
        drop_host_stores(cm);
    }
    // T294 D20: the recovery program's start makes host.cfg and takes no direct phase (no mark): the next normal boot finds new and shows the wizard once
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        flen = -1;
        read_err = 0;
        hostcfg_install(&memio);
        InitFunction::executeAll();                                      // the recovery boot: the store registers, nothing asks or marks
        drop_host_stores(cm);
        hostcfg_install(&memio);                                         // the next boot, a normal one: the file is there
        InitFunction::executeAll();
        CHECK(hs_wizard_due());
        CHECK(hs_wizard_mark());
        drop_host_stores(cm);
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_wizard_due());
        printf("T294 D20 [Setup]: a recovery boot made the file: the next normal boot is due once, then not\n");
        drop_host_stores(cm);
    }
    // T294 D9, D20 / T299 D15.1: a host.cfg of 0.3.1 (no [Setup]) is another version than the running host's: the update flow is due, the file says so and holds the version
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        set_file("[Video]\nMode=From the screen\nSystem=PAL 50 Hz\n");
        read_err = 0;
        hostcfg_install(&memio);
        int w0 = fwrites;
        InitFunction::executeAll();
        CHECK(hs_wizard_due() && hs_wizard_occasion() == 2);
        CHECK(fwrites == w0 + 1 && has("Wizard=update") && has("Version=" APP_VERSION_STRING));
        drop_host_stores(cm);
        printf("T294 D9 / T299 D15.1 [Setup]: host.cfg of 0.3.1 (no [Setup]): the update flow is due, the version stored\n");
    }
    // T299 S2: Wizard=update is the update flow's occasion: due, asking writes nothing, the mark makes it none, the next start has nothing due
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        set_file("[Video]\nSystem=PAL 50 Hz\n\n[Setup]\nWizard=update\nVersion=" APP_VERSION_STRING "\n");
        read_err = 0;
        hostcfg_install(&memio);
        int w0 = fwrites;
        InitFunction::executeAll();
        CHECK(hs_wizard_due() && hs_wizard_occasion() == 2);
        CHECK(fwrites == w0 && has("Wizard=update"));
        CHECK(hs_wizard_mark());
        CHECK(!hs_wizard_due() && hs_wizard_occasion() == 0 && has("Wizard=none"));
        drop_host_stores(cm);
        printf("T299 S2 [Setup]: Wizard=update: due (the update occasion), marked none, not due at the next start\n");
    }
    // T299 D15: the updater's step after an update of an installed host (update_trx.cc mark_update_occasion: cfgfile_set on the host.cfg it read; its copy of
    // cfgfile.cc is this file): Wizard=update, every other line kept; the host's next start has the update occasion due, its direct phase marks none before the
    // update flow plays, the start after that has nothing due. A host.cfg of 0.3.2 (its wizard marked none) and one of 0.3.1 (no [Setup]).
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        const char *before[2] = { "[Video]\nSystem=PAL 50 Hz\n\n[Setup]\nWizard=none\n\n[Start]\nCore program=Flash\n", "[Video]\nSystem=PAL 50 Hz\n" };
        for (int k = 0; k < 2; k++) {
            set_file(before[k]);
            CHECK(cfgfile_set(file, &flen, HOSTCFG_MAX, "Setup", "Wizard", "update"));
            CHECK(has("[Setup]\nWizard=update\n") && !has("Wizard=none") && has("[Video]\nSystem=PAL 50 Hz\n") && (k == 1 || has("[Start]\nCore program=Flash\n")));
            read_err = 0;
            hostcfg_install(&memio);                                     // the first start after the update
            InitFunction::executeAll();
            CHECK(hs_wizard_due() && hs_wizard_occasion() == 2);
            CHECK(hs_wizard_mark());                                     // the direct phase, before the update flow plays (S2)
            drop_host_stores(cm);
            hostcfg_install(&memio);                                     // the start after it
            InitFunction::executeAll();
            CHECK(!hs_wizard_due() && has("Wizard=none"));
            drop_host_stores(cm);
            printf("T299 D15 updater: %s: Wizard=update set, due once (the update occasion), then none\n", k ? "host.cfg of 0.3.1 (no [Setup])" : "host.cfg of 0.3.2");
        }
        // the host's own .txu install (host_core_flow.cc, env.updated = hs_wizard_mark_update) on a running host whose wizard was marked none
        set_file("[Video]\nSystem=PAL 50 Hz\n\n[Setup]\nWizard=none\nVersion=" APP_VERSION_STRING "\n");
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_wizard_due());
        CHECK(hs_wizard_mark_update() && has("Wizard=update") && has("System=PAL 50 Hz"));
        drop_host_stores(cm);
        hostcfg_install(&memio);                                         // the restart after the update
        InitFunction::executeAll();
        CHECK(hs_wizard_due() && hs_wizard_occasion() == 2);
        CHECK(hs_wizard_mark());
        drop_host_stores(cm);
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_wizard_due());
        drop_host_stores(cm);
        printf("T299 D15 .txu install: Wizard=update written by the host, due once at the restart, then none\n");
    }
    // T299 D15.1: the host checks itself. [Setup] Version is the host application that ran last; a boot that finds another one (none at all: 0.3.2 or older; a
    // build stamp that differs) writes Wizard=update and the version, the boot after it finds nothing due; a new file is not an update; an update mark stays
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        char buf[400];
        // no host.cfg: a new installation, the setup wizard (new), not the update flow; the version is stored with it
        flen = -1; read_err = 0;
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(hs_wizard_due() && hs_wizard_occasion() == 1 && has("Wizard=new") && has("Version=" APP_VERSION_STRING));
        drop_host_stores(cm);
        // host.cfg without Version (0.3.2), Wizard none: update, once
        set_file("[Setup]\nWizard=none\n");
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(hs_wizard_due() && hs_wizard_occasion() == 2 && has("Wizard=update") && has("Version=" APP_VERSION_STRING));
        CHECK(hs_wizard_mark());
        drop_host_stores(cm);
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_wizard_due() && has("Wizard=none"));
        drop_host_stores(cm);
        // another version, and the same version with another build stamp
        const char *other[2] = { "0.3.2", APP_VERSION_STRING "0" };
        for (int k = 0; k < 2; k++) {
            snprintf(buf, sizeof(buf), "[Setup]\nWizard=none\nVersion=%s\n", other[k]);
            set_file(buf);
            hostcfg_install(&memio);
            InitFunction::executeAll();
            CHECK(hs_wizard_due() && hs_wizard_occasion() == 2 && has("Version=" APP_VERSION_STRING "\n"));
            drop_host_stores(cm);
        }
        // the same version: nothing due, nothing written
        snprintf(buf, sizeof(buf), "[Setup]\nWizard=none\nVersion=%s\n", APP_VERSION_STRING);
        set_file(buf);
        hostcfg_install(&memio);
        int w0 = fwrites;
        InitFunction::executeAll();
        CHECK(!hs_wizard_due() && fwrites == w0);
        drop_host_stores(cm);
        // the updater's mark already there, another version: stays update, the flow plays once
        set_file("[Setup]\nWizard=update\nVersion=0.3.2\n");
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(hs_wizard_due() && hs_wizard_occasion() == 2 && has("Wizard=update"));
        CHECK(hs_wizard_mark());
        drop_host_stores(cm);
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_wizard_due());
        drop_host_stores(cm);
        printf("T299 D15.1 [Setup] Version: new file not an update; no Version, other version, other build stamp: update once; same version: nothing; update mark kept\n");
    }
    // review S1: a new installation whose host.cfg cannot be written: the mark does not land and says so (direct_phase then takes no first start), and the next
    // start is "new" again with no mark either - so the mark's answer, not the file, keeps the auto core starting
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        flen = -1;
        read_err = 0;
        write_err = 1;
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(hs_wizard_due());
        CHECK(!hs_wizard_mark());
        CHECK(flen < 0);
        drop_host_stores(cm);
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(hs_wizard_due());
        CHECK(!hs_wizard_mark());
        write_err = 0;
        drop_host_stores(cm);
        printf("T294 S1 [Setup]: a new host.cfg that cannot be written: the mark reports it did not land, at every start\n");
    }
    // T297 D16 (S10): [Start] Core program: SD card by default (a new file and an old one without the section), Flash written and read back at the next start;
    // a write that does not land reports it and leaves the value as host.cfg has it
    {
        ConfigManager *cm = ConfigManager::getConfigManager();
        flen = -1;
        read_err = 0;
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_app_flash() && has("[Start]") && has("Core program=SD card"));
        CHECK(hs_app_flash_set(true) && hs_app_flash() && has("Core program=Flash"));
        drop_host_stores(cm);
        hostcfg_install(&memio);                                         // the next start reads it back
        InitFunction::executeAll();
        CHECK(hs_app_flash());
        write_err = 1;
        CHECK(!hs_app_flash_set(false) && hs_app_flash());              // not saved: not applied either
        write_err = 0;
        drop_host_stores(cm);
        set_file("[Video]\nSystem=PAL 50 Hz\n");                          // an update from 0.3.1: no [Start], the default, no [Start] written
        hostcfg_install(&memio);
        InitFunction::executeAll();
        CHECK(!hs_app_flash() && !has("[Start]"));                        // (the file is written once: [Setup] Version, T299 D15.1)
        drop_host_stores(cm);
        printf("T297 D16 [Start]: Core program SD card by default, Flash read back, a failed write keeps the value\n");
    }

    // the page files of the original's fallback and the FileManager are never touched
    CHECK(FileManager::calls == 1);                                 // the one create_dir of the ConfigManager constructor
    printf("%d checks, %d failed\n", checks, fails);
    fflush(stdout);
    _exit(fails != 0);              // T294: the board never destroys its statics; here the [Setup] store's object would outlive the ConfigManager at exit
}
