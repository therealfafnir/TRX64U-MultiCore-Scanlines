#!/usr/bin/env python3
"""Builds the directory tree the render bench runs over (T101 D8): real .cor bundles from tools/cor_pack.py.
   mktree.py <root>      (root/Flash, root/Usb0, root/SD)"""
import os, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "tools"))
import cor_pack as C

root = sys.argv[1]
hdr = C.BIT_MAGIC
for key in b"abcd":
    hdr += bytes([key]) + struct.pack(">H", 6) + b"xxxxx\0"
bit = hdr + b"e" + struct.pack(">I", 4096 + 8 + 4) + b"\xFF" * 8 + C.SYNC + bytes(range(256)) * 16
app = bytes((i * 5) & 0xFF for i in range(3000))
# a 32x32 RGB565 little endian icon whose first pixel is 0xF800 (red)
icon = b"".join(struct.pack("<H", 0xF800 if (x, y) == (0, 0) else (x << 11) | ((y * 2) << 5) | (31 - x)) for y in range(32) for x in range(32))
HOST = "820eded2"

def put(path, data):
    p = os.path.join(root, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

def core(name, ver="1.0", icon=None, contract=C.CONTRACT, host=HOST, short=None):
    return C.pack(name, ver, bit, app, 0x30000, 0x30010, host, contract=contract, icon=icon, short=short)

put("Flash/cores/tiny.cor", core("Tiny", "0.2"))
put("SD/cores/trx64.cor", core("TRX64 Ultimate (C64)", "1.0-rc1"))
put("SD/readme.txt", b"not a bundle\n")
put("Usb0/cores/vc20.cor", core("VC-20 (PAL)", "0.1", icon=icon))
# T209 D15: logo-less cores for the text tile: a short name from the manifest, the widest one the format allows, none (the first letters of the name)
put("Usb0/tiles/pet.cor", core("Commodore PET", "0.1", short="PET"))
put("Usb0/tiles/wide.cor", core("Wide tile", "0.1", short="MMMM"))
put("Usb0/tiles/plain.cor", core("VIC-20 (PAL)", "0.1"))
put("Usb0/cores/c2.cor", core("Future", "9.0", contract=3))
bad = bytearray(core("Bad icon", "0.3", icon=icon))
bad[-100] ^= 0xFF                      # a byte inside the icon record: its SHA-256 no longer matches
put("Usb0/cores/badicon.cor", bytes(bad))
# T111: the File Browser lists every file. A sparse file of 9,008,283,648 bytes (the A1200's image): its size column has to say 8.3 GiB, not the 4.0 GiB
# of a size saturated at 32 bit; and a note beside it that is no bundle.
put("Usb0/images/notes.txt", b"hello\n")
with open(os.path.join(root, "Usb0/images/MegaAGS.hdf"), "wb") as f:
    f.truncate(9008283648)
put("Usb0/old/trx64-0.9.cor", core("TRX64 Ultimate (old host)", "0.9", contract=3))
put("Usb0/old/h2.cor", core("Other host", "1", host="9ae17385"))
put("Usb0/old/garbage.cor", b"this is not a bundle at all, just text\n" * 4)
for i in range(1, 10):
    put("Usb0/many/m%d.cor" % i, core("Core number %d" % i, "1.%d" % i, icon=icon if i % 3 == 0 else None))
# T101: a folder longer than the 13 rows of the Add core list, with a name that does not fit its column (the .cfw of the
# board photo of 2026-10-22); the files are not bundles, so no scan count changes
for i in range(1, 19):
    put("Usb0/scroll/s%02d.cor" % i, core("Scroll core %d" % i, "2.%d" % i, icon=icon if i % 2 else None))
put("Usb0/scroll/trx64_update_692f643d_20261010.cfw", b"not a firmware\n")
# T101 areas: a folder of 20 bundles whose sizes all differ and whose manifests differ: a scrolling key changes the 13 names, the 13
# sizes and the manifest panel, more than the 32 invalid areas LVGL keeps by default
for i in range(1, 21):
    put("Usb0/sized/z%02d.cor" % i, C.pack("Sized %d" % i, "3.%d" % i, bit, app[:1000 + i * 97], 0x30000, 0x30010, HOST, contract=C.CONTRACT))
# T180 D7 S6: a folder of 3 pages in the File Browser (".." and 26 files = 27 rows, 13 + 13 + 1); the files are no bundles
for i in range(1, 27):
    put("Usb0/pages/p%02d.txt" % i, b"page test\n")
# T114: one bundle per core id carrying that core's real logo (cores/<id>/logo/icon.rgb565), and a twin of one
# whose icon record is damaged (its SHA-256 no longer matches the manifest)
cores = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "cores")
# TRX64 has no core directory since T115 D12: its logo (the trx64u/trx64g .cor carry it) is an extra in tools/core_logos/trx64
logos = {cid: os.path.join(cores, cid, "logo", "icon.rgb565") for cid in os.listdir(cores)}
logos["trx64"] = os.path.join(cores, "..", "tools", "core_logos", "trx64", "icon.rgb565")
for cid in sorted(logos):
    f = logos[cid]
    if not os.path.exists(f):
        continue
    logo = open(f, "rb").read()
    put("Usb0/logos/%s.cor" % cid, core(cid, "1.0", icon=logo))
    if cid == "amiga":
        b = bytearray(core(cid, "1.0", icon=logo))
        i = bytes(b).find(logo)
        b[i + 1000] ^= 0xFF
        put("Usb0/logos/bad_%s.cor" % cid, bytes(b))

# T115: a second tree for the full-firmware scenario (<root>_fw): .cfw images of the two measured layouts, in miniature
# (the packets are the real ones, the frame data and the application are short), one for a 100T only, and a core for contrast.
PRE = bytes([0xDE, 0xAD, 0x15, 0x41]) + b"U64MK2"

def bit_file(a, b, c, d, idcode, axss):
    def f(k, s):
        s = s.encode() + b"\0"
        return bytes([k]) + struct.pack(">H", len(s)) + s
    w = [0xFFFFFFFF, 0xFFFFFFFF, 0xBB, 0x11220044, 0xFFFFFFFF, 0xFFFFFFFF, 0xAA995566, 0x20000000,
         0x30008001, 0, 0x30018001, idcode]
    if axss:
        w += [0x3001A001, 0x553525D3]
    n = 64
    w += [0x30004000, 0x50000000 | n] + [0x12345678] * n + [0x30008001, 0xD] + [0x20000000] * 6
    data = b"".join(struct.pack(">I", x) for x in w)
    return C.BIT_MAGIC + f(b"a"[0], a) + f(b"b"[0], b) + f(b"c"[0], c) + f(b"d"[0], d) + b"e" + struct.pack(">I", len(data)) + data

def cfw(bits, load=0x30000):
    body = PRE + b"A" * (0x2000 - len(PRE))
    for b in bits:
        body += b
        body += b"\0" * (-len(body) % 8)
    app = bytes((i * 5) & 0xFF for i in range(0x10100))
    return body + struct.pack("<III", load, len(app), load) + app

fw_root = root + "_fw"
def putf(path, data):
    p = os.path.join(fw_root, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

G50 = bit_file("u64_mk2_artix;UserID=0XFFFFFFFF;Version=2024.1", "7a50tfgg484", "2026/09/10", "11:00:57", 0x0362C093, False)
G100 = bit_file("u64_mk2_artix;UserID=0XFFFFFFFF;Version=2024.1", "7a100tfgg484", "2026/09/10", "11:05:11", 0x03631093, False)
T50 = bit_file("top;COMPRESS=TRUE;UserID=0XFFFFFFFF;Version=2024.1", "7a50tfgg484", "2026/10/10", "18:23:21", 0x0362C093, True)
putf("Usb0/cores/gideon.cfw", cfw([G50, G100]))
putf("Usb0/cores/trx64_large.cfw", cfw([T50]))
putf("Usb0/cores/only100.cfw", cfw([G100]))
putf("Usb0/cores/vc20.cor", core("VC-20 (PAL)", "0.1"))

# T115 D7: a third tree (<root>_ic) for the logos of .cfw rows: the built-in ones by design name, a sidecar of 2048 bytes
# beside the .cfw (`gideon.icon`, replaces the built-in one) and one of 2049 bytes (`wrong.icon`, ignored).
ic_root = root + "_ic"
def puti(path, data):
    p = os.path.join(ic_root, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

M50 = bit_file("mystery_design;UserID=0XFFFFFFFF;Version=2024.1", "7a50tfgg484", "2026/10/01", "10:00:00", 0x0362C093, False)
puti("Usb0/cores/gideon.cfw", cfw([G50, G100]))
puti("Usb0/cores/gideon.icon", bytes(((i * 37 + 11) ^ (i >> 3)) & 0xFF for i in range(2048)))
puti("Usb0/cores/gideon_plain.cfw", cfw([G50, G100]))
puti("Usb0/cores/mystery.cfw", cfw([M50]))
puti("Usb0/cores/trx64.cfw", cfw([T50]))
puti("Usb0/cores/wrong.cfw", cfw([T50]))
puti("Usb0/cores/wrong.icon", bytes((i * 29 + 7) & 0xFF for i in range(2049)))

# T115 §7: a fourth tree (<root>_lc) for the LARGE .cor: a package with its own icon, one with a damaged bitstream record (the hash fails on
# adding, the probe does not hash), one for the 100T, and a layer-2 core beside them.
lc_root = root + "_lc"
def putl(path, data):
    p = os.path.join(lc_root, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

def fbit(idcode, axss=True, frames=64):
    return bit_file("top;UserID=0XFFFFFFFF;Version=2024.1", "7a50tfgg484", "2026/10/25", "12:00:00", idcode, axss)

lapp = bytes((i * 11 + 3) & 0xFF for i in range(0x10100))
good = C.pack_large("amiga1200", "Amiga 1200 (AGA)", "0.3.0", fbit(0x0362C093), lapp, icon=icon)
putl("Usb0/cores/amiga1200.cor", good)
dam = bytearray(good)
dam[-50] ^= 0xFF                                           # inside the bitstream record (the last record)
putl("Usb0/cores/damaged.cor", bytes(dam))
C.IDCODE_XC7A50T = 0x03631093                              # the packer refuses a 100T; this file is made around it
putl("Usb0/cores/big100t.cor", C.pack_large("big100t", "Big for 100T", "1", fbit(0x03631093), lapp))
C.IDCODE_XC7A50T = 0x0362C093
putl("Usb0/cores/vc20.cor", core("VC-20 (PAL)", "0.1"))

# T101 S10: the boot.cfg the start-up bench loads: 13 entries of an older boot.cfg (no stored check)
put("Flash/boot.cfg", ("default=0\n" + "".join("core=%s|%s||0\n" % (p, n) for p, n in [
    ("/Usb0/cores/vc20.cor", "VC-20 (PAL)"), ("/SD/cores/trx64.cor", "TRX64 Ultimate (C64)"), ("/Flash/cores/tiny.cor", "Tiny"),
    ("/Usb0/cores/c2.cor", "Future"), ("/Usb0/cores/gone.cor", "Gone")] + [("/Usb0/many/m%d.cor" % i, "Core number %d" % i) for i in range(1, 9)])).encode())

# T137: a fifth tree (<root>_cv) for the conversion of a .cfw/.ue2 to a .cor (T in the File Browser): a Gideon-style .cfw, a .ue2 as the vendors ship them
# (the updater's record first, loading at 0x03000000; the bench builds with the hash of this file in its table), a file that only has the name, a firmware on
# the internal drive, and a layer-2 core. There is no cores folder on the stick: the conversion makes it.
cv_root = root + "_cv"
def putc(path, data):
    p = os.path.join(cv_root, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

def ue2(bits, load=0x03000000):
    img = b"A" * 0x2000
    for b in bits:
        img += b
        img += b"\0" * (-len(img) % 8)
    app = bytes((i * 5) & 0xFF for i in range(0x10100))
    img += struct.pack("<III", 0x30000, len(app), 0x30000) + app
    return struct.pack("<III", load, len(img), load) + img

putc("Usb0/fw/gideon.cfw", cfw([G50, G100]))
putc("Usb0/fw/vendor.ue2", ue2([G50]))
putc("Usb0/fw/junk.cfw", b"not a firmware\n")
putc("Usb0/fw/notes.txt", b"not a bundle\n")
putc("Usb0/fw/ours.cor", core("VC-20 (PAL)", "0.1"))
putc("Flash/fw/gideon.cfw", cfw([G50, G100]))
putc("SD/readme.txt", b"x\n")

# T137: a sixth tree (<root>_fwr) for the restore of the original firmware (R in the File Browser): every kind of file the host tells apart, from the same
# writers as tests/hostapp/test_fwrestore (mkrestoretest.py): a backup of this board's chip, a backup of another chip, a converted (foreign) .cor, a .cor of ours,
# a vendor-style .cfw that is not on the table, a MultiCore update package, a tester .cfw
import subprocess
fwr_dir = os.path.join(root + "_fwr", "Usb0", "fw")
os.makedirs(fwr_dir, exist_ok=True)
subprocess.check_call([sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "mkrestoretest.py"), fwr_dir])
for junk in ("facts.txt", "icon.bin"):
    os.remove(os.path.join(fwr_dir, junk))

# T152: a seventh tree (<root>_txu) for the MultiCore update (U on a .txu in the File Browser), the flash protection and the ESP32 inspection (F8): .txu files from the
# real writer (tests/hostapp/mktxutest.py), vendor-style files with and without an ESP32 image set (mkesptest.py), three partial cores for the running host and two
# large cores on the SD card (the S2 question counts them).
import test_cor_pack as TC
here = os.path.dirname(os.path.abspath(__file__))
txu_dir = os.path.join(root + "_txu", "Usb0", "upd")
os.makedirs(txu_dir, exist_ok=True)
subprocess.check_call([sys.executable, os.path.join(here, "..", "mktxutest.py"), txu_dir])
for junk in os.listdir(txu_dir):                      # the browser shows 13 rows: only the files the bench uses stay
    if junk not in ("both.txu", "newkey.txu", "iface_bad.txu", "iface_fixed.txu", "crc.txu", "payload_app.txu", "foreign_origin.txu", "not_txu.cfw", "not_txu.ue2"):
        os.remove(os.path.join(txu_dir, junk))
esp_dir = os.path.join(root + "_txu", "Usb0", "esp")
os.makedirs(esp_dir, exist_ok=True)
subprocess.check_call([sys.executable, os.path.join(here, "..", "mkesptest.py"), esp_dir])
for name in sorted(os.listdir(esp_dir)):
    if name not in ("v111.ue2", "v18.ue2", "app_only.ue2", "damaged.ue2", "plain.cfw"):
        os.remove(os.path.join(esp_dir, name))

def put_t(path, data):
    p = os.path.join(root + "_txu", path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

for i in (1, 2, 3):
    put_t("SD/cores/partial%d.cor" % i, core("Partial core %d" % i, "1.%d" % i))
for i in (1, 2):
    put_t("SD/cores/large%d.cor" % i, C.pack_large(cid="large%d" % i, name="Large core %d" % i, version="2.%d" % i, bit=TC.full_bit(frames=2000),
                                                   app=bytes((j * 3) & 0xFF for j in range(3000)), icon=icon))
put_t("Usb0/upd/notes.txt", b"not an update\n")
put_t("Usb0/upd/gideon.cfw", cfw([G50, G100]))

# T271: an eighth tree (<root>_txp) for the app patches (.txp): two vendor firmwares as boot menu entries (the bitstreams of a .ue2 as the vendors ship them: one per FPGA),
# three patches registered in /SD/patches (made by tools/txp_pack.py from the very bitstreams of the firmwares), four files in the File Browser's inbox, and
# (<root>_nosd) the same without a card.
import hashlib
import txp_pack as TP
txp_root = root + "_txp"
nosd_root = root + "_nosd"

def put_x(base, path, data):
    p = os.path.join(base, path)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data)

G50b = bit_file("u64_mk2_artix;UserID=0XFFFFFFFF;Version=2024.1", "7a50tfgg484", "2026/11/20", "09:30:12", 0x0362C093, False)
G100b = bit_file("u64_mk2_artix;UserID=0XFFFFFFFF;Version=2024.1", "7a100tfgg484", "2026/11/20", "09:31:44", 0x03631093, False)
papp = bytes((i * 13 + 7) & 0xFF for i in range(0x14000))
def patch(name, ver, base_ver, bits, esp="1.14"):
    return TP.pack(name, ver, "jusii", "C64 Ultimate", base_ver, bits, papp, esp, "1.14")

put_x(txp_root, "Usb0/fw/c64u-1.2.1.ue2", ue2([G50, G100]))
put_x(txp_root, "Usb0/fw/c64u-1.3.0.ue2", ue2([G50b, G100b]))
put_x(txp_root, "Usb0/cores/vc20.cor", core("VC-20 (PAL)", "0.1", icon=icon))
put_x(txp_root, "Usb0/appfw/prkl-1.2.1s2p30.ue2", ue2([]))     # T292 P2: a vendor-style file with an application and no bitstream: P makes a patch of it
put_x(txp_root, "SD/patches/Prkl_1.2.1s2p12.txp", patch("prkl", "1.2.1s2p12", "1.2.1", [G50, G100]))
put_x(txp_root, "SD/patches/Prkl_1.2.1s2p19.txp", patch("prkl", "1.2.1s2p19", "1.2.1", [G50, G100]))
put_x(txp_root, "SD/patches/Prkl_1.3.0s1p01.txp", patch("prkl", "1.3.0s1p01", "1.3.0", [G50b, G100b]))
put_x(txp_root, "Usb0/inbox/Prkl_1.2.1s2p20.txp", patch("prkl", "1.2.1s2p20", "1.2.1", [G50, G100]))
put_x(txp_root, "Usb0/inbox/Prkl_1.3.2s1p01.txp", patch("prkl", "1.3.2s1p01", "1.3.2", [bit_file("u64_mk2_artix;UserID=0XFFFFFFFF;Version=2024.1", "7a50tfgg484", "2026/12/01", "10:00:00", 0x0362C093, False)]))
put_x(txp_root, "Usb0/inbox/Prkl_needs_new_esp.txp", patch("prkl", "1.2.1s2p21", "1.2.1", [G50, G100], esp="1.30"))
bad_txp = bytearray(patch("prkl", "1.2.1s2p22", "1.2.1", [G50, G100]))
bad_txp[-100] ^= 0xFF                                          # a byte inside the application: its SHA-256 no longer matches
put_x(txp_root, "Usb0/inbox/Prkl_damaged.txp", bytes(bad_txp))

def fwentry(base, rel, name, bitfile, defcfg=""):
    data = open(os.path.join(base, rel), "rb").read()
    st = os.stat(os.path.join(base, rel))
    return "core=/%s|%s|%s|%d|%d|00000000%s\n" % (rel, name, hashlib.sha256(bitfile).hexdigest(), len(data), int(st.st_mtime), "|" + defcfg if defcfg else "")

put_x(txp_root, "Flash/boot.cfg", ("default=1\n" + "core=/Usb0/cores/vc20.cor|VC-20 (PAL)||0\n" +
      fwentry(txp_root, "Usb0/fw/c64u-1.2.1.ue2", "C64 Ultimate 1.2.1", G50, "@Prkl_1.2.1s2p19.txp") +
      fwentry(txp_root, "Usb0/fw/c64u-1.3.0.ue2", "C64 Ultimate 1.3.0", G50b, "@Prkl_1.2.1s2p12.txp")).encode())
put_x(nosd_root, "Usb0/inbox/Prkl_1.2.1s2p20.txp", patch("prkl", "1.2.1s2p20", "1.2.1", [G50, G100]))
put_x(nosd_root, "Usb0/fw/c64u-1.2.1.ue2", ue2([G50, G100]))
put_x(nosd_root, "Flash/boot.cfg", ("default=-1\n" + fwentry(nosd_root, "Usb0/fw/c64u-1.2.1.ue2", "C64 Ultimate 1.2.1", G50)).encode())

# T292 P3 (#288): the Cores and ROMs page over a card with 30 cores (a folder and a .cfg each: 90 entries, past the old 64 of the listing), and over a card whose cores folder is
# bigger than the page reads (300 files): the page says so and offers nothing for deletion.
for tag, ncore, nfile in (("_cm30", 30, 0), ("_cmbig", 8, 300)):
    for i in range(ncore):
        put_x(root + tag, "SD/cores/core%02d.cor" % i, core("Core %02d" % i, "1.0"))
        put_x(root + tag, "SD/cores/core%02d.cfg" % i, b"x\n")
        put_x(root + tag, "SD/cores/core%02d/core%02d.cfg" % (i, i), b"x\n")
    put_x(root + tag, "SD/cores/zz-notes.txt", b"belongs to no core\n")
    for i in range(nfile):
        put_x(root + tag, "SD/cores/x%03d.txt" % i, b"x\n")
    put_x(root + tag, "Flash/boot.cfg", b"default=-1\n")

# T296 S5: the config overlay over a core with more configs than the overlay shows (20; HC_CFGOV_ROWS = 8): the boot menu's one entry, RIGHT opens the overlay, + and - page it
cfgpg = root + "_cfgpg"
put_x(cfgpg, "SD/cores/big.cor", core("Big core", "1.0"))
for i in range(20):
    put_x(cfgpg, "SD/cores/big/configs/cfg%02d.cfg" % i, b"x\n")
put_x(cfgpg, "Flash/boot.cfg", b"default=0\ncore=/SD/cores/big.cor|Big core||0\n")

# T296 B2: the boot menu editor over 20 entries (more than its window shows): Page Down / Page Up move its window
edpg = root + "_edpg"
text = "default=0\n"
for i in range(20):
    put_x(edpg, "SD/cores/e%02d.cor" % i, core("Entry core %02d" % i, "1.0"))
    text += "core=/SD/cores/e%02d.cor|Entry %02d||0\n" % (i, i)
put_x(edpg, "Flash/boot.cfg", text.encode())

# T304 S4: a stock firmware as a large .cor (mkrestoretest.py's backup of Commodore 1.1.0, origin backup) with 7 configs, a core of ours and a stock firmware as a
# .ue2 (D4) in the boot menu: RIGHT on the stock .cor shows "Start with default settings" below "Boot safe graphics mode" (10 rows: the overlay's window scrolls to
# it, R1), on the .ue2 after "Start with its settings" (R6: a firmware file's first row); RIGHT on the core of ours shows no such row
t304 = root + "_t304"
put_x(t304, "Usb0/fw/c64u-1.1.0.cor", open(os.path.join(fwr_dir, "backup.cor"), "rb").read())
for n in ("Games", "Demos", "Music", "BASIC", "GEOS", "NTSC tests", "Tape"):
    put_x(t304, "Usb0/fw/c64u-1.1.0/configs/%s.cfg" % n, b"x\n")
put_x(t304, "Usb0/cores/vc20.cor", core("VC-20 (PAL)", "0.1", icon=icon))
put_x(t304, "Usb0/fw/c64u-1.2.1.ue2", ue2([G50, G100]))
put_x(t304, "Flash/boot.cfg", ("default=1\ncore=/Usb0/fw/c64u-1.1.0.cor|Commodore 1.1.0||0\ncore=/Usb0/cores/vc20.cor|VC-20 (PAL)||0\n" +
      fwentry(t304, "Usb0/fw/c64u-1.2.1.ue2", "C64 Ultimate 1.2.1", G50)).encode())

# T294: the setup wizard's tree (<root>_wiz). Every core with a description (cores/<id>/app/desc.toml) as a .cor with its real record 6, so the ROM page reads
# each core's ROM rows (a list longer than the page; the cores that need ROM files miss them, there are none) and the picture page finds the cores with System Mode.
# Every core has its folder but two (the folder step names them); the C128's .cfg holds its own System Mode PAL (the picture page says "its own"). Two EDIDs for the
# menu simulator's --edid: edid60.bin names only 60 Hz modes (the picture page is shown), edid50.bin names 576p50 too (it is not).
import re
import descrec
wiz = root + "_wiz"
put_x(wiz, "Flash/boot.cfg", b"default=0\ncore=/SD/cores/c128.cor|Commodore 128||0\n")
for cid in sorted(os.listdir(cores)):
    d = os.path.join(cores, cid, "app", "desc.toml")
    if not os.path.exists(d):
        continue
    text = open(d).read()
    try:
        rec = descrec.compile_text(text, d)
    except Exception:
        continue                                                   # a description the compiler refuses outside its lane: not in this tree
    m = re.search(r'^name = "([^"]+)"', text, re.M)
    put_x(wiz, "SD/cores/%s.cor" % cid, C.pack(m.group(1) if m else cid, "1.0", bit, app, 0x30000, 0x30010, HOST, contract=C.CONTRACT, desc=rec))
    if cid in ("coleco", "ti99"):
        continue                                                   # no folder yet: added by hand after the install
    for sub in ("roms", "saves", "configs"):
        os.makedirs(os.path.join(wiz, "SD/cores", cid, sub), exist_ok=True)
put_x(wiz, "SD/cores/c128/c128.cfg", b"[C128 Settings]\nSystem Mode=PAL\n")
def edid(vics):
    """An EDID of 256 bytes: the base block (a header, no detailed timing) and a CEA extension whose video data block names the VICs."""
    b = bytearray(128)
    b[0:8] = b"\x00\xff\xff\xff\xff\xff\xff\x00"
    b[18], b[19] = 1, 3
    for i in range(8):
        b[38 + 2 * i] = b[39 + 2 * i] = 0x01
    b[126] = 1
    b[127] = (0x100 - sum(b[:127]) % 256) % 256
    e = bytearray(128)
    e[0], e[1] = 0x02, 0x03
    blk = bytes([0x40 | len(vics)]) + bytes(vics)
    e[4:4 + len(blk)] = blk
    e[2] = 4 + len(blk)
    e[127] = (0x100 - sum(e[:127]) % 256) % 256
    return bytes(b + e)
put_x(wiz, "edid60.bin", edid([2, 4, 16]))                          # 480p, 720p60, 1080p60
put_x(wiz, "edid50.bin", edid([2, 4, 16, 17, 19, 31]))              # ... and 576p50, 720p50, 1080p50
# T299 round 2: <root>_wiznew, a new installation: the same cores, none has a folder yet (the folder step makes them, the tour that follows shows the first core's)
import shutil
wiznew = root + "_wiznew"
shutil.copytree(wiz, wiznew)
for cid in os.listdir(os.path.join(wiznew, "SD/cores")):
    p = os.path.join(wiznew, "SD/cores", cid)
    if os.path.isdir(p):
        shutil.rmtree(p)
# T299 round 2 item 8: <root>_wizvc, one core that misses three ROM files by several names (the ROM tour's step 2 names them; a name must not break inside at 480p)
wizvc = root + "_wizvc"
shutil.copytree(wiz, wizvc)
for cid in os.listdir(os.path.join(wizvc, "SD/cores")):
    p = os.path.join(wizvc, "SD/cores", cid)
    if cid != "vc20.cor" and cid != "vc20":
        shutil.rmtree(p) if os.path.isdir(p) else os.remove(p)
