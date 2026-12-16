// T113 5.5 on the generic application: the Commodore 128 descriptor (cores/c128/app/lib/c128.cc) against a model of the core's register page E
// (byte offsets 0xE000 + off from the core window, T113 section 5.5) and of the DDR2 window. The 72 KiB system ROM image at window offset
// 0x00C00000 and the flush of the ROM line cache behind it, D4080 taken only in the hold, MON_SEL live and the pixel layer that follows it,
// the picture (640 x 400 or woven 640 x 480 by FB_LATEST b2, 2 x 2, three buffers), Freeze's held bit, the menu (1541 and 1581 pieces), and the USB keyboard's extra keys.
// The descriptor is the real one. Offsets are literal numbers on purpose: this is the bench's own reading of the table in the spec.
#include <algorithm>
#include "cbm_rig.h"
#include "drive_model.h"
#include "cbm1541.h"
#include "d1541_drive.h"
#include "regset.h"
#include "sha256.h"
#include "c128_keys.h"
#include "videomode.h"
#include "picture.h"
#include "picmodes.h"
#include "menuctl.h"
#include "keyboard.h"
#include "engines.h"
#include "rawkeys.h"
#include "hotkeys.h"
#include <utility>
#include <stdio.h>

extern const CoreDesc c128_desc;                // cores.h lists the shared app's cores; the C128 is its own app (cores/c128/app/lib)

// picture.cc calls the board's video_apply (video_stub.cc has a weak one that does nothing): this bench records the System Modes it is given
static std::vector<std::pair<int, int>> g_applied;
// T259 D25: the A/V layer bit the app asks for (the board-side setter; this one wins over the weak stub of video_stub.cc): -1 never called
static int g_av_layer = -1;
void video_set_av_layer(bool layer) { g_av_layer = layer ? 1 : 0; }
void video_apply(int sys, int hdmi) { g_applied.push_back({ sys, hdmi }); }

#define T_PAGE        0xE000u
#define T_MON_SEL     (T_PAGE + 0x020)
#define T_D4080       (T_PAGE + 0x021)
#define T_XKEYS       (T_PAGE + 0x028)
#define T_XSPECIAL    (T_PAGE + 0x02B)
#define T_STATUS      (T_PAGE + 0x030)
#define T_ROM_CTRL    (T_PAGE + 0x040)
#define T_ROM_BASE    (T_PAGE + 0x050)
#define T_FB_LATEST   (T_PAGE + 0x060)
#define T_FRAME_SEQ   (T_PAGE + 0x061)
#define T_FB_BASE     (T_PAGE + 0x064)
#define T_FB_STRIDE   (T_PAGE + 0x068)
#define T_ROM_BYTES   73728u
#define T_ROM_WIN     0x00C00000u
#define T_FB_ADDR     0x01D00000u
#define T_FB_STRIDE_BYTES 0x00100000u

const CoreDesc *const core_table[] = { &c128_desc, 0 };

struct C128Io : FakeIo {
    uint8_t e[0x100];
    int flushes = 0;
    int busy_reads = 0;                   // how many reads of ROM_CTRL see the walker busy after a flush
    int busy_left = 0;
    bool busy_stuck = false;
    bool deaf = false;                    // the DDR2 takes no writes
    uint32_t rom_base = 0x01C00000u;
    int d4080_running = 0;                // writes of D4080 while the machine ran
    int mon_running = 0;
    uint8_t status_bits = 0;              // C128_STATUS b0 C64 mode, b1 Z80 (besides the held bit)
    uint8_t chr[8192];                    // the character ROM store (T113 5.7): CHR_ADDR / CHR_DATA, byte i = image byte 0x10000 + i
    uint32_t chr_addr = 0;
    bool chr_deaf = false;                // the store takes no writes
    int chr_writes = 0, dbg_clears = 0;
    struct Dw { uint32_t off, n; };
    std::vector<Dw> dw;
    DriveModel dm;                        // drive A as the cbm1541 library sees it (the drive ROM area, the type register)
    struct DrvReset { uint8_t v; bool held, stopped; };
    std::vector<DrvReset> drv_resets;     // T170 F1: each write of the drive's reset register, with the machine's reset line and C64_STOP at that moment
    void drv_wr(uint32_t off, uint8_t v)
    {
        if (off == 1) drv_resets.push_back({ v, in_reset, stopped });
        dm.wr(off, v);
    }
    bool drv_present() { return dm.present; }
    uint8_t drv_rd(uint32_t off) { return dm.rd(off); }
    void ddr_abs_write(uint32_t addr, const void *p, uint32_t n) { dm.abs_write(addr, p, n); }
    void ddr_abs_read(uint32_t addr, void *p, uint32_t n) { dm.abs_read(addr, p, n); }
    uint8_t *drv_buffer(uint32_t bytes, uint32_t *phys) { return dm.buffer(bytes, phys); }
    C128Io() { memset(e, 0, sizeof(e)); memset(chr, 0, sizeof(chr)); }
    uint8_t rd(uint32_t reg)
    {
        if (reg < T_PAGE) return FakeIo::rd(reg);
        uint32_t off = reg - T_PAGE;
        if (off == 0x40) {
            if (busy_stuck) return 1;
            if (busy_left > 0) { busy_left--; return 1; }
            return 0;
        }
        if (off >= 0x50 && off <= 0x53) return (uint8_t)(rom_base >> (8 * (off - 0x50)));
        if (off == 0x30) return (stopped ? 0x08 : 0x00) | status_bits;
        if (off == 0x90) return (uint8_t)chr_addr;
        if (off == 0x91) return (uint8_t)(chr_addr >> 8);
        if (off == 0x92) { uint8_t b = chr[chr_addr & 8191]; chr_addr = (chr_addr + 1) & 8191; return b; }
        return off < sizeof(e) ? e[off] : 0;
    }
    void wr(uint32_t reg, uint8_t v)
    {
        if (reg < T_PAGE) { FakeIo::wr(reg, v); return; }
        log.push_back({ reg, v, t });
        uint32_t off = reg - T_PAGE;
        if (off == 0x40) {
            if (v & 1) { flushes++; events.push_back("flush"); busy_left = busy_reads; }
            return;
        }
        if (off >= 0x50 && off <= 0x53) return;                   // read only
        if (off == 0x90) { chr_addr = (chr_addr & 0x1F00) | v; return; }
        if (off == 0x91) { chr_addr = (chr_addr & 0xFF) | ((uint32_t)(v & 0x1F) << 8); return; }
        if (off == 0x92) { if (!chr_deaf) chr[chr_addr & 8191] = v; chr_writes++; chr_addr = (chr_addr + 1) & 8191; return; }
        if (off == 0xB8) { dbg_clears++; return; }
        if (off == 0x21 && !in_reset) d4080_running++;
        if (off == 0x20 && !in_reset) mon_running++;
        if (off < sizeof(e)) e[off] = v;
    }
    void ddr_write(uint32_t off, const void *p, uint32_t n)
    {
        if (off < 0x00D00000u) {                                  // the picture's buffers (Video::init) are not the ROM
            dw.push_back({ off, n });
            events.push_back("ddr_write");
        }
        if (!deaf) FakeIo::ddr_write(off, p, n);
    }
    void mode_reset(bool on)
    {
        FakeIo::mode_reset(on);
        if (on) e[0x20] = 0;                                      // the core resets MON_SEL with the machine
    }
};

// T170 F3: the host's gateware for a frame-buffer core (the C128's VDC / capture layer is one): it runs the row it is asked for, so the HDMI family is whatever the application requests
// (the VIC path's gateware, which replaces the family by the System Mode's, is not this core's: picture_extend gives a core with a frame buffer no VIC scale). g_gw_io: non-null = a gateware answers.
static C128Io *g_gw_io = 0;
static int g_gw_row = 2;
static bool g_gw_refuse = false;                    // the gateware is still busy with the host's own mode change: the request does not come up, the row stays
bool video_gateware_present(void) { return g_gw_io != 0; }
int video_gateware_row(void) { return g_gw_io ? g_gw_row : -1; }
bool video_apply_gateware(int sys, int hdmi)
{
    if (g_gw_refuse) {
        return false;
    }
    g_gw_row = video_mode_index(hdmi, sys);
    return true;
}

static Bytes pattern(int role, size_t n)
{
    Bytes v(n);
    for (size_t i = 0; i < n; i++) v[i] = (uint8_t)(i * 7 + role * 61 + (i >> 8) + (i >> 13));
    return v;
}

#define IMG "/usb0/roms/c128/boot0.rom"

struct Rig {
    C128Io io;
    FakeFs fs;
    PxRec px;
    CoreCtx c;
    Settings *st;
    Video *vid;
    Rig()
    {
        memset(&c, 0, sizeof(c));
        c.desc = &c128_desc; c.io = &io; c.fs = &fs;
        st = new Settings(c128_desc.settings, c128_desc.nsettings, c128_desc.store, &fs, "/sd/cores/c128.cfg", 0);
        st->load();
        c.settings = st;
        vid = new Video(c128_desc.video, &px, &io);
        vid->set_alt(c128_desc.alt_video);                  // T194: the second picture, as run.cc gives it
        c.video = vid;
    }
    void image(int role = 1) { fs.put(IMG, pattern(role, T_ROM_BYTES)); }
    bool boot()
    {
        BoundedUi ui;
        BootResult r = boot_start(&c, &ui);
        return r == BOOT_RUNNING;
    }
    void set(const char *key, int v) { st->set(st->find(key), v); }
    // the live setting as the menu applies it
    void apply(const char *key) { regset_apply_setting(&c, st->find(key)); }
    Bytes window(uint32_t off, uint32_t n) { return Bytes(io.ddr.begin() + off, io.ddr.begin() + off + n); }
};

static uint32_t reg32(C128Io &io, uint32_t r) { return io.e[r - T_PAGE] | (io.e[r - T_PAGE + 1] << 8) | (io.e[r - T_PAGE + 2] << 16) | ((uint32_t)io.e[r - T_PAGE + 3] << 24); }

// the expected extra matrix, written out here once more: name, USB usage codes, K column, PB row
struct Want { const char *name; uint8_t u0, u1; int col, row; };
static const Want want[] = {
    { "HELP", 0x4B, 0, 0, 0 },      { "KP 8", 0x60, 0, 0, 1 },     { "KP 5", 0x5D, 0, 0, 2 },     { "TAB", 0x2B, 0, 0, 3 },
    { "KP 2", 0x5A, 0, 0, 4 },      { "KP 4", 0x5C, 0, 0, 5 },     { "KP 7", 0x5F, 0, 0, 6 },     { "KP 1", 0x59, 0, 0, 7 },
    { "ESC", 0x29, 0, 1, 0 },       { "KP +", 0x57, 0, 1, 1 },     { "KP -", 0x56, 0, 1, 2 },     { "LINE FEED", 0x4E, 0, 1, 3 },
    { "KP ENTER", 0x58, 0, 1, 4 },  { "KP 6", 0x5E, 0, 1, 5 },     { "KP 9", 0x61, 0, 1, 6 },     { "KP 3", 0x5B, 0, 1, 7 },
    { "ALT", 0xE2, 0xE6, 2, 0 },    { "KP 0", 0x62, 0, 2, 1 },     { "KP .", 0x63, 0, 2, 2 },     { "CURSOR UP", 0x52, 0, 2, 3 },
    { "CURSOR DOWN", 0x51, 0, 2, 4 }, { "CURSOR LEFT", 0x50, 0, 2, 5 }, { "CURSOR RIGHT", 0x4F, 0, 2, 6 }, { "NO SCROLL", 0x48, 0, 2, 7 },
};

// T289: VICE's file name of a ROM is in the row of its role
static bool vice_name(const CoreDesc &d, const char *role, const char *name)
{
    for (int i = 0; i < d.nroms; i++)
        if (!strcmp(d.roms[i].role, role))
            for (int k = 0; k < ROM_NAMES_MAX && d.roms[i].names[k]; k++)
                if (!strcmp(d.roms[i].names[k], name)) return true;
    return false;
}

int main()
{
    CHECK(vice_name(c128_desc, "1541 drive", "dos1541ii-251968-03.bin"));
    CHECK(vice_name(c128_desc, "1581 drive", "dos1581-318045-02.bin"));
    CHECK(vice_name(c128_desc, "1571 drive", "dos1571-310654-05.bin"));
    CHECK(vice_name(c128_desc, "1571 drive", "1571.310654-05.bin"));

    OpResult res;

    // ---- the start: the image goes to the window at 0x00C00000 and nowhere else, the cache is flushed after the last byte, the machine is
    // held while it happens
    {
        Rig r;
        r.image();
        CHECK(r.boot());
        CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == pattern(1, T_ROM_BYTES));
        CHECK_EQ(r.window(T_ROM_WIN - 1, 1)[0], 0);                       // not one byte below ...
        CHECK_EQ(r.window(T_ROM_WIN + T_ROM_BYTES, 1)[0], 0);              // ... or above
        CHECK_EQ(r.io.dw.size(), 1u);
        CHECK_EQ(r.io.dw[0].off, T_ROM_WIN);
        CHECK_EQ(r.io.dw[0].n, T_ROM_BYTES);
        CHECK_EQ(r.io.flushes, 1);
        // the character ROMs (image bytes 0x10000..0x11FFF) are in the VIC's store, 8 KiB, written once, and nothing of the rest
        {
            Bytes img1 = pattern(1, T_ROM_BYTES);
            CHECK_EQ(r.io.chr_writes, 8192);
            CHECK(memcmp(r.io.chr, img1.data() + 0x10000, 8192) == 0);
            CHECK(r.io.dbg_clears >= 1);                                   // the frame meter starts at the release
        }
        int w = -1, f = -1, rel = -1;
        for (size_t i = 0; i < r.io.events.size(); i++) {
            if (r.io.events[i] == "ddr_write") w = (int)i;
            if (r.io.events[i] == "flush") f = (int)i;
            if (r.io.events[i] == "mode_unreset") rel = (int)i;
        }
        CHECK(w >= 0 && f > w && rel > f);                                  // image, then flush, then the release
        CHECK_STR(ev_first(r.io.events), "mode_reset");
        CHECK_EQ(r.io.d4080_running, 0);
        CHECK_EQ(r.io.mon_running, 0);
        // the picture: buffers announced; the default picture is the 40 columns (T194): the VIC's capture on the layer, format 3, 400 x 270, rows of 208 bytes, no buffer named
        CHECK_EQ(reg32(r.io, T_FB_BASE), T_FB_ADDR);
        CHECK_EQ(reg32(r.io, T_FB_STRIDE), T_FB_STRIDE_BYTES);
        r.vid->show();
        CHECK_EQ(r.vid->picture(), 1);
        CHECK(r.vid->visible());
        CHECK_EQ(r.px.last(PX_SIZE), (270u << 16) | 400u);
        CHECK_EQ(r.px.last(PX_STRIDE), 208u);
        CHECK_EQ(r.px.last(PX_CTRL) & 0x0Fu, 7u);                           // format 3, on (the scale bits are the old host's layout, not read by the gateware)
        CHECK_EQ(r.px.count(PX_FRONT), 0);
        // 80 columns: the layer set up for the VDC's picture at 2 x 2 on 1920 x 1080: 640 x 400 (1280 x 800) when FB_LATEST b2 is clear, woven 640 x 480 when set
        // three buffers: buffer 2 is flipped to (layer on first), buffer 3 does not exist
        r.set("Picture shown", 1);
        r.apply("Picture shown");
        CHECK(r.vid->visible());
        CHECK_EQ(r.vid->picture(), 0);
        // T113 D11: before the core has reported a picture the layer is the descriptor's 640 x 480 (the woven picture), at 2 x 2 (1280 x 960) centred on 1080 lines
        CHECK_EQ(r.px.last(PX_SIZE), (480u << 16) | 640u);
        CHECK_EQ(r.px.last(PX_STRIDE), 1280u);
        CHECK_EQ(r.px.last(PX_POS), (60u << 16) | 320u);
        CHECK_EQ(r.px.last(PX_FRONT), T_FB_ADDR);
        CHECK_EQ(r.px.last(PX_CTRL), Video::ctrl_value(2, true));
        {   // the service follows the newest picture: FB_LATEST b2 clear = 400 rows (1280 x 800, y 140), set = 480 rows woven (y 60)
            r.io.e[0x60] = 0x82;
            CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            CHECK_EQ(r.px.last(PX_SIZE), (400u << 16) | 640u);
            CHECK_EQ(r.px.last(PX_POS), (140u << 16) | 320u);
            r.io.e[0x60] = 0x86;
            CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            CHECK_EQ(r.px.last(PX_SIZE), (480u << 16) | 640u);
            CHECK_EQ(r.px.last(PX_POS), (60u << 16) | 320u);
            CHECK_EQ(r.px.last(PX_CTRL), Video::ctrl_value(2, true));
            // T257: a picture shaking across the window's reference (200 lines, 201, 200 ...) switches once up and does not flap; back to 400 only after 1 s of frames of 200 lines or less
            int n0 = r.px.count(PX_SIZE);
            for (int i = 0; i < 20; i++) {
                r.io.e[0x60] = (i & 1) ? 0x86 : 0x82;
                r.io.delay_ms(16);
                CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            }
            CHECK_EQ(r.px.count(PX_SIZE), n0);                                // 480 stayed, no switch
            r.io.e[0x60] = 0x82;
            for (int i = 0; i < 50; i++) {                                    // 800 ms of small frames
                r.io.delay_ms(16);
                CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            }
            CHECK_EQ(r.px.count(PX_SIZE), n0);
            CHECK_EQ(r.px.last(PX_SIZE), (480u << 16) | 640u);
            r.io.e[0x60] = 0x86;                                              // a big frame resets the hold
            r.io.delay_ms(16);
            CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            r.io.e[0x60] = 0x82;
            for (int i = 0; i < 50; i++) {
                r.io.delay_ms(16);
                CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            }
            CHECK_EQ(r.px.last(PX_SIZE), (480u << 16) | 640u);                // 800 ms since the reset: still 480
            for (int i = 0; i < 20; i++) {
                r.io.delay_ms(16);
                CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            }
            CHECK_EQ(r.px.last(PX_SIZE), (400u << 16) | 640u);                // held for over 1 s: one switch down
            int n1 = r.px.count(PX_SIZE);
            CHECK(n1 > n0);
            for (int i = 0; i < 5; i++) {
                r.io.delay_ms(16);
                CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            }
            CHECK_EQ(r.px.count(PX_SIZE), n1);
            r.io.e[0x60] = 0x86;                                              // and up again at once
            CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
            CHECK_EQ(r.px.last(PX_SIZE), (480u << 16) | 640u);
        }
        r.io.e[0x60] = 0x82; r.io.e[0x61] = 5;
        CHECK(r.vid->poll());
        CHECK_EQ(r.px.last(PX_BACK), T_FB_ADDR + 2 * T_FB_STRIDE_BYTES);
        r.io.e[0x60] = 0x83; r.io.e[0x61] = 6;
        CHECK(!r.vid->poll());
        // Freeze: the descriptor's held bit is the one the core raises while C64_STOP is on
        CHECK_EQ(freeze_status(&r.io, c128_desc.freeze) & c128_desc.freeze.mask, 0);
        r.io.stop(true);
        CHECK_EQ(freeze_status(&r.io, c128_desc.freeze) & c128_desc.freeze.mask, c128_desc.freeze.mask);
        r.io.stop(false);
    }
    // ---- a blob of the wrong size is refused before the window is touched; so is an image the DDR2 does not keep
    {
        Rig r;
        r.image();
        CHECK(r.boot());
        r.io.dw.clear(); r.io.flushes = 0;
        Bytes img = pattern(2, T_ROM_BYTES);
        Bytes big = pattern(2, T_ROM_BYTES + 1);
        for (uint32_t bad : { T_ROM_BYTES - 1, T_ROM_BYTES + 1, 65536u, 0u }) {
            OpIn small = in_blob("data", big.data(), bad);
            CHECK_EQ(ops_call(&r.c, "c128.put_rom", &small, 1, &res), OPE_FAILED);
            CHECK(strstr(res.msg, "73728") != 0);
        }
        CHECK(r.io.dw.empty());
        CHECK_EQ(r.io.flushes, 0);
        CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == pattern(1, T_ROM_BYTES));  // the image of the start is still the one in the window
        r.io.deaf = true;
        OpIn full = in_blob("data", img.data(), (uint32_t)img.size());
        CHECK_EQ(ops_call(&r.c, "c128.put_rom", &full, 1, &res), OPE_FAILED);
        CHECK(strstr(res.msg, "read-back") != 0);
        CHECK_EQ(r.io.flushes, 0);                                          // no flush for an image that did not land
        r.io.deaf = false;
        // a core that keeps its ROM somewhere else (another version) gets nothing written
        r.io.dw.clear();
        r.io.rom_base = 0x01E00000u;
        CHECK_EQ(ops_call(&r.c, "c128.put_rom", &full, 1, &res), OPE_FAILED);
        CHECK(strstr(res.msg, "01E00000") != 0);
        CHECK(r.io.dw.empty());
        r.io.rom_base = 0x01C00000u;
        // the flush: the walker is busy for a few reads, then done; a walker that never finishes ends in a reason, not a hang
        r.io.busy_reads = 5;
        CHECK_EQ(ops_call(&r.c, "c128.put_rom", &full, 1, &res), OPE_OK);
        CHECK_EQ(r.io.flushes, 1);
        CHECK_EQ(r.io.busy_left, 0);
        CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == img);
        r.io.busy_stuck = true;
        uint32_t t0 = r.io.t;
        CHECK_EQ(ops_call(&r.c, "c128.put_rom", &full, 1, &res), OPE_FAILED);
        CHECK(strstr(res.msg, "flush") != 0);
        CHECK(r.io.t - t0 < 1000);
        r.io.busy_stuck = false;
        // the character store that does not take the bytes ends in a reason; one that does holds the new image's character ROMs
        Bytes img5 = pattern(5, T_ROM_BYTES);                                // another image: the store still holds the old one's bytes
        OpIn full5 = in_blob("data", img5.data(), (uint32_t)img5.size());
        r.io.chr_deaf = true;
        CHECK_EQ(ops_call(&r.c, "c128.put_rom", &full5, 1, &res), OPE_FAILED);
        CHECK(strstr(res.msg, "character") != 0);
        r.io.chr_deaf = false;
        CHECK_EQ(ops_call(&r.c, "c128.put_rom", &full5, 1, &res), OPE_OK);
        CHECK(memcmp(r.io.chr, img5.data() + 0x10000, 8192) == 0);
    }
    // ---- the ROM manager: a file of the wrong size is told by name and size; the image under other names; Reload puts the new file
    {
        Rig q;
        q.fs.put(IMG, Bytes(32768, 1));
        RomResult rr[ROMS_MAX];
        char summary[300];
        CHECK_EQ(rom_scan(&q.fs, c128_desc.folder, c128_desc.roms, c128_desc.nroms, rr, summary, sizeof(summary), 0), ROM_WRONG_SIZE);
        CHECK(strstr(summary, "73728") != 0);
        Rig n;
        n.fs.put("/usb0/roms/c128/C128.ROM", pattern(3, T_ROM_BYTES));
        CHECK(n.boot());
        CHECK(n.window(T_ROM_WIN, T_ROM_BYTES) == pattern(3, T_ROM_BYTES));
        Rig r;
        r.image();
        CHECK(r.boot());
        r.fs.put(IMG, pattern(9, T_ROM_BYTES));
        CHECK_EQ(ops_call(&r.c, "machine.reload_roms", 0, 0, &res), OPE_OK);
        CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == pattern(9, T_ROM_BYTES));
        CHECK_EQ(r.io.flushes, 2);
        // Reset leaves the image alone
        r.io.dw.clear();
        CHECK_EQ(ops_call(&r.c, "machine.cold_reset", 0, 0, &res), OPE_OK);
        CHECK(r.io.dw.empty());
        CHECK_EQ(r.io.flushes, 2);
    }
    // ---- T258: VICE's six files make the system image (bytes generated here, never a real ROM)
    {
        static const struct { const char *name; uint32_t size; } vice[6] = {
            { "basic64-901226-01.bin", 8192 }, { "kernal64-901227-03.bin", 8192 }, { "kernal-318020-05.bin", 16384 },
            { "basiclo-318018-04.bin", 16384 }, { "basichi-318019-04.bin", 16384 }, { "chargen-315079-01.bin", 8192 } };
        Bytes want;
        for (int k = 0; k < 6; k++) {
            Bytes b = pattern(20 + k, vice[k].size);
            want.insert(want.end(), b.begin(), b.end());
        }
        CHECK_EQ(want.size(), T_ROM_BYTES);
        auto put_parts = [&](Rig &r, int skip) {
            size_t at = 0;
            for (int k = 0; k < 6; k++) {
                if (k != skip) r.fs.put(std::string("/usb0/roms/c128/") + vice[k].name, Bytes(want.begin() + at, want.begin() + at + vice[k].size));
                at += vice[k].size;
            }
        };
        RomResult rr[ROMS_MAX];
        char summary[OP_MSG_MAX];                    // the size the code really uses for a sentence (ops.h)
        // S1: the parts alone start the machine with the image they make, the character set in the VIC's store too
        {
            Rig r;
            put_parts(r, -1);
            CHECK(r.boot());
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == want);
            CHECK(memcmp(r.io.chr, want.data() + 0x10000, 8192) == 0);
            CHECK_EQ(r.io.flushes, 1);
        }
        // S2: a whole image wins over the parts
        {
            Rig r;
            put_parts(r, -1);
            r.image(5);
            CHECK(r.boot());
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == pattern(5, T_ROM_BYTES));
        }
        // S3: five of six: told by the missing one, all its parts are needed; nothing is put
        {
            Rig r;
            put_parts(r, 3);
            CHECK_EQ(rom_scan(&r.fs, c128_desc.folder, c128_desc.roms, c128_desc.nroms, rr, summary, sizeof(summary), 0), ROM_MISSING);
            CHECK(strstr(summary, "basiclo-318018-04.bin") != 0 && strstr(summary, "needs all its parts") != 0);
            CHECK(!rr[0].composed);
        }
        // S4: a part of the wrong size is told by name and size
        {
            Rig r;
            put_parts(r, 5);
            r.fs.put("/usb0/roms/c128/chargen-315079-01.bin", Bytes(4096, 1));
            CHECK_EQ(rom_scan(&r.fs, c128_desc.folder, c128_desc.roms, c128_desc.nroms, rr, summary, sizeof(summary), 0), ROM_WRONG_SIZE);
            CHECK(strstr(summary, "chargen-315079-01.bin") != 0 && strstr(summary, "4096 bytes") != 0 && strstr(summary, "8192") != 0);
        }
        // S5: nothing there: the sentence names the image's files and the parts
        {
            Rig r;
            CHECK_EQ(rom_scan(&r.fs, c128_desc.folder, c128_desc.roms, c128_desc.nroms, rr, summary, sizeof(summary), 0), ROM_MISSING);
            CHECK(strstr(summary, "boot0.rom") != 0 && strstr(summary, "basic64-901226-01.bin") != 0);
            // the whole sentence arrives, in the buffer the code really uses: the sentence ends with "Or its parts:" and each part's name stands on its own line (T258 D12: six lines, the last is the end of the text), the sentences are joined by full stops
            CHECK(strstr(summary, "\nchargen-315079-01.bin") != 0 && strlen(summary) < sizeof(summary) - 1);
            CHECK(strstr(summary, ". Or its parts:\nbasic64-901226-01.bin\nkernal64-901227-03.bin\nkernal-318020-05.bin\nbasiclo-318018-04.bin\nbasichi-318019-04.bin\nchargen-315079-01.bin") != 0);
            CHECK(strcmp(summary + strlen(summary) - strlen("\nchargen-315079-01.bin"), "\nchargen-315079-01.bin") == 0 && !strchr(strstr(summary, "Or its parts:"), ','));
            // with a core folder (the .cor start): the longest of the C128's own sentences, whole, joined by a full stop
            CHECK_EQ(rom_scan(&r.fs, c128_desc.folder, c128_desc.roms, c128_desc.nroms, rr, summary, sizeof(summary), 0, "/sd/cores/Commodore_128/roms"), ROM_MISSING);
            CHECK(strstr(summary, "/sd/cores/Commodore_128/roms/. Or its parts:\nbasic64-901226-01.bin\n") != 0 && strstr(summary, "\nchargen-315079-01.bin") != 0);
        }
        // S5b: the same on the real paths of Reload (machine.reload_roms) and of the developer start (no core folder: the roots list would not fit and is cut at a sentence)
        {
            Rig r;
            r.image();
            CHECK(r.boot());
            r.fs.files.erase(IMG);
            r.fs.names.erase(IMG);
            CHECK_EQ(ops_call(&r.c, "machine.reload_roms", 0, 0, &res), OPE_FAILED);
            CHECK(strstr(res.msg, "\nchargen-315079-01.bin") != 0 && strlen(res.msg) < sizeof(res.msg) - 1);
            put_parts(r, 3);
            CHECK_EQ(ops_call(&r.c, "machine.reload_roms", 0, 0, &res), OPE_FAILED);
            CHECK(strstr(res.msg, "basiclo-318018-04.bin) not found") != 0 && strstr(res.msg, "needs all its parts. Put it there, or use one boot0.rom.") != 0);
            Rig d;
            CHECK_EQ(rom_scan(&d.fs, c128_desc.folder, c128_desc.roms, c128_desc.nroms, rr, summary, sizeof(summary), 0, 0), ROM_MISSING);
            CHECK(strstr(summary, "\nchargen-315079-01.bin") != 0 && strlen(summary) < sizeof(summary) - 1);
            CHECK(strstr(summary, ". Or its parts:\n") != 0);
        }
        // S6: Reload takes parts that arrived after the start
        {
            Rig r;
            r.image();
            CHECK(r.boot());
            r.fs.files.erase(IMG);
            r.fs.names.erase(IMG);
            put_parts(r, -1);
            CHECK_EQ(ops_call(&r.c, "machine.reload_roms", 0, 0, &res), OPE_OK);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == want);
        }
    }
    // ---- the menu's file action: .rom -> load as system image (exactly 72 KiB), from any folder
    {
        Rig r;
        r.image();
        CHECK(r.boot());
        const FileAction *act = 0;
        for (int i = 0; i < c128_desc.nfiletypes; i++) {
            if (!strcmp(c128_desc.filetypes[i].ext, ".rom")) act = &c128_desc.filetypes[i].actions[0];
        }
        CHECK(act != 0);
        if (act) {
            r.fs.put("/usb0/other/custom.rom", pattern(4, T_ROM_BYTES));
            r.fs.put("/usb0/other/short.rom", pattern(4, 16384));
            CHECK_EQ(ops_run_bound(&r.c, act->op, act->bind, act->nbind, "/usb0/other/custom.rom", &res), OPE_OK);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == pattern(4, T_ROM_BYTES));
            CHECK_EQ(r.io.flushes, 2);
            CHECK_EQ(ops_run_bound(&r.c, act->op, act->bind, act->nbind, "/usb0/other/short.rom", &res), OPE_FAILED);
            CHECK(strstr(res.msg, "73728") != 0);
            CHECK_EQ(ops_run_bound(&r.c, act->op, act->bind, act->nbind, "/usb0/other/none.rom", &res), OPE_FAILED);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == pattern(4, T_ROM_BYTES));
            CHECK_EQ(r.io.flushes, 2);
        }
    }
    // ---- the settings: D4080 is a register the core takes at its reset, written only in the hold; MON_SEL is live and drives the layer
    {
        Rig r;
        r.image();
        CHECK(r.boot());
        CHECK_EQ(r.io.e[0x21], 0);                                          // the start wrote the default: 40 columns
        r.set("40/80 DISPLAY (at next reset)", 1);
        CHECK_EQ(r.io.e[0x21], 0);                                          // choosing writes nothing
        const Task *reset = 0;
        for (int i = 0; i < c128_desc.ntasks; i++) if (c128_desc.tasks[i].label && !strcmp(c128_desc.tasks[i].label, "Reset")) reset = &c128_desc.tasks[i];
        CHECK(reset != 0);
        if (reset) {
            CHECK_EQ(ops_run_bound(&r.c, reset->op, reset->bind, reset->nbind, 0, &res), OPE_OK);
            CHECK_EQ(r.io.e[0x21], 1);
            CHECK_EQ(r.io.d4080_running, 0);
        }
        // MON_SEL live: the register, the layer on, and a layer that is given back by show() (menu close) stays on
        r.set("Picture shown", 1);
        r.apply("Picture shown");
        CHECK_EQ(r.io.e[0x20], 1);
        CHECK(r.vid->visible());
        CHECK_EQ(r.px.last(PX_CTRL), Video::ctrl_value(2, true));
        CHECK_EQ(g_av_layer, 1);                                  // T259 D25 (S14): the VDC shown, the A/V port takes the layer
        r.vid->hide(); r.vid->show();
        CHECK(r.vid->visible());
        // and back: the layer shows the VIC's capture, and show() after a menu brings that one back
        r.set("Picture shown", 0);
        r.apply("Picture shown");
        CHECK_EQ(r.io.e[0x20], 0);
        CHECK(r.vid->visible());
        CHECK_EQ(r.vid->picture(), 1);
        CHECK_EQ(g_av_layer, 0);                                  // D25: the VIC shown, its own raster
        r.vid->hide(); r.vid->show();
        CHECK(r.vid->visible());
        CHECK_EQ(r.vid->picture(), 1);
        CHECK_EQ(r.px.last(PX_CTRL) & 0x0Fu, 7u);
        // a Reset: the core resets MON_SEL, the setting writes the person's choice again before the release
        r.set("Picture shown", 1);
        CHECK_EQ(ops_call(&r.c, "machine.cold_reset", 0, 0, &res), OPE_OK);
        CHECK_EQ(r.io.e[0x20], 1);
        CHECK(r.vid->visible());
        // the monitor-switch key: the core toggles MON_SEL on its own, the service moves the layer
        r.io.e[0x20] = 0;
        CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
        CHECK_EQ(r.vid->picture(), 1);
        CHECK(r.vid->visible());
        CHECK_EQ(g_av_layer, 0);                                  // D25: the key's switch to the VIC moves the A/V port too
        r.io.e[0x20] = 1;
        CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
        CHECK(r.vid->visible());
        CHECK_EQ(g_av_layer, 1);                                  // and back to the VDC
        // the menu is open: the layer is the menu's, the service must not take it back
        r.vid->hide();
        r.c.menu_open = true;
        r.io.e[0x20] = 0;
        CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
        r.io.e[0x20] = 1;
        CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &res), OPE_OK);
        CHECK(!r.vid->visible());
        r.c.menu_open = false;
    }
    // ---- T194 D12: Picture shown = 40 / 80 (the start picture), Auto switch on/off, Auto switch time, the 40/80 hotkey. The rules are proven on the board, not by sims
    // (Alex, 2026-11-09); here the functions the board runs get the register words and the capture's bytes.
    {
        // the settings: defaults, stored and read back, an old "Auto" label
        Rig r;
        r.image();
        CHECK(r.boot());
        int im = r.c.settings->find("Picture shown"), ia = r.c.settings->find("Auto switch"), it = r.c.settings->find("Auto switch time");
        CHECK(im >= 0 && ia >= 0 && it >= 0);
        CHECK_EQ(r.c.settings->value(im), 0);                               // 40 columns
        CHECK_EQ(r.c.settings->value(ia), 1);                               // Auto switch on
        CHECK_EQ(r.c.settings->value(it), 1);                               // 1 s
        CHECK_EQ(c128_desc.settings[im].nvalues, 2);
        CHECK_EQ(c128_desc.settings[it].nvalues, 4);
        CHECK(!strcmp(c128_desc.settings[it].values[0], "0.5 s") && !strcmp(c128_desc.settings[it].values[3], "3 s"));
        CHECK_EQ(r.io.regs[0x64], 0x00); CHECK_EQ(r.io.regs[0x65], 0x00); CHECK_EQ(r.io.regs[0x66], 0xCC); CHECK_EQ(r.io.regs[0x67], 0x01);   // STILL_BASE 0x01CC0000, inside the app's window
        CHECK_EQ(r.io.e[0x20], 0);
        r.set("Picture shown", 1); r.apply("Picture shown");
        r.set("Auto switch", 0); r.apply("Auto switch");
        r.set("Auto switch time", 3); r.apply("Auto switch time");
        CHECK_EQ(r.io.e[0x20], 1);
        Settings back(c128_desc.settings, c128_desc.nsettings, c128_desc.store, &r.fs, "/sd/cores/c128.cfg", 0);
        back.load();
        CHECK_EQ(back.value(back.find("Picture shown")), 1);
        CHECK_EQ(back.value(back.find("Auto switch")), 0);
        CHECK_EQ(back.value(back.find("Auto switch time")), 3);
        // a Reset puts the chosen start picture up again
        CHECK_EQ(ops_call(&r.c, "machine.cold_reset", 0, 0, &res), OPE_OK);
        CHECK_EQ(r.io.e[0x20], 1);
    }
    {
        Rig r;                                                              // an older .cfg with Picture shown=Auto: the label is not in the list, the default (40, Auto switch on) holds
        std::string txt = "Picture shown=Auto\n";
        r.fs.put("/sd/cores/c128.cfg", Bytes(txt.begin(), txt.end()));
        r.st->load();
        CHECK_EQ(r.c.settings->value(r.c.settings->find("Picture shown")), 0);
        CHECK_EQ(r.c.settings->value(r.c.settings->find("Auto switch")), 1);
    }
    // the rig for the rules: frames of 20 ms with the activity words, the capture's slot 0 with a byte the test changes
    struct Run {
        Rig r;
        uint8_t seq = 0, pic = 0;
        uint32_t frames = 0;
        void start(int shown, int auto_on = 1, int tsel = 1)
        {
            r.image();
            CHECK(r.boot());
            r.set("Picture shown", shown); r.apply("Picture shown");
            r.set("Auto switch", auto_on); r.apply("Auto switch");
            r.set("Auto switch time", tsel); r.apply("Auto switch time");
            r.io.regs[0x68] = 0x01;                                        // STILL_STATUS: valid, slot 0, 270 rows
            r.io.regs[0x69] = r.io.regs[0x6A] = r.io.regs[0x6B] = 0;
        }
        int mon() { return r.io.e[0x20]; }
        // ms of frames: vic = register writes, cram = colour RAM writes, vdc = data register writes, newpic: the capture changes every frame
        void go(int ms, int vic, int cram, int vdc, bool newpic = false, int den = 1)
        {
            for (int t = 0; t < ms; t += 20) {
                r.io.delay_ms(20);
                r.io.e[0xD0] = (uint8_t)vic; r.io.e[0xD1] = (uint8_t)cram; r.io.e[0xD2] = (uint8_t)vdc; r.io.e[0xD3] = (uint8_t)den; r.io.e[0xD4] = ++seq;
                frames++;
                r.io.regs[0x69] = (uint8_t)frames; r.io.regs[0x6A] = (uint8_t)(frames >> 8);
                if (newpic) { r.io.ddr[0xCC0000 + 5] = ++pic; }
                OpResult rr;
                CHECK_EQ(ops_call(&r.c, "c128.service", 0, 0, &rr), OPE_OK);
            }
        }
    };
    {   // idle READY in 80 columns stays 80: the IRQ's 23 register writes, a still capture, the VDC written now and then
        Run u; u.start(1);
        u.go(10000, 23, 0, 0);
        CHECK_EQ(u.mon(), 1);
        u.go(10000, 39, 0, 2);
        CHECK_EQ(u.mon(), 1);
    }
    {   // the Robots case: boot in 80, "WAKING UP THE ROBOTS" on the VDC, then the game draws on the VIC: VIC picture one switch time after the last VDC write, not before
        Run u; u.start(1);
        u.go(3000, 23, 0, 0);
        u.go(2000, 23, 0, 40);                                              // the VDC text
        CHECK_EQ(u.mon(), 1);
        u.go(900, 23, 120, 0, true);                                        // the game draws: colour RAM, the picture changes; the VDC has been quiet for 900 ms
        CHECK_EQ(u.mon(), 1);
        u.go(200, 23, 120, 0, true);                                        // 1.1 s of VDC quiet
        CHECK_EQ(u.mon(), 0);
        CHECK_EQ(u.r.vid->picture(), 1);
        u.go(5000, 23, 120, 0, true);                                       // it stays
        CHECK_EQ(u.mon(), 0);
    }
    {   // c128.auto_diag: the board's read-only view of the Auto watching (the Robots sequence, read at each stage)
        Run u; u.start(1);
        u.go(3000, 23, 0, 0);
        u.go(2000, 23, 0, 40);
        u.go(900, 23, 120, 0, true);
        uint32_t rev = 0;
        const char *d = ops_of(&u.r.c)->state(&u.r.c, "c128.auto_diag", &rev);
        CHECK(d != 0);
        CHECK(strstr(d, "shown=1 auto=on") != 0);
        CHECK(strstr(d, "sw=1000") != 0);
        CHECK(strstr(d, "quiet=0 oth=1 dec=-2") != 0);                      // the VIC is active, the VDC has been quiet for 900 ms only
        CHECK(strstr(d, "last(vic=23 cram=120 vdc=0") != 0);
        CHECK(strstr(d, "frv=100 ") != 0);                                  // 2000 ms of 20 ms frames with VDC writes
        u.go(200, 23, 120, 0, true);
        d = ops_of(&u.r.c)->state(&u.r.c, "c128.auto_diag", &rev);
        CHECK(strstr(d, "shown=0 ") != 0);                                  // switched; the watching restarted (counters back at 0 is not claimed, the picture is)
        CHECK(strstr(d, "hash(ok=") != 0 && strstr(d, "still=00") != 0);
    }
    {   // the picture alone (no register or colour RAM write, DMA / RAM-written bitmap) is VIC activity; the same picture again is none
        Run u; u.start(1);
        u.go(3000, 23, 0, 0);
        u.go(3000, 23, 0, 0, false);
        CHECK_EQ(u.mon(), 1);
        u.go(2000, 23, 0, 0, true);
        CHECK_EQ(u.mon(), 0);
    }
    {   // both active: no flicker, over 20 s the picture never changes
        Run u; u.start(1);
        u.go(500, 23, 0, 10);
        for (int i = 0; i < 100; i++) {
            u.go(100, 23, 90, 10, true);
            CHECK_EQ(u.mon(), 1);
        }
        Run w; w.start(0);
        w.go(500, 23, 90, 0, true);
        for (int i = 0; i < 100; i++) {
            w.go(100, 23, 90, 10, true);
            CHECK_EQ(w.mon(), 0);
        }
    }
    {   // and back: the VIC shown, the program goes to the VDC and the VIC goes quiet
        Run u; u.start(0);
        u.go(2000, 23, 90, 0, true);
        CHECK_EQ(u.mon(), 0);
        u.go(900, 23, 0, 30);
        CHECK_EQ(u.mon(), 0);                                               // the VIC was written 0 ms ago... the first frame of this stretch was 20 ms after its last
        u.go(300, 23, 0, 30);
        CHECK_EQ(u.mon(), 1);
    }
    {   // Auto switch off: never
        Run u; u.start(1, 0);
        u.go(3000, 23, 0, 0);
        u.go(10000, 23, 150, 0, true);
        CHECK_EQ(u.mon(), 1);
        Run w; w.start(0, 0);
        w.go(10000, 23, 0, 40);
        CHECK_EQ(w.mon(), 0);
    }
    {   // the switch time: 3 s is not over after 2.5 s, 0.5 s is over after 0.6 s
        Run u; u.start(1, 1, 3);
        u.go(1000, 23, 0, 0);
        u.go(100, 23, 0, 5);
        u.go(2500, 23, 120, 0, true);
        CHECK_EQ(u.mon(), 1);
        u.go(600, 23, 120, 0, true);
        CHECK_EQ(u.mon(), 0);
        Run w; w.start(1, 1, 0);
        w.go(1000, 23, 0, 0);
        w.go(100, 23, 0, 5);
        w.go(600, 23, 120, 0, true);
        CHECK_EQ(w.mon(), 0);
    }
    {   // the hotkey flips by hand, Auto keeps watching: the VIC still draws, the VDC is quiet -> back to the VIC after the switch time, not at once
        Run u; u.start(0);
        u.go(2000, 23, 90, 0, true);
        char line[64];
        HkLoop lp;
        CHECK(lp.perform(&u.r.c, 1u << HKA_CORE, line, sizeof(line)));
        CHECK_EQ(u.mon(), 1);
        CHECK(strstr(line, "80") != 0);
        u.go(900, 23, 90, 0, true);
        CHECK_EQ(u.mon(), 1);
        u.go(300, 23, 90, 0, true);
        CHECK_EQ(u.mon(), 0);
        u.go(300, 23, 0, 0);                                                // the program goes idle (a still picture; the last change is sampled)
        CHECK(lp.perform(&u.r.c, 1u << HKA_CORE, line, sizeof(line)));      // and by hand again, the program idle now: it stays
        CHECK_EQ(u.mon(), 1);
        u.go(5000, 23, 0, 0);
        CHECK_EQ(u.mon(), 1);
        // with Auto off the hotkey still flips
        u.r.set("Auto switch", 0); u.r.apply("Auto switch");
        CHECK(lp.perform(&u.r.c, 1u << HKA_CORE, line, sizeof(line)));
        CHECK_EQ(u.mon(), 0);
        CHECK_EQ(u.r.vid->picture(), 1);
    }
    {   // the hotkey's item and default key in the F8 list; C64 mode shows the VIC, Z80 mode leaves the picture
        CoreDesc o; static Setting store[SETTINGS_MAX];
        CHECK(!hk_extend(&c128_desc, &o, store));
        CHECK_EQ(o.nsettings, c128_desc.nsettings + 1 + HK_NACT + HK_NSYS);   // T305: the system actions (power cycle, power off) are rows too
        int k = -1;
        for (int i = 0; i < o.nsettings; i++) if (!strcmp(o.settings[i].key, "Hotkey picture 40/80")) k = i;
        CHECK(k >= 0);
        if (k >= 0) { CHECK_EQ(o.settings[k].def, 19); CHECK(!strcmp(o.settings[k].label, "Picture 40 / 80")); }   // matrix key D (18) + 1
        uint8_t regs[HK_NREGS]; hk_regs(c128_desc.hotkeys->def, regs);
        CHECK(regs[2 + 18 / 8] & (1u << (18 % 8)));
        Run u; u.start(1);
        u.r.io.status_bits = 0x02;                                          // Z80
        u.go(5000, 23, 150, 0, true);
        CHECK_EQ(u.mon(), 1);
        u.r.io.status_bits = 0x01;                                          // C64 mode
        u.go(100, 23, 0, 0);
        CHECK_EQ(u.mon(), 0);
    }
    // ---- drive A: 1541 and 1581. The tasks of both pieces, the .d81 type, the 1581 ROM, the media slot
    {
        const Task *d81 = 0, *d64 = 0;
        for (int i = 0; i < c128_desc.ntasks; i++) {
            const char *l = c128_desc.tasks[i].label;
            if (l && !strcmp(l, "Create blank D81")) d81 = &c128_desc.tasks[i];
            if (l && !strcmp(l, "Create blank D64")) d64 = &c128_desc.tasks[i];
        }
        CHECK(d64 != 0);
        CHECK(d81 != 0);
        if (d81) {
            CHECK_STR(d81->op, "drive.create");
            CHECK_STR(d81->ask, "Name of the new D81");
            CHECK_STR(d81->ask_state, "drive.suggest.d81");
        }
        bool has81 = false, has_rom81 = false;
        for (int i = 0; i < c128_desc.nfiletypes; i++) has81 = has81 || !strcmp(c128_desc.filetypes[i].ext, ".d81");
        for (int i = 0; i < c128_desc.nroms; i++) has_rom81 = has_rom81 || !strcmp(c128_desc.roms[i].role, "1581 drive");
        CHECK(has81);
        CHECK(has_rom81);
        CHECK(desc_has_capability(&c128_desc, "drive_a"));
        CHECK(desc_has_capability(&c128_desc, "iec"));
        CHECK(desc_has_capability(&c128_desc, "iec_trace"));    // T170: the report reads the bus trace page only for this
        CHECK_EQ(c128_desc.nmedia, 1);
        CHECK_STR(c128_desc.media[0].name, "Drive {Drive Bus ID}:");
        CHECK_STR(c128_desc.roms[0].put_op, "c128.put_rom");
        CHECK_EQ(c128_desc.roms[0].sizes[0], T_ROM_BYTES);
        CHECK(c128_desc.roms[0].required);
        CHECK(!memcmp(c128_desc.id, "C128", 4));
        // T113 5.6: "Restart core" clears the 64 KiB RAM block the application's RAM window reaches (block 1 and the VDC's RAM it does not)
        CHECK_EQ(c128_desc.cold_ram_bytes, 65536u);
    }

    // ---- the USB keyboard's extra keys: every one of the 24 matrix cells has exactly one key (ALT two: left and right), no other code gets
    // one, no C64 key is an extra key; CAPS LOCK, 40/80 and the monitor switch are XSPECIAL bits
    {
        bool cell[3][8] = {};
        uint8_t known[256] = {};
        int n = (int)(sizeof(want) / sizeof(want[0]));
        CHECK_EQ(n, 24);
        for (int i = 0; i < n; i++) {
            for (uint8_t u : { want[i].u0, want[i].u1 }) {
                if (!u) continue;
                C128XKey k;
                CHECK(c128_xkey_for(u, &k));
                CHECK_EQ(k.col, want[i].col);
                CHECK_EQ(k.row, want[i].row);
                CHECK_EQ(c128_xspecial_for(u), 0);
                CHECK(!known[u]);
                known[u] = 1;
            }
            CHECK(!cell[want[i].col][want[i].row]);                          // no two keys on one cell
            cell[want[i].col][want[i].row] = true;
        }
        for (int col = 0; col < 3; col++) for (int row = 0; row < 8; row++) CHECK(cell[col][row]);
        known[0x39] = known[0x44] = known[0x45] = 1;
        CHECK_EQ(c128_xspecial_for(0x39), 0x01);
        CHECK_EQ(c128_xspecial_for(0x44), 0x02);
        CHECK_EQ(c128_xspecial_for(0x45), 0x04);
        for (int u = 0; u < 256; u++) {
            C128XKey k;
            if (!known[u]) {
                CHECK(!c128_xkey_for((uint8_t)u, &k));
                CHECK_EQ(c128_xspecial_for((uint8_t)u), 0);
            } else if (u != 0x39 && u != 0x44 && u != 0x45) {
                CHECK(c128_xkey_for((uint8_t)u, &k));
            }
        }
        // the C64's own keys by name: letters, digits, RETURN, DEL, SPACE, punctuation, F1-F8, HOME, INS, shifts, CTRL, C=, the keypad's / and *
        for (int u = 0x04; u <= 0x38; u++) { C128XKey k; CHECK(!c128_xkey_for((uint8_t)u, &k) || u == 0x29 || u == 0x2B); }
        for (uint8_t u : { 0x28, 0x2A, 0x2C, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x40, 0x41, 0x4A, 0x49, 0x4C, 0x4D, 0xE0, 0xE1, 0xE3, 0xE4, 0xE5, 0xE7, 0x54, 0x55 }) {
            C128XKey k;
            CHECK(!c128_xkey_for(u, &k));
            CHECK_EQ(c128_xspecial_for(u), 0);
        }
        // pressed together: HELP + KP 8 + LINE FEED + NO SCROLL, CAPS LOCK; written to the core's page
        Rig r;
        uint8_t down[] = { 0x4B, 0x60, 0x4E, 0x48, 0x39, 0x04 };
        c128_xkeys_apply(&r.io, down, (int)sizeof(down));
        CHECK_EQ(r.io.e[0x28], 0x03);                                       // K0: rows 0 and 1
        CHECK_EQ(r.io.e[0x29], 0x08);                                       // K1: row 3
        CHECK_EQ(r.io.e[0x2A], 0x80);                                       // K2: row 7
        CHECK_EQ(r.io.e[0x2B], 0x01);
        c128_xkeys_apply(&r.io, down, 0);                                    // all released: the levels fall
        CHECK(r.io.e[0x28] == 0 && r.io.e[0x29] == 0 && r.io.e[0x2A] == 0 && r.io.e[0x2B] == 0);
    }
    // ---- T141 P2, S1/S2: a USB report reaches the extra-key registers through the application's USB hook (rawkeys_usb_report) and the core's poll
    // (engines_poll), not through a direct call of c128_xkeys_apply. Written from the table `want` and the XSPECIAL bits, not read from c128.cc.
    {
        Rig r;
        engines_of(&r.c);
        auto rep = [](uint8_t mods, uint8_t a = 0, uint8_t b = 0, uint8_t c = 0) {
            uint8_t x[8] = { mods, 0, a, b, c, 0, 0, 0 };
            rawkeys_usb_report(x);
        };
        auto poll = [&]() { for (int i = 0; i < 3; i++) engines_poll(&r.c); };
        auto regs = [&](uint8_t k0, uint8_t k1, uint8_t k2, uint8_t sp) {
            return r.io.e[0x28] == k0 && r.io.e[0x29] == k1 && r.io.e[0x2A] == k2 && r.io.e[0x2B] == sp;
        };
        CHECK(!rawkeys_active());                                           // F10 stays a menu key on the C128 (no raw key queue)
        CHECK(regs(0, 0, 0, 0));
        for (int i = 0; i < 24; i++) {
            for (uint8_t u : { want[i].u0, want[i].u1 }) {
                if (!u) continue;
                if (u >= 0xE0) rep((uint8_t)(1u << (u - 0xE0))); else rep(0, u);   // ALT is in the modifier byte
                poll();
                uint8_t k[3] = { 0, 0, 0 };
                k[want[i].col] = (uint8_t)(1u << want[i].row);
                if (!regs(k[0], k[1], k[2], 0)) printf("  press %s (usage %02X): K0..K2 = %02X %02X %02X\n", want[i].name, u, r.io.e[0x28], r.io.e[0x29], r.io.e[0x2A]);
                CHECK(regs(k[0], k[1], k[2], 0));
                rep(0);
                poll();
                if (!regs(0, 0, 0, 0)) printf("  release %s (usage %02X) left a bit\n", want[i].name, u);
                CHECK(regs(0, 0, 0, 0));
            }
        }
        // the special keys: CAPS LOCK, F11 = 40/80, F12 = monitor switch, as levels
        rep(0, 0x39); poll(); CHECK(regs(0, 0, 0, 0x01));
        rep(0, 0x44); poll(); CHECK(regs(0, 0, 0, 0x02));
        rep(0, 0x45); poll(); CHECK(regs(0, 0, 0, 0x04));
        rep(0); poll(); CHECK(regs(0, 0, 0, 0));
        // typing: the letters, digits, RETURN, SPACE, F1, the left shift and CTRL are the C64 matrix's, they set no extra key
        rep(0x02, 0x04, 0x1E, 0x28); poll(); CHECK(regs(0, 0, 0, 0));
        rep(0x01, 0x2C, 0x3A); poll(); CHECK(regs(0, 0, 0, 0));
        rep(0);
        // together: HELP + KP 8 (K0 rows 0, 1), LINE FEED (K1 row 3), left ALT (K2 row 0)
        rep(0x04, 0x4B, 0x60, 0x4E); poll(); CHECK(regs(0x03, 0x08, 0x01, 0));
        rep(0x04, 0x60); poll(); CHECK(regs(0x02, 0, 0x01, 0));              // HELP and LINE FEED up
        rep(0); poll(); CHECK(regs(0, 0, 0, 0));
        // once: the page is written when the keys change, not on every poll
        size_t n0 = r.io.log.size();
        rep(0, 0x29); poll();
        size_t n1 = r.io.log.size();
        CHECK(n1 > n0);
        poll(); poll();
        CHECK_EQ(r.io.log.size(), n1);
        rep(0); poll();
        // SCROLL LOCK is the application's menu key: it is not an extra key and it is not sent
        rep(0, 0x47); poll(); CHECK(regs(0, 0, 0, 0));
        rep(0);
        // the menu: a key down is released in the machine when the menu opens, USB keys go nowhere while it is open, and a key still held at the close
        // is ignored until it has been up
        rep(0, 0x29); poll(); CHECK(regs(0, 0x01, 0, 0));
        rawkeys_menu(&r.c, true);
        CHECK(regs(0, 0, 0, 0));
        rep(0, 0x4B); rawkeys_menu(&r.c, false);                             // HELP is held across the close
        poll(); CHECK(regs(0, 0, 0, 0));
        rep(0, 0x4B, 0x2B); poll(); CHECK(regs(0x08, 0, 0, 0));              // TAB comes, HELP stays ignored
        rep(0); poll(); CHECK(regs(0, 0, 0, 0));
        rep(0, 0x4B); poll(); CHECK(regs(0x01, 0, 0, 0));                    // up once, then pressed: HELP works again
        rep(0); poll();
        // an ErrorRollOver report says nothing: what is down stays down
        rep(0, 0x29); poll();
        { uint8_t x[8] = { 0, 0, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01 }; rawkeys_usb_report(x); }
        poll(); CHECK(regs(0, 0x01, 0, 0));
        rep(0); poll();
    }
    // ---- T140 D24 item 3: the System Mode. Four values (PAL, NTSC, PAL-60, NTSC-50 in the order of t_video_mode); each one hands the host's PLL the mode (the call a
    // change of the Picture makes) and writes C64_VIDEOFORMAT with the bits host/mode_ctl.v turns into the vmode the core (and the analogue encoder: c128_avout.v, PAL
    // 4.43361875 MHz in 0 and 2, NTSC 3.579545 MHz in 1 and 3) runs in. The chain from the byte to vmode is checked against mode_ctl.v's own line.
    {
        int si = -1;
        for (int i = 0; i < c128_desc.nsettings; i++) if (!strcmp(c128_desc.settings[i].key, "System Mode")) si = i;
        CHECK(si >= 0);
        if (si >= 0) {
            CHECK_EQ(c128_desc.settings[si].nvalues, 4);
            CHECK_STR(c128_desc.settings[si].values[0], "PAL");
            CHECK_STR(c128_desc.settings[si].values[1], "NTSC");
            CHECK_STR(c128_desc.settings[si].values[2], "PAL-60");
            CHECK_STR(c128_desc.settings[si].values[3], "NTSC-50");
            CHECK_EQ(c128_desc.settings[si].when, WHEN_LIVE);
        }
        // mode_ctl.v: the requested vmode is {b5 != b0, b0} of the format byte (any other line there and this model is stale)
        {
            std::string path = std::string(COREAPP_DIR) + "/../host/mode_ctl.v";
            FILE *f = fopen(path.c_str(), "r");
            CHECK(f != 0);
            bool found = false;
            char line[400];
            while (f && fgets(line, sizeof(line), f)) {
                if (strstr(line, "wire [1:0] fmt_mode = {fmt_s2[5] != fmt_s2[0], fmt_s2[0]};")) found = true;
            }
            if (f) fclose(f);
            CHECK(found);
        }
        static const uint8_t fmt_want[4] = { 0x00, 0x2B, 0x2A, 0x01 };     // u64.h: CYCLES_65 0x20, NTSC_FREQ 0x08, 60_HZ 0x02, NTSC_ENCODING 0x01
        Rig r;
        r.image();
        CHECK(r.boot());
        CHECK_EQ(r.io.vfmt, 0);                                              // the start applies the stored value: PAL
        for (int m : { 1, 2, 3, 0, 1 }) {
            g_applied.clear();
            r.set("System Mode", m);
            r.apply("System Mode");
            CHECK_EQ(r.io.vfmt, fmt_want[m]);
            int vmode = (((r.io.vfmt >> 5) & 1) != (r.io.vfmt & 1) ? 2 : 0) | (r.io.vfmt & 1);   // mode_ctl.v's expression
            CHECK_EQ(vmode, m);
            CHECK_EQ(g_applied.size(), 1u);                                  // the host's PLL was given the mode once ...
            if (g_applied.size() == 1) CHECK_EQ(g_applied[0].first, m);
            int s = -1, h = -1;
            CHECK(video_unpack(video_current, &s, &h));                      // ... and the application knows it (a later Picture change keeps the system)
            CHECK_EQ(s, m);
            {   // the Picture page's foot line names the System Mode as it is (PAL-60 is not "NTSC 60 Hz"), not the 50 / 60 Hz family the gateware takes
                static const char *const sysname[4] = { "PAL 50 Hz", "NTSC 60 Hz", "PAL 60 Hz", "NTSC 50 Hz" };
                PictureModes pm;
                picture_modes(&r.c, &pm);
                char foot[240];
                picmodes_info(&pm, foot, sizeof(foot));
                std::string want = std::string("The rate follows the System Mode: ") + sysname[m] + ".";
                CHECK(strstr(foot, want.c_str()) != 0);
            }
            // the same value again: no second PLL change (the screen would lose its sync), the format byte is rewritten harmlessly
            g_applied.clear();
            r.apply("System Mode");
            CHECK(g_applied.empty());
            CHECK_EQ(r.io.vfmt, fmt_want[m]);
        }
        // a Picture change after NTSC keeps NTSC
        r.set("System Mode", 1);
        r.apply("System Mode");
        g_applied.clear();
        picture_apply(&r.c, 2);                                              // 720p
        CHECK(!g_applied.empty());
        if (!g_applied.empty()) CHECK_EQ(g_applied.back().first, 1);
        // the stored choice is applied at the next start
        {
            Rig q;
            q.image();
            q.set("System Mode", 3);
            CHECK(q.boot());
            CHECK_EQ(q.io.vfmt, 0x01);
        }
    }

    // ---- T185 D4: the ROM set. The kit's parts are synthetic (the C64 part: CBMBASIC at offset 4, reset vector $FCE2; the C64 KERNAL alone: vector $FCE2;
    // the C128 part: no BASIC, vector $FF3D); no ROM byte of any machine is in this file. The files are SELECTED by the person (the use_jiffy_* operations
    // behind the settings rows and the browser's file actions); nothing is searched by name.
    {
        auto c64part = [](int role) { Bytes v = pattern(role, 16384); memcpy(&v[4], "CBMBASIC", 8); v[0x3FFC] = 0xE2; v[0x3FFD] = 0xFC; return v; };
        auto c64k8 = [](int role) { Bytes v = pattern(role, 8192); v[0x1FFC] = 0xE2; v[0x1FFD] = 0xFC; return v; };
        auto c128part = [](int role) { Bytes v = pattern(role, 16384); memset(&v[4], 0x11, 8); v[0x3FFC] = 0x3D; v[0x3FFD] = 0xFF; return v; };
        auto cat = [](Bytes a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); return a; };
        const char *K = "/usb0/kit/";
        auto put = [&](Rig &r, const char *name, const Bytes &b) { r.fs.put(std::string(K) + name, b); };
        auto path = [&](const char *name) { return std::string(K) + name; };
        // the selection as the settings row / the file action makes it
        auto sel = [&](Rig &r, const char *op, const char *name, OpResult *o) {
            memset(o, 0, sizeof(*o));
            std::string full = path(name);                              // the argument points into it: it must outlive the call
            OpIn in = in_str("path", full.c_str());
            return ops_call(&r.c, op, &in, 1, o);
        };
        auto txt = [&](Rig &r, const char *key) { return std::string(r.st->text(r.st->find(key))); };
        auto setrom = [&](Rig &r, int v, OpResult *o) {
            memset(o, 0, sizeof(*o));
            r.set("ROM set", v);
            OpIn in = in_int("value", v);
            ops_call(&r.c, "c128.set_romset", &in, 1, o);
        };
        Bytes std1 = pattern(1, T_ROM_BYTES);
        Bytes want = std1;                                                  // the standard image with the kit's 16 KiB parts over their regions
        { Bytes a = c64part(2), b = c128part(3); memcpy(&want[0], a.data(), 16384); memcpy(&want[0x4000], b.data(), 16384); }

        // the rows: kind 3, WHEN_RESET, nothing selected by default, the ROM set itself Standard by default
        {
            const char *keys[4] = { "JiffyDOS C128 ROM", "JiffyDOS C64 ROM", "JiffyDOS 1541 ROM", "JiffyDOS 1581 ROM" };
            const char *ops[4] = { "c128.use_jiffy_c128", "c128.use_jiffy_c64", "c128.use_jiffy_1541", "c128.use_jiffy_1581" };   // (the 1571 row, T170 F4, has its own scenario below)
            for (int k = 0; k < 4; k++) {
                int idx = -1;
                for (int i = 0; i < c128_desc.nsettings; i++) if (!strcmp(c128_desc.settings[i].key, keys[k])) idx = i;
                CHECK(idx >= 0);
                if (idx >= 0) {
                    CHECK_EQ(c128_desc.settings[idx].kind, 3);
                    CHECK_EQ(c128_desc.settings[idx].when, WHEN_RESET);
                    CHECK_STR(c128_desc.settings[idx].apply, ops[k]);
                    CHECK_STR(c128_desc.settings[idx].values[0], "");
                }
            }
            for (int i = 0; i < c128_desc.nsettings; i++) if (!strcmp(c128_desc.settings[i].key, "ROM set")) { CHECK_EQ(c128_desc.settings[i].def, 0); CHECK_EQ(c128_desc.settings[i].when, WHEN_RESET); CHECK_STR(c128_desc.settings[i].values[0], "Standard"); }
        }
        // Stock (the default): the image byte-identical to the file, written once, flushed once; the kit files lying in the roms folder under the old names
        // are NOT taken (no search); nothing is said, no kit file is read
        {
            Rig r;
            r.image();
            r.fs.put("/usb0/roms/c128/jiffydos_c64.bin", c64part(2));
            r.fs.put("/usb0/roms/c128/jiffydos_c128.bin", c128part(3));
            CHECK(r.boot());
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == std1);
            CHECK_EQ(r.io.dw.size(), 1u);
            CHECK_EQ(r.io.flushes, 1);
            CHECK_EQ(r.io.chr_writes, 8192);
            CHECK_EQ(r.c.notice[0], 0);
            CHECK(!r.c.notice_pending);
            // JiffyDOS chosen, nothing selected: the files lying there are still not taken; the line says so; the machine runs on the standard image
            Rig j;
            j.image();
            j.fs.put("/usb0/roms/c128/jiffydos_c64.bin", c64part(2));
            j.fs.put("/usb0/roms/c128/jiffydos_c128.bin", c128part(3));
            j.set("ROM set", 1);
            CHECK(j.boot());
            CHECK(j.window(T_ROM_WIN, T_ROM_BYTES) == std1);
            CHECK(j.c.started);
            CHECK(strstr(j.c.notice, "no file selected, the machine starts Stock") != 0);
            CHECK(j.c.notice_pending);
        }
        // the selection: each accepted size, kept in the setting (and the .cfg), taken at the start with ROM set JiffyDOS, the parts at their offsets
        {
            Rig r;
            r.image();
            put(r, "c64.bin", c64part(2));
            put(r, "c128.bin", c128part(3));
            OpResult o;
            CHECK_EQ(sel(r, "c128.use_jiffy_c128", "c128.bin", &o), OPE_OK);
            CHECK(strstr(o.msg, "c128.bin selected") != 0);
            CHECK_EQ(sel(r, "c128.use_jiffy_c64", "c64.bin", &o), OPE_OK);
            CHECK_STR(txt(r, "JiffyDOS C128 ROM").c_str(), "/usb0/kit/c128.bin");
            CHECK_STR(txt(r, "JiffyDOS C64 ROM").c_str(), "/usb0/kit/c64.bin");
            Settings again(c128_desc.settings, c128_desc.nsettings, c128_desc.store, &r.fs, "/sd/cores/c128.cfg", 0);
            again.load();
            CHECK_STR(again.text(again.find("JiffyDOS C128 ROM")), "/usb0/kit/c128.bin");
            // selected but Stock chosen: the window keeps the standard image and nothing is said
            CHECK(r.boot());
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == std1);
            CHECK_EQ(r.c.notice[0], 0);
            setrom(r, 1, &o);                                                // the window follows at once
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == want);
            CHECK(strstr(o.msg, "JiffyDOS C128 ROM not selected") == 0 && strstr(o.msg, "JiffyDOS C64 ROM not selected") == 0);
            setrom(r, 0, &o);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == std1);
            CHECK_EQ(o.msg[0], 0);
            // a start with JiffyDOS: the parts by sha-free byte compare, the characters written once, flush after the last write and before the release
            Rig j;
            j.image();
            put(j, "c64.bin", c64part(2));
            put(j, "c128.bin", c128part(3));
            sel(j, "c128.use_jiffy_c128", "c128.bin", &o);
            sel(j, "c128.use_jiffy_c64", "c64.bin", &o);
            j.set("ROM set", 1);
            CHECK(j.boot());
            CHECK(j.window(T_ROM_WIN, T_ROM_BYTES) == want);
            CHECK_EQ(j.io.chr_writes, 8192);
            CHECK(memcmp(j.io.chr, std1.data() + 0x10000, 8192) == 0);
            int w_last = -1, f_last = -1, rel = -1;
            for (size_t i = 0; i < j.io.events.size(); i++) {
                if (j.io.events[i] == "ddr_write") w_last = (int)i;
                if (j.io.events[i] == "flush") f_last = (int)i;
                if (j.io.events[i] == "mode_unreset") rel = (int)i;
            }
            CHECK(w_last >= 0 && f_last > w_last && rel > f_last);
            // the C128DCR kit's one file (32768: the C64 part first) does the work of both
            Rig d;
            d.image();
            put(d, "dcr.bin", cat(c64part(2), c128part(3)));
            CHECK_EQ(sel(d, "c128.use_jiffy_c128", "dcr.bin", &o), OPE_OK);
            d.set("ROM set", 1);
            CHECK(d.boot());
            CHECK(d.window(T_ROM_WIN, T_ROM_BYTES) == want);
            // the C128 part alone: the C64 part stays standard, and the message says so
            Rig h;
            h.image();
            put(h, "c128.bin", c128part(3));
            sel(h, "c128.use_jiffy_c128", "c128.bin", &o);
            h.set("ROM set", 1);
            CHECK(h.boot());
            Bytes hwant = std1;
            memcpy(&hwant[0x4000], c128part(3).data(), 16384);
            CHECK(h.window(T_ROM_WIN, T_ROM_BYTES) == hwant);
            CHECK(strstr(h.c.notice, "not selected") == 0 && h.c.notice[0] == 0);   // an unselected part is no notice
            // the C64 part alone: without the C128 part the whole image stays standard
            Rig a;
            a.image();
            put(a, "c64.bin", c64part(2));
            sel(a, "c128.use_jiffy_c64", "c64.bin", &o);
            a.set("ROM set", 1);
            CHECK(a.boot());
            CHECK(a.window(T_ROM_WIN, T_ROM_BYTES) == std1);
            CHECK(strstr(a.c.notice, "not selected") == 0 && a.c.notice[0] == 0);
            // the window held the standard image all along: choosing Standard writes nothing again
            size_t dwa = a.io.dw.size();
            setrom(a, 0, &o);
            CHECK_EQ(a.io.dw.size(), dwa);
            CHECK_EQ(o.msg[0], 0);
            // the C64 KERNAL alone (8192): at +0x2000, the BASIC half of the C64 part stays standard
            Rig k;
            k.image();
            put(k, "k8.bin", c64k8(4));
            put(k, "c128.bin", c128part(3));
            CHECK_EQ(sel(k, "c128.use_jiffy_c64", "k8.bin", &o), OPE_OK);
            sel(k, "c128.use_jiffy_c128", "c128.bin", &o);
            k.set("ROM set", 1);
            CHECK(k.boot());
            Bytes kwant = std1;
            memcpy(&kwant[0x2000], c64k8(4).data(), 8192);
            memcpy(&kwant[0x4000], c128part(3).data(), 16384);
            Bytes kw = k.window(T_ROM_WIN, T_ROM_BYTES);
            CHECK(kw == kwant);
            CHECK(memcmp(&kw[0], &std1[0], 0x2000) == 0);                    // nothing lands at +0x0000
            // clearing: "" selects nothing again
            { OpIn in = in_str("path", ""); CHECK_EQ(ops_call(&k.c, "c128.use_jiffy_c64", &in, 1, &o), OPE_OK); }
            CHECK_STR(txt(k, "JiffyDOS C64 ROM").c_str(), "");
            CHECK(strstr(o.msg, "no file selected") != 0);
        }
        // a selected file that is gone at the start: that part stays Stock, the line gives the reason
        {
            Rig r;
            r.image();
            put(r, "c64.bin", c64part(2));
            put(r, "c128.bin", c128part(3));
            OpResult o;
            sel(r, "c128.use_jiffy_c128", "c128.bin", &o);
            sel(r, "c128.use_jiffy_c64", "c64.bin", &o);
            r.fs.files.erase(path("c64.bin"));
            r.set("ROM set", 1);
            CHECK(r.boot());
            Bytes hwant = std1;
            memcpy(&hwant[0x4000], c128part(3).data(), 16384);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == hwant);
            CHECK(strstr(r.c.notice, "JiffyDOS C64 ROM: cannot open the file") != 0);
            r.fs.files.erase(path("c128.bin"));
            setrom(r, 1, &o);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == std1);
            CHECK(strstr(o.msg, "JiffyDOS C128 ROM: cannot open the file") != 0);
        }
        // refused sizes and contents: the reason, nothing kept, nothing written
        {
            Rig r;
            r.image();
            CHECK(r.boot());
            size_t dws = r.io.dw.size();
            OpResult o;
            Bytes bad = c128part(3); bad[0x3FFD] = 0x80;
            put(r, "s16383", Bytes(16383, 0x55));
            put(r, "s8192", Bytes(8192, 0x55));
            put(r, "zero", Bytes(16384, 0x00));
            put(r, "c64part", c64part(2));
            put(r, "c128part", c128part(3));
            put(r, "badvec", bad);
            { Bytes k = c64k8(4); k[0x1FFC] = 0x3D; k[0x1FFD] = 0xFF; put(r, "k8bad", k); }
            put(r, "s16384", Bytes(16384, 1));
            put(r, "dcr_rev", cat(c128part(3), c64part(2)));
            put(r, "k8ok", c64k8(4));
            struct Ref { const char *op, *file, *word; int rc; };
            Ref refs[] = {
                { "c128.use_jiffy_c128", "s16383", "16383 bytes", OPE_FAILED },
                { "c128.use_jiffy_c128", "s8192", "8192 bytes", OPE_FAILED },
                { "c128.use_jiffy_c128", "zero", "empty", OPE_FAILED },
                { "c128.use_jiffy_c128", "c64part", "C64 part", OPE_FAILED },
                { "c128.use_jiffy_c128", "badvec", "reset vector", OPE_FAILED },
                { "c128.use_jiffy_c128", "dcr_rev", "C64", OPE_FAILED },
                { "c128.use_jiffy_c128", "k8ok", "8192 bytes", OPE_FAILED },
                { "c128.use_jiffy_c64", "c128part", "no C64 BASIC", OPE_FAILED },
                { "c128.use_jiffy_c64", "s16383", "16383 bytes", OPE_FAILED },
                { "c128.use_jiffy_c64", "k8bad", "$FCE2", OPE_FAILED },
                { "c128.use_jiffy_1541", "s16383", "16383 bytes", OPE_FAILED },
                { "c128.use_jiffy_1541", "zero", "empty", OPE_FAILED },
                { "c128.use_jiffy_1581", "s16384", "32768", OPE_FAILED },
                { "c128.use_jiffy_c128", "nofile", "cannot open", OPE_FAILED },
            };
            for (size_t i = 0; i < sizeof(refs) / sizeof(refs[0]); i++) {
                CHECK_EQ(sel(r, refs[i].op, refs[i].file, &o), refs[i].rc);
                if (!strstr(o.msg, refs[i].word)) { printf("  refusal %zu (%s %s): \"%s\"\n", i, refs[i].op, refs[i].file, o.msg); }
                CHECK(strstr(o.msg, refs[i].word) != 0);
                CHECK(strstr(o.msg, refs[i].file) != 0);                     // the file's name is in the line
            }
            CHECK_STR(txt(r, "JiffyDOS C128 ROM").c_str(), "");
            CHECK_STR(txt(r, "JiffyDOS C64 ROM").c_str(), "");
            CHECK_STR(txt(r, "JiffyDOS 1541 ROM").c_str(), "");
            CHECK_STR(txt(r, "JiffyDOS 1581 ROM").c_str(), "");
            CHECK_EQ(r.io.dw.size(), dws);
            // control: the right file in the same place is taken
            CHECK_EQ(sel(r, "c128.use_jiffy_c128", "c128part", &o), OPE_OK);
            CHECK_STR(txt(r, "JiffyDOS C128 ROM").c_str(), "/usb0/kit/c128part");
            // a refused file replaces nothing already selected
            CHECK_EQ(sel(r, "c128.use_jiffy_c128", "badvec", &o), OPE_FAILED);
            CHECK_STR(txt(r, "JiffyDOS C128 ROM").c_str(), "/usb0/kit/c128part");
        }
        // drives: the 1541 and 1581 ROMs selected; with JiffyDOS drive A holds the JiffyDOS ROM of its type, with Stock the stock one; not selected: the line, stock
        {
            Bytes s41 = pattern(5, 32768), j41 = pattern(7, 32768), s81 = pattern(6, 32768), j81 = pattern(8, 32768);
            auto rig = [&](bool j41f, bool j81f, bool kit = true) {
                Rig *r = new Rig();
                r->io.dm.multi = true;
                r->image();
                OpResult o;
                if (kit) { put(*r, "c64.bin", c64part(2)); put(*r, "c128.bin", c128part(3)); sel(*r, "c128.use_jiffy_c64", "c64.bin", &o); sel(*r, "c128.use_jiffy_c128", "c128.bin", &o); }
                r->fs.put("/usb0/a.d81", Bytes(819200, 0));
                r->fs.put("/usb0/a.d64", Bytes(174848, 0));
                r->fs.put("/usb0/roms/c128/1541.rom", s41);
                r->fs.put("/usb0/roms/c128/1581.rom", s81);
                if (j41f) { put(*r, "j41.bin", j41); CHECK_EQ(sel(*r, "c128.use_jiffy_1541", "j41.bin", &o), OPE_OK); }
                if (j81f) { put(*r, "j81.bin", j81); CHECK_EQ(sel(*r, "c128.use_jiffy_1581", "j81.bin", &o), OPE_OK); }
                return r;
            };
            Rig *r = rig(true, true);
            CHECK(r->boot());
            CHECK(r->io.dm.rom() == s41);                                    // Stock, the selection made: stock
            OpResult o;
            setrom(*r, 1, &o);
            CHECK(r->io.dm.rom() == j41);
            CHECK_EQ(o.msg[0], 0);
            OpIn m1[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d81"), in_str("mode", "rw") };
            CHECK_EQ(ops_call(&r->c, "drive.mount", m1, 3, &res), OPE_OK);
            CHECK(r->io.dm.rom() == j81);
            setrom(*r, 0, &o);
            CHECK(r->io.dm.rom() == s81);
            setrom(*r, 1, &o);
            CHECK(r->io.dm.rom() == j81);
            OpIn m2[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d64"), in_str("mode", "rw") };
            CHECK_EQ(ops_call(&r->c, "drive.mount", m2, 3, &res), OPE_OK);
            CHECK(r->io.dm.rom() == j41);
            setrom(*r, 0, &o);
            CHECK(r->io.dm.rom() == s41);
            delete (CbmDrive *)r->c.drive; r->c.drive = 0;
            delete r;
            // the start with JiffyDOS: the drive holds the JiffyDOS ROM from the first cycle
            r = rig(true, true);
            r->set("ROM set", 1);
            CHECK(r->boot());
            CHECK(r->io.dm.rom() == j41);
            delete (CbmDrive *)r->c.drive; r->c.drive = 0;
            delete r;
            // JiffyDOS chosen, no 1541 file selected: no line, the stock ROM stays; the 1581's file is taken
            r = rig(false, true);
            CHECK(r->boot());
            setrom(*r, 1, &o);
            CHECK(strstr(o.msg, "not selected") == 0);
            CHECK(r->io.dm.rom() == s41);
            CHECK_EQ(ops_call(&r->c, "drive.mount", m1, 3, &res), OPE_OK);
            setrom(*r, 1, &o);
            CHECK(r->io.dm.rom() == j81);
            delete (CbmDrive *)r->c.drive; r->c.drive = 0;
            delete r;
            // nothing selected at all: one line, Stock everywhere
            r = rig(false, false, false);
            CHECK(r->boot());
            setrom(*r, 1, &o);
            CHECK_STR(o.msg, "ROM set JiffyDOS: no file selected, the machine starts Stock");
            CHECK(r->io.dm.rom() == s41);
            delete (CbmDrive *)r->c.drive; r->c.drive = 0;
            delete r;
            // T170 D8 decision 2 (JiffyDOS wins): 1571.rom is there; ROM set JiffyDOS = drive A is the 1541 with its JiffyDOS ROM, Standard = the 1571
            {
                Bytes s71 = pattern(9, 32768);
                for (int start_jiffy = 0; start_jiffy < 2; start_jiffy++) {
                    Rig *q = rig(true, true);
                    q->io.dm.has1571 = true;
                    q->fs.put("/usb0/roms/c128/1571.rom", s71);
                    if (start_jiffy) q->set("ROM set", 1);
                    CHECK(q->boot());
                    CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), start_jiffy ? "1541" : "1571");
                    CHECK(q->io.dm.rom() == (start_jiffy ? j41 : s71));
                    OpResult q2;
                    setrom(*q, start_jiffy ? 0 : 1, &q2);                    // the other way
                    CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), start_jiffy ? "1571" : "1541");
                    CHECK(q->io.dm.rom() == (start_jiffy ? s71 : j41));
                    setrom(*q, start_jiffy ? 1 : 0, &q2);                    // and back
                    CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), start_jiffy ? "1541" : "1571");
                    CHECK(q->io.dm.rom() == (start_jiffy ? j41 : s71));
                    // "Set as 1541 ROM" with JiffyDOS set takes effect (the 1541 stays, the answer says what runs); under Standard the 1571 keeps the drive and the answer says so
                    Bytes n41 = pattern(21, 32768);
                    q->fs.put("/usb0/n41.rom", n41);
                    OpIn sp[1] = { in_str("path", "/usb0/n41.rom") };
                    OpResult q3;
                    CHECK_EQ(ops_call(&q->c, "c128.set_drive_rom", sp, 1, &q3), OPE_OK);
                    if (start_jiffy) {
                        CHECK(strstr(q3.msg, "runs the 1541 (JiffyDOS ROM)") != 0);
                        CHECK(q->io.dm.rom() == j41);
                    } else {
                        CHECK(strstr(q3.msg, "runs the 1571") != 0);
                        CHECK(q->io.dm.rom() == s71);
                        setrom(*q, 1, &q2);                                  // the browser's file is the stock 1541 ROM now: JiffyDOS still wins
                        CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), "1541");
                        CHECK(q->io.dm.rom() == j41);
                    }
                    // a .d64 in the drive is one-sided: the ROM set's switch to JiffyDOS still takes drive A to the 1541 (review 12-06: sides() is the drive's capacity)
                    setrom(*q, 0, &q2);
                    CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), "1571");
                    q->fs.put("/usb0/one.d64", Bytes(174848, 0));
                    OpIn md[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/one.d64"), in_str("mode", "rw") };
                    OpResult qm;
                    CHECK_EQ(ops_call(&q->c, "drive.mount", md, 3, &qm), OPE_OK);
                    setrom(*q, 1, &q2);
                    CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), "1541");
                    CHECK(q->io.dm.rom() == j41);
                    CHECK(strstr(q2.msg, "Eject the .d71") == 0);
                    delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                    delete q;
                }
            }
            // T170 D10 S7: JiffyDOS on the 1571. ROM set JiffyDOS with jiffydos_1571.bin in the roms folder: drive A is the 1571 with that ROM; without the file the 1541 with the
            // JiffyDOS 1541 ROM (D8). Standard: the 1571 with 1571.rom either way. A .d71 and a .d64 are mounted under each. The chip's value (D9, S6) is the state `hw.drive_a` (the SDK's hardware chip, D11).
            {
                Bytes s71 = pattern(9, 32768), j71 = pattern(11, 32768);
                for (int with_file = 0; with_file < 2; with_file++) {
                    for (int start_jiffy = 0; start_jiffy < 2; start_jiffy++) {
                        Rig *q = rig(true, true);
                        q->io.dm.has1571 = true;
                        q->fs.put("/usb0/roms/c128/1571.rom", s71);
                        if (with_file) q->fs.put("/usb0/roms/c128/jiffydos_1571.bin", j71);
                        q->fs.put("/usb0/a.d71", Bytes(349696, 0));
                        if (start_jiffy) q->set("ROM set", 1);
                        CHECK(q->boot());
                        const bool is71 = !start_jiffy || with_file;
                        CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), is71 ? "1571" : "1541");
                        CHECK_STR(ops_state(&q->c, "hw.drive_a"), is71 ? "1571" : "1541");
                        CHECK(q->io.dm.rom() == (!start_jiffy ? s71 : with_file ? j71 : j41));
                        OpResult q2;
                        setrom(*q, start_jiffy ? 0 : 1, &q2);                // the other ROM set
                        const bool now71 = start_jiffy || with_file;
                        CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), now71 ? "1571" : "1541");
                        CHECK(q->io.dm.rom() == (start_jiffy ? s71 : with_file ? j71 : j41));
                        setrom(*q, start_jiffy ? 1 : 0, &q2);                // and back
                        CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), is71 ? "1571" : "1541");
                        CHECK(q->io.dm.rom() == (!start_jiffy ? s71 : with_file ? j71 : j41));
                        // a .d64 mounts under each; a .d71 under the 1571 and is refused by the pinned 1541; the type follows the image (a .d81 makes the 1581)
                        OpIn m64[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d64"), in_str("mode", "rw") };
                        OpResult q4;
                        CHECK_EQ(ops_call(&q->c, "drive.mount", m64, 3, &q4), OPE_OK);
                        CHECK_STR(ops_state(&q->c, "hw.drive_a"), is71 ? "1571" : "1541");
                        OpIn m71[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d71"), in_str("mode", "rw") };
                        OpResult q5;
                        if (is71) {
                            CHECK_EQ(ops_call(&q->c, "drive.mount", m71, 3, &q5), OPE_OK);
                            CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1571");
                        } else {
                            CHECK(ops_call(&q->c, "drive.mount", m71, 3, &q5) != OPE_OK);
                            CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1541");
                        }
                        OpIn m81[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d81"), in_str("mode", "rw") };
                        OpResult q6;
                        CHECK_EQ(ops_call(&q->c, "drive.mount", m81, 3, &q6), OPE_OK);
                        CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1581");
                        // the JiffyDOS 1571 file put by hand (the maintenance page's put operation) unpins the 1541 at once: with a .d64 in (the .d81 made the drive a 1581,
                        // an eject leaves it so), drive A is the 1571 with that ROM
                        if (!with_file && start_jiffy) {
                            OpIn md[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d64"), in_str("mode", "rw") };
                            OpResult q8;
                            CHECK_EQ(ops_call(&q->c, "drive.mount", md, 3, &q8), OPE_OK);
                            CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1541");
                            OpIn pj = in_blob("data", j71.data(), (uint32_t)j71.size());
                            OpResult q7;
                            CHECK_EQ(ops_call(&q->c, "c128.put_drive_rom_jiffy1571", &pj, 1, &q7), OPE_OK);
                            CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), "1571");
                            CHECK(q->io.dm.rom() == j71);
                        }
                        delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                        delete q;
                    }
                }
            }
            // T170 F4 (board 2026-12-06): the settings row "JiffyDOS 1571 ROM" / the file action "Use as JiffyDOS 1571 ROM" (op c128.use_jiffy_1571) picks the JiffyDOS 1571 ROM by its file, as the
            // 1541 and 1581 rows do. ROM set JiffyDOS with the file picked: drive A is the 1571 with that ROM (also against a JiffyDOS 1541 ROM, which the 1571 outranks), Standard: the 1571 with
            // its stock ROM; a file of the wrong size is refused and changes nothing; clearing the row takes the ROM away again (the 1541 with its JiffyDOS ROM comes back).
            {
                Bytes s71 = pattern(9, 32768), j71 = pattern(11, 32768);
                for (int start_jiffy = 0; start_jiffy < 2; start_jiffy++) {
                    Rig *q = rig(true, true);
                    q->io.dm.has1571 = true;
                    q->fs.put("/usb0/roms/c128/1571.rom", s71);
                    q->fs.put("/usb0/kit/j71.bin", j71);
                    q->fs.put("/usb0/kit/j41.bin", pattern(13, 32768));
                    q->fs.put("/usb0/kit/short.bin", pattern(14, 16384));
                    if (start_jiffy) q->set("ROM set", 1);
                    CHECK(q->boot());
                    CHECK(q->st->find("JiffyDOS 1571 ROM") >= 0);
                    auto use = [&](const char *op, const char *path, OpResult *res) {
                        memset(res, 0, sizeof(*res));
                        OpIn in = in_str("path", path);
                        return ops_call(&q->c, op, &in, 1, res);
                    };
                    OpResult u;
                    const Bytes before = q->io.dm.rom();
                    CHECK_EQ(use("c128.use_jiffy_1541", "/usb0/kit/j41.bin", &u), OPE_OK);
                    CHECK_EQ(use("c128.use_jiffy_1571", "/usb0/kit/short.bin", &u), OPE_FAILED);          // 16384 bytes: the row takes 32768 only
                    CHECK(strstr(u.msg, "32768") != 0);
                    CHECK_STR(q->st->text(q->st->find("JiffyDOS 1571 ROM")), "");
                    CHECK(q->io.dm.rom() == before);                                                         // nothing changed
                    CHECK_EQ(use("c128.use_jiffy_1571", "/usb0/kit/j71.bin", &u), OPE_OK);
                    CHECK_STR(q->st->text(q->st->find("JiffyDOS 1571 ROM")), "/usb0/kit/j71.bin");
                    CHECK_STR(((CbmDrive *)q->c.drive)->type_name(), "1571");
                    CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1571");
                    CHECK(q->io.dm.rom() == (start_jiffy ? j71 : s71));                                      // the ROM set chooses which of the two runs
                    OpResult q2;
                    setrom(*q, start_jiffy ? 0 : 1, &q2);                                                    // the other ROM set
                    CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1571");
                    CHECK(q->io.dm.rom() == (start_jiffy ? s71 : j71));
                    setrom(*q, 1, &q2);
                    CHECK(q->io.dm.rom() == j71);
                    {   // T170 F4 S2: a refused file leaves the previous row value and the drive as they are
                        const Bytes keep = q->io.dm.rom();
                        CHECK_EQ(use("c128.use_jiffy_1571", "/usb0/kit/short.bin", &u), OPE_FAILED);
                        CHECK_STR(q->st->text(q->st->find("JiffyDOS 1571 ROM")), "/usb0/kit/j71.bin");
                        CHECK(q->io.dm.rom() == keep);
                    }
                    CHECK_EQ(use("c128.use_jiffy_1571", "", &u), OPE_OK);                                    // cleared: the JiffyDOS 1541 ROM comes back (the 1541, pinned)
                    setrom(*q, 1, &q2);
                    CHECK_STR(ops_state(&q->c, "hw.drive_a"), "1541");
                    delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                    delete q;
                }
            }
            // T170 F4 B1/S1: the row survives a restart (a new rig on the stored .cfg), and clearing it gives a jiffydos_1571.bin of the roms folder back
            {
                Bytes s41 = pattern(5, 32768), s71 = pattern(9, 32768), j71 = pattern(11, 32768), jf = pattern(17, 32768);
                for (int variant = 0; variant < 3; variant++) {                    // 0: JiffyDOS, 1: Standard with 1571.rom, 2: Standard without 1571.rom
                    Rig *q = new Rig();
                    q->io.dm.multi = true; q->io.dm.has1571 = true;
                    q->image();
                    if (variant != 2) q->fs.put("/usb0/roms/c128/1571.rom", s71);
                    q->fs.put("/usb0/roms/c128/1541.rom", s41);
                    q->fs.put("/usb0/kit/j71.bin", j71);
                    if (variant == 0) q->set("ROM set", 1);
                    CHECK(q->boot());
                    OpIn in = in_str("path", "/usb0/kit/j71.bin");
                    OpResult u;
                    CHECK_EQ(ops_call(&q->c, "c128.use_jiffy_1571", &in, 1, &u), OPE_OK);
                    Rig *n = new Rig();
                    n->io.dm.multi = true; n->io.dm.has1571 = true;
                    n->fs.files = q->fs.files; n->fs.names = q->fs.names;
                    n->st->load();
                    CHECK_STR(n->st->text(n->st->find("JiffyDOS 1571 ROM")), "/usb0/kit/j71.bin");
                    if (variant == 0) n->set("ROM set", 1);
                    CHECK(n->boot());
                    CHECK_STR(ops_state(&n->c, "hw.drive_a"), variant == 2 ? "1541" : "1571");
                    if (variant != 2) CHECK(n->io.dm.rom() == (variant == 0 ? j71 : s71));
                    delete (CbmDrive *)n->c.drive; n->c.drive = 0;
                    delete n;
                    delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                    delete q;
                }
                {   // S1 and the nit: the folder's file comes back when the row is cleared, and a later folder put replaces the row's ROM
                    Rig *q = new Rig();
                    q->io.dm.multi = true; q->io.dm.has1571 = true;
                    q->image();
                    q->fs.put("/usb0/roms/c128/1571.rom", s71);
                    q->fs.put("/usb0/roms/c128/jiffydos_1571.bin", jf);
                    q->fs.put("/usb0/kit/j71.bin", j71);
                    q->set("ROM set", 1);
                    CHECK(q->boot());
                    CHECK(q->io.dm.rom() == jf);
                    OpResult u;
                    OpIn in = in_str("path", "/usb0/kit/j71.bin");
                    CHECK_EQ(ops_call(&q->c, "c128.use_jiffy_1571", &in, 1, &u), OPE_OK);
                    CHECK(q->io.dm.rom() == j71);
                    OpIn none = in_str("path", "");
                    CHECK_EQ(ops_call(&q->c, "c128.use_jiffy_1571", &none, 1, &u), OPE_OK);
                    CHECK(q->io.dm.rom() == jf);
                    CHECK_EQ(ops_call(&q->c, "c128.use_jiffy_1571", &in, 1, &u), OPE_OK);
                    OpIn pj = in_blob("data", jf.data(), (uint32_t)jf.size());
                    CHECK_EQ(ops_call(&q->c, "c128.put_drive_rom_jiffy1571", &pj, 1, &u), OPE_OK);
                    CHECK_EQ(ops_call(&q->c, "c128.use_jiffy_1571", &none, 1, &u), OPE_OK);        // the row no longer owns the ROM: nothing to take away
                    CHECK(q->io.dm.rom() == jf);
                    delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                    delete q;
                }
            }
            // T170 D10 (review): no 1571.rom, only the JiffyDOS 1571 file. JiffyDOS: the 1571 with it; Standard: the 1541 with its stock ROM (D8: Standard without 1571.rom is the
            // 1541), never the JiffyDOS 1571 ROM under Standard
            {
                Bytes j71 = pattern(11, 32768);
                for (int start_jiffy = 0; start_jiffy < 2; start_jiffy++) {
                    Rig *q = rig(true, true);
                    q->io.dm.has1571 = true;
                    q->fs.put("/usb0/roms/c128/jiffydos_1571.bin", j71);
                    if (start_jiffy) q->set("ROM set", 1);
                    CHECK(q->boot());
                    OpResult q9;
                    for (int step = 0; step < 2; step++) {
                        const bool jiffy = (start_jiffy ^ step) != 0;
                        if (step) setrom(*q, jiffy ? 1 : 0, &q9);
                        CHECK_STR(ops_state(&q->c, "hw.drive_a"), jiffy ? "1571" : "1541");
                        CHECK(q->io.dm.rom() == (jiffy ? j71 : s41));
                    }
                    delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                    delete q;
                }
            }
            // T170 D9 S6: F1 Home shows the type as a chip beside the machine (MenuCtl::hw_tags): the 1571 where the gateware and its ROM are, the 1581 with a .d81 in, the 1541 otherwise
            {
                struct Host : MenuHost {
                    void info(int, char *out, int) { out[0] = 0; }
                    bool return_to_host(char *msg, int n) { snprintf(msg, n, "no"); return false; }
                };
                for (int has71 = 0; has71 < 2; has71++) {
                    Rig *q = rig(true, true);
                    q->io.dm.has1571 = has71;
                    q->fs.put("/usb0/roms/c128/1571.rom", pattern(9, 32768));
                    CHECK(q->boot());
                    Host host;
                    MenuCtl m(&q->c, &host);
                    m.open();
                    m.key(KEY_F1);
                    auto badge = [&]() {                                   // T170 D9: Home's chip beside the machine (the drive's type)
                        char hw[4][12];
                        int k = m.hw_tags(hw, 4);
                        CHECK(k <= 1);
                        return std::string(k ? hw[0] : "");
                    };
                    CHECK_STR(badge().c_str(), has71 ? "1571" : "1541");
                    OpIn m81[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d81"), in_str("mode", "rw") };
                    OpResult q6;
                    CHECK_EQ(ops_call(&q->c, "drive.mount", m81, 3, &q6), OPE_OK);
                    CHECK_STR(badge().c_str(), "1581");
                    OpIn m64[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/a.d64"), in_str("mode", "rw") };
                    CHECK_EQ(ops_call(&q->c, "drive.mount", m64, 3, &q6), OPE_OK);
                    CHECK_STR(badge().c_str(), has71 ? "1571" : "1541");
                    setrom(*q, 1, &q6);                                          // the ROM set JiffyDOS pins the 1541 (a JiffyDOS 1541 ROM is selected): the badge follows
                    CHECK_STR(badge().c_str(), "1541");
                    delete (CbmDrive *)q->c.drive; q->c.drive = 0;
                    delete q;
                }
            }
            // the window the drive library shows: a 16 KiB ROM lies in both halves of its 32 KiB (d1541_drive.cc put_rom)
            auto win = [](Bytes b) { if (b.size() == 16384) b.insert(b.end(), b.begin(), b.end()); return b; };
            // T258 D6 S11: the 8,192-byte JiffyDOS file is the upper half: the stock ROM's first 8 KiB, then the file (a 16 KiB and a 32 KiB stock ROM alike)
            for (uint32_t stock_n : { 16384u, 32768u }) {
                Bytes sk = pattern(13, stock_n), half = pattern(12, 8192);
                Rig *h = new Rig();
                h->io.dm.multi = true;
                h->image();
                put(*h, "c64.bin", c64part(2)); put(*h, "c128.bin", c128part(3)); put(*h, "half.bin", half);
                h->fs.put("/usb0/roms/c128/1541.rom", sk);
                OpResult ho;
                CHECK_EQ(sel(*h, "c128.use_jiffy_c64", "c64.bin", &ho), OPE_OK);
                CHECK_EQ(sel(*h, "c128.use_jiffy_c128", "c128.bin", &ho), OPE_OK);
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "half.bin", &ho), OPE_OK);
                h->set("ROM set", 1);
                CHECK(h->boot());
                Bytes want16(sk.begin() + (stock_n - 16384), sk.begin() + (stock_n - 16384) + 8192);   // the 1541 part of the file is its last 16 KiB
                want16.insert(want16.end(), half.begin(), half.end());
                CHECK(h->io.dm.rom() == win(want16));
                setrom(*h, 0, &ho);
                CHECK(h->io.dm.rom() == win(sk));                                 // back to Standard: the stock ROM whole
                setrom(*h, 1, &ho);
                CHECK(h->io.dm.rom() == win(want16));
                CHECK_EQ(ho.msg[0], 0);
                delete (CbmDrive *)h->c.drive; h->c.drive = 0;
                delete h;
            }
            // S12: the half without a stock ROM: the line says the stock ROM is needed, drive A holds no ROM, the machine starts
            {
                Rig *h = new Rig();
                h->io.dm.multi = true;
                h->image();
                put(*h, "c64.bin", c64part(2)); put(*h, "c128.bin", c128part(3)); put(*h, "half.bin", pattern(12, 8192));
                OpResult ho;
                CHECK_EQ(sel(*h, "c128.use_jiffy_c64", "c64.bin", &ho), OPE_OK);
                CHECK_EQ(sel(*h, "c128.use_jiffy_c128", "c128.bin", &ho), OPE_OK);
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "half.bin", &ho), OPE_OK);
                // T258 D10 (timing): at the pick, before any start, the note is there and the reply of the pick says it instead of "used from the next start"
                const char *pn = "The half needs the stock 1541 ROM too: put it in roms/c128 (USB stick or SD card)";
                CHECK(!strcmp(ops_state(&h->c, "c128.jf1541_note"), pn));
                CHECK(!strcmp(ho.msg, (std::string("JiffyDOS 1541 ROM: half.bin selected. ") + pn).c_str()));
                { OpIn none = in_str("path", ""); memset(&ho, 0, sizeof(ho)); CHECK_EQ(ops_call(&h->c, "c128.use_jiffy_1541", &none, 1, &ho), OPE_OK); }   // no file: no note
                CHECK_EQ(ops_state(&h->c, "c128.jf1541_note")[0], 0);
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "half.bin", &ho), OPE_OK);
                CHECK(h->boot());
                setrom(*h, 1, &ho);
                if (!strstr(ho.msg, "JiffyDOS 1541 ROM needs the stock ROM too")) printf("  S12: \"%s\"\n", ho.msg);
                CHECK(strstr(ho.msg, "JiffyDOS 1541 ROM needs the stock ROM too. Put it in roms/c128 on a USB stick or SD card.") != 0);
                CHECK(h->io.dm.rom() == Bytes(32768, 0));
                // T258 D10: the row's foot note (Setting::note_state) says what the half needs and where it goes; it fits the foot (under 100 characters)
                const char *fn = ops_state(&h->c, "c128.jf1541_note");
                CHECK(fn && !strcmp(fn, "The half needs the stock 1541 ROM too: put it in roms/c128 (USB stick or SD card)") && strlen(fn) < 100);
                // T252: a core that runs from its .cor reads ROMs only from the roms folder beside it, so both texts name that folder, not roms/c128 on a stick
                snprintf(h->c.cor_path, sizeof(h->c.cor_path), "/sd/cores/Commodore_128.cor");
                setrom(*h, 1, &ho);
                CHECK(!strcmp(ho.msg, "JiffyDOS 1541 ROM needs the stock ROM too. Put it in /sd/cores/Commodore_128/roms."));
                fn = ops_state(&h->c, "c128.jf1541_note");
                CHECK(fn && !strcmp(fn, "The half needs the stock 1541 ROM too: put it in /sd/cores/Commodore_128/roms") && strlen(fn) < 100);
                h->c.cor_path[0] = 0;
                // the stock ROM arrives later (put again): the composition follows
                Bytes sk = pattern(13, 16384);
                OpIn in = in_blob("data", sk.data(), sk.size());
                CHECK_EQ(ops_call(&h->c, "c128.put_drive_rom", &in, 1, &ho), OPE_OK);
                Bytes want16(sk.begin(), sk.begin() + 8192), half = pattern(12, 8192);
                want16.insert(want16.end(), half.begin(), half.end());
                CHECK(h->io.dm.rom() == win(want16));
                CHECK(ops_state(&h->c, "c128.jf1541_note")[0] == 0);       // the stock ROM is there: no note
                delete (CbmDrive *)h->c.drive; h->c.drive = 0;
                delete h;
            }
            // T258 D10 (timing): a 16 KiB file without stock, and the half with the stock ROM in the folder, give no note and the plain reply
            {
                Rig *h = new Rig();
                h->io.dm.multi = true;
                h->image();
                put(*h, "j16.bin", pattern(14, 16384)); put(*h, "half.bin", pattern(12, 8192));
                OpResult ho;
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "j16.bin", &ho), OPE_OK);
                CHECK_EQ(ops_state(&h->c, "c128.jf1541_note")[0], 0);
                CHECK(strstr(ho.msg, "selected, used from the next start with ROM set JiffyDOS") != 0);
                delete (CbmDrive *)h->c.drive; h->c.drive = 0;
                delete h;
            }
            // S13: a whole 16,384-byte JiffyDOS 1541 file is taken whole; the half's refusals: 16,383 bytes, empty, all 0xFF
            {
                Rig *h = new Rig();
                h->io.dm.multi = true;
                h->image();
                put(*h, "c64.bin", c64part(2)); put(*h, "c128.bin", c128part(3));
                Bytes j16 = pattern(14, 16384);
                put(*h, "j16.bin", j16); put(*h, "ff.bin", Bytes(8192, 0xFF)); put(*h, "z.bin", Bytes(8192, 0x00)); put(*h, "s16383", Bytes(16383, 0x55));
                h->fs.put("/usb0/roms/c128/1541.rom", pattern(13, 16384));
                OpResult ho;
                CHECK_EQ(sel(*h, "c128.use_jiffy_c64", "c64.bin", &ho), OPE_OK);
                CHECK_EQ(sel(*h, "c128.use_jiffy_c128", "c128.bin", &ho), OPE_OK);
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "ff.bin", &ho), OPE_FAILED);
                CHECK(strstr(ho.msg, "empty") != 0);
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "z.bin", &ho), OPE_FAILED);
                CHECK(strstr(ho.msg, "empty") != 0);
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "s16383", &ho), OPE_FAILED);
                CHECK(strstr(ho.msg, "needs 8192, 16384 or 32768") != 0);
                CHECK_STR(txt(*h, "JiffyDOS 1541 ROM").c_str(), "");
                CHECK_EQ(sel(*h, "c128.use_jiffy_1541", "j16.bin", &ho), OPE_OK);
                h->set("ROM set", 1);
                CHECK(h->boot());
                CHECK(h->io.dm.rom() == win(j16));
                delete (CbmDrive *)h->c.drive; h->c.drive = 0;
                delete h;
            }
            // "Set as 1541 ROM" in the browser replaces the stock 1541 ROM; with JiffyDOS chosen the drive keeps its JiffyDOS ROM
            r = rig(true, true);
            CHECK(r->boot());
            Bytes other = pattern(11, 32768);
            r->fs.put("/usb0/other/d.rom", other);
            const FileAction *act = 0;
            for (int i = 0; i < c128_desc.nfiletypes; i++) {
                if (!strcmp(c128_desc.filetypes[i].ext, ".rom")) act = &c128_desc.filetypes[i].actions[1];
            }
            CHECK(act != 0);
            if (act) {
                CHECK_STR(act->op, "c128.set_drive_rom");
                CHECK_EQ(ops_run_bound(&r->c, act->op, act->bind, act->nbind, "/usb0/other/d.rom", &res), OPE_OK);
                CHECK(r->io.dm.rom() == other);
                setrom(*r, 1, &o);
                CHECK(r->io.dm.rom() == j41);
            }
            delete (CbmDrive *)r->c.drive; r->c.drive = 0;
            delete r;
        }
        // the file actions of the browser: .rom and .bin offer the four "Use as JiffyDOS" choices, bound to the operations, the path is the file
        {
            const char *want_ops[4] = { "c128.use_jiffy_c128", "c128.use_jiffy_c64", "c128.use_jiffy_1541", "c128.use_jiffy_1581" };
            const char *exts[2] = { ".rom", ".bin" };
            for (int e = 0; e < 2; e++) {
                const FileType *ft = 0;
                for (int i = 0; i < c128_desc.nfiletypes; i++) if (!strcmp(c128_desc.filetypes[i].ext, exts[e])) ft = &c128_desc.filetypes[i];
                CHECK(ft != 0);
                if (!ft) continue;
                for (int k = 0; k < 4; k++) {
                    bool found = false;
                    for (int a = 0; a < ft->nactions; a++) {
                        if (!strcmp(ft->actions[a].op, want_ops[k])) found = true;
                    }
                    CHECK(found);
                }
            }
            Rig r;
            r.image();
            r.fs.put("/usb0/x/kit.bin", c128part(3));
            const FileType *ft = 0;
            for (int i = 0; i < c128_desc.nfiletypes; i++) if (!strcmp(c128_desc.filetypes[i].ext, ".bin")) ft = &c128_desc.filetypes[i];
            if (ft) {
                for (int a = 0; a < ft->nactions; a++) {
                    if (!strcmp(ft->actions[a].op, "c128.use_jiffy_c128")) {
                        CHECK_EQ(ops_run_bound(&r.c, ft->actions[a].op, ft->actions[a].bind, ft->actions[a].nbind, "/usb0/x/kit.bin", &res), OPE_OK);
                    }
                }
            }
            CHECK_STR(txt(r, "JiffyDOS C128 ROM").c_str(), "/usb0/x/kit.bin");
        }
        // the browser's image replaces the standard one underneath the selected parts
        {
            Rig r;
            r.image();
            r.fs.put("/usb0/kit/c128.bin", c128part(3));
            OpResult o;
            sel(r, "c128.use_jiffy_c128", "c128.bin", &o);
            r.set("ROM set", 1);
            CHECK(r.boot());
            Bytes std9 = pattern(9, T_ROM_BYTES), want9 = std9;
            memcpy(&want9[0x4000], c128part(3).data(), 16384);
            OpIn in9 = in_blob("data", std9.data(), (uint32_t)std9.size());
            CHECK_EQ(ops_call(&r.c, "c128.put_rom", &in9, 1, &res), OPE_OK);
            CHECK(r.window(T_ROM_WIN, T_ROM_BYTES) == want9);
            CHECK(memcmp(r.io.chr, std9.data() + 0x10000, 8192) == 0);
        }
    }
    // ---- T185 D4: the file selector of the settings rows (MenuCtl). F5 Settings: the four rows say "Not selected"; RETURN opens the selector with "No file" on
    // top; a file is taken when the core's operation accepts it (the selector closes, the row shows the file's name), refused with the reason it stays open
    // and the status line says why; "No file" clears. Control: the refused file leaves the selection as it was.
    {
        struct Host : MenuHost {
            void info(int, char *out, int) { out[0] = 0; }
            bool return_to_host(char *msg, int n) { snprintf(msg, n, "no"); return false; }
        };
        Rig r;
        Host host;
        r.image();
        Bytes good = pattern(3, 16384); memset(&good[4], 0x11, 8); good[0x3FFC] = 0x3D; good[0x3FFD] = 0xFF;
        r.fs.put("/usb0/kit/good.bin", good);
        r.fs.put("/usb0/kit/short.bin", Bytes(8192, 0x55));
        r.fs.put("/usb0/kit/other.bin", good);
        MenuCtl m(&r.c, &host);
        r.st->load();
        m.open();
        m.key(KEY_F5);
        m.key('1');                                                   // the core's own tab (the ROM rows); T273: a '2' here now opens the Input tab
        auto left = [&](int i) { char l[300], v[100]; bool a; m.row(i, l, 300, v, 100, &a); return std::string(l); };
        auto value = [&](int i) { char l[300], v[100]; bool a; m.row(i, l, 300, v, 100, &a); return std::string(v); };
        auto find = [&](const char *t) { for (int i = 0; i < m.rows(); i++) if (left(i) == t) return i; return -1; };
        auto go = [&](const char *t) { int i = find(t); CHECK(i >= 0); if (i < 0) return false; for (int g = 0; g < 400 && m.selected() > i; g++) m.key(KEY_UP); for (int g = 0; g < 400 && m.selected() < i; g++) m.key(KEY_DOWN); return true; };
        const char *rows4[4] = { "JiffyDOS C128 ROM", "JiffyDOS C64 ROM", "JiffyDOS 1541 ROM", "JiffyDOS 1581 ROM" };
        for (int k = 0; k < 4; k++) {
            int i = find(rows4[k]);
            CHECK(i >= 0);
            if (i >= 0) CHECK_STR(value(i).c_str(), "Not selected");
        }
        CHECK(go("JiffyDOS C128 ROM"));
        m.key(KEY_RETURN);
        CHECK(m.picking());
        CHECK_STR(left(0).c_str(), "No file");
        CHECK(strstr(m.status(), "JiffyDOS C128 ROM") != 0);
        // to the folder: from where the selector opened, by the names of the rows
        if (find("kit/") < 0 && go("usb0/")) m.key(KEY_RETURN);
        CHECK(go("kit/"));
        m.key(KEY_RETURN);
        CHECK(find("good.bin") >= 0 && find("short.bin") >= 0);              // files are listed (the folder browser of a task lists none)
        // the refused file: the selector stays, the status says why, nothing is selected
        CHECK(go("short.bin"));
        m.key(KEY_RETURN);
        CHECK(m.picking());
        CHECK(m.status_bad());
        CHECK(strstr(m.status(), "short.bin") != 0 && strstr(m.status(), "8192 bytes") != 0);
        CHECK_STR(r.st->text(r.st->find("JiffyDOS C128 ROM")), "");
        // the good one: taken, the selector closes
        CHECK(go("good.bin"));
        m.key(KEY_RETURN);
        CHECK(!m.picking());
        CHECK_STR(r.st->text(r.st->find("JiffyDOS C128 ROM")), "/usb0/kit/good.bin");
        CHECK_STR(value(find("JiffyDOS C128 ROM")).c_str(), "good.bin");
        CHECK(!m.status_bad());
        // reopened: it opens in the folder of the file selected, "No file" clears it
        CHECK(go("JiffyDOS C128 ROM"));
        m.key(KEY_RETURN);
        CHECK(m.picking());
        CHECK(find("good.bin") >= 0);
        for (int g = 0; g < 400 && m.selected() > 0; g++) m.key(KEY_UP);
        m.key(KEY_RETURN);
        CHECK(!m.picking());
        CHECK_STR(r.st->text(r.st->find("JiffyDOS C128 ROM")), "");
        CHECK_STR(value(find("JiffyDOS C128 ROM")).c_str(), "Not selected");
        // cancelling (ESC) changes nothing
        CHECK(go("JiffyDOS 1581 ROM"));
        m.key(KEY_RETURN);
        CHECK(m.picking());
        m.key(KEY_ESCAPE);
        CHECK(!m.picking());
        CHECK_STR(r.st->text(r.st->find("JiffyDOS 1581 ROM")), "");
    }

    // ---- T206 S1: Run Disk. The disk is mounted, the machine reset, and LOAD"*",8,1 / RUN typed once BASIC 7 is up ($1C01 in TXTTAB $2D/$2E), into
    // the C128's keyboard buffer KEYD $034A with its count NDX $D0 (ten keys at most per piece) - not into the C64's $0277 / $C6.
    {
        Rig r;
        r.io.dm.multi = true;
        r.image();
        r.fs.put("/usb0/run.d64", Bytes(174848, 0));
        r.fs.put("/usb0/run.d81", Bytes(819200, 0));
        r.fs.put("/usb0/roms/c128/1541.rom", pattern(5, 32768));
        r.fs.put("/usb0/roms/c128/1581.rom", pattern(6, 32768));
        CHECK(r.boot());
        CHECK(c128_desc.type_op && !strcmp(c128_desc.type_op, "c128.type_script"));
        for (const char *ext : { ".d64", ".g64", ".d81" }) {
            for (int i = 0; i < c128_desc.nfiletypes; i++) {
                if (strcmp(c128_desc.filetypes[i].ext, ext)) continue;
                bool run = false;
                for (int k = 0; k < c128_desc.filetypes[i].nactions; k++) run = run || !strcmp(c128_desc.filetypes[i].actions[k].label, "Run Disk");
                CHECK(run);
            }
        }
        // two machines: BASIC 7 (the RAM already holds TXTTAB $1C01 from the run before, so nothing may be typed before the 2 s of ready_ms), and the
        // machine in C64 mode (TXTTAB $0801: the READY of another BASIC, nothing is typed, the notice says so)
        for (int machine = 0; machine < 2; machine++) {
            for (const char *img : { "/usb0/run.d64", "/usb0/run.d81" }) {
                r.io.events.clear();
                r.io.ram[0x2D] = 0x01; r.io.ram[0x2E] = (uint8_t)(machine ? 0x08 : 0x1C);
                r.io.ram[0xD0] = 0;
                r.io.ram[0xC6] = 0;
                OpIn in[2] = { in_str("slot", "iec:drive_a"), in_str("path", img) };
                OpResult res;
                memset(&res, 0, sizeof(res));
                CHECK_EQ(ops_call(&r.c, "drive.mount_run", in, 2, &res), OPE_OK);
                bool reset = false;
                for (auto &e : r.io.events) reset = reset || e == "mode_reset";
                CHECK(reset);
                std::string typed;
                uint32_t t0 = r.io.now_ms();
                bool early = false;
                for (int i = 0; i < 400; i++) {
                    r.io.delay_ms(50);
                    ops_call(&r.c, "c128.service", 0, 0, &res);
                    if (r.io.ram[0xD0]) {
                        if (r.io.now_ms() - t0 < 2000) early = true;
                        typed += std::string((const char *)&r.io.ram[0x034A], r.io.ram[0xD0]);
                        r.io.ram[0xD0] = 0;
                    }
                }
                CHECK(!early);                                                   // not before ready_ms, even with a pointer that already says BASIC
                CHECK_EQ(r.io.ram[0xC6], 0);                                      // the C64's buffer is not used
                if (machine == 1) {
                    CHECK(typed.empty());                                         // TXTTAB $0801: not the C128's BASIC 7
                    CHECK(r.c.notice_pending && strstr(r.c.notice, "did not reach READY"));
                    r.c.notice_pending = false;
                } else {
                    CHECK(typed == "LOAD\"*\",8,1\rRUN\r");
                }
            }
        }
    }

    // ---- T170 F3 (board 2026-12-06): "Keep this picture?" at every start and reset. The machine is set to System Mode PAL and the host hands over a 60 Hz mode (59.8 Hz); the
    // gateware (modelled above) runs the System Mode's family. The start and the resets run the application's own path: picture_extend and picture_start as run.cc calls them, the
    // settings of boot_start / boot_cold_reset / boot_warm_reset (the System Mode, then Picture). None of them may change the rate family nor ask; a mode the person picks asks.
    for (int var = 0; var < 3; var++) {                      // the gateware powers up in 50 Hz, in 60 Hz, or in 50 Hz and does not take the picture's first request (the host is still busy)
        const int pre60 = var == 1;
        Rig r0;
        r0.image();
        r0.io.vfmt = pre60 ? 0x2B : 0x00;
        g_gw_io = &r0.io;
        g_gw_row = video_mode_index(VID_HDMI_1080P, pre60 ? VID_SYS_NTSC60 : VID_SYS_PAL50);
        PictureEnv env = { EDID_ROW_MASK, 0, true, VID_SYS_NTSC60, false, false, false, false, false, false };   // the hand-over says 60 Hz; a frame-buffer core: picture_extend gives it no VIC scale
        CoreDesc ext;
        Setting store[SETTINGS_MAX];
        CHECK(picture_extend(&c128_desc, &ext, store, &env) == 0);
        Settings *xs = new Settings(ext.settings, ext.nsettings, ext.store, &r0.fs, "/sd/cores/c128x.cfg", 0);
        xs->load();
        xs->set(xs->find("System Mode"), 0);
        xs->set(xs->find("Picture shown"), 1);                // 80 columns
        r0.c.desc = &ext;
        r0.c.settings = xs;
        g_gw_refuse = var == 2;
        picture_start(&r0.c, VID_SYS_NTSC60, VID_HDMI_1080P);
        g_gw_refuse = false;
        CHECK(r0.boot());
        char msg[160];
        auto family_is_pal = [&]() {
            int s = -1, h = -1;
            return video_unpack(video_current, &s, &h) && s == VID_SYS_PAL50 && video_row_sys(g_gw_row) == VID_SYS_PAL50;     // the app's and the gateware's family
        };
        CHECK(!picture_confirm_pending());                    // the start
        CHECK(family_is_pal());
        CHECK(boot_cold_reset(&r0.c, msg, sizeof(msg)) == 0);
        CHECK(!picture_confirm_pending());                    // the cold reset
        CHECK(family_is_pal());
        CHECK(boot_warm_reset(&r0.c, msg, sizeof(msg)) == 0);
        CHECK(!picture_confirm_pending());                    // the warm reset
        CHECK(family_is_pal());
        CHECK(boot_restart(&r0.c, msg, sizeof(msg)) == 0);
        CHECK(!picture_confirm_pending());                    // the restart
        CHECK(family_is_pal());
        // a mode the person picks still asks (Q7), at the System Mode's rate
        picture_apply(&r0.c, 3);                              // 720p
        CHECK(picture_confirm_pending());
        CHECK(family_is_pal());
        picture_confirm_key();
        g_gw_io = 0;
    }

    // ---- T170 F1 (#278, board 2026-12-10): a .d64 in the 1571, a program has left drive A in its own code, then a reset from the menu (the menu holds the machine with
    // C64_STOP, so the drive stands still: its gateware never takes the machine's reset) and a .d71 mounted: LOAD"$",8 hung until "Reload ROMs, reset". The hold of
    // every reset now pulses the drive's own reset (b0 of its reset register) while the machine is held and stopped, then gives the register back (6: resets with
    // the machine, stands still in the menu). A drive that does not reset with the machine gets no pulse.
    {
        Rig r;
        r.io.dm.multi = true;
        r.io.dm.has1571 = true;
        r.image();
        r.fs.put("/usb0/roms/c128/1541.rom", pattern(5, 32768));
        r.fs.put("/usb0/roms/c128/1571.rom", pattern(9, 32768));
        r.fs.put("/usb0/t.d64", Bytes(174848, 0));
        r.fs.put("/usb0/t.d71", Bytes(349696, 0));
        CHECK(r.boot());
        CHECK_STR(ops_state(&r.c, "hw.drive_a"), "1571");
        OpIn m64[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/t.d64"), in_str("mode", "rw") };
        CHECK_EQ(ops_call(&r.c, "drive.mount", m64, 3, &res), OPE_OK);
        char msg[160];
        auto reset_in_menu = [&]() {
            r.io.stop(true);                                  // Freeze::enter: the menu is open
            r.io.drv_resets.clear();
            int roms = r.io.dm.abs_writes;
            CHECK(boot_cold_reset(&r.c, msg, sizeof(msg)) == 0);
            CHECK_EQ(r.io.dm.abs_writes, roms);               // a plain reset: no ROM went into the drive again (that would reset it too)
            r.io.stop(false);                                 // the menu closes
            bool pulsed = false;
            for (const C128Io::DrvReset &w : r.io.drv_resets) {
                if ((w.v & 1) && w.held && w.stopped) pulsed = true;
            }
            return pulsed;
        };
        CHECK(reset_in_menu());
        CHECK(!r.io.drv_resets.empty() && r.io.drv_resets.back().v == 6);
        OpIn m71[3] = { in_str("slot", "iec:drive_a"), in_str("path", "/usb0/t.d71"), in_str("mode", "rw") };
        CHECK_EQ(ops_call(&r.c, "drive.mount", m71, 3, &res), OPE_OK);
        CHECK_STR(ops_state(&r.c, "hw.drive_a"), "1571");
        CHECK_STR(ops_state(&r.c, "drive.drive_a.image"), "t.d71");
        ((CbmDrive *)r.c.drive)->set_reset_with_c64(false);
        CHECK(!reset_in_menu());
        delete (CbmDrive *)r.c.drive; r.c.drive = 0;
    }

    DONE("test_c128");
}
