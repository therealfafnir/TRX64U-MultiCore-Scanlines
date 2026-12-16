#!/usr/bin/env python3
"""T239.6 D17: the behaviour A/B of the HOST app in ue2emu. The same walk (ab_emu.walk) on two images of the host app, BEFORE and AFTER, each scenario in its
own emulator from the same fixtures (flash image, USB sticks, SD card, cores), one value per line recorded after every step, then compared; the first
difference is named and the exit code is 1. The entry point and the list of normalisations is tests/hostapp/ab_emu.sh (its header).

  ab_emu.py --before DIR --after DIR --out DIR [--only S1,S2] [--jobs 1|2] [--walk FILE] [--kit DIR] [--emu PATH] [--reuse]
  ab_emu.py --compare --out DIR            compare the two runs already in DIR (no emulator)
  ab_emu.py --selftest                     the normalisers, the walk parser and the compare on planted differences (no emulator)

DIR (an images directory): hostapp_emu.elf (the host app linked with -DHOSTAPP_EMU_FLASH, ci/lib.sh link_host_app) and, for the core round, vc20.app and
vc20.elf (the VIC-20's app linked from the same SDK package: tests/hostapp/ab_emu_images.sh makes such a directory from a checkout). Recorded per step
(<out>/<before|after>/<scenario>/NN_<step>.png and .txt): the frame; the REST answers of the step's own calls and GET /v1/ui/state + GET /v1/status;
the host's console lines of the step (the UART, the emulator's stdout); the emulator's own lines (stderr: core starts by ICAP/IPROG, the USB stick's
syncs); every file of every emulated medium (path, size, SHA-256, times); the flash image's SHA-256 and the files of its /flash volume.
Exit: 0 no difference, 1 a difference (or a run that did not complete), 77 nothing to run with (no local emulator, kit or images: said out loud)."""
import argparse, base64, datetime, glob, hashlib, http.client, json, mmap, os, re, shutil, socket, struct, subprocess, sys, tempfile, time, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tests', 'updater'))
from fatread import Fat, mounted_region, holds_volume, SECTOR, C64U_CAPS  # noqa: E402

STAMP = '0.3.3-dev+ab0e0000'          # every version field of both builds (TRXVSTAMP, TRXHSTAMP, TRXBSTAMP, the core app's): a build's commit is no behaviour
FIXTIME = (2020, 1, 1, 12, 0, 0)       # mtime of every fixture file (the USB stick's FAT gets them, ue2-vfat image.rs): a time no RTC stamp of a run can have
KEYWAIT, SETTLE = 450, 900             # ms emulated after a key line, and at the end of every step before it is recorded (parity_walk.py's values)

# ---- the normalisations (ab_emu.sh lists the same ids in its header; the selftest checks it) ------------------------------------------------------------------
NORMS = {
    'rtc-fat': 'a FAT directory entry\'s create / write / access time that lies in the run\'s wall-clock window (+-15 h): the emulated RTC counts the Mac\'s '
               'UTC seconds (ue2-core misc.rs RtcTimer), FatFs stamps with it; shown as <rtc>, zero in the flash hash. A fixture\'s 2020-01-01 is compared. '
               'The "." and ".." entries of a folder carry the stamps of its creation: not listed, zero in the hash',
    'rtc-vsn': 'the volume serial number of a FAT or exFAT volume when it is a time in the window: as a FAT date-time (FatFs f_mkfs takes it from GET_FATTIME, '
               'the RTC) or as Unix seconds (ue2-vfat image.rs gives the USB stick\'s volume the Mac\'s clock); for exFAT also the two boot checksum sectors '
               'that cover it are zero in the hash',
    'rtc-text': 'a date-time stamp YYYYMMDD-HHMMSS / YYYY-MM-DD HH:MM:SS / YYYY-MM-DD HH:MM / YYYYMMDDHHMMSS (FTP MLSx) / Mmm DD HH:MM (FTP LIST, this '
                'year) in a REST body or header, an FTP reply or listing, a console line, a file name or a text file\'s content, when it names a time '
                'in the window: <rtc>',
    'token': 'every scenario starts on a flash without /Flash/trx/ui.token and is granted one (POST /v1/ui/grant, the first login): its 32 hex digits come '
             'from the timer jitter (uic_svc.cc do_grant). It is checked to be in the flash image, then it is <token> in every line, in ui.token\'s content '
             'and in the flash hash',
    'c64-cursor': 'the frame: a difference whose pixels all lie in one character cell outside the host canvas (the top-left 960 x 540) is the blinking C64 '
                  'cursor behind the host UI (parity_walk.py cursor_cell_only), not counted',
    'emu-time': 'in a log line (the console, the bug report\'s log, a text file the host writes such as REPORT/STARTLOG.TXT): a duration the app measured in '
                'emulated time (N ms, t+N, at +N ms, the "+N" after a t+<ms> in REPORT/MENUTIME.TXT) is <ms>, '
                'and the lines that exist only because such a duration crossed a limit are dropped (hostui.cc: '
                '"[host] render N ms" from 5 ms, "[host] long pass" above 100 ms, "[host] status refresh took" and "[host] build step ... took" from 20 ms; '
                'sectors.cc "[sectors] ... took" from 20 ms). The harness drives the emulator in real time, so where a key lands in emulated time moves by '
                'milliseconds from run to run',
    'usb-idle': 'the "@" that usb_base.cc prints after every 5 s without a USB event is taken off the line it lands on (the line itself is kept)',
    'console-stream': 'console and emulator lines are compared as one stream per scenario, not step by step: a line that arrives a moment later belongs to the '
                      'next step\'s record, but its place in the stream is the same',
    'heap-ptr': 'a memory address the host prints with %p (usb_scsi.cc / usb_ms_cbi.cc "Path Dev", usb_base.cc "Queue =", "This =", "this =", "Parent =", '
                '"bytes loaded from", disk.cc "partition_list is", "Partition created!", config.cc "opened flash:", sd_card.cc "initialized to true..", '
                'the two of "[TRX UI] LVGL ... buffers at A, B") is <ptr>: '
                'where the heap puts a block depends on the order of the allocations, and a rebuilt binary has another layout',
    'norm-size': 'a text file whose content one of these normalisations changed is listed with the length of the normalised text (size=<norm N>)',
    'sntp-time': 'the line "--> Time Received: <unix seconds> (current TZ = ...)" is dropped: the network time the host gets from the user-mode network '
                 'is the Mac\'s clock, and the line comes whenever that answer arrives',
    'slirp-port': 'the source port of a connection from the Mac (10.0.2.2:N, the user-mode network\'s address) in an FTP reply or a console line is <port>',
    'emu-run': 'in the emulator\'s own lines: the run\'s directory is <run>, the output directory (fixtures) <out>, the build\'s copy of its images '
               '<out>/img-<side>, a stick\'s work image <name>-<hash>, the ports picked for it <port>; its closing statistics lines (instructions, emulated '
               'seconds, MIPS, % of realtime) are dropped',
}


# ---- time window and stamps ---------------------------------------------------------------------------------------------------------------------------------
class Window:
    """The wall-clock span of the runs (UTC), widened by 15 h for any time zone the host app may apply."""
    def __init__(self):
        self.lo = self.hi = None

    def open(self):
        t = datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None)
        self.lo = t if self.lo is None else min(self.lo, t)

    def close(self):
        t = datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None)
        self.hi = t if self.hi is None else max(self.hi, t)

    def has(self, dt):
        if dt is None or self.lo is None:
            return False
        hi = self.hi or datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None)
        return self.lo - datetime.timedelta(hours=15) <= dt <= hi + datetime.timedelta(hours=15)


WIN = Window()


def mkdt(y, mo, d, h=0, mi=0, s=0):
    try:
        return datetime.datetime(y, mo, d, h, mi, s)
    except ValueError:
        return None


MONTHS = ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec']
STAMP_RES = [
    (re.compile(r'(?<!\d)(20\d\d)(\d\d)(\d\d)-(\d\d)(\d\d)(\d\d)(?!\d)'), lambda m: mkdt(*map(int, m.groups()))),
    (re.compile(r'(?<!\d)(20\d\d)-(\d\d)-(\d\d)[ T](\d\d):(\d\d):(\d\d)(?!\d)'), lambda m: mkdt(*map(int, m.groups()))),
    (re.compile(r'(?<!\d)(20\d\d)-(\d\d)-(\d\d)[ T](\d\d):(\d\d)(?![\d:])'), lambda m: mkdt(*map(int, m.groups()))),
    (re.compile(r'(?<![\d.])(20\d\d)(\d\d)(\d\d)(\d\d)(\d\d)(\d\d)(?!\d)'), lambda m: mkdt(*map(int, m.groups()))),          # FTP MLSx modify=
    (re.compile(r'\b(Jan|Feb|Mar|Apr|May|Jun|Jul|Aug|Sep|Oct|Nov|Dec) +(\d{1,2}) +(\d\d):(\d\d)\b'),                                # FTP LIST, this year
     lambda m: mkdt((WIN.lo or datetime.datetime.now(datetime.timezone.utc)).year, MONTHS.index(m.group(1)) + 1, int(m.group(2)), int(m.group(3)), int(m.group(4)))),
]


LOG_DROP = re.compile(r'^\[host\] render \d+ ms, \d+ px invalid$|^\[host\] long pass \d+ ms: |^\[host\] status refresh took \d+ ms$|'
                      r'^\[host\] build step: area \d+ stage \d+ took \d+ ms$|^\[sectors\] unit \d+: sector \d+ (read|write) took \d+ ms$|'
                      r'^--> Time Received: \d+ ')                                  # sntp-time: the Mac's clock, when its answer comes
LOG_MS = re.compile(r'(?<![\w.])\d+(?= ?ms\b)')
LOG_T = re.compile(r'\bt\+\d+\b')
LOG_DELTA = re.compile(r'(?<=t\+<ms> )\+\d+\b')                               # menu timing (T229): "t+2365 +635 build_ui: menu view"
LOG_BUFS = re.compile(r'(buffers at )[0-9A-Fa-f]{8}, [0-9A-Fa-f]{8}')            # LVGL's draw buffers: where a build's data ends
SLIRP_PORT = re.compile(r'\b10\.0\.2\.2:\d+')
LOG_PTR = re.compile(r'((?:Path Dev|Queue =|This =|this =|partition_list is|Partition created!|Parent =|opened flash:|bytes loaded from|initialized to true\.\.)'
                     r' )([0-9A-Fa-f]{8})(?: ([0-9A-Fa-f]{8}))?')


def norm_log(l):
    """emu-time, usb-idle, slirp-port on one log line; None when the line is dropped."""
    l = l.lstrip('@')
    if LOG_DROP.search(l):
        return None
    l = LOG_PTR.sub(lambda m: m.group(1) + '<ptr>' + (' <ptr>' if m.group(3) else ''), l)
    l = LOG_BUFS.sub(r'\1<ptr>, <ptr>', l)
    return SLIRP_PORT.sub('10.0.2.2:<port>', LOG_DELTA.sub('+<ms>', LOG_T.sub('t+<ms>', LOG_MS.sub('<ms>', l))))


def norm_log_text(t):
    """norm_log over every line of a text (a log file's content, the bug report)."""
    return '\n'.join(x for x in (norm_log(l) for l in t.split('\n')) if x is not None)


def norm_text(s):
    """rtc-text: a stamp that names a time in the window becomes <rtc>."""
    for rx, conv in STAMP_RES:
        s = rx.sub(lambda m: '<rtc>' if WIN.has(conv(m)) else m.group(0), s)
    return s


def fat_dt(date, tm):
    if date == 0:
        return None
    return mkdt(1980 + (date >> 9), (date >> 5) & 15, date & 31, tm >> 11, (tm >> 5) & 63, (tm & 31) * 2)


def fat_stamp_text(date, tm):
    dt = fat_dt(date, tm)
    if dt is None:
        return '-' if date == 0 and tm == 0 else 'raw:%04x/%04x' % (date, tm)
    return '<rtc>' if WIN.has(dt) else dt.strftime('%Y-%m-%d %H:%M:%S')


# ---- FAT listings -----------------------------------------------------------------------------------------------------------------------------------------
class Region:
    """bytes-like view of a file region (mmap + offset) for fatread.Fat: slices and len only."""
    def __init__(self, buf, base, size):
        self.b, self.base, self.size = buf, base, size

    def __len__(self):
        return self.size

    def __getitem__(self, k):
        if isinstance(k, slice):
            a, b, _ = k.indices(self.size)
            return bytes(self.b[self.base + a:self.base + b])
        return self.b[self.base + k]


class Walker(Fat):
    """fatread.Fat with the raw directory entries: name, attributes, size, first cluster, the times, and the entry's offset in the volume."""
    def dir_spans(self, c):
        if c == 0 and self.type != 32:
            o = (self.rsv + self.nfat * self.fatsz) * self.bps
            return [(o, self.rootn * 32)]
        return [((self.datastart + (x - 2) * self.spc) * self.bps, self.spc * self.bps) for x in self.chain(c or self.rootcl)]

    def raw_entries(self, c=0, dots=None):
        """The entries of a folder; `dots` (a list) collects the offsets of its "." and ".." entries, which carry the folder's RTC stamps."""
        out, lfn = [], []
        for off, n in self.dir_spans(c):
            raw = self.d[off:off + n]
            for i in range(0, len(raw), 32):
                e = raw[i:i + 32]
                if len(e) < 32 or e[0] == 0:
                    return out
                if e[0] == 0xE5:
                    lfn = []
                    continue
                if e[11] == 0x0F:
                    part = e[1:11] + e[14:26] + e[28:32]
                    lfn.insert(0, part.decode('utf-16le', 'replace').split('\x00')[0].replace('\uffff', ''))
                    continue
                if e[11] & 0x08:
                    lfn = []
                    continue
                sn = e[:8].decode('latin1').rstrip() + ('.' + e[8:11].decode('latin1').rstrip() if e[8:11].strip() else '')
                if sn in ('.', '..'):
                    if dots is not None:
                        dots.append(off + i)
                    lfn = []
                    continue
                hi, lo = struct.unpack_from('<H', e, 20)[0], struct.unpack_from('<H', e, 26)[0]
                ct, cd, ad, wt, wd = (struct.unpack_from('<H', e, k)[0] for k in (14, 16, 18, 22, 24))
                out.append(dict(name=''.join(lfn) or sn, short=sn, attr=e[11], dir=bool(e[11] & 0x10), size=struct.unpack_from('<I', e, 28)[0],
                                cl=(hi << 16) | lo, ct=ct, cd=cd, ad=ad, wt=wt, wd=wd, off=off + i))
                lfn = []
        return out


def fat_vsn(w):
    """The volume serial number and its offset in the boot sector."""
    o = 67 if w.type == 32 else 39
    return struct.unpack_from('<I', w.d[0:512], o)[0], o


def list_volume(w, lines, prefix, rtc_offsets, hash_files=True):
    """Every file and folder of the volume as lines; rtc_offsets collects (offset in the volume, length) of the times that are RTC stamps (rtc-fat)."""
    vsn, vo = fat_vsn(w)
    vdt = fat_dt(vsn >> 16, vsn & 0xFFFF)
    unix = datetime.datetime(1970, 1, 1) + datetime.timedelta(seconds=vsn)
    if WIN.has(vdt) or WIN.has(unix):
        rtc_offsets.append((vo, 4))
        lines.append('%s volume FAT%d serial <rtc>' % (prefix, w.type))
    else:
        lines.append('%s volume FAT%d serial %08x' % (prefix, w.type, vsn))

    def walk(c, path, depth):
        if depth > 12:
            lines.append('%s %s/ (deeper than 12 levels: not listed)' % (prefix, path))
            return
        dots = []
        ents = w.raw_entries(c, dots)
        for o in dots:                                               # "." and "..": not listed, their RTC stamps zero in the hash (rtc-fat)
            for do, to in ((16, 14), (24, 22), (18, None)):
                d, t = struct.unpack_from('<H', w.d[o + do:o + do + 2])[0], (struct.unpack_from('<H', w.d[o + to:o + to + 2])[0] if to else 0)
                if fat_stamp_text(d, t) == '<rtc>':
                    rtc_offsets.append((o + do, 2))
                    if to is not None:
                        rtc_offsets.append((o + to, 2))
                    if do == 16:
                        rtc_offsets.append((o + 13, 1))
        for e in sorted(ents, key=lambda e: e['name'].lower()):
            p = path + '/' + norm_text(e['name'])
            stamps = []
            for k, (d, t, do, to) in (('c', (e['cd'], e['ct'], 16, 14)), ('w', (e['wd'], e['wt'], 24, 22)), ('a', (e['ad'], 0, 18, None))):
                txt = fat_stamp_text(d, t)
                if txt == '<rtc>':
                    rtc_offsets.append((e['off'] + do, 2))
                    if to is not None:
                        rtc_offsets.append((e['off'] + to, 2))
                    if k == 'c':
                        rtc_offsets.append((e['off'] + 13, 1))       # the tenths of the create time
                if k == 'a':
                    txt = txt.split(' ')[0]
                stamps.append('%s=%s' % (k, txt))
            if e['dir']:
                lines.append('%s %s/ attr=%02x %s' % (prefix, p, e['attr'], ' '.join(stamps)))
                walk(e['cl'], p, depth + 1)
            else:
                h, size = '-', '%d' % e['size']
                if hash_files:
                    try:
                        data = raw = w.read(e)
                        if name_is_text(e['name']):
                            data = norm_log_text(norm_text(data.decode('latin1'))).encode('latin1')
                        if tok_now():
                            data = data.replace(tok_now().encode(), b'<token>')
                        if data != raw:                              # a normalised text (times, pointers): its length is the normalised one
                            size = '<norm %d>' % len(data)
                        h = hashlib.sha256(data).hexdigest()[:24]
                    except Exception as ex:
                        h = 'unreadable(%s)' % type(ex).__name__
                lines.append('%s %s size=%s sha=%s attr=%02x %s' % (prefix, p, size, h, e['attr'], ' '.join(stamps)))
    walk(0, '', 0)


import threading
_TL = threading.local()     # the granted token of the scenario this thread runs (--jobs 2 runs two scenarios in two threads)


def tok_now():
    return getattr(_TL, 'token', None)




def name_is_text(n):
    return n.lower().endswith(('.txt', '.cfg', '.log', '.ini', '.md', '.json', '.toml', '.token'))


def mbr_partition(buf):
    """(offset, size) of the first FAT or exFAT partition of a disk image with an MBR, or (0, len) for a superfloppy. Type 07 is the exFAT partition
    the File Browser's format writes (FatFs f_mkfs)."""
    b = bytes(buf[:512])
    if b[510:512] == b'\x55\xaa' and b[0x1BE + 4] in (0x01, 0x04, 0x06, 0x07, 0x0B, 0x0C, 0x0E):
        lba, n = struct.unpack_from('<II', b, 0x1BE + 8)
        return lba * 512, n * 512
    return 0, len(buf)


def exfat_record(mm, off, size, lines, prefix):
    """An exFAT volume (the File Browser's format, FatFs f_mkfs): its geometry, the entries of its root directory and the SHA-256 of the partition. The
    volume serial number is the RTC's FAT date-time (ff.c: st_dword(buf + BPB_VolIDEx, GET_FATTIME())): in the window it is <rtc> and zero in the hash,
    and so are the two boot checksum sectors that cover it (rtc-vsn); a file entry's times in the window are <rtc> and zero in the hash (rtc-fat)."""
    b = bytes(mm[off:off + 512])
    fat_off, fat_len, heap, ncl, root, vsn = struct.unpack_from('<IIIIII', b, 80)
    bps, spc = 1 << b[108], 1 << b[109]
    patch = {}                                                   # byte offset in the partition -> bytes
    vdt = fat_dt(vsn >> 16, vsn & 0xFFFF)
    vs = '<rtc>' if WIN.has(vdt) else '%08x' % vsn
    if WIN.has(vdt):
        for base in (0, 12 * bps):
            patch[base + 100] = bytes(4)
            patch[base + 11 * bps] = bytes(bps)
    lines.append('%s volume exFAT serial %s, %d B sectors, %d sectors a cluster, FAT at %d (%d), heap at %d, %d clusters, root cluster %d'
                 % (prefix, vs, bps, spc, fat_off, fat_len, heap, ncl, root))
    csz = bps * spc
    c, seen, ents = root, 0, []
    while 2 <= c < ncl + 2 and seen < 64:
        base = heap * bps + (c - 2) * csz
        for o in range(base, base + csz, 32):
            e = bytes(mm[off + o:off + o + 32])
            if e[0] == 0:
                c = 0
                break
            ents.append((o, e))
        else:
            nxt = struct.unpack_from('<I', bytes(mm[off + fat_off * bps + 4 * c:off + fat_off * bps + 4 * c + 4]))[0]
            c = nxt if nxt not in (0, 0xFFFFFFFF) else 0
            seen += 1
            continue
        break
    for o, e in ents:
        t = e[0]
        if t == 0x85:
            times = []
            for k in (8, 12, 16):
                v = struct.unpack_from('<I', e, k)[0]
                dt = fat_dt(v >> 16, v & 0xFFFF)
                times.append('<rtc>' if WIN.has(dt) else (dt.strftime('%Y-%m-%d %H:%M:%S') if dt else '%08x' % v))
                if WIN.has(dt):
                    patch[o + k] = bytes(4)
            if any(x == '<rtc>' for x in times):
                patch[o + 20] = bytes(3)                              # the 10 ms parts that go with them
            lines.append('%s entry file attr=%04x c=%s w=%s a=%s' % (prefix, struct.unpack_from('<H', e, 4)[0], times[0], times[1], times[2]))
        elif t == 0xC1:
            lines.append('%s entry name "%s"' % (prefix, e[2:32].decode('utf-16-le', 'replace').rstrip('\x00')))
        else:
            lines.append('%s entry type %02x %s' % (prefix, t, e[1:].hex()))
    h = hashlib.sha256()
    pos, step = 0, 1 << 20
    marks = sorted(patch)
    while pos < size:
        end = min(size, pos + step)
        chunk = bytearray(mm[off + pos:off + end])
        for m in marks:
            if pos <= m < end:
                pb = patch[m]
                chunk[m - pos:m - pos + len(pb)] = pb[:end - m]
        h.update(chunk)
        pos = end
    lines.append('%s partition sha=%s (%d rtc fields zeroed)' % (prefix, h.hexdigest()[:24], len(patch)))


def list_disk(path, lines, prefix):
    """A disk image (USB stick, SD card): its partition's files, or the raw image's SHA-256 when no FAT can be read there."""
    if not path or not os.path.exists(path):
        lines.append('%s (no image)' % prefix)
        return
    with open(path, 'rb') as f:
        mm = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
        try:
            off, n = mbr_partition(mm)
            try:
                if bytes(mm[off + 3:off + 11]) == b'EXFAT   ':
                    exfat_record(mm, off, min(n, len(mm) - off), lines, prefix)
                    return
                w = Walker(Region(mm, off, min(n, len(mm) - off)))
                list_volume(w, lines, prefix, [])
            except Exception as ex:
                h = hashlib.sha256()
                h.update(mm[:])
                lines.append('%s no FAT readable (%s): raw sha=%s' % (prefix, type(ex).__name__, h.hexdigest()[:24]))
        finally:
            mm.close()


def flash_record(path, lines):
    """The flash image: the files of the mounted /flash volume, and the SHA-256 of the whole image with the RTC stamps of that volume zeroed (rtc-fat,
    rtc-vsn) and the granted token, if any, replaced (token)."""
    raw = bytearray(open(path, 'rb').read())
    off, nsec = mounted_region(raw, C64U_CAPS)
    if holds_volume(raw, (off, nsec)):
        w = Walker(Region(raw, off, nsec * SECTOR))
        rtc = []
        vl = []
        list_volume(w, vl, 'flash', rtc)
        for o, n in rtc:
            raw[off + o:off + o + n] = bytes(n)
        if tok_now():
            raw = bytearray(bytes(raw).replace(tok_now().encode(), b'T' * 32))
        lines.append('flash sha=%s (rtc stamps zeroed: %d)' % (hashlib.sha256(raw).hexdigest()[:24], len(rtc)))
        lines.extend(vl)
    else:
        lines.append('flash sha=%s (no /flash volume at %#x)' % (hashlib.sha256(raw).hexdigest()[:24], off))


def stable_read_flash(path, lines, settle_wall=0.7):
    """ue2emu writes a changed sector back 500 ms of wall time after the first change (flash.rs FLUSH_DELAY): read when the file has not changed for
    `settle_wall` seconds, twice the same."""
    for _ in range(20):
        a = os.stat(path).st_mtime
        if time.time() - a < settle_wall:
            time.sleep(settle_wall)
            continue
        h1 = hashlib.sha256(open(path, 'rb').read()).digest()
        time.sleep(0.05)
        if os.stat(path).st_mtime == a and hashlib.sha256(open(path, 'rb').read()).digest() == h1:
            break
    flash_record(path, lines)


# ---- JSON and text as lines -----------------------------------------------------------------------------------------------------------------------------
def json_lines(text, prefix):
    try:
        o = json.loads(text)
    except Exception:
        return ['%s (not JSON) %s' % (prefix, l) for l in norm_text(text).splitlines()] or ['%s (empty)' % prefix]
    out = []

    def walk(v, p):
        if isinstance(v, dict):
            out.append('%s%s {%d}' % (prefix, p, len(v)))
            for k, x in v.items():
                walk(x, p + '.' + k)
        elif isinstance(v, list):
            out.append('%s%s [%d]' % (prefix, p, len(v)))
            for i, x in enumerate(v):
                walk(x, '%s[%d]' % (p, i))
        else:
            out.append('%s%s = %s' % (prefix, p, norm_text(json.dumps(v, ensure_ascii=False))))
    walk(o, '')
    return out


def html_lines(text, prefix):
    return ['%s %s' % (prefix, l) for l in norm_text(text).replace('><', '>\n<').splitlines()]


def body_lines(ctype, body, prefix):
    t = body.decode('utf-8', 'replace')
    if 'json' in ctype or t[:1] in '{[':
        return json_lines(t, prefix)
    if 'html' in ctype:
        return html_lines(t, prefix)
    return ['%s %s' % (prefix, l) for l in norm_log_text(norm_text(t)).splitlines()] or ['%s (empty)' % prefix]     # the bug report holds the log


# ---- the walk ---------------------------------------------------------------------------------------------------------------------------------------
# ab_emu.walk: `scenario NAME key=value...`, then `step NAME`, then lines. A step's lines are the emulator's control language (key, wait, type, hold,
# release, restore, usbkey, rocker, expect-console, ...) or the harness's own verbs:
#   ftp 'CMD ARG' ...                                            one FTP session (do_ftp), recorded reply by reply
#   rest METHOD PATH [BODY] [tok=none|bad|bearer|xtrx|query] [hdr=NAME:VALUE|NAME:N*C] [repeat=N:TEXT] [chunked]
#                                                                one HTTP request to the host app, recorded (status, type, disposition, body as lines);
#                                                                N*C a header of N characters C, repeat= a body of TEXT N times, chunked: sent chunked
#   ws PATH [recv N] [send JSON ...]                             a WebSocket session: its first N messages, then the reply to each message sent
#   restart                                                      a clean quit (the flash and the sticks written) and the same machine started again
# Every key line is followed by KEYWAIT ms, every step by SETTLE ms, then the step is recorded. @TOK@ in a line is the token, @Q@ the question id the last T106
# page named (name="q" value=...), @UQ@ the one the last service answer named ("q":...).
def parse_walk(text):
    scen = []
    for n, ln in enumerate(text.splitlines(), 1):
        s = ln.strip()
        if not s.startswith(('type ', 'rest ', 'ws ')):
            s = s.split('#', 1)[0].strip()
        if not s:
            continue
        if s.startswith('scenario '):
            f = s.split()
            opts = {}
            for kv in f[2:]:
                k, _, v = kv.partition('=')
                opts[k] = v or '1'
            scen.append({'name': f[1], 'opts': opts, 'steps': []})
        elif s.startswith('step '):
            if not scen:
                raise SystemExit('walk line %d: a step before the first scenario' % n)
            scen[-1]['steps'].append({'name': s.split()[1], 'cmds': []})
        else:
            if not scen or not scen[-1]['steps']:
                raise SystemExit('walk line %d: a line before the first step: %s' % (n, s))
            scen[-1]['steps'][-1]['cmds'].append(s)
    names = [x['name'] for x in scen]
    if len(names) != len(set(names)):
        raise SystemExit('walk: a scenario name twice')
    return scen


# ---- fixtures (made once per invocation, the same bytes for both builds) ----------------------------------------------------------------------------------
def fix_times(top):
    t = time.mktime(datetime.datetime(*FIXTIME).timetuple())
    for d, ds, fs in os.walk(top):
        for x in fs + ds:
            os.utime(os.path.join(d, x), (t, t), follow_symlinks=False)
    os.utime(top, (t, t))


def run_py(*args):
    subprocess.run([sys.executable] + list(args), check=True, stdout=subprocess.DEVNULL)


_FX_LOCK = threading.RLock()


def _locked(f):
    """The fixtures are made once per invocation; two runs at a time (--jobs 2) must not make the same one twice."""
    def g(*a, **k):
        with _FX_LOCK:
            return f(*a, **k)
    return g


class Fixtures:
    def __init__(self, out, kit):
        self.d = os.path.join(out, 'fixtures')
        self.kit = kit
        self.made = {}

    @_locked
    def gen(self, name):
        """A generator's output dir (tests/hostapp/mk*.py: the real writers of the formats), once."""
        d = os.path.join(self.d, 'gen', name)
        if not os.path.isdir(d):
            os.makedirs(d)
            run_py(os.path.join(ROOT, 'tests', 'hostapp', name + '.py'), d)
        return d

    @_locked
    def flash(self, kind):
        """installed: the kit's flash with /Flash/trx/host.cfg [Setup] Wizard=none Version=STAMP (an installed host, emu_host.sh installed_flash); updated:
        the same with Wizard=update (the first start after an update, hostsetup_board.cc occasion TO_UPDATE); new: the kit's flash as it is (a new
        installation: the setup wizard)."""
        p = os.path.join(self.d, 'flash-%s.bin' % kind)
        if os.path.exists(p):
            return p
        os.makedirs(self.d, exist_ok=True)
        tmp = p + '.tmp'
        shutil.copy(os.path.join(self.kit, 'flash.bin'), tmp)
        if kind in ('installed', 'updated'):
            run_py(os.path.join(ROOT, 'tests', 'updater', 'fatwrite.py'), 'section', tmp, 'trx/host.cfg', 'Setup',
                   'Wizard=%s' % ('none' if kind == 'installed' else 'update'), 'Version=' + STAMP)
        elif kind != 'new':
            raise SystemExit('walk: flash=%s is neither installed, updated nor new' % kind)
        os.rename(tmp, p)
        return p

    @_locked
    def bitstream(self):
        """A full bitstream of the XC7A50T (tools/test_cor_pack.py full_bit, the packer's own test data) for the large VIC-20 .cor of the core round."""
        p = os.path.join(self.d, 'vc20.bit')
        if not os.path.exists(p):
            os.makedirs(self.d, exist_ok=True)
            sys.path.insert(0, os.path.join(ROOT, 'tools'))
            import test_cor_pack as TC
            open(p, 'wb').write(TC.full_bit(frames=2000))
        return p

    @_locked
    def sd(self):
        """An SD card: a 64 MiB FAT32 image made once (u64-emulator scripts/make-sd-image.sh), None when that script is not here."""
        p = os.path.join(self.d, 'sd.img')
        if os.path.exists(p):
            return p
        mk = os.path.expanduser('~/Development/u64-emulator/scripts/make-sd-image.sh')
        if not os.path.exists(mk):
            return None
        os.makedirs(self.d, exist_ok=True)
        subprocess.run(['bash', mk, p, '64'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return p

    @_locked
    def stick(self, kind):
        """A USB stick's directory (its files get FIXTIME)."""
        d = os.path.join(self.d, 'stick-' + kind)
        if os.path.isdir(d):
            return d
        os.makedirs(d)
        mk = getattr(self, 'stick_' + kind.replace('-', '_'), None)
        if not mk:
            raise SystemExit('walk: no stick "%s"' % kind)
        mk(d)
        fix_times(d)
        return d

    def stick_empty(self, d):
        open(os.path.join(d, 'readme.txt'), 'w').write('an almost empty stick\n')

    def stick_main(self, d):
        """The stick of the main walk: the VIC-20 .cor (@VC20@: put in per build), its roms and three configs, the docs (update packages, a vendor file
        that is no update, plain files), games, a folder of 80 files, a zip, firmware files for convert / restore / ESP32."""
        for sub in ('cores/vc20/roms', 'cores/vc20/configs', 'cores/zzold/roms', 'docs', 'games', 'many', 'zips', 'fw', 'esp'):
            os.makedirs(os.path.join(d, sub))
        open(os.path.join(d, 'cores', 'zzold', 'roms', 'old.rom'), 'wb').write(bytes(range(256)) * 4)   # a folder of no core (Cores and ROMs deletes it); after vc20.cor
        for n, sz in (('basic.bin', 8192), ('kernal.bin', 8192), ('char.bin', 4096)):
            open(os.path.join(d, 'cores/vc20/roms', n), 'wb').write(bytes(sz))
        for n in ('Alpha', 'Bravo', 'Charlie'):
            open(os.path.join(d, 'cores/vc20/configs', n + '.cfg'), 'w').write('# ab_emu config\n')
        tx = self.gen('mktxutest')
        for n in ('both.txu', 'app_only.txu', 'crc.txu', 'not_txu.cfw'):
            shutil.copy(os.path.join(tx, n), os.path.join(d, 'docs', n))
        open(os.path.join(d, 'docs', 'readme.txt'), 'w').write('hello\n' * 400)
        open(os.path.join(d, 'docs', 'notes.md'), 'w').write('# notes\nsecond line\n')
        for i in range(1, 4):
            open(os.path.join(d, 'games', 'game%d.prg' % i), 'wb').write(bytes([1, 8]) + bytes(range(256)) * i)
        for i in range(1, 81):
            open(os.path.join(d, 'many', 'file%02d.txt' % i), 'w').write('x%d\n' % i)
        write_zips(os.path.join(d, 'zips'))
        cv = self.gen('mkconvtest')
        shutil.copy(os.path.join(cv, 'vendor.cfw'), os.path.join(d, 'fw', 'vendor.cfw'))
        shutil.copy(os.path.join(cv, 'vendor.ue2'), os.path.join(d, 'fw', 'vendor.ue2'))
        rs = self.gen('mkrestoretest')
        for n in ('backup.cor', 'tester.cfw', 'mc_update.cfw', 'foreign.cor'):
            shutil.copy(os.path.join(rs, n), os.path.join(d, 'fw', n))
        es = self.gen('mkesptest')
        for n in ('v111.ue2', 'damaged.ue2', 'plain.cfw'):
            shutil.copy(os.path.join(es, n), os.path.join(d, 'esp', n))

    def stick_txp(self, d):
        """The patches of T271 (tests/hostapp/mktxptest.py, the real writer tools/txp_pack.py): two vendor-style firmwares and the patches that name them,
        one that fits no firmware, a damaged one, one that needs the ESP32 at 1.30, one whose name is too long (emu_t271_txp.sh's stick)."""
        g = self.gen('mktxptest')
        c = os.path.join(d, 'cores')
        os.makedirs(c)
        for src, dst in (('fw121.ue2', 'a_fw121.ue2'), ('fw130.ue2', 'b_fw130.ue2'), ('good.txp', 'c_prkl_p19.txp'), ('good_p12.txp', 'd_prkl_p12.txp'),
                         ('nofit.txp', 'e_prkl_needs_132.txp'), ('bad_app_sha.txp', 'f_prkl_damaged.txp'), ('esp130.txp', 'g_prkl_esp130.txp'),
                         ('good.txp', 'h_this_patch_file_name_is_too_long.txp')):
            shutil.copy(os.path.join(g, src), os.path.join(c, dst))

    def stick_scratch(self, d):
        """A second stick the walk may format and write: a few files, the two zips again and (per build, prepare_work) cores/apps/unzip.u2a: the File
        Browser's unzip loads unzip.u2a from <medium of the zip>/cores/apps, then /SD/cores/apps (host_core_flow_zip.cc)."""
        write_zips(os.path.join(d, 'a_zips'))                  # first row in either order (folders first or by name)
        os.makedirs(os.path.join(d, 'old'))
        open(os.path.join(d, 'old', 'a.txt'), 'w').write('A\n')
        open(os.path.join(d, 'b.prg'), 'wb').write(bytes([1, 8, 0, 0]))

    def stick_cores24(self, d):
        """A card full of cores: 24 copies of the VIC-20 .cor (@VC20@), for the wizard's page of cores."""
        os.makedirs(os.path.join(d, 'cores'))
        open(os.path.join(d, 'cores', '.vc20-copies'), 'w').write('24\n')

    def stick_cores33(self, d):
        os.makedirs(os.path.join(d, 'cores'))
        open(os.path.join(d, 'cores', '.vc20-copies'), 'w').write('33\n')


# ---- the emulator -----------------------------------------------------------------------------------------------------------------------------------
def free_port():
    s = socket.socket()
    s.bind(('127.0.0.1', 0))
    p = s.getsockname()[1]
    s.close()
    return p


def tail(path, n=30):
    try:
        return ''.join(open(path, errors='replace').readlines()[-n:])
    except Exception:
        return '(none)'


class LogCursor:
    """The complete lines a log file got since the last call (a partial last line waits for the next)."""
    def __init__(self, path):
        self.path, self.pos, self.rest = path, 0, b''

    def take(self):
        try:
            with open(self.path, 'rb') as f:
                f.seek(self.pos)
                data = f.read()
        except FileNotFoundError:
            return []
        self.pos += len(data)
        data = self.rest + data
        lines = data.split(b'\n')
        self.rest = lines.pop()
        return [l.decode('utf-8', 'replace').rstrip('\r') for l in lines]


class Emu:
    def __init__(self, a, work, img, opts, fx):
        self.a, self.work, self.img, self.opts, self.fx = a, work, img, opts, fx
        self.tok = None
        self.last_q = self.last_uq = ''          # the question ids of the last answers that named one (@Q@: the T106 page's, @UQ@: the service's)
        self.p = None
        self.sticks = []

    def argv(self):
        w = self.work
        argv = ['nice', '-n', '15', self.a.emu, 'run', '--board', 'c64u', '--caps', '24E40226', '--trx-io=on', '--icap', '--cor-dir', os.path.join(w, 'cors'),
                '--core-dir', os.path.join(w, 'profiles'), '--firmware', os.path.join(self.img, 'hostapp_emu.elf'), '--roms', os.path.join(self.a.kit, 'roms'),
                '--flash', os.path.join(w, 'flash.bin')]
        for s in self.sticks:
            argv += ['--usb-dir', s]
        argv += ['--usb-dir-work', os.path.join(w, 'usbwork')]
        if os.path.exists(os.path.join(w, 'sd.img')):
            argv += ['--sd', os.path.join(w, 'sd.img')]
        if self.opts.get('usbkbd'):
            argv += ['--usb-keyboard']
        if self.opts.get('screen'):
            argv += ['--screen', self.opts['screen']]
        self.ctlport, self.http, self.ftp = free_port(), free_port(), free_port()
        self.pasv = {g: free_port() for g in range(FTP_PASV0, FTP_PASV0 + FTP_PASVN)}
        fwd = ['tcp:127.0.0.1:%d:80' % self.http, 'tcp:127.0.0.1:%d:21' % self.ftp] + ['tcp:127.0.0.1:%d:%d' % (h, g) for g, h in self.pasv.items()]
        argv += ['--headless', '--speed', 'realtime', '--net', 'user', '--hostfwd', ','.join(fwd),
                 '--control', '127.0.0.1:%d' % self.ctlport, '--max-seconds', str(int(self.opts.get('max', '1500')))]
        return argv

    def start(self):
        self.out_f = open(os.path.join(self.work, 'console.log'), 'ab')
        self.err_f = open(os.path.join(self.work, 'emu.log'), 'ab')
        WIN.open()
        self.p = subprocess.Popen(self.argv(), stdout=self.out_f, stderr=self.err_f, cwd=self.work)
        LIVE.add(self.p)
        self.sock = None
        for _ in range(300):
            try:
                self.sock = socket.create_connection(('127.0.0.1', self.ctlport))
                break
            except OSError:
                if self.p.poll() is not None:
                    break
                time.sleep(0.1)
        if not self.sock:
            raise RuntimeError('no control port; emulator log:\n' + tail(os.path.join(self.work, 'emu.log')))
        self.rf = self.sock.makefile('r')

    def ctl(self, line):
        self.sock.sendall((line + '\n').encode())
        lines = []
        while True:
            l = self.rf.readline()
            if not l:
                return 'error closed', lines
            l = l.rstrip('\n')
            if l.startswith('ok') or l.startswith('error'):
                return l, lines
            lines.append(l)

    def must(self, line):
        r, ls = self.ctl(line)
        if not r.startswith('ok'):
            raise RuntimeError('"%s" -> %s %s' % (line, r, ' | '.join(ls)[:300]))
        return ls

    def boot(self):
        """Until the host app serves the web (its line "[web] http"), then 1.5 s; the first GET /v1/ui/hello that answers; then the grant (token)."""
        r, _ = self.ctl('expect-console "[web] http" 180000')
        if not r.startswith('ok'):
            raise RuntimeError('the host app did not come up (%s); console tail:\n%s' % (r, tail(os.path.join(self.work, 'console.log'))))
        self.must('wait 1500')
        for _ in range(60):
            st, _, _ = self.http_req('GET', '/v1/ui/hello', tok='none')
            if st == 200:
                break
            self.must('wait 500')
        else:
            raise RuntimeError('no answer to GET /v1/ui/hello')
        if self.tok:
            return 'token kept'
        st, h, b = self.http_req('POST', '/v1/ui/grant', tok='none')
        try:
            t = json.loads(b).get('token', '')
        except Exception:
            t = ''
        if st != 200 or not re.fullmatch(r'[0-9a-f]{32}', t or ''):
            raise RuntimeError('the first login got no token: %d %s' % (st, b[:120]))
        self.tok = t
        _TL.token = t
        self.must('wait 1500')
        time.sleep(0.8)
        return 'token granted, in the flash image: %s' % ('yes' if t.encode() in open(os.path.join(self.work, 'flash.bin'), 'rb').read() else 'NO')

    def http_req(self, method, path, body=None, tok='query', headers=None):
        """(status, headers dict, body bytes); status 0 when the connection failed."""
        hdr = dict(headers or {})
        t = self.tok
        if tok == 'bad' and t:
            t = t[:-1] + ('0' if t[-1] != '0' else '1')
        if t and tok in ('query', 'bad'):
            path += ('&' if '?' in path else '?') + 't=' + t
        elif t and tok == 'bearer':
            hdr['Authorization'] = 'Bearer ' + t
        elif t and tok == 'xtrx':
            hdr['X-Trx-Token'] = t
        if body is not None:
            body = body.encode() if isinstance(body, str) else body
            hdr.setdefault('Content-Type', 'application/json' if body[:1] in (b'{', b'[') else 'application/x-www-form-urlencoded')
        chunked = hdr.pop('chunked', None) is not None
        try:
            c = http.client.HTTPConnection('127.0.0.1', self.http, timeout=25)
            if chunked:
                c.request(method, path, body=iter([body or b'']), headers=hdr, encode_chunked=True)
            else:
                c.request(method, path, body=body, headers=hdr)
            r = c.getresponse()
            data = r.read()
            h = {k.lower(): v for k, v in r.getheaders()}
            c.close()
            return r.status, h, data
        except Exception as ex:
            return 0, {}, ('%s: %s' % (type(ex).__name__, ex)).encode()

    def state(self):
        for _ in range(20):
            st, h, b = self.http_req('GET', '/v1/ui/state')
            if st != 504:
                return st, h, b
            self.must('wait 500')
        return st, h, b

    def ws(self, path, sends, nfirst):
        """A WebSocket session, recorded so that two runs give the same lines: the upgrade's status line, the first `nfirst` messages (hello, the first
        snapshot), then per message sent the reply to it (an intent's ack by its id, the sub / get / error answer, a JSON-RPC reply by its id); the
        snapshots and notes the service pushes while the harness waits for a reply are counted out (their number follows the emulated time), every other
        pushed message (an event) is recorded where it came."""
        out = []
        p = path.replace('@TOK@', self.tok or '')
        sk = socket.create_connection(('127.0.0.1', self.http), timeout=10)
        key = base64.b64encode(b'ab_emu-ws-key-16').decode()
        sk.sendall(('GET %s HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n'
                    % (p, key)).encode())
        buf = b''
        while b'\r\n\r\n' not in buf:
            c = sk.recv(4096)
            if not c:
                break
            buf += c
        head, _, rest = buf.partition(b'\r\n\r\n')
        out.append('upgrade ' + head.split(b'\r\n')[0].decode('latin1'))
        if b' 101 ' not in head.split(b'\r\n')[0]:
            out.extend(body_lines('application/json', rest, '  body'))
            sk.close()
            return out
        pend = [rest]

        def rd(n):
            d = pend[0][:n]
            pend[0] = pend[0][n:]
            while len(d) < n:
                c = sk.recv(n - len(d))
                if not c:
                    raise EOFError
                d += c
            return d

        def recv(timeout):
            sk.settimeout(timeout)
            h = rd(2)
            ln = h[1] & 127
            if ln == 126:
                ln = struct.unpack('>H', rd(2))[0]
            elif ln == 127:
                ln = struct.unpack('>Q', rd(8))[0]
            op, m = h[0] & 15, rd(ln).decode('utf-8', 'replace')
            try:
                return op, m, json.loads(m)
            except Exception:
                return op, m, None

        def push(o):
            return isinstance(o, dict) and o.get('t') in ('snap', 'note')
        for i in range(nfirst):
            try:
                op, m, o = recv(5)
                out.extend(json_lines(m, '  first%d' % (i + 1)))
            except (socket.timeout, EOFError, OSError):
                out.append('  (no message %d)' % (i + 1))
        for k, sent in enumerate(sends):
            pl = sent.replace('@TOK@', self.tok or '').encode()
            mask = b'\x01\x02\x03\x04'
            hdr = bytes([0x81, 0x80 | len(pl)]) if len(pl) < 126 else bytes([0x81, 0x80 | 126]) + struct.pack('>H', len(pl))
            sk.sendall(hdr + mask + bytes(b ^ mask[i % 4] for i, b in enumerate(pl)))
            out.append('  sent %s' % sent)
            try:
                so = json.loads(sent)
            except Exception:
                so = None
            if isinstance(so, dict) and so.get('jsonrpc') and 'id' not in so:
                want = None                                     # a JSON-RPC notification: no reply
            elif isinstance(so, dict) and so.get('jsonrpc'):
                want = lambda o, i=so['id']: isinstance(o, dict) and o.get('id') == i
            elif isinstance(so, dict) and 'do' in so:
                want = lambda o, i=so.get('id'): isinstance(o, dict) and o.get('t') == 'ack' and (i is None or o.get('id') == i)
            elif isinstance(so, dict) and so.get('t') == 'get':
                want = lambda o: isinstance(o, dict) and o.get('t') in ('snap', 'error')
            elif isinstance(so, dict) and so.get('t') == 'sub':
                want = lambda o: isinstance(o, dict) and o.get('t') == 'sub'
            else:
                want = lambda o: o is None or (isinstance(o, dict) and ('error' in o or o.get('t') == 'error'))
            t0, skipped = time.time(), 0
            while True:
                left = (1.5 if want is None else 6) - (time.time() - t0)
                if left <= 0:
                    out.append('  (no reply)' if want else '  (no reply, as for a notification)')
                    break
                try:
                    op, m, o = recv(left)
                except (socket.timeout, EOFError, OSError):
                    out.append('  (no reply)' if want else '  (no reply, as for a notification)')
                    break
                if op == 8:
                    out.append('  close frame')
                    break
                if want and want(o):
                    out.extend(json_lines(m, '  reply%d' % (k + 1)))
                    break
                if push(o):
                    skipped += 1
                    continue
                out.extend(json_lines(m, '  event'))
        try:
            sk.sendall(bytes([0x88, 0x80]) + b'\x00\x00\x00\x00')
        except OSError:
            pass
        sk.close()
        return out

    def quit(self):
        try:
            self.ctl('quit')
        except Exception:
            pass
        try:
            self.p.wait(timeout=60)
        except Exception:
            self.p.kill()
            self.p.wait()
        LIVE.discard(self.p)
        WIN.close()
        self.out_f.close()
        self.err_f.close()


# ---- running a scenario on one build ----------------------------------------------------------------------------------------------------------------------
EMU_STATS = re.compile(r'^\d+ instructions, .* s emulated|^\d+ MIPS, \d+ % of realtime')


def norm_emu_line(l, work):
    l = l.replace(work, '<run>').replace(os.path.realpath(work), '<run>')
    out = os.path.dirname(os.path.dirname(work))                # <out>: the fixtures (the bitstream the cores hand back to) live there
    l = l.replace(os.path.realpath(out), '<out>').replace(out, '<out>')
    l = re.sub(r'127\.0\.0\.1:\d+', '127.0.0.1:<port>', l)
    l = re.sub(r'(usbwork/[^/ ]+)-[0-9a-f]{10}(?=/)', r'\1-<hash>', l)       # ue2emu names a stick's work image after a hash of its path
    l = l.replace('/img-before/', '/img-<side>/').replace('/img-after/', '/img-<side>/')   # the build's own copy of the images
    l = re.sub(r'(?<=[ :])\d{4,5}(?= ->|->)', '<port>', l)
    return norm_text(l)


def step_lines(e, rec, extra):
    """The step's record after its own lines (extra): state, status, console, emulator lines, media, flash."""
    lines = list(extra)
    st, h, b = e.state()
    lines.append('state GET /v1/ui/state -> %d' % st)
    lines += body_lines(h.get('content-type', ''), b, '  state')
    st, h, b = e.http_req('GET', '/v1/status', tok='none')
    lines.append('status GET /v1/status -> %d' % st)
    lines += body_lines(h.get('content-type', ''), b, '  status')
    lines += [x for x in (norm_console('console | ' + norm_text(l)) for l in rec['con'].take()) if x is not None]
    lines += ['emulator | ' + norm_emu_line(l, e.work) for l in rec['err'].take() if not EMU_STATS.search(l)]
    if tok_now():
        lines = [l.replace(tok_now(), '<token>') for l in lines]
    for i, s in enumerate(e.sticks):
        list_disk(usb_image(e.work, s), lines, 'usb%d' % i)
    if os.path.exists(os.path.join(e.work, 'sd.img')):
        list_disk(os.path.join(e.work, 'sd.img'), lines, 'sd')
    stable_read_flash(os.path.join(e.work, 'flash.bin'), lines)
    return lines


def usb_image(work, stick):
    """The image the guest writes for the --usb-dir stick: ue2-vfat keeps snapshot.img (a copy between run slices, no half block write) beside image-<n>.img
    in <usbwork>/<name>-<hash>/; the newest of them."""
    base = os.path.basename(stick.rstrip('/'))
    cands = []
    for d in glob.glob(os.path.join(work, 'usbwork', base + '-*')):
        for n in ['snapshot.img'] + sorted(glob.glob(os.path.join(d, 'image-*.img'))):
            p = os.path.join(d, n)
            if os.path.exists(p):
                cands.append(p)
    snap = [c for c in cands if c.endswith('snapshot.img')]
    return snap[0] if snap else (max(cands, key=os.path.getmtime) if cands else None)


def put_vc20(img, fx, dest_dir, name='vc20.cor'):
    """The large VIC-20 .cor of this build: the fixture bitstream and the build's vc20.app (tools/cor_pack.py pack_large); None when the images have none."""
    app = os.path.join(img, 'vc20.app')
    if not os.path.exists(app):
        return None
    p = os.path.join(img, 'vc20-large.cor')
    with _FX_LOCK:
        if not os.path.exists(p):
            sys.path.insert(0, os.path.join(ROOT, 'tools'))
            import cor_pack as C
            open(p + '.tmp', 'wb').write(C.pack_large('vc20', 'VIC-20', STAMP, open(fx.bitstream(), 'rb').read(), open(app, 'rb').read()))
            os.rename(p + '.tmp', p)
    os.makedirs(dest_dir, exist_ok=True)
    shutil.copy(p, os.path.join(dest_dir, name))
    return os.path.join(dest_dir, name)


def write_zips(d):
    import zipfile
    os.makedirs(d, exist_ok=True)
    with zipfile.ZipFile(os.path.join(d, 'pack.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
        for i in range(1, 4):
            z.writestr(zipfile.ZipInfo('pack/item%d.prg' % i, date_time=FIXTIME), bytes([1, 8]) + bytes(range(64)) * i)
    with zipfile.ZipFile(os.path.join(d, 'single.zip'), 'w', zipfile.ZIP_DEFLATED) as z:
        z.writestr(zipfile.ZipInfo('one.prg', date_time=FIXTIME), bytes([1, 8, 0x60]))


def prepare_work(a, tag, scen, img, fx):
    w = os.path.join(a.out, tag, 'work-' + scen['name'])
    shutil.rmtree(w, ignore_errors=True)
    for d in ('cors', 'profiles', 'usbwork'):
        os.makedirs(os.path.join(w, d))
    o = scen['opts']
    shutil.copy(fx.flash(o.get('flash', 'installed')), os.path.join(w, 'flash.bin'))
    sticks = []
    for i, kind in enumerate([x for x in o.get('stick', 'main').split(',') if x]):
        dst = os.path.join(w, 'stick%d-%s' % (i, kind))
        shutil.copytree(fx.stick(kind), dst, symlinks=True)
        cores = os.path.join(dst, 'cores')
        cp = os.path.join(cores, '.vc20-copies')
        if os.path.exists(cp):
            n = int(open(cp).read())
            os.remove(cp)
            for k in range(1, n + 1):
                put_vc20(img, fx, cores, 'c%02d.cor' % k)
        elif kind == 'main':
            put_vc20(img, fx, cores)
        elif kind == 'scratch' and os.path.exists(os.path.join(img, 'unzip.u2a')):
            os.makedirs(os.path.join(dst, 'cores', 'apps'))
            shutil.copy(os.path.join(img, 'unzip.u2a'), os.path.join(dst, 'cores', 'apps', 'unzip.u2a'))
        fix_times(dst)
        sticks.append(dst)
    if o.get('sd'):
        sd = fx.sd()
        if not sd:
            raise RuntimeError('no SD image: u64-emulator scripts/make-sd-image.sh is not here')
        shutil.copy(sd, os.path.join(w, 'sd.img'))
    cor = put_vc20(img, fx, os.path.join(w, 'cors'))
    if cor:
        subprocess.run([sys.executable, '-I', os.path.join(ROOT, 'tools', 'ue2emu_core.py'), 'profile', 'vc20', cor, os.path.join(w, 'profiles')],
                       check=True, stdout=subprocess.DEVNULL)
        shutil.copy(os.path.join(img, 'vc20.elf'), os.path.join(w, 'profiles', 'coreapp.elf'))
    return w, sticks


def run_scenario(a, tag, scen, img, fx):
    """One emulator for the scenario (a `restart` makes a second one on the same files). Writes <out>/<tag>/<scenario>/NN_<step>.png and .txt."""
    d = os.path.join(a.out, tag, scen['name'])
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    w, sticks = prepare_work(a, tag, scen, img, fx)
    e = Emu(a, w, img, scen['opts'], fx)
    e.sticks = sticks
    rec = {'con': LogCursor(os.path.join(w, 'console.log')), 'err': LogCursor(os.path.join(w, 'emu.log'))}
    _TL.token = None
    e.start()
    name = 'boot'
    try:
        booted = e.boot()
        for i, st in enumerate(scen['steps']):
            name = st['name']
            extra = ['boot: ' + booted] if i == 0 else []
            for c in st['cmds']:
                c = c.replace('@TOK@', e.tok or '')
                verb = c.split()[0]
                if verb == 'rest':
                    extra += do_rest(e, c)
                elif verb == 'ws':
                    extra += do_ws(e, c)
                elif verb == 'ftp':
                    extra += do_ftp(e, c)
                elif verb == 'restart':
                    e.quit()
                    e.start()
                    extra.append('restart: ' + e.boot())
                elif verb == 'png':
                    raise RuntimeError('the walk takes its pictures itself (step %s)' % name)
                else:
                    e.must(c)
                    if verb in ('key', 'restore', 'usbkey', 'type', 'rocker'):
                        e.must('wait %d' % KEYWAIT)
            e.must('wait %d' % SETTLE)
            stem = '%02d_%s' % (i, name)
            e.must('png ' + os.path.join(d, stem + '.png'))
            lines = ['step %s %s' % (scen['name'], stem)] + step_lines(e, rec, extra)
            open(os.path.join(d, stem + '.txt'), 'w').write('\n'.join(lines) + '\n')
            if a.verbose:
                print('  %s %s %s' % (tag, scen['name'], stem), flush=True)
    except Exception as ex:
        open(os.path.join(d, 'FAILED'), 'w').write('step %s: %s\n' % (name, ex))
        raise RuntimeError('%s %s: step %s: %s\n--- console tail\n%s--- emulator tail\n%s' % (tag, scen['name'], name, ex, tail(os.path.join(w, 'console.log')),
                                                                                       tail(os.path.join(w, 'emu.log'))))
    finally:
        e.quit()
    # the whole console of the run, for reading; the compare uses the per-step lines
    shutil.copy(os.path.join(w, 'console.log'), os.path.join(d, 'console.log'))
    shutil.copy(os.path.join(w, 'emu.log'), os.path.join(d, 'emu.log'))
    if not a.keep:
        shutil.rmtree(w, ignore_errors=True)
    open(os.path.join(d, 'DONE'), 'w').write('%d steps\n' % len(scen['steps']))


def split_args(c):
    """rest METHOD PATH [BODY] [tok=...] [hdr=Name:Value]: BODY may be quoted."""
    import shlex
    return shlex.split(c)


def do_rest(e, c):
    f = split_args(c)
    method, path = f[1], f[2]
    body, tok, hdrs = None, 'query', {}
    for x in f[3:]:
        if x.startswith('tok='):
            tok = x[4:]
        elif x == 'chunked':
            hdrs['chunked'] = '1'
        elif x.startswith('repeat='):                       # repeat=N:TEXT: TEXT N times (a long path, header or body)
            n_, _, t_ = x[7:].partition(':')
            body = t_ * int(n_)
        elif x.startswith('hdr='):
            k, _, v = x[4:].partition(':')
            m_ = re.fullmatch(r'(\d+)\*(.)', v)
            hdrs[k] = m_.group(2) * int(m_.group(1)) if m_ else v
        else:
            body = x
    shown = (path, next((x for x in f[3:] if x.startswith('repeat=')), body))
    path = re.sub(r'\{(\d+)\*(.)\}', lambda m: m.group(2) * int(m.group(1)), path)     # {N*C}: N characters C (a long path)
    path = path.replace('@Q@', e.last_q).replace('@UQ@', e.last_uq)
    body = body.replace('@Q@', e.last_q).replace('@UQ@', e.last_uq) if body is not None else None
    st, h, b = e.http_req(method, path, body, tok=tok, headers=hdrs)
    m = re.search(rb'name="q" value="([^"]+)"', b)
    if m:
        e.last_q = m.group(1).decode()
    m = re.search(rb'"q":"([^"]+)"', b)
    if m:
        e.last_uq = m.group(1).decode()
    path, body = shown
    out = ['rest %s %s%s%s -> %d' % (method, path, (' ' + body) if body is not None else '', '' if tok == 'query' else ' (token: %s)' % tok, st)]
    for k in ('content-type', 'content-disposition', 'connection', 'upgrade'):
        if k in h:
            out.append('  header %s: %s' % (k, norm_text(h[k])))
    out += body_lines(h.get('content-type', ''), b, '  body')
    return out


FTP_PASV0, FTP_PASVN = 51000, 24          # ftpd.cc bind_port_first: each PASV binds the next port from 51000 (per boot); the first 24 are forwarded


def do_ftp(e, c):
    """ftp 'CMD ARG' ...: one FTP session to the host's ftpd (port 21, passive data through the forwards above), recorded reply by reply.
    LIST / NLST / MLSD ARG: the listing lines; RETR PATH: size and SHA-256 of the data; STOR PATH=TEXT: TEXT uploaded; USER NAME[:PASS]: the login;
    any other line goes as it is (sendcmd); an error reply is recorded as it came."""
    import ftplib
    out = []
    f = ftplib.FTP(timeout=20)
    pasv = e.pasv

    def makepasv():
        host, port = ftplib.FTP.makepasv(f)
        if port not in pasv:
            raise ftplib.error_proto('passive port %d is not forwarded' % port)
        return '127.0.0.1', pasv[port]
    f.makepasv = makepasv
    try:
        out.append('ftp connect: ' + f.connect('127.0.0.1', e.ftp))
    except Exception as ex:
        return ['ftp connect: %s %s' % (type(ex).__name__, ex)]
    for x in split_args(c)[1:]:
        verb, _, arg = x.partition(' ')
        v = verb.upper()
        out.append('ftp> ' + x)
        try:
            if v in ('LIST', 'NLST', 'MLSD'):
                ls = []
                r = f.retrlines(x, ls.append)
                out += ['  | ' + l for l in ls] + ['  ' + r]
            elif v == 'RETR':
                buf = bytearray()
                r = f.retrbinary(x, buf.extend)
                out += ['  data %d bytes sha256 %s' % (len(buf), hashlib.sha256(bytes(buf)).hexdigest()), '  ' + r]
            elif v == 'STOR':
                path, _, text = arg.partition('=')
                import io
                out.append('  ' + f.storbinary('STOR ' + path, io.BytesIO(text.encode())))
            elif v == 'USER':
                name, _, pw = arg.partition(':')
                out.append('  ' + f.login(name, pw))
            else:
                out.append('  ' + f.sendcmd(x))
        except ftplib.all_errors as ex:
            out.append('  error %s: %s' % (type(ex).__name__, ex))
    try:
        out.append('  ' + f.quit())
    except Exception as ex:
        out.append('  quit: %s %s' % (type(ex).__name__, ex))
    return [SLIRP_PORT.sub('10.0.2.2:<port>', norm_text(l)) for l in out]


def do_ws(e, c):
    f = split_args(c)
    path, sends, n = f[1], [], 1
    i = 2
    while i < len(f):
        if f[i] == 'send':
            sends.append(f[i + 1])
            i += 2
        elif f[i] == 'recv':
            n = int(f[i + 1])
            i += 2
        else:
            raise RuntimeError('ws: what is "%s"' % f[i])
    return ['ws %s' % path] + e.ws(path, sends, n)


# ---- the images of one build -----------------------------------------------------------------------------------------------------------------------------
def stamp_images(src, dst):
    """Copies of the build's images with every version field = STAMP (tools/stamp_version.py), so the two builds' commits are no difference."""
    shutil.rmtree(dst, ignore_errors=True)
    os.makedirs(dst)
    st = os.path.join(ROOT, 'tools', 'stamp_version.py')
    shutil.copy(os.path.join(src, 'hostapp_emu.elf'), dst)
    for m in ('TRXVSTAMP', 'TRXHSTAMP', 'TRXBSTAMP'):
        subprocess.run([sys.executable, '-I', st, 'stamp', os.path.join(dst, 'hostapp_emu.elf'), '--marker', m, '--version', STAMP], check=True,
                       stdout=subprocess.DEVNULL)
    if os.path.exists(os.path.join(src, 'vc20.app')) and os.path.exists(os.path.join(src, 'vc20.elf')):
        shutil.copy(os.path.join(src, 'vc20.app'), dst)
        shutil.copy(os.path.join(src, 'vc20.elf'), dst)
        subprocess.run([sys.executable, '-I', st, 'stamp', os.path.join(dst, 'vc20.elf'), os.path.join(dst, 'vc20.app'), '--version', STAMP], check=True,
                       stdout=subprocess.DEVNULL)
    if os.path.exists(os.path.join(src, 'unzip.u2a')):
        shutil.copy(os.path.join(src, 'unzip.u2a'), dst)            # the build's unzip app; it carries no version field
    open(os.path.join(dst, 'SOURCE'), 'w').write('%s\n%s\n' % (os.path.abspath(src), '\n'.join(
        '%s %s' % (hashlib.sha256(open(os.path.join(src, n), 'rb').read()).hexdigest(), n) for n in sorted(os.listdir(src))
        if n in ('hostapp_emu.elf', 'vc20.app', 'vc20.elf', 'unzip.u2a'))))
    return dst


# ---- the compare ------------------------------------------------------------------------------------------------------------------------------------
def png_rgb(path):
    """(w, h, rows of RGB bytes); PIL when it is there, else zlib with the PNG filters (8-bit RGB / RGBA, not interlaced)."""
    try:
        from PIL import Image
        im = Image.open(path).convert('RGB')
        w, h = im.size
        b = im.tobytes()
        return w, h, [b[y * w * 3:(y + 1) * w * 3] for y in range(h)]
    except ImportError:
        pass
    d = open(path, 'rb').read()
    pos, idat = 8, b''
    while pos < len(d):
        n, t = struct.unpack('>I4s', d[pos:pos + 8])
        c = d[pos + 8:pos + 8 + n]
        if t == b'IHDR':
            w, h, depth, ct, _, _, il = struct.unpack('>IIBBBBB', c)
            bpp = 3 if ct == 2 else 4
        elif t == b'IDAT':
            idat += c
        pos += 12 + n
    raw, stride, rows, prev = zlib.decompress(idat), w * bpp, [], bytearray(w * bpp)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a_ = line[i - bpp] if i >= bpp else 0
            b_ = prev[i]
            c_ = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a_) & 255
            elif f == 2: line[i] = (line[i] + b_) & 255
            elif f == 3: line[i] = (line[i] + (a_ + b_) // 2) & 255
            elif f == 4:
                p = a_ + b_ - c_
                pa, pb, pc = abs(p - a_), abs(p - b_), abs(p - c_)
                line[i] = (line[i] + (a_ if pa <= pb and pa <= pc else b_ if pb <= pc else c_)) & 255
        prev = line
        rows.append(bytes(line) if bpp == 3 else bytes(x for k, x in enumerate(line) if k % 4 != 3))
    return w, h, rows


def cursor_cell_only(w, h, box):
    """c64-cursor (parity_walk.py): all differing pixels in one cell of w/60 square, outside the host canvas of a 1920 x 1080 frame (any cell of a frame of another
    size that carries no UI)."""
    x0, y0, x1, y1 = box
    if w < 480:
        return False
    cell = w // 60
    if x1 - x0 + 1 > cell or y1 - y0 + 1 > cell:
        return False
    if (w, h) == (1920, 1080):
        return x0 >= 960 or y0 >= 540
    return False


def png_diff(pa, pb):
    """None when equal (also when only the C64 cursor cell differs, which is said in the second value), else a text."""
    if open(pa, 'rb').read() == open(pb, 'rb').read():
        return None, False
    wa, ha, ra = png_rgb(pa)
    wb, hb, rb = png_rgb(pb)
    if (wa, ha) != (wb, hb):
        return 'frame size %dx%d vs %dx%d' % (wa, ha, wb, hb), False
    cnt, box = 0, None
    for y in range(ha):
        if ra[y] == rb[y]:
            continue
        a_, b_ = ra[y], rb[y]
        for x in range(wa):
            if a_[x * 3:x * 3 + 3] != b_[x * 3:x * 3 + 3]:
                cnt += 1
                box = (x, y, x, y) if box is None else (min(box[0], x), min(box[1], y), max(box[2], x), max(box[3], y))
    if cnt == 0:
        return None, False
    if cursor_cell_only(wa, ha, box):
        return None, True
    return '%d pixels differ in the box x %d-%d, y %d-%d' % (cnt, box[0], box[2], box[1], box[3]), False


STREAM = ('console | ', 'emulator | ')


def norm_console(l):
    """A console line 'console | TEXT' after emu-time, usb-idle and slirp-port (applied when it is recorded and again at the compare); None: dropped."""
    x = norm_log(l[len('console | '):])
    return None if x is None else 'console | ' + x


def cmp_lines(text):
    """A record's lines as the compare sees them: the line normalisations applied again (idempotent), so a record made by an older harness compares
    the way a new one would."""
    out = []
    for l in text.splitlines():
        if l.startswith('console | '):
            l = norm_console(l)
        elif l.startswith('  body '):
            x = norm_log(l[7:])
            l = None if x is None else '  body ' + x
        elif l.startswith('emulator | '):
            l = re.sub(r'(usbwork/[^/ ]+)-[0-9a-f]{10}(?=/)', r'\1-<hash>', l).replace('/img-before/', '/img-<side>/').replace('/img-after/', '/img-<side>/')
        if l is None:
            continue
        out.append(SLIRP_PORT.sub('10.0.2.2:<port>', l))
    return out


def compare(out, ta='before', tb='after', quiet=False):
    """Every scenario, step by step: the text record line by line, then the frame. Returns (number of differing steps, the first difference's text)."""
    da, db = os.path.join(out, ta), os.path.join(out, tb)
    first, ndiff, nsteps, masked = None, 0, 0, 0
    for scen in sorted(n for n in os.listdir(da) if os.path.isdir(os.path.join(da, n)) and not n.startswith(('work-', 'img'))):
        sa, sb = os.path.join(da, scen), os.path.join(db, scen)
        if not os.path.isdir(sb):
            msg = 'scenario %s: only in %s' % (scen, ta)
            first = first or msg
            ndiff += 1
            print('DIFF ' + msg)
            continue
        for f in ('FAILED',):
            for s, t in ((sa, ta), (sb, tb)):
                if os.path.exists(os.path.join(s, f)):
                    msg = 'scenario %s did not complete on %s: %s' % (scen, t, open(os.path.join(s, f)).read().strip())
                    first = first or msg
                    ndiff += 1
                    print('DIFF ' + msg)
        stems = sorted(set(n[:-4] for n in os.listdir(sa) if n.endswith('.txt')) | set(n[:-4] for n in os.listdir(sb) if n.endswith('.txt')))
        stream = {ta: [], tb: []}                                 # console-stream: (step, line) per side
        for stem in stems:
            nsteps += 1
            fa, fb = os.path.join(sa, stem + '.txt'), os.path.join(sb, stem + '.txt')
            if not os.path.exists(fa) or not os.path.exists(fb):
                msg = '%s %s: the step is only in %s' % (scen, stem, ta if os.path.exists(fa) else tb)
            else:
                la, lb = cmp_lines(open(fa).read()), cmp_lines(open(fb).read())
                stream[ta] += [(stem, l) for l in la if l.startswith(STREAM)]
                stream[tb] += [(stem, l) for l in lb if l.startswith(STREAM)]
                la, lb = [l for l in la if not l.startswith(STREAM)], [l for l in lb if not l.startswith(STREAM)]
                msg = None
                for i in range(max(len(la), len(lb))):
                    x = la[i] if i < len(la) else '(end of record)'
                    y = lb[i] if i < len(lb) else '(end of record)'
                    if x != y:
                        msg = '%s %s line %d:\n      %s: %s\n      %s: %s' % (scen, stem, i + 1, ta, x, tb, y)
                        break
                if msg is None:
                    pd, m = png_diff(os.path.join(sa, stem + '.png'), os.path.join(sb, stem + '.png'))
                    masked += 1 if m else 0
                    if pd:
                        msg = '%s %s frame: %s\n      look at %s and %s' % (scen, stem, pd, os.path.join(sa, stem + '.png'), os.path.join(sb, stem + '.png'))
            if msg:
                ndiff += 1
                first = first or msg
                if not quiet:
                    print('DIFF ' + msg)
            elif not quiet and os.environ.get('AB_EMU_LIST'):
                print('same %s %s' % (scen, stem))
        xa, xb = stream[ta], stream[tb]
        for i in range(max(len(xa), len(xb))):
            a_ = xa[i] if i < len(xa) else ('-', '(end of the stream)')
            b_ = xb[i] if i < len(xb) else ('-', '(end of the stream)')
            if a_[1] != b_[1]:
                msg = '%s console stream, line %d (%s at step %s, %s at step %s):\n      %s: %s\n      %s: %s' % (scen, i + 1, ta, a_[0], tb, b_[0], ta, a_[1], tb, b_[1])
                ndiff += 1
                first = first or msg
                if not quiet:
                    print('DIFF ' + msg)
                break
    print('compare %s vs %s: %d steps, %d differ%s' % (ta, tb, nsteps, ndiff, ', %d frame(s) equal but for the C64 cursor cell (c64-cursor)' % masked if masked else ''))
    return ndiff, first, nsteps


# ---- selftest ---------------------------------------------------------------------------------------------------------------------------------------
def selftest():
    bad = []

    def check(ok, what):
        print('%s selftest: %s' % ('PASS' if ok else 'FAIL', what))
        if not ok:
            bad.append(what)
    WIN.lo = datetime.datetime(2026, 12, 16, 8, 0, 0)
    WIN.hi = datetime.datetime(2026, 12, 16, 9, 0, 0)
    check(norm_text('report/20261216-081530.txt') == 'report/<rtc>.txt', 'rtc-text: a report name of the run is <rtc>')
    check(norm_text('report/20200101-120000.txt') == 'report/20200101-120000.txt', 'rtc-text: a fixture date stays')
    check(norm_text('at 2026-12-16 08:15:30 and 2026-12-16 08:15') == 'at <rtc> and <rtc>', 'rtc-text: both long forms')
    check(norm_text('2026-12-18 08:15:30') == '2026-12-18 08:15:30', 'rtc-text: a date two days off stays')
    check(norm_text('version 0.3.3-dev+20261216') == 'version 0.3.3-dev+20261216', 'rtc-text: a number without the time part stays')
    check(norm_text('type=file;modify=20261216081530; a.txt') == 'type=file;modify=<rtc>; a.txt', 'rtc-text: an FTP MLSx time of the run is <rtc>')
    check(norm_text('-rw-rw-rw-   1 user     ftp        12 Dec 16 08:15 a.txt') == '-rw-rw-rw-   1 user     ftp        12 <rtc> a.txt',
          'rtc-text: an FTP LIST time of the run is <rtc>')
    check(norm_text('12 Jan 01  2020 game1.prg') == '12 Jan 01  2020 game1.prg', 'rtc-text: an FTP LIST date of another year stays')
    check(norm_log('[host] render 58 ms, 1 px invalid') is None and norm_log('[host] long pass 135 ms: keys+status 135, build 0') is None,
          'emu-time: the lines a duration over a limit makes are dropped')
    check(norm_log('@[host] legacy: read from the SD card once in 620 ms') == '[host] legacy: read from the SD card once in <ms> ms',
          'emu-time, usb-idle: the duration is <ms>, the idle mark goes')
    check(norm_log('[t+265 ms] phase core app run') == '[t+<ms> ms] phase core app run' and norm_log('[mt] t+16445 first key handled') == '[mt] t+<ms> first key handled',
          'emu-time: start log and [mt] times')
    check(norm_log('[host] key 04 (1 queued): update 1 ms, render+flush 116 ms, key to screen 131 ms, area 394848 px')
          == '[host] key 04 (1 queued): update <ms> ms, render+flush <ms> ms, key to screen <ms> ms, area 394848 px', 'emu-time: the key line keeps its area')
    check(norm_log('Path Dev 006D2DAC 006F0870. Current lun 0. BS = 512. CAP = 524288') == 'Path Dev <ptr> <ptr>. Current lun 0. BS = 512. CAP = 524288',
          'heap-ptr: the two addresses of the USB disk line')
    check(norm_log('*** FPGA Capabilities: 24E40226 ***') == '*** FPGA Capabilities: 24E40226 ***', 'heap-ptr: other hex values stay')
    check(norm_log('220 C64 Ultimate FTP: IP = 10.0.2.15. Hello 10.0.2.2:33750') == '220 C64 Ultimate FTP: IP = 10.0.2.15. Hello 10.0.2.2:<port>', 'slirp-port')
    check(norm_log('[host] Copied game1.prg to /USB0/docs (read back, SHA-256 equal)') == '[host] Copied game1.prg to /USB0/docs (read back, SHA-256 equal)',
          'emu-time: a line without a duration stays')
    check(norm_log('  t+2365 +635 build_ui: menu view') == '  t+<ms> +<ms> build_ui: menu view' and norm_log('x +635 y') == 'x +635 y',
          'emu-time: the menu timing\'s +N after a t+N, no other +N')
    check(norm_log('[TRX UI] LVGL 9.6.0 on the pixel layer: buffers at 004D7AC0, 005D4CF0, heap free 5662400')
          == '[TRX UI] LVGL 9.6.0 on the pixel layer: buffers at <ptr>, <ptr>, heap free 5662400', 'heap-ptr: LVGL\'s two buffers, the heap stays')
    mbr = bytearray(512)
    mbr[510:512] = b'\x55\xaa'
    mbr[0x1BE + 4] = 0x07
    struct.pack_into('<II', mbr, 0x1BE + 8, 2048, 4096)
    check(mbr_partition(mbr) == (2048 * 512, 4096 * 512), 'rtc-vsn: the exFAT partition (type 07) of the format is found')
    img = bytearray(64 * 512)                                        # FAT12: 1 reserved sector, one FAT, 16 root entries, folder SUB at cluster 2
    img[0:3] = b'\xeb\x3c\x90'
    struct.pack_into('<HBHBHHBH', img, 11, 512, 1, 1, 1, 16, 64, 0xF8, 1)
    img[512:515] = b'\xf8\xff\xff'
    img[515:517] = b'\xff\x0f'                                       # cluster 2: end of chain
    rt, sub = 2 * 512, 3 * 512
    tm = (8 << 11) | (15 << 5) | 15
    img[rt:rt + 11] = b'SUB        '
    img[rt + 11] = 0x10
    struct.pack_into('<H', img, rt + 26, 2)
    for i, n in enumerate((b'.          ', b'..         ')):
        e = sub + 32 * i
        img[e:e + 11] = n
        img[e + 11] = 0x10
        struct.pack_into('<HH', img, e + 22, tm, ((2026 - 1980) << 9) | (12 << 5) | 16)
    offs = []
    list_volume(Walker(bytes(img)), [], 'x', offs, hash_files=False)
    check(all((sub + 32 * i + k, 2) in offs for i in (0, 1) for k in (22, 24)), 'rtc-fat: the stamps of "." and ".." are zero in the hash')
    d = ((2026 - 1980) << 9) | (12 << 5) | 16
    check(fat_stamp_text(d, (8 << 11) | (15 << 5) | 15) == '<rtc>', 'rtc-fat: a FAT time of the run is <rtc>')
    d0 = ((2020 - 1980) << 9) | (1 << 5) | 1
    check(fat_stamp_text(d0, 12 << 11) == '2020-01-01 12:00:00', 'rtc-fat: the fixture time is kept')
    check(json_lines('{"a":{"b":[1,"x"]}}', '') == [' {1}', '.a {1}', '.a.b [2]', '.a.b[0] = 1', '.a.b[1] = "x"'], 'JSON as lines')
    w = parse_walk('scenario s flash=new stick=main,scratch\nstep a\n key f3  # c\n rest GET /v1/status tok=none\nstep b\n type "x # y"\n')
    check(w == [{'name': 's', 'opts': {'flash': 'new', 'stick': 'main,scratch'}, 'steps': [{'name': 'a', 'cmds': ['key f3', 'rest GET /v1/status tok=none']},
                                                                                       {'name': 'b', 'cmds': ['type "x # y"']}]}], 'the walk parser')
    check(cursor_cell_only(1920, 1080, (1000, 700, 1031, 731)) and not cursor_cell_only(1920, 1080, (1000, 700, 1032, 731)), 'c64-cursor: one cell, not one pixel wider')
    check(not cursor_cell_only(1920, 1080, (100, 400, 100, 400)), 'c64-cursor: never inside the host canvas')
    l = norm_emu_line('icap: IPROG at /tmp/x/work-a/cors/vc20.cor via 127.0.0.1:51234', '/tmp/x/work-a')
    check(l == 'icap: IPROG at <run>/cors/vc20.cor via 127.0.0.1:<port>', 'emu-run: run dir and port: %s' % l)
    hdr = open(os.path.join(ROOT, 'tests', 'hostapp', 'ab_emu.sh')).read().split('\nset ', 1)[0]
    missing = [k for k in NORMS if '# ' + k + ':' not in hdr and ('#   ' + k + ':') not in hdr]
    check(not missing, 'every normalisation is listed in the header of tests/hostapp/ab_emu.sh (missing: %s)' % (missing or 'none'))
    # the compare: one changed character in a record is found and named
    t = tempfile.mkdtemp()
    try:
        for tag in ('before', 'after'):
            os.makedirs(os.path.join(t, tag, 'sc'))
            txt = 'step sc 00_a\n  state.footer = "UP/DOWN select"\n' if tag == 'before' else 'step sc 00_a\n  state.footer = "UP/DOWN selekt"\n'
            open(os.path.join(t, tag, 'sc', '00_a.txt'), 'w').write(txt)
            shutil.copy(os.path.join(ROOT, 'tests', 'hostapp', 'render', os.listdir(os.path.join(ROOT, 'tests', 'hostapp', 'render'))[0]), t) if False else None
        n, first, _ = compare(t, quiet=True)
        check(n == 1 and 'selekt' in first and 'line 2' in first, 'the compare names the first differing line: %s' % (first or '').split('\n')[0])
    finally:
        shutil.rmtree(t)
    return 1 if bad else 0


# ---- main -------------------------------------------------------------------------------------------------------------------------------------------
LIVE = set()                                         # the emulators running now: a harness that is stopped (SIGTERM, ^C) takes them with it


def stop_live(*_):
    for p in list(LIVE):
        try:
            p.kill()
        except Exception:
            pass
    os._exit(130)


def main():
    import signal
    signal.signal(signal.SIGTERM, stop_live)
    signal.signal(signal.SIGINT, stop_live)
    signal.signal(signal.SIGHUP, stop_live)
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--before')
    ap.add_argument('--after')
    ap.add_argument('--out')
    ap.add_argument('--only', default='')
    ap.add_argument('--jobs', type=int, default=1)
    ap.add_argument('--walk', default=os.path.join(HERE, 'ab_emu.walk'))
    ap.add_argument('--kit', default=os.environ.get('UE2EMU_KIT') or os.path.expanduser('~/scratch/ue2emu-kit'))
    ap.add_argument('--emu', default=os.environ.get('UE2EMU_BIN') or os.path.expanduser('~/Development/u64-emulator/target/release/ue2emu'))
    ap.add_argument('--keep', action='store_true', help='keep the work directories (flash, sticks, logs) of every run')
    ap.add_argument('--reuse', action='store_true', help='keep a scenario of a build that already has DONE in <out> (a re-compare after a walk change)')
    ap.add_argument('--compare', action='store_true')
    ap.add_argument('--selftest', action='store_true')
    ap.add_argument('--verbose', action='store_true')
    ap.add_argument('--side', choices=('both', 'before', 'after'), default='both',
                    help='run one build only (the other one\'s records stay in <out>); both: compare after the runs, one: compare only with --compare')
    a = ap.parse_args()
    if a.selftest:
        return selftest()
    if not a.out:
        ap.error('--out is needed')
    a.out = os.path.abspath(a.out)
    if a.compare:
        n, first, _ = compare(a.out)
        print('ab_emu: %s' % ('FIRST DIFFERENCE: ' + first if first else 'no difference'))
        return 1 if n else 0
    need = [a.emu, os.path.join(a.kit, 'roms'), os.path.join(a.kit, 'flash.bin'), a.walk]
    for k in ('before', 'after'):
        v = getattr(a, k)
        if not v or not os.path.exists(os.path.join(v, 'hostapp_emu.elf')):
            print('ab_emu SKIPPED out loud: --%s must be an images directory with hostapp_emu.elf (got %s)' % (k, v))
            return 77
    if any(not os.path.exists(x) for x in need):
        print('ab_emu SKIPPED out loud: need a local ue2emu with a network (%s; the CI image runs without one), the kit (%s: roms/, flash.bin) and the walk (%s)'
              % (a.emu, a.kit, a.walk))
        return 77
    scen = parse_walk(open(a.walk).read())
    if a.only:
        want = set(a.only.split(','))
        unknown = want - {s['name'] for s in scen}
        if unknown:
            ap.error('--only: no scenario %s' % ', '.join(sorted(unknown)))
        scen = [s for s in scen if s['name'] in want]
    os.makedirs(a.out, exist_ok=True)
    fx = Fixtures(a.out, a.kit)
    imgs = {t: stamp_images(getattr(a, t), os.path.join(a.out, 'img-' + t)) for t in ('before', 'after') if a.side in ('both', t)}
    t0 = time.time()
    jobs = [(tag, s) for s in scen for tag in (('before', 'after') if a.side == 'both' else (a.side,))]
    errors = []

    def one(j):
        tag, s = j
        if a.reuse and os.path.exists(os.path.join(a.out, tag, s['name'], 'DONE')):
            return None
        t1 = time.time()
        try:
            run_scenario(a, tag, s, imgs[tag], fx)
            print('run %-6s %-14s %3d steps in %4.0f s' % (tag, s['name'], len(s['steps']), time.time() - t1), flush=True)
            return None
        except Exception as ex:
            print('run %-6s %-14s FAILED: %s' % (tag, s['name'], str(ex).split('\n')[0]), flush=True)
            return '%s' % ex
    if a.jobs > 1:
        from concurrent.futures import ThreadPoolExecutor
        with ThreadPoolExecutor(max_workers=min(a.jobs, 2)) as ex:      # at most two emulators at a time (nice -n 15)
            errors = [r for r in ex.map(one, jobs) if r]
    else:
        errors = [r for r in map(one, jobs) if r]
    for e in errors:
        print('--- a run did not complete:\n' + e)
    if a.side != 'both':
        return 1 if errors else 0
    n, first, nsteps = compare(a.out)
    print('ab_emu: %d scenarios, %d steps per build, %.0f s; %s' % (len(scen), nsteps, time.time() - t0,
                                                                   ('FIRST DIFFERENCE: ' + first) if first else 'no difference'))
    return 1 if (n or errors) else 0


if __name__ == '__main__':
    sys.exit(main())
