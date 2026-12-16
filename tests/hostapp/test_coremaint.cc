// T148 S6: the "Cores and ROMs" maintenance - the scan (per core: folder, ROMs present or missing, saves; orphans; duplicates) and the removal of
// what belongs to no core (host/app/lib/coremaint.cc) over a RAM disk.
#include "coremaint.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <map>
#include <set>
#include <string>
#include <vector>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
#define CHECK_STR(a, b) do { std::string _a = (a), _b = (b); if (_a != _b) { printf("FAIL %s:%d \"%s\" vs \"%s\"\n", __FILE__, __LINE__, _a.c_str(), _b.c_str()); fails++; } } while (0)

typedef std::vector<uint8_t> Bytes;

struct Ram : FoFs, CmFs {
    std::map<std::string, Bytes> files;
    std::set<std::string> dirs;
    std::map<std::string, std::string> names;           // .cor path -> manifest name
    std::map<std::string, Bytes> records;               // .cor path -> record 6 (T239.3 P1-6)
    struct H { std::string path; size_t pos; };
    std::vector<std::string> prog;                       // S10: the steps the scan reported ("what:done/total:file")
    std::set<std::string> fail_list;                     // folders that exist but cannot be listed (read error, no memory)
    int stop_at = 0;                                     // > 0: progress() says stop at this step of "Reading cores"
    bool progress(const char *what, int done, int total, const char *file)
    {
        char b[160];
        snprintf(b, sizeof(b), "%s:%d/%d:%s", what, done, total, file);
        prog.push_back(b);
        return stop_at > 0 && !strcmp(what, "Reading cores") && done == stop_at;
    }

    void put(const std::string &p, size_t n, int seed)
    {
        Bytes b(n);
        for (size_t i = 0; i < n; i++) b[i] = (uint8_t)((i * 7 + seed + (i >> 8)) & 0xFF);
        files[p] = b;
        for (size_t s = p.find('/', 1); s != std::string::npos; s = p.find('/', s + 1)) dirs.insert(p.substr(0, s));
    }
    bool has(const std::string &p) { return files.count(p) || dirs.count(p); }
    // FoFs
    bool stat(const char *path, FoStat *st)
    {
        std::string p = path;
        if (files.count(p)) { st->dir = false; st->size = files[p].size(); return true; }
        if (dirs.count(p)) { st->dir = true; st->size = 0; return true; }
        return false;
    }
    int dir_entries(const char *path)
    {
        CmEntry e[200];
        return list(path, e, 200);
    }
    bool free_bytes(const char *, uint64_t *) { return false; }
    bool same_volume(const char *, const char *) { return true; }
    void *open_read(const char *path) { if (!files.count(path)) return 0; H *h = new H; h->path = path; h->pos = 0; return h; }
    void *open_write(const char *) { return 0; }
    int read(void *hh, void *buf, uint32_t n)
    {
        H *h = (H *)hh;
        Bytes &b = files[h->path];
        size_t k = b.size() - h->pos < n ? b.size() - h->pos : n;
        memcpy(buf, b.data() + h->pos, k);
        h->pos += k;
        return (int)k;
    }
    bool write(void *, const void *, uint32_t) { return false; }
    bool close(void *hh) { delete (H *)hh; return true; }
    bool remove(const char *path) { std::string p = path; if (files.erase(p)) return true; return dirs.erase(p) > 0; }
    bool rename(const char *, const char *) { return false; }
    // CmFs
    int list(const char *dir, CmEntry *out, int max)
    {
        std::string d = dir;
        if (d == "/") {
            std::set<std::string> top;
            for (auto &p : dirs) if (p.find('/', 1) == std::string::npos) top.insert(p.substr(1));
            int n = 0;
            for (auto &t : top) if (n < max) { memset(&out[n], 0, sizeof(CmEntry)); strncpy(out[n].name, t.c_str(), 55); out[n].dir = true; n++; }
            return n;
        }
        if (!dirs.count(d) || fail_list.count(d)) return -1;
        std::string pre = d + "/";
        std::map<std::string, CmEntry> found;
        for (auto &kv : files) {
            if (kv.first.compare(0, pre.size(), pre)) continue;
            std::string rest = kv.first.substr(pre.size());
            size_t sl = rest.find('/');
            CmEntry e; memset(&e, 0, sizeof(e));
            strncpy(e.name, (sl == std::string::npos ? rest : rest.substr(0, sl)).c_str(), 55);
            e.dir = sl != std::string::npos;
            e.size = e.dir ? 0 : kv.second.size();
            found[e.name] = e;
        }
        for (auto &p : dirs) {
            if (p.compare(0, pre.size(), pre)) continue;
            std::string rest = p.substr(pre.size());
            size_t sl = rest.find('/');
            std::string nm = sl == std::string::npos ? rest : rest.substr(0, sl);
            CmEntry e; memset(&e, 0, sizeof(e));
            strncpy(e.name, nm.c_str(), 55);
            e.dir = true;
            found[nm] = e;
        }
        int n = 0;
        for (auto &kv : found) if (n < max) out[n++] = kv.second;
        return n;
    }
    bool core_name(const char *p, char *name, int n)
    {
        if (!names.count(p)) return false;
        snprintf(name, n, "%s", names[p].c_str());
        return true;
    }
    bool core_roms(const char *p, CmRows *out)
    {
        if (!records.count(p)) return false;
        return cm_rows_from_record(records[p].data(), (uint32_t)records[p].size(), out);
    }
};

static bool slurp(const char *path, Bytes *b)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t buf[4096];
    size_t n;
    b->clear();
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) b->insert(b->end(), buf, buf + n);
    fclose(f);
    return true;
}

static Ram *world()
{
    Ram *r = new Ram;
    // Apple IIe: folder, system ROM there, video ROM missing, two saves
    r->put("/SD/cores/apple2.cor", 100, 1);
    r->names["/SD/cores/apple2.cor"] = "Apple IIe";
    r->put("/SD/cores/apple2/apple2.cfg", 40, 2);
    r->put("/SD/cores/apple2/roms/apple2e.rom", 16384, 3);
    r->put("/SD/cores/apple2/saves/a.sav", 10, 4);
    r->put("/SD/cores/apple2/saves/b.sav", 10, 5);
    // Atari: complete, and the old .cfg still beside the .cor
    r->put("/SD/cores/atari800.cor", 100, 6);
    r->names["/SD/cores/atari800.cor"] = "Atari 800 XL";
    r->put("/SD/cores/atari800.cfg", 30, 7);
    r->put("/SD/cores/atari800/roms/ATARIXL.ROM", 16384, 8);
    r->put("/SD/cores/atari800/roms/basic.rom", 8192, 9);
    // ZX: a ROM set - one complete set (48K) is enough
    r->put("/SD/cores/zx.cor", 100, 10);
    r->names["/SD/cores/zx.cor"] = "ZX Spectrum 48K / 128K";
    r->put("/SD/cores/zx/roms/48.rom", 16384, 11);
    // a core with no folder yet, and a core nobody listed ROMs for
    r->put("/SD/cores/nes.cor", 100, 12);
    r->names["/SD/cores/nes.cor"] = "Nintendo Entertainment System";
    // the one-folder layout of T112: a .cor in its own folder is a core's folder, not an orphan
    r->put("/SD/cores/amiga/amiga.cor", 100, 13);
    r->put("/SD/cores/amiga/amiga.cfg", 20, 14);
    // #43: the applications every core reads (/SD/cores/apps, coreapp/src/appindex.h APP_SHARED_FOLDER): no core's folder, not an orphan
    r->put("/SD/cores/apps/unzip.u2a", 30000, 26);
    r->put("/SD/cores/apps/notes.txt", 10, 27);
    // what belongs to no core
    r->put("/SD/cores/ghost/ghost.cfg", 20, 15);
    r->put("/SD/cores/ghost/roms/x.rom", 4096, 16);
    r->put("/SD/cores/ghost/saves/s.sav", 50, 17);
    r->put("/SD/cores/gone/gone.cfg", 20, 18);                       // a folder of no core without saves: goes entirely
    r->put("/SD/cores/gone/roms/y.rom", 2048, 19);
    r->put("/SD/cores/junk.txt", 77, 20);
    r->put("/SD/cores/old.cfg", 12, 21);
    r->put("/SD/cores/fw121.ue2", 3000, 21);                        // T292 D4: firmware files of P stay
    r->put("/SD/cores/FW130.CFW", 3000, 21);
    r->put("/SD/cores/fw121.ue2.settings.bin", 98304, 28);          // T304 D4: the settings seesaw's files of a firmware file lie beside it
    r->put("/SD/cores/FW130.CFW.settings.tmp", 98304, 29);
    // the old places
    r->put("/SD/cores/roms/apple2e-video.rom", 8192, 22);           // no copy anywhere else
    r->put("/SD/roms/atari800/atarixl.rom", 16384, 8);              // the same bytes as the core folder's: a copy exists
    r->put("/SD/roms/atari800/basic.rom", 8192, 99);                // the same size as the core folder's, other bytes: not a copy
    // the flash is Gideon's: never looked at
    r->put("/Flash/cores/junk.txt", 5, 23);
    r->put("/Flash/roms/kernal.bin", 8192, 24);
    // a medium without cores/
    r->put("/USB1/stuff/file.bin", 10, 25);
    return r;
}

static const CmCore *core_of(const CmReport &rep, const char *file)
{
    for (int i = 0; i < rep.ncores; i++) if (!strcasecmp(rep.core[i].file, file)) return &rep.core[i];
    return 0;
}
static const CmOrphan *orph_of(const CmReport &rep, const char *path)
{
    for (int i = 0; i < rep.norph; i++) if (!strcmp(rep.orph[i].path, path)) return &rep.orph[i];
    return 0;
}

int main(int argc, char **argv)
{
    // ---- the table: what a core needs, against the files in its folder
    {
        CmEntry e[2];
        memset(e, 0, sizeof(e));
        int need, have;
        char miss[120];
        cm_rom_status("Atari 800 XL", e, 0, &need, &have, miss, sizeof(miss));
        CHECK(need == 2 && have == 0);
        CHECK_STR(miss, "ATARIXL.ROM, BASIC.ROM");
        strcpy(e[0].name, "atarixl.ROM"); e[0].size = 16384;               // case-blind
        strcpy(e[1].name, "ataribas.rom"); e[1].size = 100;                // the second name, a wrong size
        cm_rom_status("Atari 800 XL", e, 2, &need, &have, miss, sizeof(miss));
        CHECK(need == 2 && have == 1);
        CHECK_STR(miss, "BASIC.ROM");
        e[1].size = 8192;
        cm_rom_status("Atari 800 XL", e, 2, &need, &have, miss, sizeof(miss));
        CHECK(need == 2 && have == 2 && !miss[0]);
        cm_rom_status("Nintendo Entertainment System", e, 2, &need, &have, miss, sizeof(miss));
        CHECK(need == 0 && have == 0 && !miss[0]);
    }
    // ---- T258: the C128's system image is there as its file, or as all of VICE's six files, not as five of them
    {
        static const struct { const char *name; uint32_t size; } vice[6] = {
            { "basic64-901226-01.bin", 8192 }, { "kernal64-901227-03.bin", 8192 }, { "kernal-318020-05.bin", 16384 },
            { "basiclo-318018-04.bin", 16384 }, { "basichi-318019-04.bin", 16384 }, { "chargen-315079-01.bin", 8192 } };
        CmEntry e[6];
        memset(e, 0, sizeof(e));
        int need, have;
        char miss[120];
        cm_rom_status("Commodore 128", e, 0, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 0 && !strcmp(miss, "boot0.rom"));
        for (int k = 0; k < 6; k++) { strcpy(e[k].name, vice[k].name); e[k].size = vice[k].size; }
        cm_rom_status("Commodore 128", e, 5, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 0);
        cm_rom_status("Commodore 128", e, 6, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 1 && !miss[0]);
        e[5].size = 4096;
        cm_rom_status("Commodore 128", e, 6, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 0);
        memset(e, 0, sizeof(e));
        strcpy(e[0].name, "boot0.rom"); e[0].size = 73728;
        cm_rom_status("Commodore 128", e, 1, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 1);
    }
    // ---- T258: the same on the C128's record (cores/c128/app/desc.toml, argv[3]): the host reads the rows of the record, where a part is flagged 8 | into << 4
    if (argc >= 4) {
        Bytes rec;
        CHECK(slurp(argv[3], &rec));
        CmRows *rows = new CmRows;
        CHECK(cm_rows_from_record(rec.data(), (uint32_t)rec.size(), rows));
        CHECK(rows->n == 11);                                                     // image, 1541, 1581, 1571 (T170 D8), JiffyDOS 1571 (D10), six VICE parts
        CHECK(rows->n == 11 && rows->req[0].flags == 1 && rows->req[0].sizes[0] == 73728 && !rows->req[0].sizes[1]);
        CHECK(rows->req[3].flags == 0 && rows->req[3].sizes[0] == 32768);         // the 1571 drive ROM: optional
        CHECK(rows->req[4].flags == 0 && rows->req[4].sizes[0] == 32768);         // the JiffyDOS 1571 drive ROM: optional
        for (int k = 5; k < rows->n && k < 11; k++) {
            CHECK(rows->req[k].flags == (8 | (1 << 4)));                          // a part of the image of row 1
        }
        static const struct { const char *name; uint32_t size; } vice[6] = {
            { "basic64-901226-01.bin", 8192 }, { "kernal64-901227-03.bin", 8192 }, { "kernal-318020-05.bin", 16384 },
            { "basiclo-318018-04.bin", 16384 }, { "basichi-318019-04.bin", 16384 }, { "chargen-315079-01.bin", 8192 } };
        CmEntry e[6];
        memset(e, 0, sizeof(e));
        int need, have;
        char miss[120];
        for (int k = 0; k < 6; k++) { strcpy(e[k].name, vice[k].name); e[k].size = vice[k].size; }
        cm_rom_status_rows(*rows, e, 6, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 1 && !miss[0]);                                 // all six parts
        cm_rom_status_rows(*rows, e, 5, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 0);                                             // five of them
        memset(e, 0, sizeof(e));
        strcpy(e[0].name, "boot0.rom"); e[0].size = 73728;
        cm_rom_status_rows(*rows, e, 1, &need, &have, miss, sizeof(miss));
        CHECK(need == 1 && have == 1 && !miss[0]);                                 // the image file
        delete rows;
    }
    Ram *w = world();
    CmReport *rep = new CmReport;
    CHECK(cm_scan(*w, *w, rep));

    // ---- S10: every .cor is one step, in the order of the card, and the total is the same at every step
    {
        int reads = 0, total = -1;
        for (size_t i = 0; i < w->prog.size(); i++) {
            if (w->prog[i].compare(0, 14, "Reading cores:") == 0) {
                reads++;
                int d = 0, t = 0;
                CHECK(sscanf(w->prog[i].c_str() + 14, "%d/%d", &d, &t) == 2 && d == reads);
                CHECK(total < 0 || t == total);
                total = t;
            }
        }
        CHECK(reads == 4 && total == 4);
        w->prog.clear();
        w->stop_at = 2;
        CmReport *part = new CmReport;
        CHECK(!cm_scan(*w, *w, part));                                                     // ESC at the second core: the scan ends, nothing after it was read
        int reads2 = 0;
        for (size_t i = 0; i < w->prog.size(); i++) reads2 += w->prog[i].compare(0, 14, "Reading cores:") == 0;
        CHECK(reads2 == 2 && part->ncores == 1);
        w->stop_at = 0;
        delete part;
    }

    // ---- S6: each core shows present / folder / ROMs / saves
    CHECK(rep->ncores == 4);
    const CmCore *a2 = core_of(*rep, "apple2.cor");
    CHECK(a2 && a2->folder && a2->need == 2 && a2->have == 1 && a2->saves == 2);
    CHECK(a2 && strstr(a2->missing, "apple2e-video.rom") && !strstr(a2->missing, "apple2e.rom"));
    CHECK(a2 && !strcmp(a2->medium, "SD") && !strcmp(a2->name, "Apple IIe"));
    const CmCore *at = core_of(*rep, "atari800.cor");
    CHECK(at && at->folder && at->need == 2 && at->have == 2 && !at->missing[0] && at->saves == 0);
    const CmCore *zx = core_of(*rep, "zx.cor");
    CHECK(zx && zx->folder && zx->need == 1 && zx->have == 1 && !zx->missing[0]);            // one complete set is enough
    const CmCore *nes = core_of(*rep, "nes.cor");
    CHECK(nes && !nes->folder);
    CHECK(rep->core[0].medium[0] && !core_of(*rep, "junk.txt"));

    // ---- orphans
    CHECK(orph_of(*rep, "/SD/cores/junk.txt") && orph_of(*rep, "/SD/cores/junk.txt")->deletable);
    CHECK(orph_of(*rep, "/SD/cores/old.cfg") && orph_of(*rep, "/SD/cores/old.cfg")->deletable);
    CHECK(!orph_of(*rep, "/SD/cores/fw121.ue2") && !orph_of(*rep, "/SD/cores/FW130.CFW") && !core_of(*rep, "fw121.ue2"));   // T292 D4: a .ue2 or .cfw is no orphan and is never offered for deletion
    CHECK(!orph_of(*rep, "/SD/cores/fw121.ue2.settings.bin") && !orph_of(*rep, "/SD/cores/FW130.CFW.settings.tmp"));     // T304 D4: the settings of a firmware file belong to it
    CHECK(!orph_of(*rep, "/SD/cores/atari800.cfg"));                                         // the .cfg of a present core
    CHECK(!orph_of(*rep, "/SD/cores/apps") && !orph_of(*rep, "/SD/cores/apps/unzip.u2a") && !orph_of(*rep, "/SD/cores/apps/notes.txt"));   // #43
    CHECK(!orph_of(*rep, "/SD/cores/amiga") && !orph_of(*rep, "/SD/cores/amiga/amiga.cfg"));  // a folder with its own .cor
    CHECK(!orph_of(*rep, "/SD/cores/apple2") && !orph_of(*rep, "/SD/cores/apple2/saves/a.sav"));
    const CmOrphan *g = orph_of(*rep, "/SD/cores/ghost");
    CHECK(g && g->dir && !g->deletable);                                                     // it holds a save
    CHECK(orph_of(*rep, "/SD/cores/ghost/ghost.cfg") && orph_of(*rep, "/SD/cores/ghost/ghost.cfg")->deletable);
    CHECK(orph_of(*rep, "/SD/cores/ghost/roms/x.rom") && orph_of(*rep, "/SD/cores/ghost/roms/x.rom")->deletable);
    CHECK(orph_of(*rep, "/SD/cores/ghost/saves/s.sav") && !orph_of(*rep, "/SD/cores/ghost/saves/s.sav")->deletable);
    CHECK(orph_of(*rep, "/SD/cores/gone") && orph_of(*rep, "/SD/cores/gone")->deletable);
    CHECK(orph_of(*rep, "/SD/cores/gone/roms") && orph_of(*rep, "/SD/cores/gone/roms")->deletable);
    // the old places: a copy in a core folder makes a file deletable, a file with no copy is listed and stays
    CHECK(orph_of(*rep, "/SD/roms/atari800/atarixl.rom") && orph_of(*rep, "/SD/roms/atari800/atarixl.rom")->deletable);
    CHECK(orph_of(*rep, "/SD/roms/atari800/basic.rom") && !orph_of(*rep, "/SD/roms/atari800/basic.rom")->deletable);
    CHECK(orph_of(*rep, "/SD/cores/roms/apple2e-video.rom") && !orph_of(*rep, "/SD/cores/roms/apple2e-video.rom")->deletable);
    // the flash and a medium without cores/ are not looked at
    CHECK(!orph_of(*rep, "/Flash/cores/junk.txt") && !orph_of(*rep, "/Flash/roms/kernal.bin"));
    // 7 files go (junk, old.cfg, ghost.cfg, ghost x.rom, gone.cfg, gone y.rom, the Atari copy) and 3 folders (gone, gone/roms, ghost/roms)
    CHECK(rep->ndelete == 10);
    CHECK(orph_of(*rep, "/SD/cores/ghost/roms") && orph_of(*rep, "/SD/cores/ghost/roms")->deletable);
    CHECK(rep->delete_bytes == 77 + 12 + 20 + 4096 + 20 + 2048 + 16384);

    // ---- duplicates: the same ROM content in several places (size and SHA-256), not the same size with other bytes
    CHECK(rep->ndups == 1);
    CHECK(rep->ndups >= 1 && rep->dup[0].n == 2 && rep->dup[0].size == 16384 && !strcasecmp(rep->dup[0].name, "ATARIXL.ROM"));

    // ---- the removal: only what is listed, never a .cor, never inside a present core's folder
    Ram before = *w;
    CmDelete dl;
    cm_delete(*w, *rep, &dl);
    CHECK(dl.deleted == 10 && dl.failed == 0 && dl.refused == 0);
    CHECK(!w->has("/SD/cores/junk.txt") && !w->has("/SD/cores/old.cfg") && !w->has("/SD/cores/gone") && !w->has("/SD/cores/gone/gone.cfg"));
    CHECK(!w->has("/SD/cores/ghost/ghost.cfg") && !w->has("/SD/cores/ghost/roms/x.rom") && !w->has("/SD/roms/atari800/atarixl.rom"));
    CHECK(w->has("/SD/cores/ghost/saves/s.sav") && w->has("/SD/cores/ghost"));                  // the save stays, so does its folder
    CHECK(w->has("/SD/roms/atari800/basic.rom") && w->has("/SD/cores/roms/apple2e-video.rom"));  // no copy: stays
    for (const char *keep : { "/SD/cores/apple2.cor", "/SD/cores/atari800.cor", "/SD/cores/zx.cor", "/SD/cores/nes.cor", "/SD/cores/amiga/amiga.cor",
                              "/SD/cores/apple2/apple2.cfg", "/SD/cores/apple2/roms/apple2e.rom", "/SD/cores/apple2/saves/a.sav",
                              "/SD/cores/atari800.cfg", "/SD/cores/atari800/roms/ATARIXL.ROM", "/SD/cores/zx/roms/48.rom", "/Flash/cores/junk.txt",
                              "/Flash/roms/kernal.bin", "/USB1/stuff/file.bin", "/SD/cores/apps/unzip.u2a", "/SD/cores/apps/notes.txt",
                              "/SD/cores/fw121.ue2.settings.bin", "/SD/cores/FW130.CFW.settings.tmp" }) {
        CHECK(w->has(keep));
    }
    // what is gone is exactly what was listed: every other file is as it was
    int lost = 0;
    for (auto &kv : before.files) if (!w->files.count(kv.first)) lost++;
    CHECK(lost == 7);

    // ---- a tampered report cannot get a .cor or a present core's file removed (cm_may_delete looks at the card, not at the report)
    Ram *w2 = world();
    CmReport *bad = new CmReport;
    memset(bad, 0, sizeof(*bad));
    const char *tamper[] = { "/SD/cores/apple2.cor", "/SD/cores/apple2/roms/apple2e.rom", "/SD/cores/apple2/saves/a.sav", "/SD/cores/apple2", "/SD/cores/nes.cor",
                             "/Flash/cores/junk.txt", "/Flash/roms/kernal.bin", "/SD/cores/apps/unzip.u2a", "/SD/cores/apps" };
    for (const char *t : tamper) {
        CmOrphan &o = bad->orph[bad->norph++];
        snprintf(o.path, sizeof(o.path), "%s", t);
        o.deletable = true;
        o.dir = !strcmp(t, "/SD/cores/apple2") || !strcmp(t, "/SD/cores/apps");
    }
    cm_delete(*w2, *bad, &dl);
    CHECK(dl.deleted == 0 && dl.refused == 9);
    for (const char *t : tamper) CHECK(w2->has(t));
    CHECK(cm_may_delete(*w2, "/SD/cores/ghost/ghost.cfg") && cm_may_delete(*w2, "/SD/cores/junk.txt") && cm_may_delete(*w2, "/SD/roms/atari800/basic.rom"));
    CHECK(!cm_may_delete(*w2, "/SD/cores/amiga/amiga.cfg"));                                  // the one-folder layout: the .cor is in the folder

    // ---- T239.3 P1-6: a record core states its ROM needs in record 6 of its .cor; the host reads them there, not from the table
    // argv[1] = the record of tests/hostapp/golden/roms_record.toml (trx64u's four ROMs), argv[2] = the record of cores/amiga/app/desc.toml (a ROM set); both are made by run.sh
    if (argc >= 3) {
        Bytes rec4, recks;
        CHECK(slurp(argv[1], &rec4) && slurp(argv[2], &recks));
        CmRows *rows = new CmRows;
        CHECK(cm_rows_from_record(rec4.data(), (uint32_t)rec4.size(), rows));
        CHECK(rows->n == 4);
        const char *role[4] = { "BASIC", "KERNAL", "CHAR", "1541 drive" };
        for (int i = 0; i < 4 && i < rows->n; i++) CHECK_STR(rows->req[i].role, role[i]);
        CHECK(rows->n == 4 && rows->req[0].flags == 1 && rows->req[0].sizes[0] == 8192 && !rows->req[0].sizes[1]);
        CHECK(rows->n == 4 && rows->req[2].sizes[0] == 4096);
        CHECK(rows->n == 4 && rows->req[3].flags == 2 && rows->req[3].sizes[0] == 16384 && rows->req[3].sizes[1] == 32768);
        CHECK(rows->n == 4 && !strncmp(rows->req[0].names, "basic-901226-01.bin|basic.bin|", 30));
        CHECK(!cm_rows_from_record(rec4.data(), 100, rows) && rows->n == 0);                // a cut record is refused, no rows
        Bytes bad = rec4;
        bad[0] ^= 0xFF;                                                                     // not a description
        CHECK(!cm_rows_from_record(bad.data(), (uint32_t)bad.size(), rows));

        // a core the table does not know ("Zork"): its rows come from its record alone
        Ram *r = new Ram;
        r->put("/SD/cores/zork.cor", 100, 1);
        r->names["/SD/cores/zork.cor"] = "Zork";
        r->records["/SD/cores/zork.cor"] = rec4;
        r->put("/SD/cores/zork/roms/basic.bin", 8192, 2);
        r->put("/SD/cores/zork/roms/kernal.bin", 8192, 3);
        r->put("/SD/cores/zork/roms/chargen.bin", 4096, 4);
        // a ROM set from a record: Kickstart-like, any file of the extension with an allowed size
        r->put("/SD/cores/zork2.cor", 100, 5);
        r->names["/SD/cores/zork2.cor"] = "Zork Amiga";
        r->records["/SD/cores/zork2.cor"] = recks;
        r->put("/SD/cores/zork2/roms/kick13.rom", 262144, 6);
        // the same four ROMs under trx64u's manifest name: the record answers, and a record-less core of that name still has the table
        r->put("/SD/cores/trx64u.cor", 100, 7);
        r->names["/SD/cores/trx64u.cor"] = "TRX64U";
        r->records["/SD/cores/trx64u.cor"] = rec4;
        r->put("/SD/cores/trx64u/roms/kernal.bin", 8192, 8);
        r->put("/SD/cores/c64.cor", 100, 9);
        r->names["/SD/cores/c64.cor"] = "TRX64U";
        r->put("/SD/cores/c64/roms/kernal.bin", 8192, 8);
        CmReport *rr = new CmReport;
        cm_scan(*r, *r, rr);
        const CmCore *z = core_of(*rr, "zork.cor");
        CHECK(z && z->need == 3 && z->have == 3 && !z->missing[0]);                         // 4 rows, the shared 1541 ROM is not required
        const CmCore *z2 = core_of(*rr, "zork2.cor");
        CHECK(z2 && z2->need == 1 && z2->have == 1 && !z2->missing[0]);
        const CmCore *t = core_of(*rr, "trx64u.cor");
        CHECK(t && t->need == 3 && t->have == 1);
        CHECK(t && strstr(t->missing, "basic-901226-01.bin") && strstr(t->missing, "chargen-901225-01.bin") && !strstr(t->missing, "kernal"));
        const CmCore *c = core_of(*rr, "c64.cor");
        CHECK(c && c->need == 3 && c->have == 1 && c->missing[0]);                           // no record: the table of the compiled-in descriptors
        delete rr;
        delete r;
        delete rows;
    } else {
        printf("SKIP the record part: no record files given\n");
    }
    {   // T292 P3 (#288, S5): 30 cores, each a .cor + a folder (with a .cfg inside) + a .cfg + an icon: 120 entries in cores/ and one junk file - every core is read, only the junk file is offered
        Ram *r = new Ram;
        for (int i = 0; i < 30; i++) {
            char p[80];
            snprintf(p, sizeof(p), "/SD/cores/core%02d.cor", i); r->put(p, 100, i); r->names[p] = "Core";
            snprintf(p, sizeof(p), "/SD/cores/core%02d.cfg", i); r->put(p, 10, i);
            snprintf(p, sizeof(p), "/SD/cores/core%02d.icon", i); r->put(p, 10, i);
            snprintf(p, sizeof(p), "/SD/cores/core%02d/x.cfg", i); r->put(p, 10, i);
        }
        r->put("/SD/cores/zz-junk.txt", 10, 1);
        CmReport *rr = new CmReport;
        CHECK(cm_scan(*r, *r, rr));
        CHECK(rr->ncores == 30 && !rr->incomplete && !rr->truncated && rr->ndelete == 1);
        bool junk = false;
        for (int i = 0; i < rr->norph; i++) junk = junk || (rr->orph[i].deletable && strstr(rr->orph[i].path, "zz-junk.txt"));
        CHECK(junk);
        delete rr;
        delete r;
    }
    {   // S5: 300 files in cores/: the folder is not read to its end, so nothing is offered for deletion
        Ram *r = new Ram;
        for (int i = 0; i < 8; i++) { char p[80]; snprintf(p, sizeof(p), "/SD/cores/core%02d.cor", i); r->put(p, 100, i); r->names[p] = "Core"; }
        for (int i = 0; i < 300; i++) { char p[80]; snprintf(p, sizeof(p), "/SD/cores/x%03d.txt", i); r->put(p, 10, i); }
        CmReport *rr = new CmReport;
        CHECK(cm_scan(*r, *r, rr));
        CHECK(rr->incomplete && rr->ndelete == 0);
        delete rr;
        delete r;
    }
    {   // S5: 70 cores, more than the report holds
        Ram *r = new Ram;
        for (int i = 0; i < 70; i++) { char p[80]; snprintf(p, sizeof(p), "/SD/cores/c%02d.cor", i); r->put(p, 100, i); r->names[p] = "Core"; snprintf(p, sizeof(p), "/SD/cores/c%02d/a.cfg", i); r->put(p, 10, i); }
        CmReport *rr = new CmReport;
        CHECK(cm_scan(*r, *r, rr));
        CHECK(rr->incomplete && rr->truncated && rr->ndelete == 0);
        delete rr;
        delete r;
    }
    {   // a folder that is there and cannot be listed is not an empty one: not a folder of no core, and what was found beside it is not offered either
        Ram *r = new Ram;
        r->put("/SD/cores/a.cor", 100, 1); r->names["/SD/cores/a.cor"] = "Core";
        r->put("/SD/cores/junk.txt", 10, 2);
        r->put("/SD/cores/mystery/b.cor", 100, 3);
        r->put("/SD/cores/mystery/roms/k.bin", 10, 3);
        r->fail_list.insert("/SD/cores/mystery");                                   // folder_has_cor cannot read it
        CmReport *rr = new CmReport;
        CHECK(cm_scan(*r, *r, rr));
        CHECK(rr->incomplete && rr->ndelete == 0);
        r->fail_list.clear();
        r->put("/SD/cores/other/c.txt", 10, 4);
        r->fail_list.insert("/SD/cores/other");                                     // orphan_folder cannot read it
        r->files.erase("/SD/cores/mystery/b.cor");
        CHECK(cm_scan(*r, *r, rr));
        CHECK(rr->incomplete && rr->ndelete == 0);
        r->fail_list.clear();
        CHECK(cm_scan(*r, *r, rr));
        CHECK(!rr->incomplete && rr->ndelete > 0);                                  // control: the same tree read whole offers the junk
        delete rr;
        delete r;
    }
    printf("test_coremaint: %d failed\n", fails);
    return fails ? 1 : 0;
}
