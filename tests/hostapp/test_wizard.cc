// T294: the setup wizard's pure parts (host/app/lib/wizard.cc) - the flow file (S5), one item read from a core's .cfg (the picture step), the core folders
// (S8), the cores of every medium - and the wizard's ROM list (coremaint.cc cm_rom_list, S9) over a RAM disk. Happy path only (coordinator brief, 2026-12-12),
// plus the edges the review of 2026-12-12 named (S4, S5).
//   argv[1] = the record of cores/c128/app/desc.toml, argv[2] = the PET's (run.sh makes them)
#include "wizard.h"
#include <stdio.h>
#include <string.h>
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
    std::map<std::string, Bytes> records;
    struct H { std::string path; size_t pos; bool w; };
    void put(const std::string &p, const std::string &data)
    {
        files[p] = Bytes(data.begin(), data.end());
        for (size_t s = p.find('/', 1); s != std::string::npos; s = p.find('/', s + 1)) dirs.insert(p.substr(0, s));
    }
    void putn(const std::string &p, size_t n) { put(p, std::string(n, 'x')); }
    bool stat(const char *path, FoStat *st)
    {
        if (files.count(path)) { st->dir = false; st->size = files[path].size(); return true; }
        if (dirs.count(path)) { st->dir = true; st->size = 0; return true; }
        return false;
    }
    int dir_entries(const char *) { return 0; }
    bool free_bytes(const char *, uint64_t *) { return false; }
    bool same_volume(const char *, const char *) { return true; }
    void *open_read(const char *path) { if (!files.count(path)) return 0; return new H{ path, 0, false }; }
    void *open_write(const char *path) { files[path].clear(); return new H{ path, 0, true }; }
    int read(void *hh, void *buf, uint32_t n)
    {
        H *h = (H *)hh;
        Bytes &b = files[h->path];
        size_t k = b.size() - h->pos < n ? b.size() - h->pos : n;
        memcpy(buf, b.data() + h->pos, k);
        h->pos += k;
        return (int)k;
    }
    bool write(void *hh, const void *buf, uint32_t n) { H *h = (H *)hh; files[h->path].insert(files[h->path].end(), (const uint8_t *)buf, (const uint8_t *)buf + n); return true; }
    bool close(void *hh) { delete (H *)hh; return true; }
    bool remove(const char *) { return false; }
    bool rename(const char *, const char *) { return false; }
    bool make_dir(const char *path) { std::string p = path; dirs.insert(p); return true; }
    int list(const char *dir, CmEntry *out, int max)
    {
        std::string d = dir;
        std::map<std::string, CmEntry> found;
        if (d == "/") {
            for (auto &p : dirs) if (p.find('/', 1) == std::string::npos) { CmEntry e; memset(&e, 0, sizeof(e)); strncpy(e.name, p.c_str() + 1, 55); e.dir = true; found[e.name] = e; }
        } else {
            if (!dirs.count(d)) return -1;
            std::string pre = d + "/";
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
                CmEntry e; memset(&e, 0, sizeof(e));
                strncpy(e.name, rest.substr(0, rest.find('/')).c_str(), 55);
                e.dir = true;
                found[e.name] = e;
            }
        }
        int n = 0;
        for (auto &kv : found) if (n < max) out[n++] = kv.second;
        return n;
    }
    int names = 0;                                                  // the .cor files opened for their name
    bool core_name(const char *, char *name, int n) { names++; snprintf(name, n, "Core"); return true; }
    bool core_roms(const char *p, CmRows *out) { return records.count(p) && cm_rows_from_record(records[p].data(), (uint32_t)records[p].size(), out); }
    bool core_setting(const char *p, const char *k, const char *v, char *s, int sc, char *d, int dc)
    {
        return records.count(p) && cm_setting_from_record(records[p].data(), (uint32_t)records[p].size(), k, v, s, sc, d, dc);
    }
};

static bool slurp(const char *path, Bytes *out)
{
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint8_t b[4096];
    size_t n;
    while ((n = fread(b, 1, sizeof(b), f)) > 0) out->insert(out->end(), b, b + n);
    fclose(f);
    return true;
}

int main(int argc, char **argv)
{
    static WzFlow fl;
    char why[120];
    {   // S5 (T294), T299 D4: the built-in flow is six steps; the tours replace the explaining text of pages 3-5 (folders and ROMs keep their page, the menu tour is a step)
        wz_flow_default(&fl);
        CHECK(fl.n == 6);
        const int types[6] = { WZT_INFO, WZT_PICTURE, WZT_FOLDERS, WZT_ROMS, WZT_TOUR, WZT_INFO };
        for (int i = 0; i < 6 && i < fl.n; i++) CHECK(fl.step[i].type == types[i]);
        CHECK_STR(fl.step[0].title, "Welcome");
        CHECK(fl.n == 6 && !strcmp(fl.step[1].setting, "System Mode") && !strcmp(fl.step[1].value, "PAL-60") && fl.step[1].yes[0] && fl.step[1].no[0]);
        CHECK(fl.n == 6 && !strcmp(fl.step[1].title, "System Mode"));                  // D14: "Picture" is F8's HDMI resolution
        CHECK(fl.n == 6 && fl.step[2].yes[0] && fl.step[2].no[0]);                     // D11: the folder step's two choices
        CHECK(fl.n == 6 && !strcmp(fl.step[2].tour, "folders") && !strcmp(fl.step[3].tour, "roms") && !strcmp(fl.step[4].tour, "menu"));   // T299 D7, D13
        CHECK(fl.n == 6 && strchr(fl.step[0].text, '\n'));                     // an array of lines, joined by newlines
        CHECK(fl.occ == (WZO_NEW | WZO_HAND));                                          // T299 S1
        CHECK(fl.n == 6 && !strstr(fl.step[0].text, "Nothing changes until"));        // T299 S31: page 1 says that the tour's keys act
        printf("T299 S31 page 1: %s\n", fl.step[0].text + strlen(fl.step[0].text) - 69);
        CHECK(fl.n == 6 && fl.step[2].about[0] && fl.step[3].about[0] && fl.step[4].about[0] && !fl.step[0].about[0]);   // item 4: the Setup list's rows say what each tour shows
        printf("T299 item 4 about: %s | %s | %s\n", fl.step[2].about, fl.step[3].about, fl.step[4].about);
    }
    {   // T299 S3: the built-in update flow: what is new, the ROM page, Done
        wz_flow_builtin(WZO_UPDATE, &fl);
        CHECK(fl.n == 3 && fl.occ == WZO_UPDATE && fl.step[0].type == WZT_INFO && fl.step[1].type == WZT_ROMS && !strcmp(fl.step[2].title, "Done"));
        CHECK(strstr(fl.step[1].text, "$romcount") && !strstr(fl.step[1].text, "may") && fl.step[2].rows[0] && strstr(fl.step[2].rows, "System"));   // items 2, 6: the count leads, the Done page lists what the update changed
        printf("T299 S3 update flow: %d steps, \"%s\", \"%s\", \"%s\"\n", fl.n, fl.step[0].title, fl.step[1].title, fl.step[2].title);
    }
    {   // T299 D13: the built-in tours, one per file, each within the limits; their steps take the tour's title
        static const char *const names[3] = { "folders", "roms", "menu" };
        const int steps[3] = { 4, 4, 10 };
        CHECK(wz_tour_builtin_count() == 3);
        for (int i = 0; i < 3; i++) {
            CHECK(wz_tour_builtin(names[i], &fl) && fl.n == steps[i] && fl.nwarn == 0);
            for (int k = 0; k < fl.n; k++) CHECK(tour_is_coach(fl.step[k].type) && fl.step[k].title[0] && !strcmp(fl.step[k].title, fl.title));
            printf("T299 D13 tour %s: \"%s\", %d steps, %d warnings\n", names[i], fl.title, fl.n, fl.nwarn);
        }
        CHECK(!wz_tour_builtin("nosuch", &fl));
        // S23 (D11): the menu tour leads through F3 and A; its do steps wait for nav.browse, browse.add, nav.edit, entry.default, set.inc
        wz_tour_builtin("menu", &fl);
        std::string waits;
        for (int k = 0; k < fl.n; k++) if (fl.step[k].type == WZT_DO) waits += std::string(fl.step[k].wait[0]) + " ";
        CHECK_STR(waits, "nav.browse browse.add nav.edit entry.default set.inc ");
        printf("T299 S23 menu tour waits for: %s\n", waits.c_str());
    }
    {   // T299 S1: the flow of an occasion - the files first (by their `occasion`), then the built-in ones; a file without the key is for new and hand
        struct Files { std::map<std::string, std::string> f; } files;
        auto load = [](void *ctx, const char *path, char *buf, int cap) -> int {
            Files *fs = (Files *)ctx;
            if (!fs->f.count(path)) return -1;
            const std::string &t = fs->f[path];
            int n = (int)t.size() < cap ? (int)t.size() : cap;
            memcpy(buf, t.data(), (size_t)n);
            return (int)t.size();
        };
        const char *from;
        CHECK(wz_flow_pick(load, &files, WZO_NEW, &fl, &from, why, sizeof(why)) == WZF_NONE && fl.n == 6 && !from[0]);
        CHECK(wz_flow_pick(load, &files, WZO_UPDATE, &fl, &from, why, sizeof(why)) == WZF_NONE && fl.n == 3 && fl.occ == WZO_UPDATE);
        files.f[WZ_FLOW_PATH] = "occasion = [\"update\"]\n[[step]]\ntype = \"info\"\ntitle = \"Mine\"\n";
        CHECK(wz_flow_pick(load, &files, WZO_UPDATE, &fl, &from, why, sizeof(why)) == WZF_FILE && !strcmp(from, WZ_FLOW_PATH) && !strcmp(fl.step[0].title, "Mine"));
        CHECK(wz_flow_pick(load, &files, WZO_NEW, &fl, &from, why, sizeof(why)) == WZF_NONE && fl.n == 6);      // that file says update only: the built-in new flow
        files.f[WZ_FLOW_PATH] = "[[step]]\ntype = \"info\"\ntitle = \"Old\"\n";                                   // T294's file: new and hand
        CHECK(wz_flow_pick(load, &files, WZO_HAND, &fl, &from, why, sizeof(why)) == WZF_FILE && !strcmp(fl.step[0].title, "Old"));
        const char *t = "occasion = \"later\"\n[[step]]\ntype = \"info\"\ntitle = \"X\"\n";
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && strstr(why, "line 1: an occasion other than new, update, hand"));
        printf("T299 S1: %s\n", why);
        // D13: a tour file replaces the built-in tour of its name; a broken one says why and the built-in one plays
        files.f[WZ_TOURS_DIR "/menu.toml"] = "title = \"Mine\"\n[[step]]\ntype = \"mark\"\ntext = [\"x\"]\n";
        CHECK(wz_tour_load(load, &files, "menu", &fl, why, sizeof(why)) && fl.n == 1 && !strcmp(fl.step[0].title, "Mine"));
        files.f[WZ_TOURS_DIR "/roms.toml"] = "[[step]]\ntype = \"mark\"\n";
        CHECK(wz_tour_load(load, &files, "roms", &fl, why, sizeof(why)) && fl.n == 4 && strstr(why, "tours/roms.toml step 1 has no title"));
        printf("T299 D13: %s; the built-in tour plays\n", why);
    }
    {   // T299 S13, S17, S23: what the host does not know or may not pass degrades the step; a type it does not have refuses the file
        const char *t = "title = \"T\"\n[[step]]\ntype = \"do\"\nanchor = \"area:list\"\nwait = [\"entry.start\", \"web.start\"]\ngoto = \"nav.nowhere\"\n"
                        "[[step]]\ntype = \"mark\"\nanchor = \"item:settings.nosuch\"\nallow = [\"cursor.up\", \"browse.delete\"]\n"
                        "[[step]]\ntype = \"do\"\nanchor = \"key:entry.default\"\nwait = [\"entry.default\"]\ngoto = \"browse:$core\"\n";
        CHECK(wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && fl.n == 3);
        CHECK(fl.n == 3 && fl.step[0].type == WZT_MARK && !fl.step[0].anchor[0] && !fl.step[0].go[0] && fl.step[0].nwait == 0);   // a do step left without a wait: a mark step
        CHECK(fl.n == 3 && !fl.step[1].anchor[0] && fl.step[1].nallow == 1 && !strcmp(fl.step[1].allow[0], "cursor.up"));
        CHECK(fl.n == 3 && fl.step[2].type == WZT_DO && !strcmp(fl.step[2].anchor, "key:entry.default") && !strcmp(fl.step[2].go, "browse:$core"));
        CHECK(fl.nwarn == 6);
        for (int i = 0; i < fl.nwarn; i++) printf("T299 S13 line %d: %s; the step runs without it\n", fl.warn[i].line, fl.warn[i].why);
        static const char *const deny[] = { "entry.start", "entry.remove", "browse.delete", "browse.format", "browse.update", "browse.restore", "browse.convert", "cores.delete",
                                            "web.start", "web.default", "web.video" };
        for (unsigned i = 0; i < sizeof(deny) / sizeof(deny[0]); i++) {
            char w[48];
            CHECK(!wz_host_app().intent(deny[i], w, sizeof(w)) && !strcmp(w, "costs data or starts a machine"));
        }
        t = "[[step]]\ntype = \"menu\"\ntitle = \"Take cores\"\n";                                // S23 (D11): no step type adds cores
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && strstr(why, "line 2: type \"menu\" is not a step here"));
        printf("T299 S23: %s\n", why);
    }
    {   // D11, D17: an info step's rows are kept as its text (one per string); a folder step without its two choices does not parse
        const char *t = "[[step]]\ntype = \"info\"\ntitle = \"Keys\"\nrows = [\n  \"F1 | the boot menu\",\n  \"F8 | the settings\",\n]\n";
        CHECK(wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && fl.n == 1 && !strcmp(fl.step[0].rows, "F1 | the boot menu\nF8 | the settings"));
        t = "[[step]]\ntype = \"folders\"\ntitle = \"F\"\nyes = \"Make them\"\n";
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && strstr(why, "folders step needs yes and no"));
    }
    {   // S5: a file of its own replaces it; keys the host does not know are skipped
        const char *t = "version = 1  # a note\n[[step]]\ntype = \"roms\"\ntitle = \"Only ROMs\"\nicon = \"x\"\ntext = [\n  \"a\", # first\n  \"b \\\"q\\\"\",\n]\n";
        CHECK(wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)));
        CHECK(fl.n == 1 && fl.step[0].type == WZT_ROMS);
        CHECK(fl.n == 1 && !strcmp(fl.step[0].title, "Only ROMs") && !strcmp(fl.step[0].text, "a\nb \"q\""));
    }
    {   // S5: a file that does not parse says the line and why; the caller runs the built-in flow
        const char *t = "[[step]]\ntype = \"info\"\ntitle = \"A\"\n[[step]]\ntype = \"movie\"\ntitle = \"B\"\n";
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && fl.n == 0);
        CHECK(strstr(why, "line 5") && strstr(why, "movie"));
    }
    {   // review S5: the text of a step fits the page after its escapes are undone; a one-line key holds no line break
        std::string many = "[[step]]\ntype = \"info\"\ntitle = \"A\"\ntext = \"";
        for (int i = 0; i < WZ_LINES + 1; i++) many += i ? "\\nline" : "line";
        many += "\"\n";
        CHECK(!wz_flow_parse(many.data(), (int)many.size(), &fl, why, sizeof(why)) && strstr(why, "line 4") && strstr(why, "more text than a page holds"));
        std::string wide = "[[step]]\ntype = \"info\"\ntitle = \"A\"\ntext = \"" + std::string(WZ_LINE + 1, 'x') + "\"\n";
        CHECK(!wz_flow_parse(wide.data(), (int)wide.size(), &fl, why, sizeof(why)) && strstr(why, "more text than a page holds"));
        std::string twelve = "[[step]]\ntype = \"info\"\ntitle = \"A\"\ntext = \"a";
        for (int i = 1; i < WZ_LINES; i++) twelve += "\\nb";
        twelve += "\"\n";
        CHECK(wz_flow_parse(twelve.data(), (int)twelve.size(), &fl, why, sizeof(why)) && fl.n == 1);         // the edge: exactly WZ_LINES lines
        const char *t = "[[step]]\ntype = \"info\"\ntitle = \"Two\\nlines\"\n";
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && strstr(why, "line 3") && strstr(why, "one string of one line"));
        t = "[[step]]\ntype = \"picture\"\ntitle = \"P\"\nsetting = \"System Mode\"\nvalue = \"PAL-60\"\nyes = \"Y\\nes\"\nno = \"N\"\n";
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && strstr(why, "line 6"));
    }
    {   // review nits: a UTF-8 byte order mark is skipped; a second type in a step is an error
        const char *t = "\xEF\xBB\xBF[[step]]\ntype = \"info\"\ntitle = \"B\"\n";
        CHECK(wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && fl.n == 1 && !strcmp(fl.step[0].title, "B"));
        t = "[[step]]\ntype = \"info\"\ntype = \"roms\"\ntitle = \"C\"\n";
        CHECK(!wz_flow_parse(t, (int)strlen(t), &fl, why, sizeof(why)) && strstr(why, "line 3") && strstr(why, "second type"));
    }
    {   // review nit: a flow file of exactly WZ_FLOW_MAX bytes is read; one byte more is refused as longer, not cut
        static std::string file;
        file = "[[step]]\ntype = \"info\"\ntitle = \"Full\"\n";
        file += std::string(WZ_FLOW_MAX - file.size() - 1, '#') + "\n";
        struct L { static int load(char *buf, int cap) { int n = (int)file.size() < cap ? (int)file.size() : cap; memcpy(buf, file.data(), (size_t)n); return n; } };
        CHECK(file.size() == WZ_FLOW_MAX && wz_flow_read(L::load, &fl, why, sizeof(why)) == WZF_FILE && fl.n == 1);
        file += "#";
        CHECK(wz_flow_read(L::load, &fl, why, sizeof(why)) == WZF_BROKEN && strstr(why, "longer than 8192") && fl.n == 0);
        CHECK(wz_flow_read(0, &fl, why, sizeof(why)) == WZF_NONE);
        struct E { static int none(char *, int) { return -1; } static int unreadable(char *, int) { return -2; } };   // second review nit 8
        CHECK(wz_flow_read(E::none, &fl, why, sizeof(why)) == WZF_NONE && !why[0]);
        CHECK(wz_flow_read(E::unreadable, &fl, why, sizeof(why)) == WZF_BROKEN && !strcmp(why, "cannot be read") && fl.n == 0);
        printf("flow file there but unreadable: %s\n", why);
    }
    {   // the picture step reads the value in force of one item of a core's .cfg (case-blind, as the core's reader)
        const char *in = "[Video]\nMode=From the screen\n\n[Core Defaults]\nScale=Fit\nSystem Mode = PAL \n";
        char v[24];
        CHECK(wz_cfg_get(in, (int)strlen(in), "core defaults", "System Mode", v, sizeof(v)) && !strcmp(v, "PAL"));
        CHECK(!wz_cfg_get(in, (int)strlen(in), "Video", "System Mode", v, sizeof(v)));
    }
    Ram *r = new Ram;
    r->putn("/SD/cores/c128.cor", 100);
    r->putn("/SD/cores/c128/roms/1541.rom", 16384);
    r->putn("/SD/cores/new.cor", 100);
    r->putn("/Flash/cores/tiny.cor", 100);                                    // the flash is not a medium of the cores (as cm_scan)
    r->putn("/Usb0/cores/vc20.cor", 100);
    r->dirs.insert("/SD/cores/c128/saves");
    r->dirs.insert("/SD/cores/c128/configs");
    {   // the cores of every medium but the flash
        WzCore c[8];
        int found = 0, n = wz_cores(*r, c, 8, &found);
        CHECK(n == 3 && found == 3);
        char p[CM_PATH];
        wz_core_path(c[0], p, sizeof(p));
        CHECK_STR(p, "/SD/cores/c128.cor");
    }
    {   // S8: a core without its folders gets them, what exists stays
        CHECK(!wz_folder_missing(*r, "/SD/cores/c128.cor"));
        CHECK(wz_folder_missing(*r, "/SD/cores/new.cor"));
        char failed[CM_PATH + 16];
        CHECK(wz_folder_make(*r, "/SD/cores/new.cor", failed, sizeof(failed)) && !failed[0]);
        CHECK(r->dirs.count("/SD/cores/new") && r->dirs.count("/SD/cores/new/roms") && r->dirs.count("/SD/cores/new/saves") && r->dirs.count("/SD/cores/new/configs"));
        CHECK(!wz_folder_missing(*r, "/SD/cores/new.cor"));
        CHECK(r->files.count("/SD/cores/c128/roms/1541.rom"));
    }
    if (argc >= 2) {   // S9 and the picture step's list: the C128's record
        Bytes rec;
        CHECK(slurp(argv[1], &rec));
        r->records["/SD/cores/c128.cor"] = rec;
        char store[48], def[24];
        CHECK(r->core_setting("/SD/cores/c128.cor", "System Mode", "PAL-60", store, sizeof(store), def, sizeof(def)));
        CHECK_STR(store, "C128 Settings");
        CHECK_STR(def, "PAL");
        CHECK(!r->core_setting("/SD/cores/c128.cor", "System Mode", "SECAM", store, sizeof(store), def, sizeof(def)));
        static CmRomList rl;
        const int names0 = r->names;
        CHECK(cm_rom_list(*r, &rl));
        CHECK(rl.n == 3 && rl.found == 3 && r->names == names0 + 3);
        CHECK(cm_rom_list(*r, &rl, true));                          // D15 cost, second review: a read again keeps the names, each .cor is opened for its rows only
        CHECK(rl.n == 3 && r->names == names0 + 3 && !strcmp(rl.core[0].name, "Core"));
        printf("ROM list read twice: %d name reads for %d cores\n", r->names - names0, rl.n);
        const CmRomCore *c = 0;
        for (int i = 0; i < rl.n; i++) if (!strcmp(rl.core[i].file, "c128.cor")) c = &rl.core[i];
        CHECK(c && c->folder && c->have < c->need);
        // every accepted name of the system image, VICE's included (T289), with its role; printed so the run log shows the text the foot gets
        char foot[CM_MISS + 16];
        if (c) cm_miss_text(c->missing, foot, sizeof(foot), 0);
        CHECK(c && strstr(foot, "C128 system ROM image: boot0.rom, c128.rom") != 0);
        if (c) printf("c128 missing: %s\n", foot);
        // T299 S24: the ROM tour's text names the first core that misses a ROM, what it misses and its folder - from this list, not from the TOML
        WzFlow tf;
        CHECK(wz_tour_builtin("roms", &tf) && tf.n >= 3);
        char tx[TOUR_LINES * (TOUR_LINE + 1) + CM_MISS + CM_PATH];
        const int fm = wz_rom_first_missing(rl);
        CHECK(fm >= 0 && !strcmp(rl.core[fm].file, "c128.cor"));
        wz_rom_text(tf.step[1].text, rl, tx, sizeof(tx));
        CHECK(strstr(tx, "Core misses: ") && strstr(tx, "boot0.rom (or another name)") && !strstr(tx, "$rom") && !strstr(tx, "more name"));    // one name per ROM, never cut at random
        printf("T299 S24 ROM tour step 2: %s\n", tx);
        wz_rom_text(tf.step[2].text, rl, tx, sizeof(tx));
        CHECK(strstr(tx, "/SD/cores/c128/roms/") && strstr(tx, "VICE's file names"));
        printf("T299 S24 ROM tour step 3: %s\n", tx);
        // T299 item 5/6: the update flow's ROM page leads with the count from the live list; the first tour step marks a line with cells, says the no-folder line only when one exists
        wz_rom_text("$romcount", rl, tx, sizeof(tx));
        printf("T299 D14 count: %s\n", tx);
        CHECK(strstr(tx, "ROM file") && strstr(tx, "missing") && !strstr(tx, "$rom") && !strstr(tx, "may"));
        wz_rom_text(tf.step[0].text, rl, tx, sizeof(tx));
        printf("T299 S24 ROM tour step 1: %s\n", tx);
        CHECK(!strstr(tx, "$rom") && tx[strlen(tx) - 1] != '\n');
        CHECK(!strcmp(tf.step[0].anchor, "row:$cells"));
        static CmRomList nf;                                       // S14: a line that says "no folder yet" is named only when there is one; its core has no `missing` part to name
        nf = rl;
        nf.core[nf.n - 1].folder = false;
        wz_rom_text(tf.step[0].text, nf, tx, sizeof(tx));
        CHECK(strstr(tx, "\"no folder yet\""));
        for (int i = 0; i < nf.n; i++) nf.core[i].folder = false;
        wz_rom_text(tf.step[1].text, nf, tx, sizeof(tx));
        printf("T299 S14 ROM tour step 2, no core with a folder: %s\n", tx);
        CHECK(strstr(tx, "No core with a folder misses") && strstr(tx, "no folder yet"));
        static CmRomList none;                                      // S25: no core misses a ROM: the step says so, the folder is the core's own
        none.n = 0;
        wz_rom_text(tf.step[1].text, none, tx, sizeof(tx));
        CHECK_STR(tx, "No core misses a ROM file now.");
        wz_rom_text(tf.step[2].text, none, tx, sizeof(tx));
        CHECK(strstr(tx, "the core's roms/ folder"));
    } else {
        printf("SKIP the record part: no record file given\n");
    }
    if (argc >= 3) {   // review S4: the PET misses four ROMs with many names each: every role and its first name are in the foot; other names only while it fits
        Bytes rec;
        CHECK(slurp(argv[2], &rec));
        r->putn("/SD/cores/pet.cor", 100);
        r->dirs.insert("/SD/cores/pet/roms");
        r->records["/SD/cores/pet.cor"] = rec;
        static CmRomList rl;
        CHECK(cm_rom_list(*r, &rl));
        const CmRomCore *c = 0;
        for (int i = 0; i < rl.n; i++) if (!strcmp(rl.core[i].file, "pet.cor")) c = &rl.core[i];
        CHECK(c && c->need - c->have == 4);
        const int budgets[2] = { 158, 186 };                        // about what two foot lines hold at 480p and 720p (hostui.cc wz_foot_chars)
        for (int b = 0; b < 2 && c; b++) {
            char foot[CM_MISS + 16];
            int n = cm_miss_text(c->missing, foot, sizeof(foot), budgets[b]);
            CHECK(n <= budgets[b]);
            CHECK(strstr(foot, "BASIC: basic-4.901465-23-20-21.bin") && strstr(foot, "Editor: edit-4-40-n-60Hz.901499-01.bin") && strstr(foot, "KERNAL: kernal-4.901465-22.bin")
                  && strstr(foot, "Characters: characters.901640-01.bin"));
            CHECK(!strstr(foot, "..."));
            printf("pet missing (%d characters): %s\n", budgets[b], foot);
        }
    }
    delete r;
    printf("test_wizard: %s (%d failed)\n", fails ? "FAIL" : "PASS", fails);
    return fails ? 1 : 0;
}
