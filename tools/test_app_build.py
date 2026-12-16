#!/usr/bin/env python3
"""Host test for tools/app_build.py (T239.3 P3-2): the [sizes] table of a TOML B (defaults read from the headers, the range of each key, the coupling of two keys), the appsizes.h that
carries what a TOML B names, the record checked against the same table (the compiler and the reader refuse the same record), the split of the sources into the ones that depend on the
core and the ones that do not (from the compiler's own .d file, else from the text), and the flag list of the SDK against the core app Makefile. Unit and happy path.

  python3 tools/test_app_build.py        (also collected by python3 -m pytest tools/test_app_build.py)
"""
import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import app_build as A  # noqa: E402
import descrec as D  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, ".."))
INC = [os.path.join(ROOT, "coreapp", "src")]
MAKEFILE = os.path.join(ROOT, "host-app", "target", "u64ii", "riscv", "coreapp", "Makefile")
APPFLAGS = os.path.join(ROOT, "app", "lib", "appflags.mk")
EXAMPLE = os.path.join(ROOT, "app", "sdkpkg", "example", "app")


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    open(path, "w").write(text)


def toml_b(body):
    d = tempfile.mkdtemp()
    p = os.path.join(d, "b.toml")
    write(p, '[app]\nname = "t"\n' + body)
    return p


class Sizes(unittest.TestCase):
    def test_every_default_is_the_headers(self):
        eff = A.effective({}, INC)
        self.assertEqual(eff["ops"], 400)
        self.assertEqual(eff["report_bytes"], 28672)
        self.assertEqual(eff["record_bytes"], 0x20000)
        self.assertEqual(eff["rec_values"], 8192)
        self.assertEqual(len(eff), len(A.SIZES))

    def test_the_shared_app_names_no_size(self):
        self.assertEqual(A.load_sizes(os.path.join(ROOT, "coreapp", "libs", "shared.toml"), INC), {})

    def test_appsizes_carries_what_is_named(self):
        p = toml_b("[sizes]\nops = 500\nrecord_bytes = 65536\nrec_ftypes = 20\n")
        out = tempfile.mkdtemp()
        named = A.cmd_sizes(p, out, INC)
        self.assertEqual(named, {"ops": 500, "record_bytes": 65536, "rec_ftypes": 20})
        text = open(os.path.join(out, "appsizes.h")).read()
        self.assertIn("#define OPS_MAX 500\n", text)
        self.assertIn("#define DESCREC_MAX_SIZE 65536U\n", text)
        self.assertIn("#define DR_FTYPES 20\n", text)
        self.assertNotIn("STATES_MAX", text)
        self.assertFalse([l for l in text.split("\n") if l.lstrip().startswith("//")])        # -include of assembler files too: no // comment line

    def test_elements_reach_appsizes_and_the_compiler(self):
        p = toml_b("[sizes]\nelements = 3\n")
        out = tempfile.mkdtemp()
        named = A.cmd_sizes(p, out, INC)
        self.assertEqual(named, {"elements": 3})
        self.assertIn("#define OVL_ELEMENTS_MAX 3\n", open(os.path.join(out, "appsizes.h")).read())
        self.assertEqual(A.effective({}, INC)["elements"], 16)                         # overlay.h's own number when TOML B names none
        self.assertEqual(A.effective({"elements": 3}, INC)["elements"], 3)

    def test_every_key_names_a_macro_the_headers_define(self):
        for key, (macro, header, _, _) in A.SIZES.items():
            text = open(os.path.join(INC[0], header)).read()
            self.assertRegex(text, r"(?m)^#ifndef %s\b" % macro, key)         # the header lets the build override it


class Record(unittest.TestCase):
    def setUp(self):
        self.limits = dict(D.LIMITS)
        self.mods = {k: getattr(D, k) for k in ("MAX_SIZE", "KEYS_MAX", "WINDOWS_MAX", "BLOCKS_MAX", "PROPS_MAX", "FIELDS_MAX", "STATES_MAX", "ELEMENTS_MAX")}

    def tearDown(self):
        D.LIMITS.clear()
        D.LIMITS.update(self.limits)
        for k, v in self.mods.items():
            setattr(D, k, v)

    def test_the_example_record_fits_the_example_sizes(self):
        rec = os.path.join(tempfile.mkdtemp(), "r.bin")
        D.apply_sizes(A.load_sizes(os.path.join(EXAMPLE, "toml_b.toml"), INC))
        open(rec, "wb").write(D.compile_checked(open(os.path.join(EXAMPLE, "desc.toml")).read(), None, what="desc.toml", maps={}))
        A.cmd_record(os.path.join(EXAMPLE, "toml_b.toml"), rec, INC)

    def test_the_element_maximum_of_toml_b_is_the_compilers(self):
        def ui(n):
            return "".join('[[element]]\nname = "e%d"\nanchor = "center"\nw = 10\nh = 10\n' % i for i in range(n))
        D.apply_sizes(A.load_sizes(toml_b("[sizes]\nelements = 3\n"), INC))
        self.assertEqual(D.ELEMENTS_MAX, 3)
        D.compile_checked(ui(3), None, what="ui.toml", maps={})
        with self.assertRaises(D.DescError):
            D.compile_checked(ui(4), None, what="ui.toml", maps={})

    def test_apply_sizes_moves_the_compilers_limits(self):
        D.apply_sizes({"rec_binds": 900, "rec_keys": 80, "record_bytes": 0x40000, "ops": 5})
        self.assertEqual(D.LIMITS["bind"], 900)
        self.assertEqual(D.KEYS_MAX, 80)
        self.assertEqual(D.MAX_SIZE, 0x40000)


class HostRecord(unittest.TestCase):
    """T239.6 S1: [app] record of a host-kind TOML B, compiled against its [sizes] into apprec.c (app_record[], app_record_n)."""
    setUp, tearDown = Record.setUp, Record.tearDown                    # the compiler's maxima are put back after each test
    HOST = os.path.join(ROOT, "host", "app", "sdk.toml")
    MAPS = [os.path.join(ROOT, "app", "sdkpkg", "maps")]

    @staticmethod
    def c_bytes(text):
        body = text.split("app_record[] __attribute__((aligned(4))) = {", 1)[1].split("};", 1)[0]
        return bytes(int(x, 16) for x in body.replace(",", " ").split())

    def test_the_hosts_record_is_its_files_merged_and_compiled(self):
        files = A.record_files(self.HOST)
        self.assertEqual([os.path.relpath(p, os.path.dirname(self.HOST)) for p in files],
                         ["menu/%s.toml" % n for n in ("frame", "route", "f1", "f3", "f5", "f7", "f8", "keys", "legends", "api")])
        blob = A.app_record(self.HOST, INC, self.MAPS)
        self.assertEqual(blob, D.compile_files([(os.path.basename(p), open(p).read()) for p in files], maps=D.load_maps(self.MAPS)))
        self.assertEqual(D.KEYS_MAX, 256)                               # the host's [sizes] rec_keys
        out = tempfile.mkdtemp()
        self.assertEqual(A.cmd_apprec(self.HOST, out, INC, self.MAPS), len(blob))
        text = open(os.path.join(out, "apprec.c")).read()
        self.assertEqual(self.c_bytes(text), blob)
        self.assertIn("const uint32_t app_record_n = %du;" % len(blob), text)
        self.assertIn('extern "C" {', text)
        stamp = os.stat(os.path.join(out, "apprec.c")).st_mtime_ns
        os.utime(os.path.join(out, "apprec.c"), ns=(stamp - 10 ** 9, stamp - 10 ** 9))
        A.cmd_apprec(self.HOST, out, INC, self.MAPS)                    # the same record: the file is not written again (make rebuilds nothing)
        self.assertEqual(os.stat(os.path.join(out, "apprec.c")).st_mtime_ns, stamp - 10 ** 9)

    def test_the_record_is_held_to_the_sizes_of_its_toml_b(self):
        rows = "".join('[[key]]\nnode = "menu"\nkey = "f%d"\ndo = "swallow"\n' % (1 + i % 8) for i in range(65))
        small = toml_b('record = "r.toml"\n')
        write(os.path.join(os.path.dirname(small), "r.toml"), rows)
        with self.assertRaises(A.BuildError):
            A.app_record(small, INC)                                    # descrec.h's 64 rows
        big = toml_b('record = ["r.toml"]\n[sizes]\nrec_keys = 256\n')
        write(os.path.join(os.path.dirname(big), "r.toml"), rows)
        self.assertTrue(A.app_record(big, INC))

    def test_what_record_may_name(self):
        self.assertEqual(A.record_files(toml_b("")), [])
        self.assertIsNone(A.app_record(toml_b(""), INC))
        for bad in ('record = "../x.toml"\n', 'record = []\n', 'record = 3\n', 'record = "x.txt"\n', 'record = "gone.toml"\n', 'record = ["a.toml", "a.toml"]\n'):
            p = toml_b(bad)
            write(os.path.join(os.path.dirname(p), "a.toml"), "")
            with self.assertRaises(A.BuildError, msg=bad):
                A.record_files(p)
        with self.assertRaises(A.BuildError):
            A.cmd_apprec(toml_b(""), tempfile.mkdtemp(), INC)          # nothing to link


class Split(unittest.TestCase):
    def tree(self):
        d = tempfile.mkdtemp()
        inc = os.path.join(d, "inc")
        src = os.path.join(d, "src")
        write(os.path.join(inc, "ops.h"), "#define OPS_MAX 4\n")
        write(os.path.join(inc, "plain.h"), "int plain(void);\n")
        write(os.path.join(inc, "viaops.h"), '#include "ops.h"\n')
        write(os.path.join(src, "a.cc"), '#include "plain.h"\n')
        write(os.path.join(src, "b.cc"), '#include "viaops.h"\n')
        write(os.path.join(src, "c.c"), '#include <stdint.h>\n#include "plain.h"\n')
        listing = os.path.join(d, "incdirs.txt")
        write(listing, inc + "\n")
        return d, inc, src, listing

    def test_by_text(self):
        d, inc, src, listing = self.tree()
        got = A.sized([inc], [os.path.join(src, f) for f in ("a.cc", "b.cc", "c.c")])
        self.assertEqual([os.path.basename(x) for x in got], ["b.cc"])

    def test_split_writes_both_lists(self):
        d, inc, src, listing = self.tree()
        out = os.path.join(d, "out", "sdkbase")
        A.cmd_split([inc], out, [os.path.join(src, f) for f in ("a.cc", "b.cc")])
        self.assertEqual([os.path.basename(x.strip()) for x in open(os.path.join(out, "sized.real"))], ["b.cc"])
        self.assertEqual([os.path.basename(x.strip()) for x in open(os.path.join(out, "unsized.real"))], ["a.cc"])

    def test_the_core_apps_sources_split_into_both_groups(self):
        # the real include path: what the closure of the text says about the tree's own sources
        incs = [os.path.join(ROOT, d) for d in ("coreapp/src", "app/sdk", "app/loaders", "app/lib/cbm1541", "uicore", "coreapp/cores")]
        got = {os.path.basename(x) for x in A.sized(incs, [os.path.join(ROOT, "coreapp/src", f) for f in ("ops.cc", "descrec.cc", "diag.cc", "sha256.c", "heapcfg.c")])}
        self.assertEqual(got, {"ops.cc", "descrec.cc", "diag.cc"})


class CoreAppToml(unittest.TestCase):
    """V-4: the VIC-20's app is linked against its own TOML A and the blocks of the base's TOML A that its TOML B names (descrec.merge_toml_a)."""

    def vic20_head(self):
        app = os.path.join(ROOT, "cores", "vc20", "app")
        core = D.toml_loads(open(os.path.join(app, "gateware.toml")).read())
        sdk = D.toml_loads(open(os.path.join(app, "sdk.toml")).read())["app"]
        base = D.toml_loads(open(os.path.join(ROOT, "coreapp", "gateware", sdk["base_toml_a"])).read())
        doc = D.resolve_maps(D.merge_toml_a(core, base, sdk["base_blocks"], "t"), D.load_maps([os.path.join(ROOT, "app", "sdkpkg", "maps")]))
        return sdk, core, doc, D.drivers_files(doc, "t")[0]

    def test_the_vic20_driver_table_holds_the_blocks_its_two_files_name(self):
        sdk, core, doc, head = self.vic20_head()
        self.assertEqual(sdk["base_toml_a"], "host.toml")        # V-4b: the VIC-20 runs on the host bitstream, its base blocks are the host's
        self.assertEqual(sorted(b["name"] for b in doc["block"]), sorted(sdk["base_blocks"] + [b["name"] for b in core["block"]]))
        for macro in ("DRV_HAS_cart_regs", "DRV_HAS_drive_a", "DRV_HAS_icap_id", "DRV_HAS_partition", "DRV_HAS_iec_status", "DRV_ident_caps_RD()", "DRV_cart_regs_mode_WR(v)",
                      "DRV_machine_ram_ext_ADDR", "DRV_icap_id_id_loader", "DRV_partition_decouple_request_MASK", "DRV_icap_enable_enable_on_on", "DRV_iec_status_version_RD()"):
            self.assertIn(macro, head)
        self.assertEqual(doc["identity"]["id"], "VC20")          # the core's identity, not the shared app's
        D.ldfrag_doc(doc, "t")

    def test_the_vic20_driver_table_has_the_block_of_no_probe_the_app_does_not_run(self):
        # hw.cc HwBoardProbe::blocks() sets a bit of board.h BB_* from DRV_HAS_<block>: the VIC-20's table has the blocks of the ICAP loader, drive_a and iec_status, and none of the others
        import re
        _, _, doc, head = self.vic20_head()
        with open(os.path.join(ROOT, "coreapp", "src", "hw.cc")) as f:
            text = f.read()
        body = text[text.index("uint32_t blocks()"):text.index("uint8_t icap_id()")]
        asked = re.findall(r"#ifdef (DRV_HAS_\w+|HW_HAS_ICAP)\s+b \|= (BB_\w+);", body)
        self.assertEqual(sorted(bb for _, bb in asked), ["BB_CART", "BB_CMD_IF", "BB_DRIVE_A", "BB_ICAP", "BB_IEC", "BB_REU", "BB_RING"])
        have = {bb for macro, bb in asked if macro == "HW_HAS_ICAP" or ("#define %s 1" % macro) in head.splitlines()}
        self.assertEqual(have, {"BB_ICAP", "BB_DRIVE_A", "BB_IEC"})
        # the shared app's table (shared.toml) has every one of them: no probe of the C64 app is lost
        sh = D.resolve_maps(D.toml_loads(open(os.path.join(ROOT, "coreapp", "gateware", "shared.toml")).read()), D.load_maps([os.path.join(ROOT, "app", "sdkpkg", "maps")]))
        shared = D.drivers_files(sh, "s")[0].splitlines()
        for macro, bb in asked:
            if macro != "HW_HAS_ICAP":
                self.assertIn("#define %s 1" % macro, shared, bb)
        self.assertIn("#define DRV_HAS_icap 1", shared)


class Flags(unittest.TestCase):
    def test_the_sdk_flags_are_the_makefiles(self):
        A.cmd_flags(MAKEFILE, APPFLAGS)



if __name__ == "__main__":
    unittest.main()
