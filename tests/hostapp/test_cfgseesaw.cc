// T304 (docs/specs/T304-gideon-settings-seesaw.md): the settings seesaw of the stock firmwares (host/app/lib/cfgseesaw.cc, the config sectors in flashfw.cc) against a
// flash with erase semantics (the 16 MiB chip, the config sectors at 0xFE8000) and a RAM disk; both lose their power at a chosen operation (S6). Every scenario starts
// cores the way the start sequence does: cs_switch with the core's path, whether it is a stock firmware (a stock .cor, and every .cfw/.ue2: D4), and D3's flag.
// The flash below the config sectors holds a canary: nothing of the seesaw may touch it (S2, S4, S6).
//   test_cfgseesaw
#include "cfgseesaw.h"
#include "flash.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <map>

static int fails, checks;
#define CHECK(c) do { checks++; if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
typedef std::vector<uint8_t> Bytes;

// ---- the power: every change of the flash or of the RAM disk is one operation; from the cut on, none has an effect --------------------------------------------------
struct Power {
    int64_t cut_at = -1, ops = 0;
    bool dead = false;
    bool tick()
    {
        if (dead) return false;
        if (cut_at >= 0 && ops >= cut_at) { dead = true; return false; }
        ops++;
        return true;
    }
    void on() { cut_at = -1; ops = 0; dead = false; }
} pw;

class FakeFlash : public Flash {
public:
    Bytes mem;
    int erases = 0, programs = 0, reads = 0;
    FakeFlash() : mem(0x1000000, 0xFF) { memcpy(mem.data(), canary().data(), FW_CONFIG_ADDR); }
    static const Bytes &canary()                                  // the flash below 0xFE8000 (bitstreams, applications, the flash drive): a pattern nothing may change
    {
        static Bytes c;
        if (c.empty()) {
            c.resize(FW_CONFIG_ADDR);
            for (uint32_t i = 0; i < FW_CONFIG_ADDR; i++) c[i] = (uint8_t)((i >> 12) * 29 + i * 7 + 0x5A);
        }
        return c;
    }
    bool canary_ok() const { return !memcmp(mem.data(), canary().data(), FW_CONFIG_ADDR); }
    const char *get_type_string(void) { return "Winbond W25Q128"; }
    int get_page_size(void) { return 256; }
    int get_sector_size(int) { return 4096; }
    int page_to_sector(int page) { return page / 16; }
    bool need_erase(void) { return true; }
    bool erase_sector(int s) { if (!pw.tick()) return false; erases++; memset(&mem[(size_t)s * 4096], 0xFF, 4096); return true; }
    bool read_page(int p, void *b) { reads++; memcpy(b, &mem[(size_t)p * 256], 256); return true; }
    bool write_page(int p, const void *b)
    {
        if (!pw.tick()) return false;
        programs++;
        const uint8_t *s = (const uint8_t *)b;
        for (int i = 0; i < 256; i++) mem[(size_t)p * 256 + i] &= s[i];
        return true;
    }
    Bytes store() const { return Bytes(mem.begin() + FW_CONFIG_ADDR, mem.begin() + FW_CONFIG_ADDR + CS_BYTES); }
    void put_store(const Bytes &v) { memcpy(&mem[FW_CONFIG_ADDR], v.data(), CS_BYTES); }
    void zero() { erases = programs = reads = 0; }
};

// A FAT-like RAM disk: a write that the cut stops leaves the bytes written so far; f_rename does not replace a file
struct RamFs : FoFs {
    struct H { std::string path; size_t pos; bool w; };
    std::map<std::string, Bytes> files;
    std::map<std::string, bool> dirs;
    int mutations = 0;
    bool stat(const char *path, FoStat *st)
    {
        if (files.count(path)) { st->dir = false; st->size = files[path].size(); return true; }
        if (dirs.count(path)) { st->dir = true; st->size = 0; return true; }
        return false;
    }
    int dir_entries(const char *) { return 0; }
    bool free_bytes(const char *, uint64_t *b) { *b = 1u << 30; return true; }
    bool same_volume(const char *, const char *) { return true; }
    void *open_read(const char *path)
    {
        if (!files.count(path)) return 0;
        H *h = new H; h->path = path; h->pos = 0; h->w = false; return h;
    }
    void *open_write(const char *path)
    {
        if (!pw.tick()) return 0;
        mutations++;
        files[path] = Bytes();
        H *h = new H; h->path = path; h->pos = 0; h->w = true; return h;
    }
    int read(void *hh, void *buf, uint32_t n)
    {
        H *h = (H *)hh;
        Bytes &b = files[h->path];
        size_t k = b.size() - h->pos < n ? b.size() - h->pos : n;
        memcpy(buf, b.data() + h->pos, k);
        h->pos += k;
        return (int)k;
    }
    bool write(void *hh, const void *buf, uint32_t n)
    {
        if (!pw.tick()) return false;
        mutations++;
        Bytes &b = files[((H *)hh)->path];
        b.insert(b.end(), (const uint8_t *)buf, (const uint8_t *)buf + n);
        return true;
    }
    bool close(void *hh) { delete (H *)hh; return true; }
    std::string fail_remove;                                      // a remove of this path fails (a write-protected or broken medium)
    bool remove(const char *path) { if (path == fail_remove) return false; if (!pw.tick()) return false; mutations++; return files.erase(path) > 0; }
    bool rename(const char *from, const char *to)
    {
        if (!pw.tick()) return false;
        mutations++;
        if (!files.count(from) || files.count(to)) return false;
        files[to] = files[from];
        files.erase(from);
        return true;
    }
    bool make_dir(const char *p) { if (!pw.tick()) return false; dirs[p] = true; return true; }
};

static const char *A = "/SD/cores/c64u-1.2.1.cor";            // stock firmwares (each a large .cor of origin backup or foreign)
static const char *B = "/SD/cores/u64-3.15.cor";
static const char *C = "/Usb0/fw/u64-4.0.cor";
static const char *F = "/Usb0/fw/u64-3.14.cfw";               // D4: a stock firmware as a firmware file (its settings file lies beside it)
static const char *G = "/SD/fw/c64u-1.1.0.ue2";
static const char *G2 = "/SD/fw/c64u-1.1.0.cfw";              // D4 (file name corrected by the coordinator): the .cfw of the same name keeps a file of its own
static const char *V = "/SD/cores/vic20.cor";                 // a core that is no stock firmware

struct Board {                                                // the firmware files are there (the record's file is looked at before its store is saved)
    FakeFlash f;
    RamFs fs;
    Board() { for (const char *p : { A, B, C, F, G, G2, V }) fs.files[p] = Bytes(16, 0x11); }
};

// Settings as a firmware leaves them: 16 sectors of pages, 8 blank (docs/c64u-flash-layout.md: "16 of 24 sectors"), different per seed
static Bytes pat(int seed)
{
    Bytes b(CS_BYTES, 0xFF);
    for (uint32_t i = 0; i < 16 * 4096; i++) {
        b[i] = (uint8_t)((i * (seed * 2 + 1) + seed * 37) >> 3);
    }
    return b;
}
static Bytes file_of(Board &b, const char *cor)
{
    char p[300];
    cs_file_path(cor, p, sizeof(p));
    return b.fs.files.count(p) ? b.fs.files[p] : Bytes();
}
static void put_file(Board &b, const char *cor, const Bytes &v)
{
    char p[300];
    cs_file_path(cor, p, sizeof(p));
    b.fs.files[p] = v;
}
static std::string rec(Board &b)
{
    char r[CS_PATH_MAX];
    cs_rec_load(&b.fs, r, sizeof(r));
    return r;
}
static bool sw(Board &b, const char *cor, bool gideon, bool defaults = false, CsReport *out = 0)
{
    static CsBuf buf;
    CsReport r;
    bool ok = cs_switch(&b.f, &b.fs, cor, gideon, defaults, &buf, &r);
    if (out) *out = r;
    return ok;
}
static Bytes loaded(Board &b, const char *cor)
{
    Bytes v(CS_BYTES);
    return cs_load(&b.fs, cor, v.data()) ? v : Bytes();
}

// S6, one switch with the power cut at every operation: before it `last` ran with its file l_old and left l_new in the store, `next` has the file n0. After each cut the
// power comes back and the same start runs again: last's file is the old one or the new one, whole, never a half or a mix of two cores; next's file is untouched; the
// second run leaves next's settings in the store (written again from its file). Returns the number of cuts.
static int cut_switch(const char *last, const char *next, int seed)
{
    const Bytes l_old = pat(seed), l_new = pat(seed + 1), n0 = pat(seed + 2);
    int cuts = 0;
    bool completed = false;
    for (int64_t k = 0; !completed && k < 2000; k++) {
        Board b;
        put_file(b, last, l_old);
        put_file(b, next, n0);
        CHECK(cs_rec_save(&b.fs, last));
        b.f.put_store(l_new);
        pw.cut_at = k;
        pw.ops = 0;
        pw.dead = false;
        bool ok = sw(b, next, true);
        completed = !pw.dead;
        pw.on();
        if (completed) {
            CHECK(ok);
        } else {
            cuts++;
        }
        Bytes la = loaded(b, last);
        bool whole = la == l_old || la == l_new;
        CHECK(whole);
        CHECK(file_of(b, next) == n0);
        if (!whole) {
            printf("  cut after %lld operations: %s's file %s\n", (long long)k, last, la.empty() ? "missing" : "is neither the old nor the new one");
        }
        CHECK(sw(b, next, true));                                 // the next start
        la = loaded(b, last);
        CHECK(la == l_old || la == l_new);
        CHECK(b.f.store() == n0 && rec(b) == next && file_of(b, next) == n0);
        CHECK(b.f.canary_ok());
    }
    CHECK(completed && cuts > 100);
    return cuts;
}

int main()
{
    // the place: the core folder of a .cor (T148), settings/flash_config.bin; beside a .cfw/.ue2 (D4: no core folder), <name>.<ext>.settings.bin (a .cfw and a .ue2 of the
    // same name keep two files); a path with no place has none
    {
        char p[300];
        CHECK(cs_file_path(A, p, sizeof(p)) && !strcmp(p, "/SD/cores/c64u-1.2.1/settings/flash_config.bin"));
        CHECK(cs_file_path("/SD/stock.cfw", p, sizeof(p)) && !strcmp(p, "/SD/stock.cfw.settings.bin"));
        CHECK(cs_file_path(G, p, sizeof(p)) && !strcmp(p, "/SD/fw/c64u-1.1.0.ue2.settings.bin"));
        CHECK(cs_file_path(G2, p, sizeof(p)) && !strcmp(p, "/SD/fw/c64u-1.1.0.cfw.settings.bin"));
        CHECK(!cs_file_path("/x.cor", p, sizeof(p)) && !cs_file_path("/x.cfw", p, sizeof(p)) && !cs_file_path("/SD/x.bin", p, sizeof(p)) && !cs_file_path("/SD/.cfw", p, sizeof(p)));
        CHECK(FW_CONFIG_ADDR == 0xFE8000u && CS_BYTES == 98304u);
    }

    // the record: a .cor, a .cfw and a .ue2 are recorded (D4); a path of CS_PATH_MAX characters or more is refused by the save as by the load, and leaves no record
    {
        Board b;
        for (const char *p : { A, F, G }) {
            CHECK(cs_rec_save(&b.fs, p) && rec(b) == p);
        }
        std::string lng = "/SD/" + std::string(CS_PATH_MAX - 9, 'x') + ".cor";          // CS_PATH_MAX - 1 characters: the longest that is recorded
        CHECK(lng.size() == CS_PATH_MAX - 1 && cs_rec_save(&b.fs, lng.c_str()) && rec(b) == lng);
        lng.insert(4, "y");
        CHECK(!cs_rec_save(&b.fs, lng.c_str()) && rec(b).empty() && !b.fs.files.count(CS_REC_PATH));
        printf("PASS record: .cor, .cfw and .ue2 recorded; a path of %d characters is refused and leaves no record\n", CS_PATH_MAX);
    }

    // S1: 1.2.1 ran and changed a setting; the next start of any core (here one that is no stock firmware) saves the 24 sectors as 1.2.1's file first
    {
        Board b;
        CHECK(cs_rec_save(&b.fs, A));
        const Bytes s1 = pat(1);
        b.f.put_store(s1);
        b.f.zero();
        CsReport r;
        CHECK(sw(b, V, false, false, &r));
        CHECK(file_of(b, A) == s1 && file_of(b, A).size() == 98304);
        CHECK(r.saved && !r.save_same && r.untouched && b.f.erases == 0 && b.f.programs == 0);   // the store is read, not written
        CHECK(b.f.store() == s1);
        CHECK(rec(b).empty());                                    // saved: the next start saves nothing
        b.f.zero();
        int m = b.fs.mutations;
        CHECK(sw(b, V, false));                                   // ... and the start after it: no access (S5)
        CHECK(b.f.reads == 0 && b.fs.mutations == m);
        // D4: a .cfw ran: its store becomes the file beside it
        CHECK(cs_rec_save(&b.fs, F));
        const Bytes s2 = pat(2);
        b.f.put_store(s2);
        CHECK(sw(b, V, false, false, &r) && r.saved && file_of(b, F) == s2 && b.fs.files.count("/Usb0/fw/u64-3.14.cfw.settings.bin") && rec(b).empty());
        printf("PASS S1: the store 1.2.1 left is its settings file (98,304 bytes) at the next start; the sectors are only read; a .cfw's beside it\n");
    }

    // S2: 1.2.1 -> 3.15 (with a file of its own) -> 1.2.1: each finds its own settings, each switch saves the one that ran; the same with a .cfw as the second (D4)
    for (const char *two : { B, F }) {
        Board b;
        const Bytes a0 = pat(10), b0 = pat(20);
        put_file(b, A, a0);
        put_file(b, two, b0);
        b.f.put_store(pat(99));                                   // what was there at the installation
        CsReport r;
        CHECK(sw(b, A, true, false, &r) && r.restored && rec(b) == A);
        CHECK(b.f.store() == a0);
        Bytes a1 = a0;                                            // 1.2.1 runs: a setting changes
        a1[100] ^= 0x5A;
        b.f.put_store(a1);
        CHECK(sw(b, two, true, false, &r) && r.saved && r.restored);
        CHECK(file_of(b, A) == a1);                               // first 1.2.1's store saved (S1) ...
        CHECK(b.f.store() == b0 && rec(b) == two);                // ... then the second's file in the sectors
        Bytes b1 = b0;                                            // the second runs: one of its settings changes
        b1[5000] ^= 0x33;
        b.f.put_store(b1);
        CHECK(sw(b, A, true, false, &r) && r.restored);
        CHECK(b.f.store() == a1 && file_of(b, two) == b1 && rec(b) == A);   // 1.2.1 shows the setting changed in S1 again
        // the same core again (a power-on with boot behaviour Auto): its store is saved, nothing is written into the sectors
        b.f.zero();
        a1[7] ^= 1;
        b.f.put_store(a1);
        CHECK(sw(b, A, true, false, &r) && r.untouched && file_of(b, A) == a1 && b.f.erases == 0 && b.f.programs == 0 && rec(b) == A);
        CHECK(b.f.canary_ok());
        printf("PASS S2: 1.2.1 -> %s -> 1.2.1: the last one's store saved first, the new one's file written into the sectors; each shows its own settings; the flash below the store untouched\n", two);
    }

    // D4 (file name corrected by the coordinator): a .ue2 and a .cfw of the same name in one folder keep two files: .ue2 -> .cfw -> .ue2, each finds its own settings
    {
        Board b;
        const Bytes u0 = pat(70), c0 = pat(71);
        put_file(b, G, u0);
        put_file(b, G2, c0);
        CsReport r;
        CHECK(sw(b, G, true, false, &r) && r.restored && b.f.store() == u0);
        Bytes u1 = u0;                                            // the .ue2 runs: a setting changes
        u1[200] ^= 0x44;
        b.f.put_store(u1);
        CHECK(sw(b, G2, true, false, &r) && r.saved && r.restored && b.f.store() == c0 && file_of(b, G) == u1 && file_of(b, G2) == c0);
        CHECK(sw(b, G, true, false, &r) && r.saved && r.restored && b.f.store() == u1 && file_of(b, G2) == c0);
        printf("PASS D4: %s and %s keep two settings files; each finds its own\n", G, G2);
    }

    // S3: 4.0 starts for the first time (no file): nothing is written into the sectors, it reads what is there; the next start saves its store as its file (a .cfw too)
    for (const char *first : { C, G }) {
        Board b;
        const Bytes b2 = pat(30);
        CHECK(cs_rec_save(&b.fs, B));
        b.f.put_store(b2);
        b.f.zero();
        CsReport r;
        CHECK(sw(b, first, true, false, &r) && r.untouched && !r.restored);
        CHECK(file_of(b, B) == b2 && b.f.store() == b2 && b.f.erases == 0 && b.f.programs == 0);
        CHECK(file_of(b, first).empty() && rec(b) == first);
        Bytes c1 = b2;                                            // 4.0 runs over 3.15's settings and changes them
        c1[300] ^= 0x0F;
        b.f.put_store(c1);
        CHECK(sw(b, V, false));
        CHECK(file_of(b, first) == c1 && file_of(b, B) == b2 && rec(b).empty());
        printf("PASS S3: %s without a file gets nothing written (no erase, no program); the next start saves its store as its file\n", first);
    }

    // S4: "Start with default settings": the last core's store saved (D1), the sectors erased instead of the restore, the core's own file stays (no file is deleted);
    // the next switch saves the defaults as its file; a .cfw the same (D4)
    for (const char *two : { B, F }) {
        Board b;
        const Bytes a1 = pat(40), b0 = pat(41);
        put_file(b, two, b0);
        CHECK(cs_rec_save(&b.fs, A));
        b.f.put_store(a1);
        CsReport r;
        CHECK(sw(b, two, true, true, &r) && r.erased && !r.restored);
        CHECK(file_of(b, A) == a1);
        CHECK(b.f.store() == Bytes(CS_BYTES, 0xFF));
        CHECK(file_of(b, two) == b0 && rec(b) == two);
        const Bytes d = pat(42);                                  // the firmware writes its defaults
        b.f.put_store(d);
        CHECK(sw(b, A, true, false, &r) && r.restored);
        CHECK(file_of(b, two) == d && b.f.store() == a1);
        // the flag means nothing for a core that is no stock firmware
        CHECK(sw(b, V, false, true, &r) && !r.erased && b.f.store() == a1 && file_of(b, A) == a1);
        CHECK(b.f.canary_ok());
        printf("PASS S4: default settings of %s: the store of the core that ran last saved, the sectors erased, the core's file kept; the next switch saves the defaults\n", two);
    }

    // S5: neither the last core nor the new one is a stock firmware: no config sector is read or written, no file is written
    {
        Board b;
        b.f.put_store(pat(50));
        b.f.zero();
        CsReport r;
        CHECK(sw(b, V, false, false, &r) && r.untouched && !r.saved);
        CHECK(sw(b, "/SD/cores/c64.cor", false));
        CHECK(b.f.reads == 0 && b.f.erases == 0 && b.f.programs == 0 && b.fs.mutations == 0);
        printf("PASS S5: no stock firmware before or now: 0 flash reads, 0 erases, 0 programs, 0 file writes\n");
    }

    // The firmware file that ran last is gone (deleted, moved, its medium missing): nothing is saved, no folder is made for it, its record goes - before a core that is
    // no stock firmware as before one that is
    for (bool gideon : { false, true }) {
        Board b;
        CHECK(cs_rec_save(&b.fs, C));
        b.fs.files.erase(C);
        b.f.put_store(pat(55));
        b.f.zero();
        CsReport r;
        CHECK(sw(b, gideon ? B : V, gideon, false, &r) && r.gone && r.save_failed && !r.saved);
        CHECK(!b.fs.dirs.count("/Usb0/fw/u64-4.0") && !b.fs.dirs.count("/Usb0/fw/u64-4.0/settings") && file_of(b, C).empty());
        CHECK(rec(b) == (gideon ? B : ""));
        printf("PASS gone: the recorded firmware file is gone: no save, no folder made, its record removed (%s)\n", gideon ? "a stock firmware starts" : "another core starts");
    }

    // S6: the power is cut at every operation of a switch 1.2.1 -> 3.15 (the save of 1.2.1's file, the record, the sectors, the record again); the same with a .cfw (D4)
    {
        int cuts = cut_switch(A, B, 60);
        printf("PASS S6: %d power cuts in a switch: every time 1.2.1's file was whole (old or new) and the store was written again from 3.15's file at the next start\n", cuts);
        cuts = cut_switch(A, F, 63);
        int back = cut_switch(F, A, 66);
        printf("PASS S6: %d and %d power cuts in a switch .cor -> .cfw and back: the last one's file whole, the store written again from the new one's file; the flash below untouched\n", cuts, back);
    }
    // S6, the restore alone (no save before it): a cut while the sectors are written leaves no record, so the next start of another core saves nothing
    {
        const Bytes b0 = pat(70), mix0 = pat(71);
        int cuts = 0;
        for (int64_t k = 0; k < 400; k++) {
            Board b;
            put_file(b, B, b0);
            b.f.put_store(mix0);
            pw.cut_at = k;
            pw.ops = 0;
            pw.dead = false;
            sw(b, B, true);
            const bool cut = pw.dead;
            pw.on();
            if (!cut) {
                break;
            }
            cuts++;
            if (b.f.store() != b0) {
                CHECK(rec(b).empty());                            // a store that is not 3.15's whole file is nobody's
            }
            CHECK(sw(b, V, false));
            CHECK(file_of(b, B) == b0);
        }
        CHECK(cuts > 20);
        printf("PASS S6: %d cuts in the restore: a half-written store is nobody's (no record), the next start saves nothing over 3.15's file\n", cuts);
    }
    // S6, the same core again with default settings (D3): its store is saved, its record goes before the erase; a cut in the erase leaves no record, so the next start
    // saves nothing over its file (a record kept there would save the half-erased store as 1.2.1's file)
    {
        const Bytes a_old = pat(75), a_new = pat(76);
        int cuts = 0;
        for (int64_t k = 0; k < 400; k++) {
            Board b;
            put_file(b, A, a_old);
            CHECK(cs_rec_save(&b.fs, A));
            b.f.put_store(a_new);
            pw.cut_at = k;
            pw.ops = 0;
            pw.dead = false;
            sw(b, A, true, true);
            const bool cut = pw.dead;
            pw.on();
            if (!cut) {
                CHECK(b.f.store() == Bytes(CS_BYTES, 0xFF) && rec(b) == A && file_of(b, A) == a_new);
                break;
            }
            cuts++;
            CHECK(sw(b, V, false));
            const Bytes la = loaded(b, A);
            CHECK(la == a_old || la == a_new);
            CHECK(b.f.canary_ok());
        }
        CHECK(cuts > 20);
        printf("PASS S6: %d cuts in a start of the same firmware with default settings: its file whole every time\n", cuts);
    }
    // S6 (review): a stock firmware after another one where no sector is written (no file, D2; or its file holds the store already): the other's record goes before
    // anything else. When it cannot be removed, the start is refused: a record left naming 1.2.1 would save this core's session as 1.2.1's file at the next start
    for (bool has_file : { false, true }) {
        Board b;
        const Bytes a1 = pat(80);
        CHECK(cs_rec_save(&b.fs, A));
        b.f.put_store(a1);
        if (has_file) {
            put_file(b, B, a1);                                   // 3.15's file equals the store: nothing to write
        }
        b.fs.fail_remove = CS_REC_PATH;
        b.f.zero();
        CsReport r;
        CHECK(!sw(b, B, true, false, &r) && r.why[0] && r.saved);
        CHECK(b.f.erases == 0 && b.f.programs == 0 && rec(b) == A && file_of(b, A) == a1);    // refused: nothing started, the store is still 1.2.1's and saved as its file
        b.fs.fail_remove.clear();
        CHECK(sw(b, B, true, false, &r) && rec(b) == B && b.f.erases == 0 && b.f.programs == 0);
        Bytes b1 = a1;                                            // 3.15 runs and changes a setting
        b1[42] ^= 0x24;
        b.f.put_store(b1);
        CHECK(sw(b, V, false));
        CHECK(file_of(b, B) == b1 && file_of(b, A) == a1 && rec(b).empty());
        printf("PASS S6: a stock firmware after another with no sector to write (%s): the other's record goes first, a record that cannot go refuses the start\n",
               has_file ? "its file holds the store" : "no file");
    }

    printf("%s: %d checks, %d failed\n", fails ? "FAIL" : "PASS", checks, fails);
    return fails ? 1 : 0;
}
