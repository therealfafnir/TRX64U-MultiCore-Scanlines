// T271 (S2, S4, S5, S6, S7, S8; D5, D7, D12, D14, D16) and T292 P2 (S3, S4: the .txp made from an application-only firmware file): the app patches in the host core, over a fake file system whose files are the real ones of tests/hostapp/mktxptest.py
// (patches from tools/txp_pack.py, a vendor-style .ue2 and a large .cor made from the bitstreams the patches name). The functions are the board's: the entry's bitstream hash
// (hc_bitsha_file, stored when the entry is added), the registering and the delete of the file browser (host_core_flow_fileops.cc over fileops.cc), the Config overlay
// (host_core_cfgov.cc), the default and the start (host_core.cc, hc_start_sequence with the stubs of legacy_stage), the ESP32 question and its remembered pair
// (host_core_txp.cc). Negative controls (run.sh): the answer yes written to the pair file, an answer no remembering nothing, the delete clearing the default.
//   test_txp_host <dir of mktxptest.py>
#include "host_core.h"
#include "host_core_cfgov.h"
#include "host_core_txp.h"
#include "host_core_flow_fileops.h"
#include "host_core_flow_convert.h"
#include "host_core_flow.h"
#include "host_core_flow_util.h"
#include "host_core_flow_wifi.h"
#include "hostfs.h"
#include "cfw.h"
#include "txp.h"
#include "configlist.h"
#include "keyboard.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <map>
#include <set>
#include <vector>

static int g_fail = 0, g_pass = 0;
#define CHECK(c) do { if (c) { g_pass++; } else { g_fail++; printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

// ---- the fake file system: /Flash, /Usb0, /SD ---------------------------------------------------------------------------------------------------------
struct Vfs : CmFs, FoFs, StartFs {
    std::map<std::string, std::vector<uint8_t>> files;
    std::map<std::string, uint32_t> mtime;
    std::set<std::string> dirs;
    uint32_t clock = 1000;
    std::vector<std::pair<std::string, std::vector<uint8_t>>> open_w;       // handles: the file being written
    int lists = 0;

    void put(const std::string &p, const std::vector<uint8_t> &b) { files[p] = b; mtime[p] = ++clock; }
    bool put_file(const std::string &p, const std::string &real)
    {
        FILE *f = fopen(real.c_str(), "rb");
        if (!f) return false;
        std::vector<uint8_t> b;
        uint8_t buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), f)) > 0) b.insert(b.end(), buf, buf + n);
        fclose(f);
        put(p, b);
        return true;
    }
    static std::string parent(const std::string &p) { size_t s = p.rfind('/'); return s == 0 ? "/" : p.substr(0, s); }
    bool is_dir(const std::string &p) const { return p == "/" || dirs.count(p); }

    // StartFs
    bool stat(const char *path, FileStat *st) override
    {
        auto it = files.find(path);
        if (it == files.end()) return false;
        st->size = (uint32_t)it->second.size();
        st->mtime = mtime[path];
        return true;
    }
    struct Src : CorSource {
        const std::vector<uint8_t> *b;
        uint32_t size() override { return (uint32_t)b->size(); }
        bool read(uint32_t off, void *buf, uint32_t len) override
        {
            if ((uint64_t)off + len > b->size()) return false;
            memcpy(buf, b->data() + off, len);
            return true;
        }
    };
    CorSource *open(const char *path) override
    {
        auto it = files.find(path);
        if (it == files.end()) return 0;
        Src *s = new Src;
        s->b = &it->second;
        return s;
    }
    int list(const char *) override { return 0; }
    // CmFs
    int list(const char *dir, CmEntry *out, int max) override
    {
        lists++;
        if (!is_dir(dir)) return -1;
        int n = 0;
        std::string d = std::string(dir) + "/";
        for (const auto &f : files) {
            if (f.first.compare(0, d.size(), d) == 0 && f.first.find('/', d.size()) == std::string::npos && n < max) {
                snprintf(out[n].name, sizeof(out[n].name), "%s", f.first.c_str() + d.size());
                out[n].dir = false;
                out[n].size = f.second.size();
                n++;
            }
        }
        return n;
    }
    bool core_name(const char *, char *, int) override { return false; }
    // FoFs
    bool stat(const char *p, FoStat *st) override
    {
        if (is_dir(p)) { st->dir = true; st->size = 0; return true; }
        auto it = files.find(p);
        if (it == files.end()) return false;
        st->dir = false;
        st->size = it->second.size();
        return true;
    }
    int dir_entries(const char *) override { return 0; }
    bool free_bytes(const char *, uint64_t *b) override { *b = 1 << 28; return true; }
    bool same_volume(const char *a, const char *b) override { return strncmp(a, b, strchr(a + 1, '/') - a) == 0; }
    void *open_read(const char *p) override
    {
        if (!files.count(p)) return 0;
        open_w.push_back({ std::string("r:") + p, std::vector<uint8_t>() });
        return (void *)(uintptr_t)open_w.size();
    }
    void *open_write(const char *p) override
    {
        if (!is_dir(parent(p))) return 0;
        open_w.push_back({ std::string("w:") + p, std::vector<uint8_t>() });
        return (void *)(uintptr_t)open_w.size();
    }
    std::map<void *, uint32_t> pos;
    int read(void *h, void *buf, uint32_t n) override
    {
        auto &o = open_w[(uintptr_t)h - 1];
        const auto &b = files[o.first.substr(2)];
        uint32_t &p = pos[h];
        if (p >= b.size()) return 0;
        uint32_t k = n < b.size() - p ? n : (uint32_t)(b.size() - p);
        memcpy(buf, b.data() + p, k);
        p += k;
        return (int)k;
    }
    bool write(void *h, const void *buf, uint32_t n) override
    {
        auto &o = open_w[(uintptr_t)h - 1];
        o.second.insert(o.second.end(), (const uint8_t *)buf, (const uint8_t *)buf + n);
        return true;
    }
    bool close(void *h) override
    {
        auto &o = open_w[(uintptr_t)h - 1];
        pos.erase(h);
        if (o.first[0] == 'w') put(o.first.substr(2), o.second);
        return true;
    }
    bool remove(const char *p) override { mtime.erase(p); return files.erase(p) == 1; }
    bool rename(const char *a, const char *b) override { if (!files.count(a) || files.count(b)) return false; files[b] = files[a]; mtime[b] = mtime[a]; files.erase(a); return true; }
    bool make_dir(const char *p) override { if (!is_dir(parent(p))) return false; dirs.insert(p); return true; }
};
static Vfs vfs;

// the board's file functions of hostfs.h, over the fake
FoFs *hostfs_fo(void) { return &vfs; }
bool hostfs_stat(const char *path, uint32_t *size, uint32_t *mtime)
{
    FileStat st;
    if (!vfs.stat(path, &st)) return false;
    *size = st.size;
    *mtime = st.mtime;
    return true;
}
FileSource::FileSource(const char *path) : file(0), sz(0)
{
    FileStat st;
    if (vfs.stat(path, &st)) { file = (void *)&vfs.files[path]; sz = st.size; }
}
FileSource::~FileSource() { }
bool FileSource::read(uint32_t off, void *buf, uint32_t len)
{
    const auto *b = (const std::vector<uint8_t> *)file;
    if (!b || (uint64_t)off + len > b->size()) return false;
    memcpy(buf, b->data() + off, len);
    return true;
}
void ui_size_text(char *out, int cap, uint64_t n) { snprintf(out, (size_t)cap, "%llu B", (unsigned long long)n); }
void cm_delete(FoFs &, const CmReport &, CmDelete *) { }

// ---- the platform: boot.cfg in memory, the ESP32 and the pair file --------------------------------------------------------------------------------------
static std::string g_cfgtext;
static int g_cfg_saves;
static int p_load(char *, int) { return -1; }
static bool p_save(const char *t, int n) { g_cfgtext.assign(t, n); g_cfg_saves++; return true; }
static void p_changed(void) { }
static std::vector<std::string> g_logs;
static void p_log(const char *l) { g_logs.push_back(l); }
static uint32_t p_now(void) { return 0; }
static int g_startfile_calls;
static bool p_startfile(const char *, const char *, int) { g_startfile_calls++; return true; }

static bool g_esp_known = true;
static uint16_t g_esp_major = 1, g_esp_minor = 14;
static bool t_esp(uint16_t *a, uint16_t *b) { *a = g_esp_major; *b = g_esp_minor; return g_esp_known; }
static std::string g_ackfile;
static bool g_ack_exists;
static int g_ack_saves;
static int t_ack_load(char *buf, int cap)
{
    if (!g_ack_exists) return -1;
    int n = (int)g_ackfile.size() < cap ? (int)g_ackfile.size() : cap;
    memcpy(buf, g_ackfile.data(), (size_t)n);
    return n;
}
static bool t_ack_save(const char *t, int n) { g_ackfile.assign(t, n); g_ack_exists = true; g_ack_saves++; return true; }
static const HcTxpIo txp_io = { t_esp, t_ack_load, t_ack_save };

// ---- the file browser's environment: notes are recorded -------------------------------------------------------------------------------------------------
static std::string g_note;
static int g_note_tone;
static std::string g_ask;
static int g_marks;
static void f_note(void *, const char *t, int tone) { g_note = t; g_note_tone = tone; }
static uint32_t f_now(void *) { return 0; }
static void f_log(void *, const char *) { }
static bool f_scope_begin(void *, const char *, const char *, bool) { return true; }
static void f_scope_end(void *, bool) { }
static void f_progress(void *, int, const char *, const char *) { }
static void f_busy(void *, const char *) { }
static void f_nop(void *) { }
static int g_pick_ends;
static void f_pick_end(void *) { g_pick_ends++; }
static void f_mark(void *, int) { g_marks++; }
static void f_after_add(void *, int, const char *path) { hc_lazy_mark(hc_in_menu(path)); }       // the screen reads the added entry
static void f_ask(void *, const char *t) { g_ask = t ? t : ""; }
static int f_getch_nowait(void *) { return -1; }

static HcFlowEnv g_base;
static uint8_t g_buf[65536];
static HcFoEnv g_fo;

static std::string dir;
static std::vector<std::string> bits;

// what host_core_flow.cc gives the flows (the page builders, the log line, the name of a path): the same words, none of its other flows
void hp_page(HcPage *pg, int border, const char *title)
{
    memset(pg, 0, sizeof(*pg));
    pg->border = (uint8_t)border;
    snprintf(pg->title, sizeof(pg->title), "%s", title);
    pg->bar = -1;
}
void hp_line(HcPage *pg, int i, int tone, const char *text)
{
    snprintf(pg->line[i], sizeof(pg->line[i]), "%s", text);
    pg->lcol[i] = (uint8_t)tone;
}
// the stepping of a job and the page helpers, as host_core_flow.cc has them: the patch job (host_core_flow_patch.cc) runs here with a key list and a screen that only remembers its last page
static HcJob *g_cur_job;
HcJob *hc_job_current(void) { return g_cur_job; }
void HcJob::note_page(const HcPage &p) { page = p; pages++; }
int HcJob::poll_key()
{
    if (!in_used_ && in_.key >= 0) { in_used_ = true; return in_.key; }
    return env.getch(env.ctx);
}
int HcJob::poll_key_nowait()
{
    if (!in_used_ && in_.key >= 0) { in_used_ = true; return in_.key; }
    return env.getch_nowait(env.ctx);
}
bool HcJob::step(const HcJobIn &in)
{
    if (state == HCJ_DONE) return true;
    in_ = in;
    if (pc == 0) in_.key = -1;
    in_used_ = false;
    HcJob *prev = g_cur_job;
    g_cur_job = this;
    bool d = run();
    g_cur_job = prev;
    return d;
}
namespace hcf {
void flog(const HcFlowEnv &, const char *, ...) { }
const char *base_of(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
void hook(const HcFlowEnv &, int, uint64_t, uint64_t) { }
void draw(const HcFlowEnv &e, const HcPage &pg, bool) { if (HcJob *j = hc_job_current()) j->note_page(pg); }
void idle(const HcFlowEnv &) { }
void sleep_ms(const HcFlowEnv &, int) { }
bool abort_key(const HcFlowEnv &) { return false; }
}

static std::string str(const char *s) { return s ? s : ""; }

static void settle(void)
{
    HcLazy u;
    for (int i = 0; i < 200 && hc_lazy_step(true, -1, &u); i++) {
        if (u.unit == HCL_ICON) {
            hc_lazy_icon_done(u.index);                          // the screen loads the picture, then says so
        }
    }
}

// The patch job (P on an application-only firmware file) driven with a list of keys, one per step; returns the pages it drew (the last one on top)
// the file on the card as the job reads it back: with g_job_bad_readback its first byte reads wrong (a card that does not return what it was given)
static bool g_job_bad_readback = false;
struct BadRead : CorSource {
    CorSource *in;
    explicit BadRead(CorSource *s) : in(s) { }
    ~BadRead() { delete in; }
    uint32_t size() override { return in->size(); }
    bool read(uint32_t off, void *buf, uint32_t len) override
    {
        bool r = in->read(off, buf, len);
        if (r && off == 0 && len) ((uint8_t *)buf)[0] ^= 0xFF;
        return r;
    }
};
static CorSource *job_open(void *, const char *path)
{
    CorSource *s = vfs.open(path);
    return s && g_job_bad_readback && !strncmp(path, "/SD/patches/", 12) ? new BadRead(s) : s;
}
static std::string job_run(const char *path, const std::vector<int> &keys, bool *ok, std::vector<std::string> *pages = 0)
{
    HcFlowEnv e;
    memset(&e, 0, sizeof(e));
    e.note = f_note;
    e.open = job_open;
    e.getch = e.getch_nowait = [](void *) { return -1; };
    HcJob *j = hc_patch_job(e, path);
    HcJobIn in;
    in.key = -1;
    bool done = j->step(in);
    std::string last = j->page.title;
    for (size_t i = 0; i < keys.size() && !done; i++) {
        if (pages) pages->push_back(std::string(j->page.title) + "|" + j->page.line[0] + "|" + j->page.line[1] + "|" + j->page.line[3] + "|" + j->page.hint);
        in.key = keys[i];
        done = j->step(in);
    }
    last = std::string(j->page.title) + "|" + j->page.line[0] + "|" + j->page.line[1] + "|" + j->page.line[2] + "|" + j->page.line[3] + "|" + j->page.line[7] + "|" + j->page.msg + "|" + j->page.hint;
    if (pages) pages->push_back(last);
    *ok = done && j->ok;
    delete j;
    return last;
}
static std::vector<int> patch_keys(int down)
{
    std::vector<int> k;
    for (int i = 0; i < down; i++) k.push_back(KEY_DOWN);
    k.push_back(KEY_RETURN);                                                               // the core; the form opens on the first field to fill: author
    k.push_back(KEY_RETURN);                                                               // edit author
    for (const char *c = "jusii"; *c; c++) k.push_back(*c);
    k.push_back(KEY_RETURN);                                                               // taken; the form moves to base product
    k.push_back(KEY_RETURN);                                                               // edit base product (the test's firmware names none)
    for (const char *c = "Cmd"; *c; c++) k.push_back(*c);
    k.push_back(KEY_RETURN);
    k.push_back(KEY_RETURN);                                                               // edit base version
    for (const char *c = "1.2.1"; *c; c++) k.push_back(*c);
    k.push_back(KEY_RETURN);
    k.push_back(KEY_RETURN);                                                               // edit ESP32 version
    for (const char *c = "1.14"; *c; c++) k.push_back(*c);
    k.push_back(KEY_RETURN);                                                               // the form is on "Write patch"
    k.push_back(KEY_RETURN);                                                               // writes
    return k;
}

static void put_real(const char *vpath, const char *real) { CHECK(vfs.put_file(vpath, dir + "/" + real)); }

static int entry_of(const char *path) { return hc_in_menu(path); }

// The boot.cfg line of an entry, as the flow stores it when the person adds the firmware (hc_fo_add_full: the bitstream's SHA-256 goes into the entry)
static void add_fw(const char *path, const char *name)
{
    FileStat st;
    CHECK(vfs.stat(path, &st));
    CHECK(hc_fo_add_full(g_fo, path, name, st.size));
}

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    if (argc < 2) { fprintf(stderr, "usage: test_txp_host DIR\n"); return 2; }
    dir = argv[1];
    {
        FILE *f = fopen((dir + "/bits.txt").c_str(), "r");
        char l[100];
        while (f && fgets(l, sizeof(l), f)) { l[strcspn(l, "\n")] = 0; bits.push_back(l); }
        if (f) fclose(f);
    }
    CHECK(bits.size() == 3);
    memset(&g_base, 0, sizeof(g_base));
    g_base.note = f_note;
    g_base.now = f_now;
    g_base.log = f_log;
    g_base.getch_nowait = f_getch_nowait;
    memset(&g_fo, 0, sizeof(g_fo));
    g_fo.base = &g_base;
    g_fo.buf = g_buf;
    g_fo.buf_size = sizeof(g_buf);
    g_fo.scope_begin = f_scope_begin;
    g_fo.scope_end = f_scope_end;
    g_fo.progress = f_progress;
    g_fo.busy = f_busy;
    g_fo.pick_end = f_pick_end;
    g_fo.mark = f_mark;
    g_fo.after_add = f_after_add;
    g_fo.reload = f_nop;
    g_fo.ask = f_ask;

    static const HcPlatform plat = { p_load, p_save, p_changed, &vfs, p_log, p_now, p_startfile };
    hc_init(&plat);
    hc_txp_install(&txp_io);
    hc_cfgov_io(&vfs, &vfs);
    hc_cfg_reset("default=0\n");
    vfs.dirs = { "/Flash", "/Usb0", "/Usb0/fw", "/Usb0/inbox", "/SD", "/SD/patches" };
    put_real("/Usb0/fw/fw121.ue2", "fw121.ue2");
    put_real("/Usb0/fw/fw130.ue2", "fw130.ue2");
    put_real("/Usb0/fw/large121.cor", "large121.cor");
    put_real("/Usb0/inbox/prkl-1.2.1s2p30.ue2", "prkl-1.2.1s2p30.ue2");
    for (const char *n : { "good.txp", "good_p12.txp", "fits130.txp", "nofit.txp", "bad_app_sha.txp", "bad_magic.txp", "esp130.txp", "esp09.txp" }) {
        put_real((std::string("/Usb0/inbox/") + n).c_str(), n);
    }

    // D7: the entry's bitstream is the SHA-256 of the whole .bit the host picks for this FPGA, from the file as it lies in the .ue2 and from a large .cor's manifest
    char sha[65];
    CHECK(hc_bitsha_file("/Usb0/fw/fw121.ue2", sha) && bits[0] == sha);
    CHECK(hc_bitsha_file("/Usb0/fw/fw130.ue2", sha) && bits[2] == sha);
    CHECK(hc_bitsha_file("/Usb0/fw/large121.cor", sha) && bits[0] == sha);
    CHECK(!hc_bitsha_file("/Usb0/fw/missing.ue2", sha));

    // the firmware goes into the menu: the SHA-256 of its bitstream is stored with the entry (the same text a later start reads), and the entry reads as unchanged
    g_cfg_saves = 0;
    add_fw("/Usb0/fw/fw121.ue2", "C64 Ultimate 1.2.1");
    add_fw("/Usb0/fw/fw130.ue2", "C64 Ultimate 1.3.0");
    FileStat lst;
    CHECK(vfs.stat("/Usb0/fw/large121.cor", &lst) && hc_fo_add_full(g_fo, "/Usb0/fw/large121.cor", "Converted 1.2.1", lst.size));
    CHECK(hc_cfg().n == 3 && g_cfgtext.find("|" + bits[0] + "|") != std::string::npos && g_cfgtext.find("|" + bits[2] + "|") != std::string::npos);
    settle();
    CHECK(hc_est(0) == ES_OK && hc_est(1) == ES_OK && hc_est(2) == ES_OK);
    CHECK(bits[0] == hc_ebitsha(0) && bits[2] == hc_ebitsha(1) && bits[0] == hc_ebitsha(2));
    CHECK(hc_efull(0) && hc_efull(1) && hc_efull(2));

    // an entry of before the patches has size and mtime but no hash: the quiet pass reads the bitstream once (the entry shows no patch until then)
    {
        BootEntry old = hc_cfg().e[1];
        hc_entry_add("Old 1.3.0", old.path, "", old.size, old.mtime, 0);
    }
    hc_lazy_mark(1);
    { HcLazy u; for (int i = 0; i < 100 && hc_lazy_step(false, -1, &u); i++) { if (u.unit == HCL_ICON) hc_lazy_icon_done(u.index); } }
    CHECK(hc_est(1) == ES_OK && hc_ebitsha(1)[0] == 0);
    g_cfg_saves = 0;
    { HcLazy u; bool mig = false; for (int i = 0; i < 20 && hc_lazy_step(true, -1, &u); i++) { mig |= u.unit == HCL_MIGRATE; if (u.unit == HCL_ICON) hc_lazy_icon_done(u.index); } CHECK(mig); }
    CHECK(bits[2] == hc_ebitsha(1) && g_cfg_saves >= 1 && g_cfgtext.find(bits[2]) != std::string::npos);
    hc_entry_rename(1, "C64 Ultimate 1.3.0");

    // S2: the registry is /SD/patches; the Config menu of a core offers the patches whose `bits` has its bitstream's hash, of no other core
    CHECK(hc_txp_has_sd() && hc_txp_n() == 0 && hc_entry_patch_count(0) == 0 && !hc_ecfg_ok(0) && hc_ecfg_ok(2));
    CHECK(hc_cfgov_count("/Usb0/fw/fw121.ue2") == 0);
    // P on a .txp: the copy lands in /SD/patches (read back), the note names the cores that offer it
    hc_fo_register_txp(g_fo, "/Usb0/inbox/good.txp");
    CHECK(vfs.files.count("/SD/patches/good.txp") && vfs.files["/SD/patches/good.txp"] == vfs.files["/Usb0/inbox/good.txp"]);
    CHECK(g_note == "Registered: prkl 1.2.1s2p19. It is offered by: C64 Ultimate 1.2.1, Converted 1.2.1." && g_note_tone == HCT_OK);
    CHECK(g_pick_ends == 0);                                                                   // the browser is not in a target pick: it stays where it is
    CHECK(hc_txp_n() == 1 && hc_entry_patch_count(0) == 1 && hc_entry_patch_count(1) == 0 && hc_entry_patch_count(2) == 1 && hc_ecfg_ok(0) && !hc_ecfg_ok(1));
    hc_fo_register_txp(g_fo, "/Usb0/inbox/good_p12.txp");
    CHECK(hc_txp_n() == 2 && hc_entry_patch_count(0) == 2);
    // no core of the menu has its bitstream: registered anyway, the note names the firmware it needs (base)
    hc_fo_register_txp(g_fo, "/Usb0/inbox/nofit.txp");
    CHECK(vfs.files.count("/SD/patches/nofit.txp") && hc_txp_n() == 3 && g_note == "Registered: prkl 1.3.2s1p01. Needs C64 Ultimate 1.3.2." && g_note_tone == HCT_WARN);
    CHECK(hc_entry_patch_count(0) == 2 && hc_entry_patch_count(1) == 0);                     // a core offers a patch that fits it and no other
    // a firmware that arrives later and fits shows it (D12)
    hc_fo_register_txp(g_fo, "/Usb0/inbox/fits130.txp");
    CHECK(hc_txp_n() == 4 && hc_entry_patch_count(1) == 1 && g_note == "Registered: prkl 1.3.0s1p01. It is offered by: C64 Ultimate 1.3.0.");
    // a file that is damaged or no patch is refused with its reason, nothing is copied
    hc_fo_register_txp(g_fo, "/Usb0/inbox/bad_app_sha.txp");
    CHECK(!vfs.files.count("/SD/patches/bad_app_sha.txp") && g_note == "Cannot register: the patch file is damaged. Copy it again." && g_note_tone == HCT_BAD);
    hc_fo_register_txp(g_fo, "/Usb0/inbox/bad_magic.txp");
    CHECK(!vfs.files.count("/SD/patches/bad_magic.txp") && g_note == "Cannot register: not an app patch (.txp).");
    // D14: a file name that is registered asks Replace? Y/N; N changes nothing, Y replaces
    vfs.put("/Usb0/inbox/good.txp", vfs.files["/Usb0/inbox/esp130.txp"]);                     // another patch under the same file name
    auto before = vfs.files["/SD/patches/good.txp"];
    g_ask.clear();
    hc_fo_register_txp(g_fo, "/Usb0/inbox/good.txp");
    CHECK(hc_fo_replace_pending() && g_ask == "prkl 1.2.1s2p19 is already registered. Replace? Y/N" && vfs.files["/SD/patches/good.txp"] == before);
    hc_fo_replace_drop();
    CHECK(!hc_fo_replace_pending() && vfs.files["/SD/patches/good.txp"] == before);
    hc_fo_register_txp(g_fo, "/Usb0/inbox/good.txp");
    hc_fo_replace_drop();                                                                     // the screen's order: the question is dropped, then the answer runs
    hc_fo_replace_run(g_fo);
    CHECK(vfs.files["/SD/patches/good.txp"] != before && g_note.find("Registered: prkl 1.2.1s2p30.") == 0);
    CHECK(hc_resolve(HCX_BROWSE_ASK_REG, 'y') == HCA_BROWSE_REPLACE && hc_resolve(HCX_BROWSE_ASK_REG, 'Y') == HCA_BROWSE_REPLACE && hc_resolve(HCX_BROWSE_ASK_REG, 'n') == HCA_BROWSE_REPLACE_CANCEL);
    vfs.put("/SD/patches/good.txp", before);                                                  // back to the first one
    vfs.put("/Usb0/inbox/good.txp", before);
    hc_cfgov_forget();
    // a file name longer than the default config's name allows
    vfs.put("/Usb0/inbox/Prkl_1.2.1s2p19_with_a_name_that_is_far_too_long.txp", before);
    hc_fo_register_txp(g_fo, "/Usb0/inbox/Prkl_1.2.1s2p19_with_a_name_that_is_far_too_long.txp");
    CHECK(g_note.find("Cannot register: name over 31 characters") == 0 && hc_txp_n() == 4);
    // a name that cannot be the default config "@<file>" (non-ASCII, or a character FAT config names refuse) is refused with a message, not registered
    for (const char *bad : { "p\xc3\xa4tch.txp", "a*b.txp" }) {
        std::string src = std::string("/Usb0/inbox/") + bad;
        vfs.put(src, before);
        hc_fo_register_txp(g_fo, src.c_str());
        CHECK(g_note.find("Cannot register: plain ASCII") == 0 && !vfs.files.count(std::string("/SD/patches/") + bad) && hc_txp_n() == 4);
    }
    // no SD card: it says so and registers nothing
    vfs.dirs.erase("/SD/patches");
    vfs.dirs.erase("/SD");
    auto saved = vfs.files;
    for (auto it = vfs.files.begin(); it != vfs.files.end();) { if (it->first.compare(0, 4, "/SD/") == 0) it = vfs.files.erase(it); else ++it; }
    hc_cfgov_forget();
    hc_fo_register_txp(g_fo, "/Usb0/inbox/esp09.txp");
    CHECK(!hc_txp_has_sd() && g_note == "Cannot register: no SD card. The patches are kept on it." && g_note_tone == HCT_BAD && !vfs.files.count("/SD/patches/esp09.txp"));
    CHECK(hc_txp_n() == 0 && hc_entry_patch_count(0) == 0);                                   // no card: nothing is offered
    vfs.dirs.insert("/SD");
    vfs.dirs.insert("/SD/patches");
    vfs.files = saved;
    hc_cfgov_forget();
    CHECK(hc_txp_n() == 4);

    // T292 P2 (#292) S3, S4: P on a firmware file. With a bitstream it stays a full firmware (the .cor path); an application only is a patch: the person picks the core of the
    // menu, the .txp takes that core's bitstream, and the host then offers the written file for that core and no other
    {
        static CfwInfo ci;
        CorSource *fs = vfs.open("/Usb0/fw/fw121.ue2");
        CHECK(fs && cfw_probe(*fs, CFW_IDCODE_XC7A50T, ci) == CFW_OK && cfw_probe_app_only(*fs, ci) == CFW_ERR_HAS_BIT);          // S3: a bitstream: not a patch
        delete fs;
        CorSource *as = vfs.open("/Usb0/inbox/prkl-1.2.1s2p30.ue2");
        CHECK(as && cfw_probe(*as, CFW_IDCODE_XC7A50T, ci) == CFW_ERR_NO_BIT && cfw_probe_app_only(*as, ci) == CFW_OK);          // S4: no bitstream, an application record
        CHECK(ci.app_load == 0x30000 && ci.app_entry == 0x30000 && ci.app_len > 0x10000 && ci.app_data == ci.app_off + 12);
        int cores[16];
        int nc = hc_patch_cores(cores, 16);
        CHECK(nc == 2 && cores[0] == 0 && cores[1] == 1);                                                                      // the two .ue2 entries; the large core is ours, not a vendor's
        TxpBit tb;
        char prod[TXP_TEXT], ver[TXP_TEXT];
        const char *why = "";
        CHECK(hc_patch_base(cores[0], &tb, prod, sizeof(prod), ver, sizeof(ver), &why) && bits[0] == tb.sha && tb.idcode == 0x0362C093u);
        char nm[TXP_TEXT], vr[TXP_TEXT], fn[48];
        hc_patch_name_version("/Usb0/inbox/prkl-1.2.1s2p30.ue2", nm, sizeof(nm), vr, sizeof(vr));
        hc_patch_file_name("/Usb0/inbox/prkl-1.2.1s2p30.ue2", fn, sizeof(fn));
        CHECK(!strcmp(nm, "prkl") && !strcmp(vr, "1.2.1s2p30") && !strcmp(fn, "prkl-1.2.1s2p30.txp"));
        TxpInfo mk;
        memset(&mk, 0, sizeof(mk));
        snprintf(mk.name, sizeof(mk.name), "%s", nm);
        snprintf(mk.version, sizeof(mk.version), "%s", vr);
        snprintf(mk.base_product, sizeof(mk.base_product), "C64 Ultimate");
        snprintf(mk.base_version, sizeof(mk.base_version), "1.2.1");
        snprintf(mk.esp_version, sizeof(mk.esp_version), "1.14");
        mk.nbits = 1;
        mk.bits[0] = tb;
        const std::string dst = std::string("/SD/patches/") + fn;
        CHECK(txp_write(vfs, *as, ci.app_data, ci.app_len, mk, dst.c_str()) == TXW_ERR_FIELD && !vfs.files.count(dst) && !vfs.files.count(dst + ".part"));   // no author: nothing written
        snprintf(mk.author, sizeof(mk.author), "jusii");
        CHECK(txp_write(vfs, *as, ci.app_data, ci.app_len, mk, dst.c_str()) == TXW_OK && vfs.files.count(dst) && !vfs.files.count(dst + ".part"));
        // read back as the host reads every patch: header, manifest, the application's hash, the bitstream it names, and the application is the file's own
        static TxpInfo back;
        CorSource *ws = vfs.open(dst.c_str());
        CHECK(ws && txp_probe(*ws, back) == TXP_OK && txp_verify_app(*ws, back) == TXP_OK);
        CHECK(!strcmp(back.name, "prkl") && !strcmp(back.version, "1.2.1s2p30") && !strcmp(back.author, "jusii") && !strcmp(back.base_product, "C64 Ultimate") &&
              !strcmp(back.base_version, "1.2.1") && !strcmp(back.esp_version, "1.14") && !strcmp(back.esp_tested, "1.14"));
        CHECK(back.nbits == 1 && back.bits[0].idcode == 0x0362C093u && !strcmp(back.bits[0].sha, bits[0].c_str()) && back.app_size == ci.app_len);
        std::vector<uint8_t> a1(ci.app_len), a2(ci.app_len);
        CHECK(ws && ws->read(back.app_off, a2.data(), ci.app_len) && as->read(ci.app_data, a1.data(), ci.app_len) && a1 == a2);
        delete ws;
        // the writer's hex is lower case in every digit (the board's printf writes %x in capitals; txp_pack.py check refuses them): the manifest of the file holds no capital A-F digit in a hex value
        {
            const std::vector<uint8_t> &fb = vfs.files[dst];
            std::string txt(fb.begin(), fb.end());
            const size_t ip = txt.find("\"idcode\":\"");
            CHECK(ip != std::string::npos && txt.compare(ip + 10, 8, "0362c093") == 0);
            size_t mend = txt.find("\"esp_tested\"");
            bool caps = false;
            for (size_t k = 0, q = 0; k < mend && (q = txt.find(":\"", k)) != std::string::npos && q < mend; k = q + 2) {
                size_t e = txt.find('"', q + 2);
                if (e != std::string::npos && (e - q - 2 == 8 || e - q - 2 == 64)) {
                    for (size_t c = q + 2; c < e; c++) caps = caps || (txt[c] >= 'A' && txt[c] <= 'F');
                }
            }
            CHECK(!caps);
            // and the reader takes a manifest another tool wrote in capitals, keeping the digits it hands on in lower case
            std::vector<uint8_t> up = fb;
            for (size_t k = 0, q = 0; k < mend && (q = txt.find(":\"", k)) != std::string::npos && q < mend; k = q + 2) {
                size_t e = txt.find('"', q + 2);
                if (e != std::string::npos && (e - q - 2 == 8 || e - q - 2 == 64)) {
                    for (size_t c = q + 2; c < e; c++) if (up[c] >= 'a' && up[c] <= 'f') up[c] = (uint8_t)(up[c] - 32);
                }
            }
            vfs.files["/SD/patches/upper.txp"] = up;
            CorSource *us = vfs.open("/SD/patches/upper.txp");
            static TxpInfo ub;
            CHECK(us && txp_probe(*us, ub) == TXP_OK && ub.nbits == 1 && ub.bits[0].idcode == 0x0362C093u && !strcmp(ub.bits[0].sha, bits[0].c_str()) && txp_fits(ub, bits[0].c_str()));
            delete us;
            vfs.files.erase("/SD/patches/upper.txp");
        }
        delete as;
        // the host offers it for the core it was made for (the T271 path): entry 0 (that bitstream) and the large core that has it, not entry 1 (its own patch count stays 1)
        hc_txp_forget();
        int before_n = hc_txp_n();
        int r = hc_txp_find(fn);
        CHECK(r >= 0 && txp_fits(hc_txp(r).ti, hc_ebitsha(0)) && txp_fits(hc_txp(r).ti, hc_ebitsha(2)) && !txp_fits(hc_txp(r).ti, hc_ebitsha(1)));
        CHECK(hc_entry_patch_count(0) == 3 && hc_entry_patch_count(1) == 1 && hc_entry_patch_count(2) == 3 && before_n == 5);
        HcPatchRow rows[HC_TXP_ROWS];
        int nrows = hc_entry_patches(0, rows, HC_TXP_ROWS), seen = 0;
        for (int i = 0; i < nrows; i++) seen += !rows[i].grey && !strcmp(hc_txp(rows[i].reg).file, fn);
        CHECK(seen == 1);
        // an existing file of that name is replaced only by a complete, checked one
        CorSource *bs = vfs.open("/Usb0/inbox/prkl-1.2.1s2p30.ue2");
        snprintf(mk.version, sizeof(mk.version), "1.2.1s2p31");
        auto old = vfs.files[dst];
        CHECK(txp_write(vfs, *bs, ci.app_data, ci.app_len, mk, dst.c_str()) == TXW_OK && vfs.files[dst] != old && !vfs.files.count(dst + ".part"));
        // the source reads differently the second time (the hash of the manifest is taken in the first read, the copy is the second): the new file is not made, the old one stays
        struct Flip : CorSource {
            CorSource &in;
            uint32_t at;
            int seen = 0;
            Flip(CorSource &s, uint32_t a) : in(s), at(a) { }
            uint32_t size() override { return in.size(); }
            bool read(uint32_t off, void *buf, uint32_t len) override
            {
                bool r = in.read(off, buf, len);
                if (r && off <= at && at < off + len && ++seen == 2) ((uint8_t *)buf)[at - off] ^= 1;
                return r;
            }
        };
        const std::vector<uint8_t> kept = vfs.files[dst];
        CorSource *cs = vfs.open("/Usb0/inbox/prkl-1.2.1s2p30.ue2");
        Flip fl(*cs, ci.app_data + 1000);
        snprintf(mk.version, sizeof(mk.version), "1.2.1s2p32");
        CHECK(txp_write(vfs, fl, ci.app_data, ci.app_len, mk, dst.c_str()) == TXW_ERR_VERIFY && vfs.files[dst] == kept && !vfs.files.count(dst + ".part") && !vfs.files.count(dst + ".old"));
        delete cs;
        delete bs;
        vfs.files.erase(dst);                                                                  // leave the registry as the later checks expect it
        hc_txp_forget();
        CHECK(hc_txp_n() == 4);
    }

    // D5, D12, D14: the Config overlay of the core lists its patches by name and version, with the badge "Patch"; no safe-graphics row for a foreign firmware; no delete on a patch row
    CHECK(hc_cfgov_open("/Usb0/fw/fw121.ue2", "C64 Ultimate 1.2.1", entry_of("/Usb0/fw/fw121.ue2")));
    HcWifiPick pk;
    hc_cfgov_pick(&pk);
    CHECK(pk.n == 4 && !strcmp(pk.item[0].a, "Start with its settings") && !strcmp(pk.item[1].a, "prkl 1.2.1s2p19") && !strcmp(pk.item[2].a, "prkl 1.2.1s2p12"));          // in the order of their file names
    CHECK(!strcmp(pk.item[3].a, "Start with default settings") && !pk.item[3].patch);       // T304 D4: a firmware file is a stock firmware: its last row
    CHECK(pk.item[1].patch == 1 && !strcmp(pk.item[1].b, "Patch") && pk.item[2].patch == 1 && !strcmp(pk.sub, "2 patches") && !pk.item[1].c[0] && !pk.item[2].c[0]);
    CHECK(!hc_cfgov_on_safe() && hc_cfgov().fw);
    hc_cfgov_move(+1);
    CHECK(hc_cfgov_on_patch() && !hc_cfgov_patch_grey() && !strcmp(hc_cfgov_cur_name(), "@good.txp"));
    CHECK(hc_cfgov_delete() == 0 && vfs.files.count("/SD/patches/good.txp"));            // D12: no delete on a patch row
    CHECK(!hc_cfgov_rename("x"));
    hc_cfgov_move(+1);
    hc_cfgov_move(+1);
    CHECK(hc_cfgov().cur == 3 && hc_cfgov_on_defaults() && !hc_cfgov_on_safe() && !hc_cfgov_on_patch());   // no safe row after the last patch: T304's defaults row (D4)
    hc_cfgov_move(+1);
    CHECK(hc_cfgov().cur == 3);                                                               // ... is the last row
    hc_cfgov_move(-1);
    hc_cfgov_move(-1);
    CHECK(strstr(hc_foot(HCF_CFG_PATCH), "auto") && !strstr(hc_foot(HCF_CFG_PATCH), "rename") && !strstr(hc_foot(HCF_CFG_PATCH), "delete"));

    // S4: the patch as the default: the Config row sets "@<file>" in the entry (the seventh field of boot.cfg), "auto" shows on it; D again clears it
    g_cfg_saves = 0;
    CHECK(hc_cfgov_default() && !strcmp(hc_cfg().e[0].defcfg, "@good.txp") && g_cfgtext.find("|@good.txp\n") != std::string::npos);
    hc_cfgov_pick(&pk);
    CHECK(!strcmp(pk.item[1].c, "auto") && pk.item[1].ctone == HCT_HOST && !pk.item[2].c[0]);
    hc_cfgov_close();
    CHECK(hc_cfgov_open("/Usb0/fw/fw121.ue2", "C64 Ultimate 1.2.1", 0) && hc_cfgov().cur == 1 && hc_cfgov_on_patch());     // it opens on the default
    CHECK(hc_cfgov_default() && !hc_cfg().e[0].defcfg[0] && g_cfgtext.find("@good") == std::string::npos);
    CHECK(hc_cfgov_default() && !strcmp(hc_cfg().e[0].defcfg, "@good.txp"));
    hc_cfgov_close();
    char cfgn[CONFIG_NAME_MAX + 1];
    hc_entry_start_config(0, cfgn, sizeof(cfgn));
    CHECK(!strcmp(cfgn, "@good.txp"));
    // S4 on the board (2026-12-03): the power-on start came while the card was not there yet (the registry was read without the file) and the entry's lazy check had not run (state unknown):
    // the start still takes the patch, from the files as they are now
    {
        const std::vector<uint8_t> held = vfs.files["/SD/patches/good.txp"];
        vfs.remove("/SD/patches/good.txp");
        hc_cfgov_forget();
        CHECK(hc_txp_find("good.txp") < 0);                                       // the registry is read without the file and keeps that
        vfs.put("/SD/patches/good.txp", held);
        hc_lazy_reset();
        CHECK(hc_est(0) == ES_UNKNOWN && hc_ebitsha(0)[0] == 0);
        int ncl[16];
        CHECK(hc_patch_cores(ncl, 16) == 2 && ncl[0] == 0 && ncl[1] == 1);          // P2: the page decides from the files, not from the lazy check: the firmware is in the menu before it was looked at
        hc_entry_start_config(0, cfgn, sizeof(cfgn));
        CHECK(!strcmp(cfgn, "@good.txp"));
        hc_lazy_mark(0);
        settle();
        CHECK(hc_est(0) == ES_OK);
    }
    CHECK(hc_cfgov_exists("/Usb0/fw/fw121.ue2", "@good.txp") && !hc_cfgov_exists("/Usb0/fw/fw121.ue2", "@fits130.txp") && !hc_cfgov_exists("/Usb0/fw/fw121.ue2", "good"));
    // F5 steps the default through none / the patches that fit, wrapping
    char nx[40];
    CHECK(hc_cfgov_cycle("/Usb0/fw/fw121.ue2", "", +1, nx, sizeof(nx)) && !strcmp(nx, "@good.txp"));
    CHECK(hc_cfgov_cycle("/Usb0/fw/fw121.ue2", "@good.txp", +1, nx, sizeof(nx)) && !strcmp(nx, "@good_p12.txp"));
    CHECK(hc_cfgov_cycle("/Usb0/fw/fw121.ue2", "@good_p12.txp", +1, nx, sizeof(nx)) && nx[0] == 0);
    CHECK(!hc_cfgov_cycle("/Usb0/fw/fw130.ue2", "", +1, nx, sizeof(nx)) || !strcmp(nx, "@fits130.txp"));
    // the badge of a foreign firmware counts its patches
    char bd[24];
    hc_cfgov_badge_fw(2, bd, sizeof(bd)); CHECK(!strcmp(bd, "2 patches"));
    hc_cfgov_badge_fw(1, bd, sizeof(bd)); CHECK(!strcmp(bd, "1 patch"));
    // a large .cor's "N configs" badge counts its configs only: its patches are in the overlay (RIGHT), not in the badge
    CHECK(hc_cfgov_count("/Usb0/fw/large121.cor") == hc_entry_patch_count(2) && hc_entry_patch_count(2) > 0 && hc_cfgov_nconfigs(2, "/Usb0/fw/large121.cor") == 0);
    // a patch copied into /SD/patches by hand under a name the config rule refuses is not offered
    vfs.put("/SD/patches/p\xc3\xa4tch.txp", vfs.files["/SD/patches/good.txp"]);
    hc_cfgov_forget();
    CHECK(hc_txp_find("p\xc3\xa4tch.txp") < 0 && hc_txp_find("good.txp") >= 0);
    vfs.files.erase("/SD/patches/p\xc3\xa4tch.txp");
    hc_cfgov_forget();
    // a patch default is told apart by its name: "@<file>.txp" is a patch, a plain config "@x" of a large .cor is a config; a config file of the patch's shape is no config
    CHECK(hc_txp_defcfg("@good.txp") && hc_txp_defcfg("@GOOD.TXP") && !hc_txp_defcfg("@x") && !hc_txp_defcfg("@.txp") && !hc_txp_defcfg("x.txp") && !hc_txp_defcfg("") && !hc_txp_defcfg(NULL));
    {
        ConfigList cl;
        memset(&cl, 0, sizeof(cl));
        CHECK(configlist_add(&cl, "@x.cfg", false, false) && !configlist_add(&cl, "@x.txp.cfg", false, false) && cl.n == 1 && !strcmp(cl.name[0], "@x"));
    }

    // S4: the power-on start takes the patch, and so does RETURN on the row (T290 D8). The start hands the patch's path to the staging and writes nothing for it
    extern std::vector<std::string> stub_calls;
    extern std::string stub_patch_seen;
    struct StubJump { };
    HcStartHooks h = { [](int, int, const char *, void *) { return 0; }, [](void *) { return false; }, [](void *, int) { }, [](void *) { }, [](void *, const char *) { }, [](void *, bool) { }, 0 };
    auto start = [&](const char *path, bool full, const char *config) {
        stub_calls.clear();
        stub_patch_seen = "?";
        const HcStartEntry e = { path, full, 0, false, config };
        try {
            const char *w = hc_start_sequence(e, HC_START_MENU, h, 0);
            return std::string(w ? w : "");
        } catch (...) {
            return std::string("JUMP");
        }
    };
    CHECK(start("/Usb0/fw/fw121.ue2", true, "@good.txp") == "JUMP" && stub_patch_seen == "/SD/patches/good.txp");
    {
        bool staged = false, jumped = false;
        for (auto &c : stub_calls) { staged |= c.find("legacy_stage") == 0; jumped |= c == "legacy_jump"; }
        CHECK(staged && jumped);
    }
    CHECK(start("/Usb0/fw/fw121.ue2", true, "") == "JUMP" && stub_patch_seen.empty());           // the first row of RIGHT's list ("Start with its settings"): plain
    g_startfile_calls = 0;
    CHECK(start("/Usb0/fw/large121.cor", true, "@good.txp") == "JUMP" && stub_patch_seen == "/SD/patches/good.txp" && g_startfile_calls == 0);   // a large core: the patch is no config, no start file
    CHECK(start("/Usb0/fw/large121.cor", true, "") == "JUMP" && g_startfile_calls == 1);
    CHECK(start("/Usb0/fw/fw121.ue2", false, "@good.txp").find("full firmware only") != std::string::npos);      // never a partial core
    hc_start_config_set("@good.txp");                                                          // armed by the overlay: the one-shot is what the start takes
    CHECK(str(hc_start_config()) == "@good.txp");
    { const HcStartEntry e = { "/Usb0/fw/fw121.ue2", true, 0, false, 0 }; try { hc_start_sequence(e, HC_START_MENU, h, 0); } catch (...) { } }
    CHECK(stub_patch_seen == "/SD/patches/good.txp" && str(hc_start_config()).empty());

    // the patch that fits the firmware of the entry only: the other firmware refuses it with the reason, and stages nothing
    CHECK(start("/Usb0/fw/fw130.ue2", true, "@good.txp").find("needs C64 Ultimate 1.2.1") != std::string::npos);
    { bool staged = false; for (auto &c : stub_calls) staged |= c.find("legacy_stage") == 0; CHECK(!staged); }

    // S5: the core's .ue2 is replaced by another firmware: the entry reads as changed (the stored hash is not trusted), then, checked again (R), it is the other firmware
    vfs.put_file("/Usb0/fw/fw121.ue2", dir + "/fw130.ue2");
    hc_lazy_mark(0);
    settle();
    CHECK(hc_est(0) == ES_CHANGED && hc_ebitsha(0)[0] == 0);
    CHECK(hc_cfgov_open("/Usb0/fw/fw121.ue2", "C64 Ultimate 1.2.1", 0));
    hc_cfgov_pick(&pk);
    CHECK(pk.n == 3 && pk.item[1].patch == 2 && !strcmp(pk.item[1].a, "prkl 1.2.1s2p19") && !strcmp(pk.item[1].b, "changed: press R"));       // only the default is kept, greyed
    CHECK(!strcmp(pk.item[2].a, "Start with default settings"));                                // T304 D4
    hc_cfgov_close();
    hc_entry_start_config(0, cfgn, sizeof(cfgn));
    CHECK(cfgn[0] == 0);                                                                       // the power-on start goes plain
    // T292 P2 as the person does it: the patch job over the files of the test. Entry 1 (checked): the written patch is counted at once in the badge and the "configs" count of that core;
    // entry 0 (changed, no stored bitstream hash): the success page says R is needed first
    {
        const char *src = "/Usb0/inbox/prkl-1.2.1s2p30.ue2";
        const std::string pdst = "/SD/patches/prkl-1.2.1s2p30.txp";
        bool jok = false;
        const int before = hc_cfgov_count("/Usb0/fw/fw130.ue2");                                 // cached now: the count of that core's patches
        CHECK(hc_est(1) == ES_OK && hc_est(0) == ES_CHANGED);
        std::vector<int> k1 = patch_keys(1);
        k1.push_back('x');                                                                       // any key leaves the result page
        std::string pg = job_run(src, k1, &jok);
        CHECK(jok && vfs.files.count(pdst) && pg.find("Patch written") == 0);
        CHECK(pg.find("registered in /SD/patches") != std::string::npos && pg.find("press R") == std::string::npos);
        CHECK(hc_cfgov_count("/Usb0/fw/fw130.ue2") == before + 1);                               // finding: the cache was stale after the write
        // the same file again: the question names Y too; Y replaces, any other key leaves the file as it is
        std::vector<int> ky = patch_keys(1);
        ky.push_back('x');
        auto old = vfs.files[pdst];
        vfs.files[pdst].push_back(0);                                                            // (the old file differs from what the job writes)
        std::string held = std::string(reinterpret_cast<const char *>(vfs.files[pdst].data()), vfs.files[pdst].size());
        std::vector<std::string> pgs;
        job_run(src, ky, &jok, &pgs);
        CHECK(!jok && pgs.size() > 1 && pgs.back().find("Replace") == 0 && pgs.back().find("RETURN or Y replaces it") != std::string::npos);
        CHECK(std::string(reinterpret_cast<const char *>(vfs.files[pdst].data()), vfs.files[pdst].size()) == held);
        ky.back() = 'Y';
        ky.push_back('x');
        pg = job_run(src, ky, &jok);
        CHECK(jok && vfs.files[pdst] == old && !vfs.files.count(pdst + ".part") && !vfs.files.count(pdst + ".old"));
        // T292 D5: the form. Fields are valid -> Write is on; an empty required field -> RETURN on Write does nothing; ESC in the editor keeps the old value; ESC on the form cancels
        {
            std::vector<std::string> fp;
            vfs.files.erase(pdst);
            std::vector<int> kf = { KEY_DOWN, KEY_RETURN, KEY_RETURN };                          // core 1; author: edit, empty -> refused (stays in the editor)
            for (const char *c = "x"; *c; c++) kf.push_back(*c);
            kf.push_back(KEY_ESCAPE);                                                            // ESC in the editor: author is empty again
            kf.push_back(KEY_DOWN); kf.push_back(KEY_DOWN); kf.push_back(KEY_DOWN); kf.push_back(KEY_DOWN);
            kf.push_back(KEY_DOWN);                                                              // on Write patch
            kf.push_back(KEY_RETURN);                                                            // off: a field is empty
            job_run(src, kf, &jok, &fp);
            CHECK(!jok && !vfs.files.count(pdst) && fp.back().find("Patch fields") == 0 && fp.back().find("Write patch  (not yet)") != std::string::npos && fp.back().find("author: 1 to 63 plain") != std::string::npos);
            CHECK(fp.back().find("author: (empty)") != std::string::npos);
            kf.push_back(KEY_ESCAPE);                                                            // ESC on the form
            job_run(src, kf, &jok, &fp);
            CHECK(!jok && !vfs.files.count(pdst));
        }
        // a read-back that fails after the write: a new file is removed again and the page says so; a patch that was there is replaced and the page says that
        vfs.files.erase(pdst);
        hc_txp_forget();
        g_job_bad_readback = true;
        std::vector<int> kb = patch_keys(1);
        kb.push_back('x');
        pg = job_run(src, kb, &jok);
        CHECK(!jok && !vfs.files.count(pdst) && !vfs.files.count(pdst + ".part") && pg.find("Writing the patch failed") == 0);
        CHECK(pg.find("The new file was removed again") != std::string::npos && pg.find("No half-written") == std::string::npos && pg.find("Not an app patch (.txp).") != std::string::npos);
        g_job_bad_readback = false;
        job_run(src, k1, &jok);                                                                  // the good one first, then the failing read-back over it
        CHECK(jok && vfs.files.count(pdst));
        g_job_bad_readback = true;
        std::vector<int> kyes = patch_keys(1);
        kyes.push_back('Y');                                                                     // replace the patch that is there
        kyes.push_back('x');
        pg = job_run(src, kyes, &jok);
        CHECK(!jok && vfs.files.count(pdst) && pg.find("Writing the patch failed") == 0 && pg.find("replaced by this file") != std::string::npos);
        g_job_bad_readback = false;
        vfs.files.erase(pdst);
        hc_txp_forget();
        std::vector<int> k0 = patch_keys(0);
        k0.push_back('x');
        pg = job_run(src, k0, &jok);                                                             // entry 0: changed
        CHECK(jok && pg.find("Patch written") == 0 && pg.find("press R") != std::string::npos);
        vfs.files.erase(pdst);
        hc_cfgov_forget();
    }
    hc_fo_recheck(g_fo, 0);                                                                    // R: the entry stores the new firmware's bitstream hash
    settle();
    CHECK(hc_est(0) == ES_OK && bits[2] == hc_ebitsha(0) && hc_entry_patch_count(0) == 2);   // the patch of the other firmware, and the old default, greyed
    CHECK(hc_cfgov_open("/Usb0/fw/fw121.ue2", "C64 Ultimate 1.2.1", 0));
    hc_cfgov_pick(&pk);
    CHECK(pk.n == 4 && !strcmp(pk.item[1].a, "prkl 1.3.0s1p01") && pk.item[1].patch == 1 && !strcmp(pk.item[2].a, "prkl 1.2.1s2p19") && pk.item[2].patch == 2);
    CHECK(!strcmp(pk.item[2].b, "needs C64 Ultimate 1.2.1") && !pk.item[2].c[0]);
    hc_cfgov_move(+1);
    CHECK(hc_cfgov_on_patch() && !hc_cfgov_patch_grey());
    hc_cfgov_move(+1);
    CHECK(hc_cfgov_on_patch() && hc_cfgov_patch_grey());
    CHECK(!hc_cfgov_default() && !strcmp(hc_cfg().e[0].defcfg, "@good.txp"));                  // it cannot be the default (the old one stays as it was, greyed)
    hc_cfgov_close();
    hc_entry_start_config(0, cfgn, sizeof(cfgn));
    CHECK(cfgn[0] == 0);                                                                       // S5: the default no longer fits: plain
    hc_entry_defcfg(0, "");
    CHECK(hc_entry_patch_count(1) == 1 && hc_entry_patch_count(0) == 1);                       // both firmwares offer the one that fits them
    vfs.put_file("/Usb0/fw/fw121.ue2", dir + "/fw121.ue2");                                    // the 1.2.1 file is back
    hc_lazy_mark(0);
    settle();
    hc_fo_recheck(g_fo, 0);
    settle();
    CHECK(hc_est(0) == ES_OK && bits[0] == hc_ebitsha(0) && hc_entry_patch_count(0) == 2);

    // S7, changed by T297 D14: a patch damaged after it was registered: its header is fine, so it is still offered; a start does not hash it again
    // (it was hashed when it was registered), so the start stages it as it is
    hc_entry_defcfg(0, "@good.txp");
    auto good_bytes = vfs.files["/SD/patches/good.txp"];
    vfs.put_file("/SD/patches/good.txp", dir + "/bad_app_sha.txp");
    hc_cfgov_forget();
    CHECK(hc_txp_n() == 4 && hc_entry_patch_count(0) == 2);
    { std::string r = start("/Usb0/fw/fw121.ue2", true, "@good.txp");
      CHECK(r == "JUMP"); bool staged = false; for (auto &c : stub_calls) staged |= c.find("legacy_stage") == 0; CHECK(staged); }
    CHECK(start("/Usb0/fw/fw121.ue2", true, "") == "JUMP");                                    // the core still starts plain
    // the header damaged: the file is not offered any more, the start says so
    { std::vector<uint8_t> b = good_bytes; b[2] ^= 0x20; vfs.put("/SD/patches/good.txp", b); }
    hc_cfgov_forget();
    CHECK(hc_txp_n() == 3 && start("/Usb0/fw/fw121.ue2", true, "@good.txp") == "good.txp: not an app patch (.txp)");
    vfs.put("/SD/patches/good.txp", good_bytes);
    hc_cfgov_forget();
    CHECK(hc_txp_n() == 4);

    // S8: the file deleted in /SD/patches with the file browser: it is gone from every Config menu, a core that had it as its default starts plain
    CHECK(!strcmp(hc_cfg().e[0].defcfg, "@good.txp"));
    { HcFoRow row = { true, "/SD/patches", "good.txp", false }; char p[200]; const char *warn; CHECK(hc_fo_delete_check(row, p, sizeof(p), &warn) == 0 && !strcmp(p, "/SD/patches/good.txp")); hc_fo_delete_run(g_fo, row, p); }
    CHECK(!vfs.files.count("/SD/patches/good.txp") && hc_txp_n() == 3 && hc_entry_patch_count(0) == 1);
    CHECK(!hc_cfg().e[0].defcfg[0] && g_cfgtext.find("@good") == std::string::npos);
    hc_cfgov_open("/Usb0/fw/fw121.ue2", "C64 Ultimate 1.2.1", 0);
    hc_cfgov_pick(&pk);
    CHECK(pk.n == 3 && !strcmp(pk.item[1].a, "prkl 1.2.1s2p12") && !strcmp(pk.item[2].a, "Start with default settings"));
    hc_cfgov_close();
    // a delete that bypassed the browser (FTP, a PC): the entry's default is stale; the start is plain all the same
    hc_entry_defcfg(0, "@good_p12.txp");
    vfs.remove("/SD/patches/good_p12.txp");
    hc_cfgov_forget();
    hc_entry_start_config(0, cfgn, sizeof(cfgn));
    CHECK(cfgn[0] == 0 && hc_entry_patch_count(0) == 0 && !hc_ecfg_ok(0));
    hc_entry_defcfg(0, "");

    // S6: the ESP32 (D2, D8, D16). The same or a newer module: no question; an older one, or none read: the question, once per patch and module version
    vfs.put_file("/SD/patches/good.txp", dir + "/good.txp");
    vfs.put_file("/SD/patches/good_p12.txp", dir + "/good_p12.txp");
    hc_cfgov_forget();
    HcEspAsk q;
    g_esp_known = true; g_esp_major = 1; g_esp_minor = 14;
    hc_patch_esp("good.txp", &q);
    CHECK(!q.ask && q.known && !strcmp(q.needs, "1.14") && !strcmp(q.tested, "1.14") && !strcmp(q.name, "prkl 1.2.1s2p19"));
    g_esp_minor = 30;
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);
    g_esp_minor = 10;
    hc_patch_esp("good.txp", &q); CHECK(q.ask && q.known && q.major == 1 && q.minor == 10);
    HcPage pg;
    hc_patch_esp_page(&pg, q);
    CHECK(!strcmp(pg.title, "Boot anyway?") && !strcmp(pg.line[0], "prkl 1.2.1s2p19 needs ESP32 firmware 1.14 or newer.") && !strcmp(pg.line[1], "The module has 1.10.") &&
          !strcmp(pg.line[2], "The author tested it with 1.14.") && strstr(pg.hint, "Y boots") && strstr(pg.hint, "N goes back"));
    g_esp_known = false;
    hc_patch_esp("good.txp", &q); CHECK(q.ask && !q.known);
    hc_patch_esp_page(&pg, q); CHECK(!strcmp(pg.line[1], "The module's version could not be read."));
    // the default asks before the start (the direct boot goes through the menu then)
    hc_entry_defcfg(0, "@good.txp");
    g_esp_known = true; g_esp_minor = 10;
    CHECK(hc_entry_default_asks(0) && !hc_entry_default_asks(1));
    // N: nothing is remembered, the next start asks again
    g_ack_saves = 0;
    CHECK(hc_patch_esp_answer("good.txp", false) == HCR_OK && g_ack_saves == 0 && !g_ack_exists);
    hc_patch_esp("good.txp", &q); CHECK(q.ask);
    // Y: the pair (this application, this module version) is remembered and written; no question for it again
    CHECK(hc_patch_esp_answer("good.txp", true) == HCR_OK && g_ack_saves == 1 && g_ackfile.find("ack|") == 0 && g_ackfile.find("|1.10\n") != std::string::npos);
    hc_patch_esp("good.txp", &q); CHECK(!q.ask && !hc_entry_default_asks(0));
    // ... another patch asks, another module version asks
    hc_patch_esp("good_p12.txp", &q); CHECK(q.ask);
    g_esp_minor = 11;
    hc_patch_esp("good.txp", &q); CHECK(q.ask);
    g_esp_minor = 10;
    g_esp_known = false;
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);                                               // D21: a version that cannot be read does not bring the question back for a patch with a Y
    g_esp_known = true;
    // the pair survives the next boot (it is read from the file)
    hc_txp_install(&txp_io);
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);
    // a pair already known is not written twice; a second one is added to the file
    CHECK(hc_patch_esp_answer("good.txp", true) == HCR_OK && g_ack_saves == 1);
    CHECK(hc_patch_esp_answer("good_p12.txp", true) == HCR_OK && g_ack_saves == 2);
    hc_txp_install(&txp_io);
    hc_patch_esp("good_p12.txp", &q); CHECK(!q.ask);
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);
    // a patch that is gone asks nothing (the start refuses it with its reason)
    hc_patch_esp("nothere.txp", &q); CHECK(!q.ask);

    // D21: a patch with a remembered Y boots when the module's version cannot be read now; a Y given then is remembered for the patch ("ack|<sha>|*")
    g_esp_known = false;
    hc_patch_esp("good.txp", &q); CHECK(!q.ask && !q.known);                                    // remembered pair (1.10), version unread: no question
    hc_patch_esp("good_p12.txp", &q); CHECK(!q.ask);                                            // so is the second patch (it has its pair)
    g_ack_exists = false; g_ackfile.clear(); g_ack_saves = 0;
    hc_txp_install(&txp_io);                                                                   // a fresh start with no txp.cfg at all
    hc_patch_esp("good.txp", &q); CHECK(q.ask && !q.known);                                     // never answered: asks
    CHECK(hc_patch_esp_answer("good.txp", false) == HCR_OK && g_ack_saves == 0);
    CHECK(hc_patch_esp_answer("good.txp", true) == HCR_OK && g_ack_saves == 1 && g_ackfile.find("|*\n") != std::string::npos);
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);                                                // the very next start (version unread again): no question
    CHECK(hc_patch_esp_answer("good.txp", true) == HCR_OK && g_ack_saves == 1);                // not written twice
    hc_patch_esp("good_p12.txp", &q); CHECK(q.ask);                                             // another patch still asks
    hc_txp_install(&txp_io);                                                                   // the next boot reads the "*" line back
    hc_patch_esp("good.txp", &q); CHECK(!q.ask && !q.known);
    g_esp_known = true; g_esp_minor = 14;
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);                                                // the module fits: no question either way
    g_esp_minor = 10;
    hc_patch_esp("good.txp", &q); CHECK(q.ask && q.known);                                      // a known version not remembered and not ok asks (D16); "*" is not a version
    CHECK(hc_patch_esp_answer("good.txp", true) == HCR_OK && g_ack_saves == 2);
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);
    hc_txp_install(&txp_io);
    g_esp_known = false;
    hc_patch_esp("good.txp", &q); CHECK(!q.ask);                                                // both lines survive the reload
    // old files: the plain "ack|<sha>|<major>.<minor>" line loads as it did (version known: exact pair; unread: any Y); lines that are none of them are skipped
    {
        std::string sha = g_ackfile.substr(4, 64);
        g_ackfile = "ack|" + sha + "|1.10\nack|short|*\nack|" + sha + "|x.y\nnonsense\n";
        g_ack_exists = true;
        hc_txp_install(&txp_io);
        g_esp_known = true; g_esp_minor = 10;
        hc_patch_esp("good.txp", &q); CHECK(!q.ask);
        g_esp_minor = 11;
        hc_patch_esp("good.txp", &q); CHECK(q.ask);
        g_esp_known = false;
        hc_patch_esp("good.txp", &q); CHECK(!q.ask);
        hc_patch_esp("good_p12.txp", &q); CHECK(q.ask);
    }

    printf("test_txp_host: %d checks, %d failed\n", g_pass + g_fail, g_fail);
    return g_fail != 0;
}
