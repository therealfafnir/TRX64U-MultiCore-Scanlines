#include "videomode.h"
#include <stdio.h>
#include <string.h>

uint32_t video_current;

static const char *const k_hdmi[VID_HDMI_COUNT] = {
    "576p / 480p", "1280 x 720", "1920 x 1080", "800 x 600", "1024 x 768", "1280 x 1024",
};

const char *video_hdmi_name(int hdmi)
{
    return (hdmi >= 0 && hdmi < VID_HDMI_COUNT) ? k_hdmi[hdmi] : "?";
}

const char *video_sys_name(int sys)
{
    return sys == VID_SYS_NTSC60 ? "NTSC 60 Hz" : sys == VID_SYS_PAL60 ? "PAL 60 Hz" : sys == VID_SYS_NTSC50 ? "NTSC 50 Hz" : "PAL 50 Hz";
}

// 576p and 480p share one setting; 576 is the taller of the two, so a picture that fits 576 may still
// be cut on a 480-line screen. The fit below therefore measures against 480.
static const struct { int w, h; } k_size[VID_HDMI_COUNT] = {
    { 720, 480 }, { 1280, 720 }, { 1920, 1080 }, { 800, 600 }, { 1024, 768 }, { 1280, 1024 },
};

void video_mode_size(int hdmi, int *w, int *h)
{
    bool ok = hdmi >= 0 && hdmi < VID_HDMI_COUNT;
    if (w) {
        *w = ok ? k_size[hdmi].w : 0;
    }
    if (h) {
        *h = ok ? k_size[hdmi].h : 0;
    }
}

// The frame a picture is PLACED in. The host's output is always 1920 x 1080: host/vic_scaler.v has the 1080p timing wired in and
// host/overlay.v:8 ignores the HDMI timing registers, so video_apply() changes nothing the pixel layer can see, and the layer's
// position is in pixels of that frame (host/pix_layer.v). hdmi and sys are therefore not read (T107 5.6, Alex: "No, simply 1080p always").
void video_frame_size(int hdmi, int sys, int *w, int *h)
{
    (void)hdmi;
    (void)sys;
    video_mode_size(VID_HDMI_1080P, w, h);
}

void video_layout(int w, int h, int hdmi, int sys, int bias_x, int bias_y, int *scale, int *x0, int *y0)
{
    int mw = 0, mh = 0;
    video_frame_size(hdmi, sys, &mw, &mh);
    if (mw <= 0 || mh <= 0) {
        video_frame_size(VID_HDMI_1080P, sys, &mw, &mh);
    }
    int s = 1;
    for (int t = 3; t > 1; t--) {
        if (w * t <= mw && h * t <= mh) {
            s = t;
            break;
        }
    }
    // centred, then moved by the core's own offset (source pixels, so it grows with the scale), then kept
    // inside the frame: the offset never pushes the picture out of it, and a picture too large for the
    // frame even at scale 1 sits at 0, 0
    int rx = mw - w * s, ry = mh - h * s;
    int px = rx > 0 ? rx / 2 + bias_x * s : 0;
    int py = ry > 0 ? ry / 2 + bias_y * s : 0;
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px > rx && rx > 0) px = rx;
    if (py > ry && ry > 0) py = ry;
    if (scale) {
        *scale = s;
    }
    if (x0) {
        *x0 = px;
    }
    if (y0) {
        *y0 = py;
    }
}

const char *video_scale_name(int scale)
{
    static const char *const n[VID_SCALE_COUNT] = { "Integer", "Fit", "Fill" };
    return (scale >= 0 && scale < VID_SCALE_COUNT) ? n[scale] : "?";
}

void video_active_size(int hdmi, int sys, int *w, int *h)
{
    video_mode_size(hdmi, w, h);
    if (hdmi == VID_HDMI_480_576 && sys != VID_SYS_NTSC60) {
        if (h) {
            *h = 576;
        }
    } else if (hdmi == VID_HDMI_480_576 && w) {
        *w = 640;
    }
}

int video_mode_index(int hdmi, int sys)
{
    return (sys == VID_SYS_NTSC60 ? 6 : 0) + hdmi;
}

void video_layout_scaled(int w, int h, int hdmi, int sys, int scale_mode, int bias_x, int bias_y, int *ow, int *oh, int *x0, int *y0)
{
    video_layout_aspect(w, h, 1, 1, hdmi, sys, scale_mode, bias_x, bias_y, ow, oh, x0, y0);
}

void video_layout_aspect(int w, int h, int ax, int ay, int hdmi, int sys, int scale_mode, int bias_x, int bias_y, int *ow, int *oh, int *x0, int *y0)
{
    int fw = 0, fh = 0;
    video_active_size(hdmi, sys, &fw, &fh);
    if (fw <= 0 || fh <= 0) {
        video_active_size(VID_HDMI_1080P, sys, &fw, &fh);
    }
    if (ax < 1 || ay < 1) {
        ax = ay = 1;                                   // 0 : 0, the descriptor's square pixel
    }
    int w_out = w, h_out = h;
    if (w > 0 && h > 0) {
        const long sw = (long)w * ax, sh = (long)h * ay;   // the picture's shape on the screen
        if (scale_mode == VID_SCALE_FILL) {
            w_out = fw;
            h_out = fh;
        } else if (scale_mode == VID_SCALE_FIT) {
            if ((long)fw * sh <= (long)fh * sw) {
                w_out = fw;
                h_out = (int)((long)fw * sh / sw);
            } else {
                h_out = fh;
                w_out = (int)((long)fh * sw / sh);
            }
        } else {
            // Integer: a whole factor per axis, so every source pixel has the same number of output pixels. The height's is the largest that fits, the
            // width's the whole number nearest to it times the aspect; both go down together until the width fits too (square: both the same, the old rule)
            int sy = fh / h < 1 ? 1 : fh / h, sx = 1;
            for (;; sy--) {
                sx = (2 * sy * ax + ay) / (2 * ay);
                if (sx < 1) {
                    sx = 1;
                }
                if (w * sx <= fw || sy == 1) {
                    break;
                }
            }
            if (w * sx > fw && sx > 1) {
                sx = fw / w < 1 ? 1 : fw / w;
            }
            w_out = w * sx;
            h_out = h * sy;
        }
    }
    int rx = fw - w_out, ry = fh - h_out;
    int bx = w > 0 ? bias_x * w_out / w : 0, by = h > 0 ? bias_y * h_out / h : 0;
    int px = rx > 0 ? rx / 2 + bx : 0;
    int py = ry > 0 ? ry / 2 + by : 0;
    if (px < 0) px = 0;
    if (py < 0) py = 0;
    if (px > rx && rx > 0) px = rx;
    if (py > ry && ry > 0) py = ry;
    if (ow) *ow = w_out;
    if (oh) *oh = h_out;
    if (x0) *x0 = px;
    if (y0) *y0 = py;
}

// T306 D1 (2026-12-17): a display turns the signal into light by a power law (2.2 here, the user's choice from previews), so a row that is only partly in the dark part
// is mixed in light, not in the signal: else a dark band spread over three rows takes more light than one on two, and at 3.75x every fourth band is the weakest.
// k_scan_lin[i]: the light of the signal factor i / 64 (65536 = 1); k_scan_mid[i]: the light at the factor (i + 0.5) / 64, the border between the factors i and i + 1.
static const uint32_t k_scan_lin[65] = {
    0, 7, 32, 78, 147, 240, 359, 504, 676, 875, 1104, 1361, 1648,
    1966, 2314, 2693, 3104, 3547, 4022, 4530, 5072, 5646, 6255, 6897, 7574, 8286,
    9033, 9815, 10632, 11486, 12375, 13301, 14263, 15262, 16298, 17371, 18482, 19630, 20817,
    22041, 23303, 24604, 25944, 27322, 28740, 30196, 31692, 33228, 34803, 36418, 38073, 39768,
    41504, 43280, 45097, 46955, 48854, 50794, 52775, 54797, 56861, 58967, 61115, 63304, 65536
};
static const uint32_t k_scan_mid[64] = {
    2, 17, 52, 110, 191, 296, 428, 586, 772, 986, 1229, 1501, 1803,
    2136, 2500, 2895, 3322, 3781, 4272, 4797, 5355, 5946, 6572, 7232, 7926, 8655,
    9419, 10219, 11055, 11926, 12833, 13777, 14758, 15775, 16830, 17922, 19051, 20219, 21424,
    22667, 23949, 25269, 26628, 28026, 29463, 30939, 32455, 34010, 35605, 37240, 38916, 40631,
    42387, 44184, 46021, 47899, 49818, 51779, 53781, 55824, 57909, 60036, 62204, 64415
};

// the soft dark part (D1a): 32768 (1 + cos(pi i / 256)), 65536 in the middle of the band, 0 at its edge; VID_SCAN_SUB sample points per output row
static const uint32_t k_scan_cos[257] = {
    65536, 65534, 65526, 65514, 65497, 65474, 65447, 65415, 65378, 65336, 65290, 65238,
    65181, 65120, 65054, 64982, 64906, 64826, 64740, 64649, 64554, 64454, 64349, 64239,
    64125, 64006, 63882, 63754, 63621, 63483, 63340, 63193, 63042, 62886, 62725, 62560,
    62390, 62216, 62037, 61854, 61667, 61475, 61279, 61079, 60874, 60665, 60452, 60235,
    60014, 59788, 59559, 59325, 59088, 58846, 58601, 58351, 58098, 57841, 57580, 57316,
    57047, 56776, 56500, 56221, 55938, 55652, 55363, 55070, 54774, 54474, 54171, 53865,
    53556, 53243, 52928, 52609, 52288, 51963, 51636, 51306, 50973, 50637, 50299, 49958,
    49614, 49268, 48919, 48568, 48215, 47859, 47501, 47141, 46778, 46414, 46047, 45678,
    45308, 44935, 44561, 44185, 43807, 43428, 43047, 42664, 42280, 41895, 41508, 41119,
    40730, 40339, 39948, 39555, 39161, 38766, 38370, 37973, 37576, 37178, 36779, 36380,
    35980, 35579, 35179, 34777, 34376, 33974, 33572, 33170, 32768, 32366, 31964, 31562,
    31160, 30759, 30357, 29957, 29556, 29156, 28757, 28358, 27960, 27563, 27166, 26770,
    26375, 25981, 25588, 25197, 24806, 24417, 24028, 23641, 23256, 22872, 22489, 22108,
    21729, 21351, 20975, 20601, 20228, 19858, 19489, 19122, 18758, 18395, 18035, 17677,
    17321, 16968, 16617, 16268, 15922, 15578, 15237, 14899, 14563, 14230, 13900, 13573,
    13248, 12927, 12608, 12293, 11980, 11671, 11365, 11062, 10762, 10466, 10173, 9884,
    9598, 9315, 9036, 8760, 8489, 8220, 7956, 7695, 7438, 7185, 6935, 6690,
    6448, 6211, 5977, 5748, 5522, 5301, 5084, 4871, 4662, 4457, 4257, 4061,
    3869, 3682, 3499, 3320, 3146, 2976, 2811, 2650, 2494, 2343, 2196, 2053,
    1915, 1782, 1654, 1530, 1411, 1297, 1187, 1082, 982, 887, 796, 710,
    630, 554, 482, 416, 355, 298, 246, 200, 158, 121, 89, 62,
    39, 22, 10, 2, 0
};
#define VID_SCAN_SUB 32

void video_scan_table(uint8_t *table, int vact, int y0, int oh, int h, int line_rows, int zone256, int depth64, bool soft)
{
    if (vact > VID_SCAN_ROWS) {
        vact = VID_SCAN_ROWS;
    }
    for (int r = 0; r < vact; r++) {
        table[r] = 0;
    }
    if (oh <= 0 || h <= 0 || line_rows <= 0 || zone256 <= 0 || depth64 <= 0) {
        return;
    }
    // positions in units of 1 / oh source rows: output row y is [y h, (y + 1) h), a machine line is `line` long and its dark part the last `zone` of it
    const long line = (long)oh * line_rows;
    const long zone = line * (zone256 > 256 ? 256 : zone256) / 256;
    const long long dark = k_scan_lin[64 - (depth64 > 64 ? 64 : depth64)];   // the light of a row that is all in the dark part
    for (int y = 0; y < oh; y++) {
        const int r = y0 + y;
        if (r < 0 || r >= vact) {
            continue;
        }
        if (soft) {
            // the mean light of VID_SCAN_SUB points of the row; positions in 1 / (2 oh VID_SCAN_SUB) source rows, so a point is the middle of its part of the row
            const long long lu = 2LL * oh * VID_SCAN_SUB * line_rows;                 // a machine line
            const long long zu = lu * (zone256 > 256 ? 256 : zone256) / 256;          // the half width of the band
            const long long cu = lu - zu / 2;                                         // its middle
            long long acc = 0;
            for (int k = 0; k < VID_SCAN_SUB; k++) {
                const long long ph = ((2LL * ((long long)y * VID_SCAN_SUB + k) + 1) * h) % lu;
                long long d = ph > cu ? ph - cu : cu - ph;
                if (d > lu - d) {
                    d = lu - d;
                }
                const long long w = d < zu ? (long long)k_scan_cos[d * 256 / zu] : 0;
                acc += 65536 - (((65536 - dark) * w + 32768) >> 16);
            }
            const long long lin = (acc + VID_SCAN_SUB / 2) / VID_SCAN_SUB;
            int f = 0;
            while (f < 64 && lin >= (long long)k_scan_mid[f]) {
                f++;
            }
            table[r] = (uint8_t)(64 - f > 63 ? 63 : 64 - f);
            continue;
        }
        const long start = (long)y * h, end = start + h;
        long overlap = 0;
        for (long n = start / line; n * line < end; n++) {
            const long zs = n * line + (line - zone), ze = (n + 1) * line;
            const long lo = start > zs ? start : zs, hi = end < ze ? end : ze;
            if (hi > lo) {
                overlap += hi - lo;
            }
        }
        // the row's light: the uncovered share at 1, the covered share at `dark`; its signal factor is the nearest one of n / 64
        const long long lin = ((long long)(h - overlap) * 65536 + (long long)overlap * dark + h / 2) / h;
        int f = 0;
        while (f < 64 && lin >= (long long)k_scan_mid[f]) {
            f++;
        }
        table[r] = (uint8_t)(64 - f > 63 ? 63 : 64 - f);
    }
}

int video_mode_fits(int w, int h, bool allow_pc_modes)
{
    if (w <= 0 || h <= 0) {
        return VID_HDMI_1080P;
    }
    int best = VID_HDMI_1080P, best_fill = -1, best_px = 0;
    for (int m = 0; m < VID_HDMI_COUNT; m++) {
        if (!allow_pc_modes && m != VID_HDMI_480_576 && m != VID_HDMI_720P && m != VID_HDMI_1080P) {
            continue;                                  // the three CEA modes a television also takes
        }
        if (k_size[m].w < w || k_size[m].h < h) {
            continue;                                  // the picture would be cut
        }
        int fill = h * 1000 / k_size[m].h;             // per mille of the frame's height
        int px = k_size[m].w * k_size[m].h;
        if (fill > best_fill || (fill == best_fill && px > best_px)) {
            best = m;
            best_fill = fill;
            best_px = px;
        }
    }
    return best_fill < 0 ? VID_HDMI_1080P : best;
}

uint32_t video_pack(int sys, int hdmi)
{
    if (sys < 0 || hdmi < 0 || hdmi >= VID_HDMI_COUNT) {
        return 0;
    }
    return 0x80000000u | ((uint32_t)(sys & 0xFF) << 8) | (uint32_t)(hdmi & 0xFF);
}

bool video_unpack(uint32_t v, int *sys, int *hdmi)
{
    if (!(v & 0x80000000u)) {
        return false;
    }
    int h = (int)(v & 0xFF);
    if (h >= VID_HDMI_COUNT) {
        return false;
    }
    *sys = (int)((v >> 8) & 0xFF);
    *hdmi = h;
    return true;
}

bool video_gw_probe_io(const GwIo *io, GwStatus *st)
{
    *st = GwStatus();
    st->present = io->rd(GW_MAGIC_AT) == GW_MAGIC;
    if (!st->present) {
        return false;
    }
    st->version = io->rd(GW_VERSION_AT);
    st->flags = io->rd(GW_FLAGS_AT);
    st->mode = io->rd(GW_MODE_AT);
    st->seen = io->rd(GW_SEEN_AT);
    st->done = io->rd(GW_DONE_AT);
    return st->version >= 1;
}

bool video_gw_up(const GwStatus &st, int row)
{
    if (!st.present || (st.seen == st.done && (st.flags & GW_F_REFUSED))) {
        return false;
    }
    return (st.flags & GW_F_PIX_LOCKED) && (st.flags & GW_F_RUNNING) && st.mode == row;
}

bool video_gw_has_scale(const GwStatus &st)
{
    // T228: the C64-type flag alone decides. The MultiCore bitstreams tie c64_type to 0 wherever their mode_req is version 1 (host/top.v and every
    // cores/*/mono/host/top.v); TRX64-Ultimate's U16 mode_req answers version 1 with the flag set, has the scale register (0x4F01 / 0x4F0A) and holds the
    // same seven rows and the System Mode's family as T222's version 2.
    return st.present && st.version >= 1 && (st.flags & GW_F_C64_TYPE) != 0;
}

bool video_gw_has_smooth(const GwStatus &st)
{
    return video_gw_has_scale(st) && st.version >= 3;
}

bool video_gw_has_follow(const GwStatus &st)
{
    return st.present && st.version >= 4;
}

bool video_gw_has_av(const GwStatus &st)
{
    return st.present && (st.flags & GW_F_AV) != 0;
}

bool video_gw_has_av_colour(const GwStatus &st)
{
    return video_gw_has_av(st) && (st.flags & GW_F_AVCOL) != 0;
}

// T259 P7 (D21), D32: the register holds the mode (b1:0), the menu bit (b4) and the colour system (b6:5) in one byte, and a write of one part must not undo the others: the last values are kept here
static int g_av_mode = VID_AV_RGB;                     // the gateware's reset value is RGB
static int g_av_menu = 0;
static int g_av_col = VID_AVCOL_AUTO;                 // T259 D32: the gateware's reset value is Auto
static int g_av_layer = 0;                             // T259 D25: the core's own picture is the pixel layer's (the C128's VDC): b4 as for the menu

static uint8_t av_byte(void)
{
    return (uint8_t)(g_av_mode | (g_av_menu || g_av_layer ? GW_AV_MENU : 0) | (g_av_col << GW_AV_COL_SHIFT));
}

bool video_gw_set_av_io(const GwIo *io, int mode)
{
    if (mode < 0 || mode >= VID_AV_COUNT) {
        return false;
    }
    g_av_mode = mode;
    io->wr(GW_AV, av_byte());                      // b3:2 = 0: the standard is the core's (T259 D8)
    return true;
}

bool video_gw_set_av_colour_io(const GwIo *io, int col)
{
    if (col < 0 || col >= VID_AVCOL_COUNT) {
        return false;
    }
    g_av_col = col;
    io->wr(GW_AV, av_byte());
    return true;
}

void video_gw_set_av_menu_io(const GwIo *io, bool menu)
{
    g_av_menu = menu ? 1 : 0;
    io->wr(GW_AV, av_byte());
}

void video_gw_set_av_layer_io(const GwIo *io, bool layer)
{
    g_av_layer = layer ? 1 : 0;
    io->wr(GW_AV, av_byte());
}

int video_gw_row_for(const GwStatus &st, int sys, int hdmi)
{
    if (video_gw_has_scale(st) && sys == VID_SYS_PAL60) {
        sys = VID_SYS_NTSC60;                      // T222: the gateware runs the 60 Hz family for PAL-60, and reports that row back (0x4F07)
    }
    if (video_gw_has_scale(st) && hdmi > VID_HDMI_800x600) {
        hdmi = VID_HDMI_800x600;
    }
    if (video_gw_has_scale(st) && hdmi == VID_HDMI_800x600 && sys != VID_SYS_NTSC60) {
        hdmi = VID_HDMI_480_576;
    }
    return video_mode_index(hdmi, sys);
}

bool video_gw_set_scale_io(const GwIo *io, int scale, int timeout_ms)
{
    if (scale < 0 || scale >= VID_SCALE_COUNT) {
        return false;
    }
    io->wr(GW_SCALE, (uint8_t)scale);
    for (int t = 0;; t += 10) {
        if (io->rd(GW_SCALE_AT) == (uint8_t)scale) {
            return true;
        }
        if (t >= timeout_ms) {
            return false;
        }
        io->wait_ms(10);
    }
}

bool video_gw_set_follow_io(const GwIo *io, int on, int timeout_ms)
{
    if (on != 0 && on != 1) {
        return false;
    }
    io->wr(GW_FOLLOW, (uint8_t)on);
    int t = 0;
    while (io->rd(GW_FOLLOW_AT) != (uint8_t)on) {
        if (t >= timeout_ms) {
            return false;
        }
        io->wait_ms(10);
        t += 10;
    }
    io->wait_ms(20);                                   // the gateware starts the re-tune within a few clocks; the status of before it is not an answer
    t += 20;
    for (;; t += 10) {
        GwStatus st;
        video_gw_probe_io(io, &st);
        if (st.present && (st.flags & GW_F_PIX_LOCKED) && (st.flags & GW_F_RUNNING)) {
            return true;
        }
        if (t >= timeout_ms) {
            return false;
        }
        io->wait_ms(10);
    }
}

bool video_gw_set_smooth_io(const GwIo *io, int on, int timeout_ms)
{
    if (on != 0 && on != 1) {
        return false;
    }
    io->wr(GW_SMOOTH, (uint8_t)on);
    for (int t = 0;; t += 10) {
        if (io->rd(GW_SMOOTH) == (uint8_t)on) {
            return true;
        }
        if (t >= timeout_ms) {
            return false;
        }
        io->wait_ms(10);
    }
}

bool video_gw_apply_io(const GwIo *io, int sys, int hdmi, int timeout_ms)
{
    GwStatus st0;
    video_gw_probe_io(io, &st0);
    int row = video_gw_row_for(st0, sys, hdmi);
    io->wr(GW_REQ, (uint8_t)row);
    GwStatus st;
    for (int t = 0;; t += 10) {
        video_gw_probe_io(io, &st);
        if (st.present && st.seen == st.done && (st.flags & GW_F_REFUSED)) {
            return false;                              // the gateware says no: nothing changed, waiting does not help
        }
        if (video_gw_up(st, row)) {
            return true;
        }
        if (t >= timeout_ms) {
            return false;
        }
        io->wait_ms(10);
    }
}

#ifndef VIDEOMODE_NO_BOARD
#include "u64.h"
#include "itu.h"
#include "i2c_drv.h"
#include "hdmi_scan.h"

extern "C" void SetVideoPll(t_video_mode mode, int ppm);
extern "C" void ResetHdmiPll(void);

// The read Gideon's configuration does (u64_config.cc:2833-2882), without the parts that write files.
bool video_read_edid(uint8_t *buf, int max, int *len)
{
    *len = 0;
    if ((U64_HDMI_REG & U64_HDMI_HPD_CURRENT) == 0) {
        printf("[video] no hot-plug: nothing is attached, or it does not say so\n");
        return false;
    }
    if (!i2c || max < 128) {
        return false;
    }
    i2c->i2c_lock("video EDID");
    U64_HDMI_REG = U64_HDMI_DDC_ENABLE;                          // gate fix 10b: inside the lock - the bug report and the Picture service both read, and the one that waits must not find the DDC lines switched off by the one that finished
    i2c->set_channel(I2C_CHANNEL_HDMI);
    bool ok = i2c->i2c_read_block(0xA0, 0x00, buf, 128) == 0;
    if (ok) {
        *len = 128;
        if (buf[126] && max >= 256 && i2c->i2c_read_block(0xA0, 0x80, buf + 128, 128) == 0) {
            *len = 256;
        }
    } else {
        printf("[video] the screen did not answer on the DDC lines\n");
    }
    U64_HDMI_REG = U64_HDMI_DDC_DISABLE;
    i2c->i2c_unlock();
    return ok;
}

void video_apply(int sys, int hdmi)
{
    SetVideoPll((t_video_mode)sys, 0);
    SetVideoMode1080p((t_video_mode)sys, (t_hdmi_mode)hdmi);
    ResetHdmiPll();
    U64_HDMI_ENABLE = 1;
}

static void gw_wr(uint32_t off, uint8_t v) { *(volatile uint8_t *)(VID_IO_BASE + off) = v; }
static uint8_t gw_rd(uint32_t off) { return *(volatile uint8_t *)(VID_IO_BASE + off); }
static void gw_wait(int ms) { wait_ms(ms); }
static const GwIo k_gw_io = { gw_wr, gw_rd, gw_wait };

bool video_gateware_present(void)
{
    static bool seen = false;                      // an old host never grows the gateware: only a yes is kept
    if (!seen) {
        GwStatus st;
        seen = video_gw_probe_io(&k_gw_io, &st);
    }
    return seen;
}

int video_gateware_row(void)
{
    GwStatus st;
    if (!video_gw_probe_io(&k_gw_io, &st)) {
        return -1;
    }
    return st.mode < 12 ? st.mode : -1;
}

bool video_gateware_vic_scale(void)
{
    static bool seen = false;                      // the gateware does not change under a running application: only a yes is kept
    if (!seen) {
        GwStatus st;
        video_gw_probe_io(&k_gw_io, &st);
        seen = video_gw_has_scale(st);
    }
    return seen;
}

bool video_set_scale_gateware(int scale)
{
    return video_gw_set_scale_io(&k_gw_io, scale, GW_SCALE_TIMEOUT_MS);
}

// T306 D2: the scanline table of mode_req.v: 0x4F0F rewinds its write pointer, 0x4F0D writes a row and steps on, 0x4F0E b0 is "in use" and reads 0xB8 | b0
static constexpr uint32_t GW_SCAN_DATA = 0x4F0D, GW_SCANLINES = 0x4F0E, GW_SCAN_REWIND = 0x4F0F;

bool video_gateware_scanlines(void)
{
    return (gw_rd(GW_SCANLINES) & 0xFE) == 0xB8;
}

void video_set_scanlines_gateware(const uint8_t *table, int rows)
{
    if (!table || rows <= 0) {
        gw_wr(GW_SCANLINES, 0);
        return;
    }
    gw_wr(GW_SCAN_REWIND, 0);
    for (int r = 0; r < rows && r < VID_SCAN_ROWS; r++) {
        gw_wr(GW_SCAN_DATA, table[r] & 63);
    }
    gw_wr(GW_SCANLINES, 1);
}

bool video_gateware_vic_smooth(void)
{
    static bool seen = false;                      // as video_gateware_vic_scale: only a yes is kept
    if (!seen) {
        GwStatus st;
        video_gw_probe_io(&k_gw_io, &st);
        seen = video_gw_has_smooth(st);
    }
    return seen;
}

bool video_set_smooth_gateware(int on)
{
    return video_gw_set_smooth_io(&k_gw_io, on, GW_SCALE_TIMEOUT_MS);
}

bool video_gateware_follow(void)
{
    static bool seen = false;                      // as video_gateware_vic_scale: only a yes is kept
    if (!seen) {
        GwStatus st;
        video_gw_probe_io(&k_gw_io, &st);
        seen = video_gw_has_follow(st);
    }
    return seen;
}

bool video_set_follow_gateware(int on)
{
    return video_gw_set_follow_io(&k_gw_io, on, GW_APPLY_TIMEOUT_MS);
}

bool video_gateware_av(void)
{
    static bool seen = false;                      // as video_gateware_vic_scale: only a yes is kept
    if (!seen) {
        GwStatus st;
        video_gw_probe_io(&k_gw_io, &st);
        seen = video_gw_has_av(st);
    }
    return seen;
}

bool video_gateware_av_colour(void)
{
    static bool seen = false;                      // as video_gateware_av: only a yes is kept
    if (!seen) {
        GwStatus st;
        video_gw_probe_io(&k_gw_io, &st);
        seen = video_gw_has_av_colour(st);
    }
    return seen;
}

bool video_set_av_colour_gateware(int col)
{
    return video_gw_set_av_colour_io(&k_gw_io, col);
}

bool video_set_av_gateware(int mode)
{
    return video_gw_set_av_io(&k_gw_io, mode);
}

void video_set_av_menu(bool menu)
{
    if (video_gateware_av()) {
        video_gw_set_av_menu_io(&k_gw_io, menu);
    }
}

void video_set_av_layer(bool layer)
{
    if (video_gateware_av()) {
        video_gw_set_av_layer_io(&k_gw_io, layer);
    } else {
        g_av_layer = layer ? 1 : 0;               // kept for the first mode write
    }
}

bool video_apply_gateware(int sys, int hdmi)
{
    bool ok = video_gw_apply_io(&k_gw_io, sys, hdmi, GW_APPLY_TIMEOUT_MS);   // the synthesizer, the GTP and mmcm_pix follow the request
    if (!ok) {
        printf("[video] the gateware did not bring %s %s up\n", video_sys_name(sys), video_hdmi_name(hdmi));
    }
    U64_HDMI_ENABLE = 1;
    return ok;
}

bool video_edid_sig(uint32_t *sig)
{
    if ((U64_HDMI_REG & U64_HDMI_HPD_CURRENT) == 0 || !i2c) {
        return false;
    }
    uint8_t b[2] = { 0, 0 };
    i2c->i2c_lock("video EDID sig");
    U64_HDMI_REG = U64_HDMI_DDC_ENABLE;                          // gate fix 10b: inside the lock, as video_read_edid
    i2c->set_channel(I2C_CHANNEL_HDMI);
    bool ok = i2c->i2c_read_block(0xA0, 0x7E, b, 2) == 0;     // extension count, checksum
    U64_HDMI_REG = U64_HDMI_DDC_DISABLE;
    i2c->i2c_unlock();
    *sig = ok ? (0x80000000u | ((uint32_t)b[0] << 8) | b[1]) : 0x80000000u;   // attached, but it did not answer: its own value
    return true;
}

void video_start(int stored_sys, int stored_hdmi, int *used_sys, int *used_hdmi)
{
    int sys = (stored_sys >= 0) ? stored_sys : VID_SYS_PAL50;
    int hdmi;
    if (stored_hdmi >= 0 && stored_hdmi < VID_HDMI_COUNT) {
        hdmi = stored_hdmi;
        printf("[video] %s, %s (chosen)\n", video_sys_name(sys), video_hdmi_name(hdmi));
    } else {
        static uint8_t edid[256];
        int len = 0;
        video_read_edid(edid, sizeof(edid), &len);
        hdmi = video_mode_from_edid(edid, len, sys == VID_SYS_PAL50);
        printf("[video] %s, %s (from the screen, %d bytes of EDID)\n", video_sys_name(sys),
               video_hdmi_name(hdmi), len);
    }
    // The host app asks twice (before the flash disk is mounted, then with boot.cfg's choice). The same answer twice is not
    // applied twice: the PLL and the HDMI encoder are reset by video_apply, and the screen loses and regains its sync (T101 S9).
    if (video_current != video_pack(sys, hdmi)) {
        video_apply(sys, hdmi);
    } else {
        printf("[video] this mode is up already, not applied again\n");
    }
    video_current = video_pack(sys, hdmi);
    if (used_sys) {
        *used_sys = sys;
    }
    if (used_hdmi) {
        *used_hdmi = hdmi;
    }
}
#endif
